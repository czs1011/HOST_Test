#ifndef SERIAL_CONNECT_DIALOG_H
#define SERIAL_CONNECT_DIALOG_H

#include <QDialog>
#include <QtSerialPort/QSerialPortInfo>

namespace Ui {
class Serial_connect_Dialog;
}

class Serial_connect_Dialog : public QDialog
{
    Q_OBJECT

public:
    explicit Serial_connect_Dialog(QWidget *parent = nullptr);
    ~Serial_connect_Dialog();
    QString getPortName() const;
    int getBaudRate() const;

private slots:
    void on_SerialPortCfg_confirm_clicked();

    void on_SerialPortCng_cancel_clicked();


private:
    Ui::Serial_connect_Dialog *ui;
    QString m_portName;  // 保存配置
    int m_baudRate;
};

#endif // SERIAL_CONNECT_DIALOG_H