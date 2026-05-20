#include "testdata.h"

void fillTestData(QList<Shelf> &allShelves)
{
    for (int i = 0; i < allShelves.size(); ++i) {
        Shelf &shelf = allShelves[i];

        for (int j = 0; j < shelf.devices().size(); ++j) {
            Device &dev = shelf.devices()[j];
            int addr = dev.deviceAddr();

            // if (addr <= 9) {  // 只给前9个设备填测试数据
            //     dev.setEui(QString("EUI-TEST-%1").arg(addr));
            //     dev.setRssi(QString("-%1dBm").arg(70 + addr));
            //     dev.setSwr("1.2");
            //     dev.setVoltage("220.5V");
            //     dev.setCurrent("1.23A");
            //     dev.setPowerFactor("0.99");
            //     dev.setActivePower("350W");
            //     dev.setReactivePower("50Var");

                //if(addr<10){dev.setStatus(DeviceStatus::Online);}
                // // 设置状态
                // if (addr >= 1 && addr <= 3) {
                //     dev.setStatus(DeviceStatus::Finished);
                // } else if (addr == 4) {
                //     dev.setStatus(DeviceStatus::Abnormal);
                // }else if (addr >= 5 && addr <= 8 ){
                //     dev.setStatus(DeviceStatus::Running);
                // }else if (addr == 9 ){
                //     dev.setStatus(DeviceStatus::Finished);
                // }else {
                //     dev.setStatus(DeviceStatus::Offline);
                // }
            //}

            // if(addr==50){
            //     dev.setStatus(DeviceStatus::Finished);
            // }
        }
    }
}