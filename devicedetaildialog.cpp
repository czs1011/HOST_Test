#include "devicedetaildialog.h"
#include "ui_devicedetaildialog.h"

DeviceDetailDialog::DeviceDetailDialog(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::DeviceDetailDialog)
{
    ui->setupUi(this);
    this->setWindowTitle("设备详情");
}

DeviceDetailDialog::~DeviceDetailDialog()
{
    delete ui;
}

// 实现设备信息设置接口，显示所有参数
void DeviceDetailDialog::setDeviceInfo(const Device &device)
{
    // 填充设备基础信息
    ui->Shelf_label->setText(QString::number(device.shelfNum()));
    ui->addr_label->setText(QString::number(device.deviceAddr()));
    ui->LaoHuaTine_label->setText(device.formattedRemainingTime());
    ui->eui_label->setText(device.eui().isEmpty() ? "无" : device.eui());
    ui->rssi_label->setText(device.rssi().isEmpty() ? "无" : device.rssi());
    ui->swr_label->setText(device.swr().isEmpty() ? "无" : device.swr());
    ui->voltage_label->setText(device.voltage().isEmpty() ? "无" : device.voltage());
    ui->current_label->setText(device.current().isEmpty() ? "无" : device.current());
    ui->powerFactor_label->setText(device.powerFactor().isEmpty() ? "无" : device.powerFactor());
    ui->activePower_label->setText(device.activePower().isEmpty() ? "无" : device.activePower());
    ui->reactivePower_label->setText(device.reactivePower().isEmpty() ? "无" : device.reactivePower());
    ui->apparentPower_label->setText(device.apparentPower().isEmpty() ? "无" : device.apparentPower());
    ui->status_label->setText(device.statusText());
}