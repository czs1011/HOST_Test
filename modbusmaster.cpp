#include "modbusmaster.h"

ModbusMaster::ModbusMaster(QSerialPort *serialPort, QObject *parent)
    : QObject(parent), m_serialPort(serialPort), m_isReading(false), m_currentFunctionCode(0x03)
{
    m_timeoutTimer = new QTimer(this);
    m_timeoutTimer->setSingleShot(true);
    m_timeoutTimer->setInterval(1000);  // 1秒超时
    
    connect(m_serialPort, &QSerialPort::readyRead, this, &ModbusMaster::onReadyRead);
    connect(m_timeoutTimer, &QTimer::timeout, this, &ModbusMaster::onTimeout);
}

bool ModbusMaster::readHoldingRegisters(int slaveAddress, int startAddress, int quantity)
{
    if (!m_serialPort || !m_serialPort->isOpen()) {
        emit errorOccurred(slaveAddress, "串口未打开");
        return false;
    }

    if (slaveAddress < 1 || slaveAddress > 247) {
        emit errorOccurred(slaveAddress, "无效的从站地址");
        return false;
    }

    if (quantity < 1 || quantity > 125) {
        emit errorOccurred(slaveAddress, "寄存器数量超出范围(1-125)");
        return false;
    }

    // 构建Modbus RTU请求帧
    QByteArray request;
    request.append(static_cast<quint8>(slaveAddress));        // 从站地址
    request.append(static_cast<quint8>(0x03));                // 功能码：读取保持寄存器
    request.append(static_cast<quint8>((startAddress >> 8) & 0xFF));   // 起始地址高字节
    request.append(static_cast<quint8>(startAddress & 0xFF));           // 起始地址低字节
    request.append(static_cast<quint8>((quantity >> 8) & 0xFF));       // 数量高字节
    request.append(static_cast<quint8>(quantity & 0xFF));               // 数量低字节

    // 计算CRC
    quint16 crc = crc16(request);
    request.append(static_cast<quint8>(crc & 0xFF));         // CRC低字节
    request.append(static_cast<quint8>((crc >> 8) & 0xFF));  // CRC高字节

    // 发送请求
    m_serialPort->write(request);
    m_serialPort->flush();

    // 等待响应（最多等待1秒）
    if (!m_serialPort->waitForReadyRead(1000)) {
        emit errorOccurred(slaveAddress, "等待响应超时");
        return false;
    }

    // 读取响应
    QByteArray response = m_serialPort->readAll();

    // 检查响应长度
    int expectedLength = 5 + quantity * 2; // 地址(1) + 功能码(1) + 字节数(1) + 数据(2*N) + CRC(2)
    if (response.length() < expectedLength) {
        emit errorOccurred(slaveAddress, QString("响应长度不足: %1 / %2").arg(response.length()).arg(expectedLength));
        return false;
    }

    // 验证地址和功能码
    if (static_cast<quint8>(response[0]) != slaveAddress || static_cast<quint8>(response[1]) != 0x03) {
        // 检查是否是异常响应
        if (response[1] == 0x83) {
            emit errorOccurred(slaveAddress, QString("Modbus异常响应: 功能码%1").arg(response[2]));
        } else {
            emit errorOccurred(slaveAddress, "响应地址或功能码不匹配");
        }
        return false;
    }

    // 验证CRC
    quint16 responseCrc = static_cast<quint16>(static_cast<quint8>(response[response.length() - 1]) << 8) |
                          static_cast<quint8>(response[response.length() - 2]);
    QByteArray dataWithoutCrc = response.left(response.length() - 2);
    if (responseCrc != crc16(dataWithoutCrc)) {
        emit errorOccurred(slaveAddress, "CRC校验失败");
        return false;
    }

    // 解析寄存器值
    m_lastReadValues.clear();
    int byteCount = static_cast<quint8>(response[2]);
    Q_UNUSED(byteCount);
    for (int i = 0; i < quantity; i++) {
        int offset = 3 + i * 2;
        quint16 value = static_cast<quint16>(static_cast<quint8>(response[offset]) << 8) | static_cast<quint8>(response[offset + 1]);
        m_lastReadValues.append(value);
    }

    emit responseReceived(slaveAddress, m_lastReadValues);
    return true;
}

void ModbusMaster::asyncReadHoldingRegisters(int slaveAddress, int startAddress, int quantity)
{
    if (!m_serialPort || !m_serialPort->isOpen()) {
        emit errorOccurred(slaveAddress, "串口未打开");
        return;
    }

    if (slaveAddress < 1 || slaveAddress > 247) {
        emit errorOccurred(slaveAddress, "无效的从站地址");
        return;
    }

    if (quantity < 1 || quantity > 125) {
        emit errorOccurred(slaveAddress, "寄存器数量超出范围(1-125)");
        return;
    }

    // 保存当前读取状态
    m_currentSlaveAddress = slaveAddress;
    m_currentQuantity = quantity;
    m_currentFunctionCode = 0x03;
    m_isReading = true;

    // 构建Modbus RTU请求帧
    QByteArray request;
    request.append(static_cast<quint8>(slaveAddress));
    request.append(static_cast<quint8>(0x03));
    request.append(static_cast<quint8>((startAddress >> 8) & 0xFF));
    request.append(static_cast<quint8>(startAddress & 0xFF));
    request.append(static_cast<quint8>((quantity >> 8) & 0xFF));
    request.append(static_cast<quint8>(quantity & 0xFF));

    quint16 crc = crc16(request);
    request.append(static_cast<quint8>(crc & 0xFF));
    request.append(static_cast<quint8>((crc >> 8) & 0xFF));

    // 发送请求
    m_serialPort->write(request);
    m_serialPort->flush();
    
    // 启动超时定时器
    m_timeoutTimer->start();
}

// 读取输入寄存器 (功能码 0x04) - 同步版本
bool ModbusMaster::readInputRegisters(int slaveAddress, int startAddress, int quantity)
{
    if (!m_serialPort || !m_serialPort->isOpen()) {
        emit errorOccurred(slaveAddress, "串口未打开");
        return false;
    }

    if (slaveAddress < 1 || slaveAddress > 247) {
        emit errorOccurred(slaveAddress, "无效的从站地址");
        return false;
    }

    if (quantity < 1 || quantity > 125) {
        emit errorOccurred(slaveAddress, "寄存器数量超出范围(1-125)");
        return false;
    }

    // 构建Modbus RTU请求帧
    QByteArray request;
    request.append(static_cast<quint8>(slaveAddress));        // 从站地址
    request.append(static_cast<quint8>(0x04));                // 功能码：读取输入寄存器
    request.append(static_cast<quint8>((startAddress >> 8) & 0xFF));   // 起始地址高字节
    request.append(static_cast<quint8>(startAddress & 0xFF));           // 起始地址低字节
    request.append(static_cast<quint8>((quantity >> 8) & 0xFF));       // 数量高字节
    request.append(static_cast<quint8>(quantity & 0xFF));               // 数量低字节

    // 计算CRC
    quint16 crc = crc16(request);
    request.append(static_cast<quint8>(crc & 0xFF));         // CRC低字节
    request.append(static_cast<quint8>((crc >> 8) & 0xFF));  // CRC高字节

    // 发送请求
    m_serialPort->write(request);
    m_serialPort->flush();

    // 等待响应（最多等待1秒）
    if (!m_serialPort->waitForReadyRead(1000)) {
        emit errorOccurred(slaveAddress, "等待响应超时");
        return false;
    }

    // 读取响应
    QByteArray response = m_serialPort->readAll();

    // 检查响应长度
    int expectedLength = 5 + quantity * 2; // 地址(1) + 功能码(1) + 字节数(1) + 数据(2*N) + CRC(2)
    if (response.length() < expectedLength) {
        emit errorOccurred(slaveAddress, QString("响应长度不足: %1 / %2").arg(response.length()).arg(expectedLength));
        return false;
    }

    // 验证地址和功能码
    if (static_cast<quint8>(response[0]) != slaveAddress || static_cast<quint8>(response[1]) != 0x04) {
        // 检查是否是异常响应
        if (static_cast<quint8>(response[1]) == 0x84) {
            emit errorOccurred(slaveAddress, QString("Modbus异常响应: 功能码%1").arg(response[2]));
        } else {
            emit errorOccurred(slaveAddress, "响应地址或功能码不匹配");
        }
        return false;
    }

    // 验证CRC
    quint16 responseCrc = static_cast<quint16>(static_cast<quint8>(response[response.length() - 1]) << 8) |
                          static_cast<quint8>(response[response.length() - 2]);
    QByteArray dataWithoutCrc = response.left(response.length() - 2);
    if (responseCrc != crc16(dataWithoutCrc)) {
        emit errorOccurred(slaveAddress, "CRC校验失败");
        return false;
    }

    // 解析寄存器值
    m_lastReadValues.clear();
    int byteCount = static_cast<quint8>(response[2]);
    Q_UNUSED(byteCount);
    for (int i = 0; i < quantity; i++) {
        int offset = 3 + i * 2;
        quint16 value = static_cast<quint16>(static_cast<quint8>(response[offset]) << 8) | static_cast<quint8>(response[offset + 1]);
        m_lastReadValues.append(value);
    }

    emit responseReceived(slaveAddress, m_lastReadValues);
    return true;
}

// 异步读取输入寄存器
void ModbusMaster::asyncReadInputRegisters(int slaveAddress, int startAddress, int quantity)
{
    if (!m_serialPort || !m_serialPort->isOpen()) {
        emit errorOccurred(slaveAddress, "串口未打开");
        return;
    }

    if (slaveAddress < 1 || slaveAddress > 247) {
        emit errorOccurred(slaveAddress, "无效的从站地址");
        return;
    }

    if (quantity < 1 || quantity > 125) {
        emit errorOccurred(slaveAddress, "寄存器数量超出范围(1-125)");
        return;
    }

    // 保存当前读取状态
    m_currentSlaveAddress = slaveAddress;
    m_currentQuantity = quantity;
    m_currentFunctionCode = 0x04;
    m_isReading = true;

    // 构建Modbus RTU请求帧
    QByteArray request;
    request.append(static_cast<quint8>(slaveAddress));
    request.append(static_cast<quint8>(0x04));
    request.append(static_cast<quint8>((startAddress >> 8) & 0xFF));
    request.append(static_cast<quint8>(startAddress & 0xFF));
    request.append(static_cast<quint8>((quantity >> 8) & 0xFF));
    request.append(static_cast<quint8>(quantity & 0xFF));

    quint16 crc = crc16(request);
    request.append(static_cast<quint8>(crc & 0xFF));
    request.append(static_cast<quint8>((crc >> 8) & 0xFF));

    // 发送请求
    m_serialPort->write(request);
    m_serialPort->flush();
    
    // 启动超时定时器
    m_timeoutTimer->start();
}

void ModbusMaster::abortRead()
{
    m_isReading = false;
    m_timeoutTimer->stop();
}

void ModbusMaster::onReadyRead()
{
    if (!m_isReading) return;
    
    m_timeoutTimer->stop();
    
    QByteArray response = m_serialPort->readAll();
    int expectedLength = 5 + m_currentQuantity * 2;
    
    if (response.length() < expectedLength) {
        emit errorOccurred(m_currentSlaveAddress, 
            QString("响应长度不足: %1 / %2").arg(response.length()).arg(expectedLength));
        m_isReading = false;
        return;
    }

    if (static_cast<quint8>(response[0]) != m_currentSlaveAddress || static_cast<quint8>(response[1]) != m_currentFunctionCode) {
        // 检查是否是异常响应
        quint8 exceptionCode = m_currentFunctionCode | 0x80;
        if (static_cast<quint8>(response[1]) == exceptionCode) {
            emit errorOccurred(m_currentSlaveAddress, 
                QString("Modbus异常响应: 功能码%1").arg(response[2]));
        } else {
            emit errorOccurred(m_currentSlaveAddress, "响应地址或功能码不匹配");
        }
        m_isReading = false;
        return;
    }

    quint16 responseCrc = static_cast<quint16>(static_cast<quint8>(response[response.length() - 1]) << 8) |
                          static_cast<quint8>(response[response.length() - 2]);
    QByteArray dataWithoutCrc = response.left(response.length() - 2);
    if (responseCrc != crc16(dataWithoutCrc)) {
        emit errorOccurred(m_currentSlaveAddress, "CRC校验失败");
        m_isReading = false;
        return;
    }

    m_lastReadValues.clear();
    int byteCount = static_cast<quint8>(response[2]);
    for (int i = 0; i < m_currentQuantity; i++) {
        int offset = 3 + i * 2;
        quint16 value = static_cast<quint16>(static_cast<quint8>(response[offset]) << 8) | static_cast<quint8>(response[offset + 1]);
        m_lastReadValues.append(value);
    }

    emit responseReceived(m_currentSlaveAddress, m_lastReadValues);
    m_isReading = false;
}

void ModbusMaster::onTimeout()
{
    if (m_isReading) {
        m_isReading = false;
        emit timeoutOccurred(m_currentSlaveAddress);
    }
}

QVector<quint16> ModbusMaster::getLastReadValues() const
{
    return m_lastReadValues;
}

quint16 ModbusMaster::crc16(const QByteArray &data)
{
    quint16 crc = 0xFFFF;
    const quint16 poly = 0xA001;

    for (int i = 0; i < data.length(); i++) {
        crc ^= static_cast<quint8>(data[i]);
        for (int j = 0; j < 8; j++) {
            if (crc & 0x0001) {
                crc >>= 1;
                crc ^= poly;
            } else {
                crc >>= 1;
            }
        }
    }

    return crc;
}