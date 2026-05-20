#ifndef DEVICE_H
#define DEVICE_H

#include <QString>

// 设备在线状态枚举
enum class DeviceStatus {
    Offline,        // 不在线
    Running,        // 在线-进行中
    Finished,       // 在线-已完成
    Abnormal,        // 在线-异常
    Online
};

class Device
{
public:
    // 构造函数：初始化设备地址
    explicit Device(int addr = 0)
        :m_shelfNum((addr - 1) / 16 + 1), m_deviceAddr(addr), m_remainingSeconds(0),
        m_eui(""), m_rssi(""), m_swr(""),
        m_voltage(""), m_current(""), m_powerFactor(""),
        m_activePower(""), m_reactivePower(""), m_apparentPower(""),m_status(DeviceStatus::Offline){}

    // 获取/设置设备地址
    int deviceAddr() const { return m_deviceAddr; }
    void setDeviceAddr(int addr) { m_deviceAddr = addr; m_shelfNum = (addr - 1) / 16 + 1; }

    // 老化架编号的get/set方法
    int shelfNum() const { return m_shelfNum; }
    void setShelfNum(int num) { m_shelfNum = num; }

    // 设备状态相关
    DeviceStatus status() const { return m_status; }
    void setStatus(DeviceStatus status) { m_status = status; }
    QString statusText() const {
        switch (m_status) {
        case DeviceStatus::Offline: return "不在线";
        case DeviceStatus::Running: return "进行中";
        case DeviceStatus::Finished: return "已完成";
        case DeviceStatus::Abnormal: return "异常";
        case DeviceStatus::Online: return "在线";
        default: return "未知";
        }
    }

    // 剩余老化时长相关
    int remainingSeconds() const { return m_remainingSeconds; }
    void setRemainingSeconds(int seconds) { m_remainingSeconds = seconds; }
    void decreaseRemainingTime() { if (m_remainingSeconds > 0) m_remainingSeconds--; }
    void resetRemainingTime(int totalSeconds) { m_remainingSeconds = totalSeconds; }
    // 格式化剩余时长为 "hh:mm:ss"
    QString formattedRemainingTime() const {
        int h = m_remainingSeconds / 3600;
        int m = (m_remainingSeconds % 3600) / 60;
        int s = m_remainingSeconds % 60;
        return QString("%1:%2:%3")
            .arg(h, 2, 10, QChar('0'))
            .arg(m, 2, 10, QChar('0'))
            .arg(s, 2, 10, QChar('0'));
    }

    // 设备参数的get/set方法
    QString eui() const { return m_eui; }
    void setEui(const QString &eui) { m_eui = eui; }

    QString rssi() const { return m_rssi; }
    void setRssi(const QString &rssi) { m_rssi = rssi; }

    QString swr() const { return m_swr; }
    void setSwr(const QString &swr) { m_swr = swr; }

    QString voltage() const { return m_voltage; }
    void setVoltage(const QString &voltage) { m_voltage = voltage; }

    QString current() const { return m_current; }
    void setCurrent(const QString &current) { m_current = current; }

    QString powerFactor() const { return m_powerFactor; }
    void setPowerFactor(const QString &pf) { m_powerFactor = pf; }

    QString activePower() const { return m_activePower; }
    void setActivePower(const QString &ap) { m_activePower = ap; }

    QString reactivePower() const { return m_reactivePower; }
    void setReactivePower(const QString &rp) { m_reactivePower = rp; }

    QString apparentPower() const { return m_apparentPower; }
    void setApparentPower(const QString &ap) { m_apparentPower = ap; }

private:
    DeviceStatus m_status;
    int m_shelfNum;
    int m_deviceAddr;          // 设备地址
    int m_remainingSeconds;    // 剩余老化时长（秒）
    QString m_eui;             // EUI
    QString m_rssi;            // RSSI
    QString m_swr;             // SWR
    QString m_voltage;         // 电压
    QString m_current;         // 电流
    QString m_powerFactor;     // 功率因数
    QString m_activePower;     // 有功功率
    QString m_reactivePower;   // 无功功率
    QString m_apparentPower;   // 视在功率
};

#endif // DEVICE_H