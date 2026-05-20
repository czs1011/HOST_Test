#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "serial_connect_dialog.h"
#include "devicedetaildialog.h"
#include "testdata.h"
#include <QTableWidget>
#include <QScrollArea>
#include <QHeaderView>
#include <QMessageBox>
#include <QTimer>
#include <QDateTime>
#include <QDebug>

// 循环读取参数（可修改默认值）
const int MainWindow::DEFAULT_START_SLAVE = 1;      // 默认起始从站地址
const int MainWindow::DEFAULT_REG_START_ADDR = 8192;  // 默认输入寄存器起始地址（电压）
const int MainWindow::DEFAULT_REG_QUANTITY = 6;    // 默认寄存器数量（电压、电流、有功、无功、视在、功率因数）

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , m_selectedDeviceAddr(-1)
    , m_isCycling(false)
    , m_successCount(0)
    , m_failCount(0)
{
    ui->setupUi(this);

    // 初始化菜单
    QMenuBar *menuBar = this->menuBar();
    QAction *actionLaoHua = new QAction("老化", this);
    QAction *actionPara   = new QAction("参数", this);
    QAction *actionConfig = new QAction("配置", this);
    QAction *actionLog    = new QAction("日志", this);
    menuBar->addAction(actionLaoHua);
    menuBar->addAction(actionPara);
    menuBar->addAction(actionConfig);
    menuBar->addAction(actionLog);
    connect(actionConfig, &QAction::triggered, this, [=]() {ui->stackedWidget->setCurrentWidget(ui->Config_page);    });
    connect(actionLaoHua, &QAction::triggered, this, [=]() {ui->stackedWidget->setCurrentWidget(ui->LaoHua_page);    });
    connect(actionLog, &QAction::triggered, this, [=]() {ui->stackedWidget->setCurrentWidget(ui->Log_page);    });
    connect(actionPara, &QAction::triggered, this, [=]() {ui->stackedWidget->setCurrentWidget(ui->Para_page);    });
    ui->stackedWidget->setCurrentWidget(ui->LaoHua_page);

    // 初始化所有老化架
    initAllShelves();

    // 创建表格
    createDeviceTable();
    createParaTable();

    // 左键详情
    connect(ui->LaoHua_tableWidget, &QTableWidget::cellClicked, this, &MainWindow::showDeviceDetail);
    // 右键重置
    tableContextMenu = new QMenu(this);
    QAction *resetAction = new QAction("重置该设备老化时长", this);
    tableContextMenu->addAction(resetAction);
    connect(resetAction, &QAction::triggered, this, &MainWindow::resetSingleDevice);
    ui->LaoHua_tableWidget->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(ui->LaoHua_tableWidget, &QTableWidget::customContextMenuRequested, this, &MainWindow::onTableContextMenu);

    // 倒计时定时器
    countdownTimer = new QTimer(this);
    connect(countdownTimer, &QTimer::timeout, this, &MainWindow::updateCountdown);

    // 更新参数
    refreshParamTable();

    // === Serial_LED 初始化 ===
    serialPort = new QSerialPort(this);
    modbusMaster = new ModbusMaster(serialPort, this);
    m_isCycling = false;
    m_currentSlave = 0;
    m_successCount = 0;
    m_failCount = 0;
    m_slaveAddressStart = DEFAULT_START_SLAVE;
    m_slaveAddressEnd = 247;

    // 连接Modbus信号
    connect(modbusMaster, &ModbusMaster::responseReceived,
            this, &MainWindow::onSlaveResponse);
    connect(modbusMaster, &ModbusMaster::errorOccurred,
            this, &MainWindow::onSlaveError);
}

MainWindow::~MainWindow()
{
    delete ui;
}

// 测试数据
void MainWindow::initAllShelves()
{
    m_allShelves.clear();
    for (int i=1; i<=16; ++i) {
        m_allShelves.append(Shelf(i));
    }

    fillTestData(m_allShelves);
}
// 右键菜单触发
void MainWindow::onTableContextMenu(const QPoint& pos)
{
    if (!countdownTimer->isActive()) {
        return;
    }

    QTableWidgetItem *item = ui->LaoHua_tableWidget->itemAt(pos);
    if (!item) return;
    int row = item->row();
    int col = item->column();
    if (row <= 0 || col <= 0) return;

    // 计算设备地址
    m_selectedDeviceAddr = (row - 1) * 16 + (col - 1) + 1;
    tableContextMenu->exec(ui->LaoHua_tableWidget->mapToGlobal(pos));
}

// 重置单个设备时长
void MainWindow::resetSingleDevice()
{
    if (m_selectedDeviceAddr < 1 || m_selectedDeviceAddr > 256) return;

    Device *dev = getDeviceByAddr(m_selectedDeviceAddr);
    if (!dev) return;
    // 重置为总时长
    dev->resetRemainingTime(totalAgingSeconds);
    // 重置状态为进行中
    dev->setStatus(DeviceStatus::Running);
    // 更新UI
    ui->Detail_tableWidget->item(m_selectedDeviceAddr - 1, 5)->setText(dev->formattedRemainingTime());

    QMessageBox::information(this, "提示", "重置成功！");
    // 日志
    ui->log_plainTextEdit->appendPlainText(
        QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss")
        + QString(" 重置设备%1老化时长为%2小时").arg(m_selectedDeviceAddr).arg(totalAgingSeconds/3600));

    refreshParamTable();
}

// 左键显示设备详情
void MainWindow::showDeviceDetail(int row, int col)
{
    if (row <= 0 || col <= 0) return;
    // 计算设备地址
    int addr = (row - 1) * 16 + (col - 1) + 1;
    Device *dev = getDeviceByAddr(addr);
    if (!dev) return;

    // 弹窗显示完整设备信息
    DeviceDetailDialog dlg(this);
    dlg.setDeviceInfo(*dev);  // 传递完整设备对象
    dlg.exec();
}

// 开始老化
void MainWindow::on_LaoHua_Start_btn_clicked()
{
    // 1. 获取总时长
    // int hours = ui->LaoHua_Time_Box->currentText().toInt();
    // totalAgingSeconds = hours * 3600;

    //用于测试!!!
    int hours = 0;
    totalAgingSeconds = hours * 3600 + 30;

    // 2. 读取配置的地址范围
    int slaveStart = ui->slaveAddressStart->text().toInt();
    int slaveEnd = ui->slaveAddressEnd->text().toInt();
    if (slaveStart < 1) slaveStart = 1;
    if (slaveEnd > 247) slaveEnd = 247;
    if (slaveStart > slaveEnd) qSwap(slaveStart, slaveEnd);

    // 3. 只对配置范围内的从站设置老化时长
    ui->log_plainTextEdit->appendPlainText(QString("=== 设置从站 %1-%2 的老化时长为 %3 小时 ===").arg(slaveStart).arg(slaveEnd).arg(hours));
    for (int addr = slaveStart; addr <= slaveEnd; ++addr) {
        Device *dev = getDeviceByAddr(addr);
        if (dev) {
            dev->resetRemainingTime(totalAgingSeconds);
        }
    }

    // 4. 对配置范围内的从站进行通信检测，并设置状态
    ui->log_plainTextEdit->appendPlainText("=== 开始通信检测 ===");
    for (int addr = slaveStart; addr <= slaveEnd; ++addr) {
        Device *dev = getDeviceByAddr(addr);
        if (!dev) continue;

        QTableWidgetItem *timeItem = ui->Detail_tableWidget->item(addr - 1, 5);
        if (dev->status() == DeviceStatus::Offline) {
            timeItem->setText("-");
            continue;
        }

        // 同步通信检测
        bool commSuccess = false;
        if (serialPort->isOpen()) {
            commSuccess = modbusMaster->readHoldingRegisters(addr, DEFAULT_REG_START_ADDR, DEFAULT_REG_QUANTITY);
        }

        if (commSuccess) {
            // 通信成功，设为进行中
            dev->setStatus(DeviceStatus::Running);
            timeItem->setText(dev->formattedRemainingTime());
            ui->log_plainTextEdit->appendPlainText(QString("  从站 %1: 通信正常，进入老化").arg(addr));
        } else {
            // 通信异常，设为异常状态
            dev->setStatus(DeviceStatus::Abnormal);
            timeItem->setText(dev->formattedRemainingTime());
            ui->log_plainTextEdit->appendPlainText(QString("  从站 %1: 通信异常，设为异常状态").arg(addr));
        }
    }
    ui->log_plainTextEdit->appendPlainText("=== 通信检测完成 ===");

    // 5. 刷新表格背景色
    refreshTableBackgroundColor();

    // 6. 启动老化定时器
    countdownTimer->start(1000);

    // 7. 按钮样式修改
    ui->LaoHua_Start_btn->setStyleSheet("background-color: yellow; border: none;");
    ui->LaoHua_Start_btn->setText("正在老化");
    ui->LaoHua_Start_btn->setEnabled(false);

    // 8. 日志
    ui->log_plainTextEdit->appendPlainText(
        QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss")
        + " 所有设备开始老化，老化时长：" + QString::number(hours) + " 小时");

    // 9. 同时启动Modbus轮询（如果串口已打开）
    if (serialPort->isOpen()) {
        startModbusPolling();
    } else {
        ui->log_plainTextEdit->appendPlainText("警告: 串口未打开，跳过Modbus轮询");
    }
}

// 老化设备表格
void MainWindow::createDeviceTable()
{
    QTableWidget *table = ui->LaoHua_tableWidget;
    const int DEVICE_PER_SHELF = 16;
    const int TOTAL_DEVICE = 247;
    const int TOTAL_SHELF = 16;

    table->setRowCount(TOTAL_SHELF + 1);
    table->setColumnCount(DEVICE_PER_SHELF + 1);
    table->setSelectionMode(QAbstractItemView::NoSelection);
    table->horizontalHeader()->setVisible(false);
    table->verticalHeader()->setVisible(false);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->verticalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);

    QTableWidgetItem *topLeftItem = new QTableWidgetItem("老化架\\设备号");
    topLeftItem->setTextAlignment(Qt::AlignCenter);
    topLeftItem->setBackground(QColor(220, 220, 220));
    table->setItem(0, 0, topLeftItem);

    // 行头：架子 1~16
    for (int shelf = 0; shelf < TOTAL_SHELF; ++shelf) {
        QTableWidgetItem *vItem = new QTableWidgetItem(QString::number(shelf + 1));
        vItem->setTextAlignment(Qt::AlignCenter);
        vItem->setBackground(QColor(220, 220, 220));
        table->setItem(shelf + 1, 0, vItem);
    }

    // 列头：设备 1~16
    for (int dev = 0; dev < DEVICE_PER_SHELF; ++dev) {
        QTableWidgetItem *hItem = new QTableWidgetItem(QString::number(dev + 1));
        hItem->setTextAlignment(Qt::AlignCenter);
        hItem->setBackground(QColor(220, 220, 220));
        table->setItem(0, dev + 1, hItem);
    }

    for (int addr = 1; addr <= TOTAL_DEVICE; ++addr)
    {
        int shelfIndex = (addr - 1) / DEVICE_PER_SHELF;
        int devInShelf = (addr - 1) % DEVICE_PER_SHELF;
        int row = shelfIndex + 1;
        int col = devInShelf + 1;

        QTableWidgetItem *item = new QTableWidgetItem(QString::number(addr));
        item->setTextAlignment(Qt::AlignCenter);

        Device *dev = getDeviceByAddr(addr);
        if (dev) {
            // 统一使用状态颜色函数设置背景色
            item->setBackground(getDeviceStatusColor(dev->status()));
        } else {
            // 无效设备 → 灰色
            item->setBackground(Qt::gray);
        }

        table->setItem(row, col, item);
    }
}
// 详细参数表格
void MainWindow::createParaTable()
{
    QTableWidget *table = ui->Detail_tableWidget;
    const int cols = 12;
    const int rows = 247;

    table->setRowCount(rows);
    table->setColumnCount(cols);

    QStringList headers = {"老化架","设备地址", "EUI", "RSSI","SWR", "剩余老化时长","电压", "电流", "功率因数","有功功率","无功功率", "设备状态"};
    table->setHorizontalHeaderLabels(headers);
    table->verticalHeader()->setVisible(false);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);

    for (int i = 0; i < rows; ++i) {
        int deviceAddr = i + 1;
        int shelf = (deviceAddr - 1) / 16 + 1;
        Device *dev = getDeviceByAddr(deviceAddr);
        QColor rowColor = dev ? getDeviceStatusColor(dev->status()) : Qt::gray;

        // 老化架列
        QTableWidgetItem *posItem = new QTableWidgetItem(QString::number(shelf));
        posItem->setTextAlignment(Qt::AlignCenter);
        table->setItem(i, 0, posItem);

        // 设备地址列 - 保留背景色
        QTableWidgetItem *addrItem = new QTableWidgetItem(QString::number(deviceAddr));
        addrItem->setTextAlignment(Qt::AlignCenter);
        addrItem->setBackground(rowColor); // 仅设备地址列设背景色
        table->setItem(i, 1, addrItem);

        // 其他参数列
        for(int c = 2; c < cols; c++){
            QTableWidgetItem *item = new QTableWidgetItem("");
            item->setTextAlignment(Qt::AlignCenter);
            table->setItem(i, c, item);
        }
    }
}

// 打开/关闭串口（切换功能）
void MainWindow::on_Serial_open_btn_clicked()
{
    // 如果串口已打开，关闭它
    if (serialPort->isOpen()) {
        // 停止循环读取
        if (m_isCycling) {
            stopModbusPolling();
        }
        
        // 关闭串口
        serialPort->close();
        ui->Serial_label->setText("未连接");
        ui->Serial_open_btn->setText("打开");
        QMessageBox::information(this, "提示", "串口已关闭");
        return;
    }
    
    // 串口未打开，弹出配置对话框
    Serial_connect_Dialog dialog(this);
    if (dialog.exec() == QDialog::Accepted) {
        QString port = dialog.getPortName();
        int baud = dialog.getBaudRate();

        // 配置串口
        serialPort->setPortName(port);
        serialPort->setBaudRate(baud);
        serialPort->setDataBits(QSerialPort::Data8);
        serialPort->setStopBits(QSerialPort::OneStop);
        serialPort->setParity(QSerialPort::NoParity);
        serialPort->setFlowControl(QSerialPort::NoFlowControl);

        if (serialPort->open(QIODevice::ReadWrite)) {
            ui->Serial_label->setText(port+","+QString::number(baud)+",8,1,无,"+"CNT:0,RX:0");
            ui->Serial_open_btn->setText("关闭");
            QMessageBox::information(this, "提示", "串口打开成功");
        } else {
            QMessageBox::critical(this, "错误", "串口打开失败: " + serialPort->errorString());
        }
    }
    // 如果点击取消，对话框已经关闭，不做任何操作
}

// 加载配置文件
void MainWindow::on_load_btn_clicked()
{
    QString time = QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss.zzz");
    QString log = time + "  点击了加载按键";
    ui->log_plainTextEdit->appendPlainText(log);
}

// === Serial 功能实现 ===

// 开始Modbus轮询
void MainWindow::startModbusPolling()
{
    m_successCount = 0;
    m_failCount = 0;
    m_isCycling = true;

    // 从UI读取配置的地址范围
    m_slaveAddressStart = ui->slaveAddressStart->text().toInt();
    m_slaveAddressEnd = ui->slaveAddressEnd->text().toInt();

    // 验证地址范围
    if (m_slaveAddressStart < 1) m_slaveAddressStart = 1;
    if (m_slaveAddressEnd > 247) m_slaveAddressEnd = 247;
    if (m_slaveAddressStart > m_slaveAddressEnd) {
        qSwap(m_slaveAddressStart, m_slaveAddressEnd);
    }

    m_currentSlave = m_slaveAddressStart;

    // 切换到日志页面显示结果
    ui->stackedWidget->setCurrentWidget(ui->Log_page);
    ui->log_plainTextEdit->clear();
    ui->log_plainTextEdit->appendPlainText(QString("=== 开始循环读取从站 %1-%2 ===").arg(m_slaveAddressStart).arg(m_slaveAddressEnd));
    ui->log_plainTextEdit->appendPlainText(QString("参数: 从站起始=%1, 从站结束=%2, 寄存器起始=%3, 数量=%4")
        .arg(m_slaveAddressStart).arg(m_slaveAddressEnd).arg(DEFAULT_REG_START_ADDR).arg(DEFAULT_REG_QUANTITY));

    // 开始异步读取第一个从站
    pollNextSlave();
}

// 停止Modbus轮询
void MainWindow::stopModbusPolling()
{
    if (!m_isCycling) return;
    
    m_isCycling = false;
    modbusMaster->abortRead();

    ui->log_plainTextEdit->appendPlainText(QString("=== Modbus轮询已停止 ==="));
    ui->log_plainTextEdit->appendPlainText(QString("轮询统计: 成功 %1 / 失败 %2").arg(m_successCount).arg(m_failCount));
}

// 异步轮询下一个从站
void MainWindow::pollNextSlave()
{
    if (!m_isCycling || !serialPort->isOpen()) return;

    // 检查是否完成一轮
    if (m_currentSlave > m_slaveAddressEnd) {
        // 完成一轮
        int totalSlaves = m_slaveAddressEnd - m_slaveAddressStart + 1;
        ui->log_plainTextEdit->appendPlainText("=== 完成一轮 ===");
        ui->log_plainTextEdit->appendPlainText(QString("本轮统计: 成功 %1 / 失败 %2").arg(m_successCount).arg(m_failCount));
        
        // 重置计数，开始下一轮
        m_successCount = 0;
        m_failCount = 0;
        m_currentSlave = m_slaveAddressStart;
        
        // 短暂延迟后开始下一轮
        QTimer::singleShot(100, this, &MainWindow::pollNextSlave);
        return;
    }

    // 检查当前设备是否已完成老化（剩余时长为0）
    Device *dev = getDeviceByAddr(m_currentSlave);
    if (dev && dev->remainingSeconds() == 0) {
        // 设备已完成老化，跳过读取
        m_currentSlave++;
        QTimer::singleShot(0, this, &MainWindow::pollNextSlave);
        return;
    }

    // 异步读取当前从站的输入寄存器
    int totalSlaves = m_slaveAddressEnd - m_slaveAddressStart + 1;
    int currentIndex = m_currentSlave - m_slaveAddressStart + 1;
    ui->log_plainTextEdit->appendPlainText(QString("[%1/%2] 正在读取从站 %3 的输入寄存器...")
        .arg(currentIndex).arg(totalSlaves).arg(m_currentSlave));
    
    // 使用输入寄存器读取（功能码0x04）
    modbusMaster->asyncReadInputRegisters(m_currentSlave, DEFAULT_REG_START_ADDR, DEFAULT_REG_QUANTITY);
}

// 从站响应处理
void MainWindow::onSlaveResponse(int slaveAddress, const QVector<quint16> &values)
{
    if (!m_isCycling) return;

    m_successCount++;
    ui->log_plainTextEdit->appendPlainText(QString("  从站 %1 读取成功: %2 个寄存器")
        .arg(slaveAddress).arg(values.size()));
    
    // 更新设备状态为在线
    Device *dev = getDeviceByAddr(slaveAddress);
    if (dev) {
        // 根据老化状态更新设备状态
        if (dev->remainingSeconds() > 0) {
            dev->setStatus(DeviceStatus::Running);  // 进行中
        } else if (dev->remainingSeconds() == 0 && totalAgingSeconds > 0) {
            dev->setStatus(DeviceStatus::Finished); // 已完成
        } else {
            dev->setStatus(DeviceStatus::Online);   // 在线（未老化）
        }
        
        // 更新设备参数（从输入寄存器数据解析）
        // 寄存器映射：
        // values[0] = 电压 (地址8192)
        // values[1] = 电流 (地址8194)
        // values[2] = 有功功率 (地址8196)
        // values[3] = 无功功率 (地址8198)
        // values[4] = 视在功率 (地址8200)
        // values[5] = 功率因数 (地址8202)
        if (values.size() >= 6) {
            dev->setVoltage(QString::number(values[0] / 10.0, 'f', 1) + " V");
            dev->setCurrent(QString::number(values[1] / 100.0, 'f', 2) + " A");
            dev->setActivePower(QString::number(values[2] / 10.0, 'f', 1) + " W");
            dev->setReactivePower(QString::number(values[3] / 10.0, 'f', 1) + " Var");
            dev->setApparentPower(QString::number(values[4] / 10.0, 'f', 1) + " VA");
            dev->setPowerFactor(QString::number(values[5] / 1000.0, 'f', 3));
        }
        
        // 更新日志显示参数
        for (int i = 0; i < values.size(); i++) {
            ui->log_plainTextEdit->appendPlainText(QString("    寄存器[%1]: %2 (0x%3)")
                .arg(i).arg(values[i]).arg(values[i], 4, 16, QChar('0')));
        }
    }

    // 刷新表格颜色
    refreshTableBackgroundColor();

    // 继续下一个从站
    m_currentSlave++;
    QTimer::singleShot(10, this, &MainWindow::pollNextSlave);
}

// 从站错误处理
void MainWindow::onSlaveError(int slaveAddress, const QString &error)
{
    if (!m_isCycling) return;

    m_failCount++;
    ui->log_plainTextEdit->appendPlainText(QString("  从站 %1 读取失败: %2").arg(slaveAddress).arg(error));
    
    // 更新设备状态
    Device *dev = getDeviceByAddr(slaveAddress);
    if (dev && dev->status() != DeviceStatus::Offline) {
        // 如果设备正在老化中（有剩余时间），保持运行状态，不设为异常
        if (dev->remainingSeconds() > 0) {
            dev->setStatus(DeviceStatus::Running);  // 继续老化中
        } else {
            dev->setStatus(DeviceStatus::Abnormal); // 非老化状态下标记为异常
        }
        refreshTableBackgroundColor();
    }

    // 继续下一个从站
    m_currentSlave++;
    QTimer::singleShot(10, this, &MainWindow::pollNextSlave);
}

// 从站超时处理
void MainWindow::onSlaveTimeout(int slaveAddress)
{
    if (!m_isCycling) return;

    m_failCount++;
    ui->log_plainTextEdit->appendPlainText(QString("  从站 %1 读取超时").arg(slaveAddress));
    
    // 更新设备状态
    Device *dev = getDeviceByAddr(slaveAddress);
    if (dev && dev->status() != DeviceStatus::Offline) {
        // 如果设备正在老化中（有剩余时间），保持运行状态，不设为异常
        if (dev->remainingSeconds() > 0) {
            dev->setStatus(DeviceStatus::Running);  // 继续老化中
        } else {
            dev->setStatus(DeviceStatus::Abnormal); // 非老化状态下标记为异常
        }
        refreshTableBackgroundColor();
    }

    // 继续下一个从站
    m_currentSlave++;
    QTimer::singleShot(10, this, &MainWindow::pollNextSlave);
}

// Modbus响应处理（保留用于异步模式兼容）
void MainWindow::handleModbusResponse(int slaveAddress, const QVector<quint16> &values)
{
    Q_UNUSED(slaveAddress);
    Q_UNUSED(values);
    // 当前使用同步读取，此槽函数留作备用
}

// Modbus错误处理（保留用于异步模式兼容）
void MainWindow::handleModbusError(int slaveAddress, const QString &error)
{
    Q_UNUSED(slaveAddress);
    Q_UNUSED(error);
    // 当前使用同步读取，此槽函数留作备用
}

// Modbus超时处理（保留用于异步模式兼容）
void MainWindow::handleModbusTimeout(int slaveAddress)
{
    Q_UNUSED(slaveAddress);
    // 当前使用同步读取，此槽函数留作备用
}



// 根据设备地址获取设备对象
Device *MainWindow::getDeviceByAddr(int addr)
{
    if (addr < 1 || addr > 247) return nullptr;
    // 计算所属架子：(addr-1)/16 +1 → 架子编号；(addr-1)%16 → 架子内索引
    int shelfIndex = (addr - 1) / 16;
    int deviceIndexInShelf = (addr - 1) % 16;
    return &m_allShelves[shelfIndex].deviceAt(deviceIndexInShelf);
}

// 更新所有设备的剩余时长
void MainWindow::updateCountdown()
{
    bool allFinished = true;

    // 遍历所有架子，更新设备时长和状态
    for (auto &shelf : m_allShelves) {
        shelf.updateAllDevicesTime();
        for (auto &dev : shelf.devices()) {
            if (dev.status() == DeviceStatus::Offline) continue;
            if (dev.remainingSeconds() > 0) {
                dev.setStatus(DeviceStatus::Running);
            } else {
                dev.setStatus(DeviceStatus::Finished);
            }
        }
        if (!shelf.isAllDevicesFinished()) {
            allFinished = false;
        }
    }

    // 更新UI表格显示
    for (int addr = 1; addr <= 247; ++addr) {
        Device *dev = getDeviceByAddr(addr);
        if (!dev) continue;
        QTableWidgetItem *timeItem = ui->Detail_tableWidget->item(addr - 1, 5);
        if (dev->status() == DeviceStatus::Offline) {
            timeItem->setText("-");
        } else {
            timeItem->setText(dev->formattedRemainingTime());
        }
    }

    // 刷新两个表格的背景色
    refreshTableBackgroundColor();

    // 所有设备结束
    if (allFinished) {
        countdownTimer->stop();
        ui->LaoHua_Start_btn->setStyleSheet("");
        ui->LaoHua_Start_btn->setText("开始老化");
        ui->LaoHua_Start_btn->setEnabled(true);
        
        // 自动停止Modbus轮询
        stopModbusPolling();
        
        return;
    }

    refreshParamTable();
}
void MainWindow::refreshParamTable()
{
    for (int addr = 1; addr <= 247; ++addr) {
        Device *dev = getDeviceByAddr(addr);
        if (!dev) continue;

        int row = addr - 1;
        QTableWidgetItem *timeItem = ui->Detail_tableWidget->item(row, 5);
        if (dev->status() == DeviceStatus::Offline) {
            timeItem->setText("-");
        } else {
            timeItem->setText(dev->formattedRemainingTime());
        }
        ui->Detail_tableWidget->item(row, 2)->setText(dev->eui());
        ui->Detail_tableWidget->item(row, 3)->setText(dev->rssi());
        ui->Detail_tableWidget->item(row, 4)->setText(dev->swr());
        ui->Detail_tableWidget->item(row, 6)->setText(dev->voltage());
        ui->Detail_tableWidget->item(row, 7)->setText(dev->current());
        ui->Detail_tableWidget->item(row, 8)->setText(dev->powerFactor());
        ui->Detail_tableWidget->item(row, 9)->setText(dev->activePower());
        ui->Detail_tableWidget->item(row, 10)->setText(dev->reactivePower());
        // 新增：更新设备状态列文本
        ui->Detail_tableWidget->item(row, 11)->setText(dev->statusText());
    }
    refreshTableBackgroundColor();
}
// 统一的设备状态颜色获取函数
QColor MainWindow::getDeviceStatusColor(DeviceStatus status)
{
    switch (status) {
    case DeviceStatus::Running:  return Qt::yellow;       // 进行中-黄色
    case DeviceStatus::Finished: return Qt::green;        // 已完成-绿色
    case DeviceStatus::Abnormal: return Qt::red;          // 异常-红色
    case DeviceStatus::Offline:  return Qt::white;        // 不在线-白色
    default:                     return Qt::white;        // 在线-白色
    }
}

QColor MainWindow::getDeviceBackgroundColor(int addr)
{
    Device *dev = getDeviceByAddr(addr);
    if (!dev) return Qt::gray;
    return getDeviceStatusColor(dev->status());
}

void MainWindow::refreshTableBackgroundColor()
{
    // 1. 刷新参数表格（Detail_tableWidget）
    for (int addr = 1; addr <= 247; ++addr) {
        Device *dev = getDeviceByAddr(addr);
        if (!dev) continue;

        int row = addr - 1;
        QColor rowColor = getDeviceStatusColor(dev->status());

        // 仅更新设备地址列（第1列）的背景色
        QTableWidgetItem *addrItem = ui->Detail_tableWidget->item(row, 1);
        if (addrItem) {
            addrItem->setBackground(rowColor);
        }

        // 2. 刷新老化架表格（LaoHua_tableWidget）对应单元格颜色（保持原有逻辑）
        int shelfIndex = (addr - 1) / 16;
        int devInShelf = (addr - 1) % 16;
        int tableRow = shelfIndex + 1;
        int tableCol = devInShelf + 1;

        QTableWidgetItem *devTableItem = ui->LaoHua_tableWidget->item(tableRow, tableCol);
        if (devTableItem) {
            devTableItem->setBackground(rowColor);
        }

        // 补充：更新设备状态列文本（无背景色）
        QTableWidgetItem *statusItem = ui->Detail_tableWidget->item(row, 11);
        if (statusItem) {
            statusItem->setText(dev->statusText());
        }
    }
}