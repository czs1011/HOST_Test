QT += widgets
QT += core gui serialport

CONFIG += c++17

# You can make your code fail to compile if it uses deprecated APIs.
# In order to do so, uncomment the following line.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

SOURCES += \
    devicedetaildialog.cpp \
    main.cpp \
    mainwindow.cpp \
    modbusmaster.cpp \
    serial_connect_dialog.cpp \
    testdata.cpp

HEADERS += \
    device.h \
    devicedetaildialog.h \
    mainwindow.h \
    modbusmaster.h \
    serial_connect_dialog.h \
    shelf.h \
    testdata.h

FORMS += \
    devicedetaildialog.ui \
    mainwindow.ui \
    serial_connect_dialog.ui

TRANSLATIONS += \
    HOST_Test_zh_CN.ts
CONFIG += lrelease
CONFIG += embed_translations

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
