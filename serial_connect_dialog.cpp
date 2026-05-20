#include "serial_connect_dialog.h"
#include "ui_serial_connect_dialog.h"
#include <QDateTime>
#include <QDebug>

Serial_connect_Dialog::Serial_connect_Dialog(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::Serial_connect_Dialog)
{
    QStringList serialNamePort;
    ui->setupUi(this);
    this->setWindowTitle("串口配置");
    
    // 获取可用串口
    foreach (const QSerialPortInfo &info, QSerialPortInfo::availablePorts()) {
        serialNamePort << info.portName();
    }
    ui->Serial_Box->addItems(serialNamePort);
    
    // 设置默认波特率选项
    QStringList baudRates = {"9600", "19200", "38400", "57600", "115200"};
    ui->BaurdRate_Box->addItems(baudRates);
    ui->BaurdRate_Box->setCurrentText("9600");
}

Serial_connect_Dialog::~Serial_connect_Dialog()
{
    delete ui;
}

QString Serial_connect_Dialog::getPortName() const
{
    return m_portName;
}

int Serial_connect_Dialog::getBaudRate() const
{
    return m_baudRate;
}

void Serial_connect_Dialog::on_SerialPortCfg_confirm_clicked()
{
    // 保存配置参数
    m_portName = ui->Serial_Box->currentText();
    m_baudRate = ui->BaurdRate_Box->currentText().toInt();
    
    qDebug() << QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss.zzz")
             << "串口配置已选择:" << m_portName << m_baudRate;
    
    this->accept();
}

void Serial_connect_Dialog::on_SerialPortCng_cancel_clicked()
{
    this->reject();
    qDebug() << QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss.zzz")
             << "取消串口配置";
}