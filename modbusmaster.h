#ifndef MODBUSMASTER_H
#define MODBUSMASTER_H

#include <QObject>
#include <QSerialPort>
#include <QTimer>

class ModbusMaster : public QObject
{
    Q_OBJECT
public:
    explicit ModbusMaster(QSerialPort *serialPort, QObject *parent = nullptr);

    // 读取保持寄存器 (功能码 0x03) - 同步版本
    bool readHoldingRegisters(int slaveAddress, int startAddress, int quantity);
    
    // 异步读取保持寄存器
    void asyncReadHoldingRegisters(int slaveAddress, int startAddress, int quantity);
    
    // 读取输入寄存器 (功能码 0x04) - 同步版本
    bool readInputRegisters(int slaveAddress, int startAddress, int quantity);
    
    // 异步读取输入寄存器
    void asyncReadInputRegisters(int slaveAddress, int startAddress, int quantity);
    
    // 获取最后一次读取的寄存器值
    QVector<quint16> getLastReadValues() const;
    
    // 获取当前使用的功能码
    quint8 currentFunctionCode() const { return m_currentFunctionCode; }
    
    // 计算CRC16校验
    quint16 crc16(const QByteArray &data);
    
    // 停止当前读取（用于超时取消）
    void abortRead();

signals:
    void responseReceived(int slaveAddress, const QVector<quint16> &values);
    void errorOccurred(int slaveAddress, const QString &error);
    void timeoutOccurred(int slaveAddress);  // 新增超时信号

private slots:
    void onReadyRead();
    void onTimeout();

private:
    QSerialPort *m_serialPort;
    QVector<quint16> m_lastReadValues;
    QTimer *m_timeoutTimer;
    int m_currentSlaveAddress;
    int m_currentQuantity;
    quint8 m_currentFunctionCode;  // 当前功能码
    bool m_isReading;
};

#endif // MODBUSMASTER_H