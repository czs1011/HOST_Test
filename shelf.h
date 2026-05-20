#ifndef SHELF_H
#define SHELF_H

#include <QList>
#include "device.h"

class Shelf
{
public:
    // 构造函数：初始化老化架编号，创建16个设备
    explicit Shelf(int shelfNum = 0) : m_shelfNum(shelfNum) {
        // 每个架子固定16个设备
        int startAddr = (shelfNum - 1) * 16 + 1;
        for (int i = 0; i < 16; ++i) {
            int devAddr = startAddr + i;
            if (devAddr > 247) break; // 超过247则停止创建
            m_devices.append(Device(devAddr));
        }
    }
    // 获取老化架编号
    int shelfNum() const { return m_shelfNum; }

    // 获取架子内的所有设备
    QList<Device> &devices() { return m_devices; }
    const QList<Device> &devices() const { return m_devices; }

    // 根据架子内的设备索引（0-15）获取设备
    Device &deviceAt(int index) {
        if (index >= 0 && index < m_devices.size()) {
            return m_devices[index];
        }
        // 异常处理：返回空设备（实际项目可抛异常）
        static Device invalidDevice;
        return invalidDevice;
    }

    // 批量重置架子内所有设备的老化时长
    void resetAllDevicesTime(int totalSeconds) {
        for (auto &device : m_devices) {
            if (device.status() != DeviceStatus::Offline) {
                device.resetRemainingTime(totalSeconds);
            }
        }
    }

    // 批量更新架子内所有设备的剩余时长（-1秒）
    void updateAllDevicesTime() {
        for (auto &device : m_devices) {
            if (device.status() != DeviceStatus::Offline) {
                device.decreaseRemainingTime();
            }
        }
    }

    // 检查架子内是否所有设备都已完成老化
    bool isAllDevicesFinished() const {
        for (const auto &device : m_devices) {
            if (device.remainingSeconds() > 0) {
                return false;
            }
        }
        return true;
    }

private:
    int m_shelfNum;            // 老化架编号（1-16）
    QList<Device> m_devices;   // 架子内的16个设备
};

#endif // SHELF_H