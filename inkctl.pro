QT += core gui qml quick quickcontrols2 concurrent

CONFIG += c++17 release
TARGET = inkctl
TEMPLATE = app

HEADERS += \
    src/backend.h \
    src/cli.h \
    src/cupsrunner.h \
    src/escp2.h \
    src/theme.h \
    src/translator.h

SOURCES += \
    src/main.cpp \
    src/backend.cpp \
    src/cli.cpp \
    src/cupsrunner.cpp \
    src/escp2.cpp \
    src/theme.cpp \
    src/translator.cpp

RESOURCES += src/resources.qrc
