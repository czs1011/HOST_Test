#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QTimer>
#include <QDateTime>
#include <QDialog>
#include <QFormLayout>
#include <QLabel>
#include <QCursor>
#include <QtSerialPort/QSerialPort>
#include <QVector>
#include "shelf.h"
#include "device.h"
#include "modbusmaster.h"


QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void on_Serial_open_btn_clicked();      //打开串口
    void on_load_btn_clicked();             //加载配置文件
    void updateCountdown();                 //计算并显示剩余老化时长
    void on_LaoHua_Start_btn_clicked();     //统一开始老化
    void showDeviceDetail(int row, int col);//弹出浮窗以查看设具体信息
    void onTableContextMenu(const QPoint& pos); // 右键菜单触发
    void resetSingleDevice();               // 重置单个设备时长



    // === Serial_LED 功能 ===
    void startModbusPolling();              // 开始Modbus轮询
    void stopModbusPolling();               // 停止Modbus轮询
    void pollNextSlave();                   // 异步轮询下一个从站
    void handleModbusResponse(int slaveAddress, const QVector<quint16> &values);  // Modbus响应
    void handleModbusError(int slaveAddress, const QString &error);              // Modbus错误
    void handleModbusTimeout(int slaveAddress);
    void onSlaveResponse(int slaveAddress, const QVector<quint16> &values);  // 从站响应
    void onSlaveError(int slaveAddress, const QString &error);               // 从站错误
    void onSlaveTimeout(int slaveAddress);                                   // 从站超时

private:
    Ui::MainWindow *ui;

    // 表格函数声明
    void createDeviceTable();
    void createParaTable();
    // 初始化所有老化架
    void initAllShelves();
    // 根据设备地址获取设备对象
    Device *getDeviceByAddr(int addr);
    QColor getDeviceBackgroundColor(int addr);
    void refreshParamTable();
    QColor getDeviceStatusColor(DeviceStatus status);
    void refreshTableBackgroundColor();


    QTimer *countdownTimer;  // 定时器
    int remainingSeconds;    // 剩余秒数
    int totalAgingSeconds;   // 总老化时长（统一）
    QMap<int, int> deviceRemainingSeconds; // 每个设备的剩余时长（key=设备地址 1-256）
    QMenu *tableContextMenu; // 右键弹出的菜单
    QList<Shelf> m_allShelves; // 所有老化架（16个）
    int m_selectedDeviceAddr;  // 右键选中的设备地址

    // === Serial_LED 成员变量 ===
    QSerialPort *serialPort;
    ModbusMaster *modbusMaster;
    bool m_isCycling;             // 是否正在循环读取
    int m_currentSlave;           // 当前轮询的从站地址
    int m_successCount;           // 成功读取计数
    int m_failCount;              // 失败计数
    int m_slaveAddressStart;      // 配置的起始从站地址
    int m_slaveAddressEnd;        // 配置的结束从站地址

    // 循环读取参数（可修改默认值）
    static const int DEFAULT_START_SLAVE;      // 默认起始从站地址
    static const int DEFAULT_REG_START_ADDR;  // 默认寄存器起始地址
    static const int DEFAULT_REG_QUANTITY;    // 默认寄存器数量

};

#endif // MAINWINDOW_H