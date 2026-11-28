QT += core gui quick quickcontrols2 concurrent testlib
CONFIG += c++17 testcase
TARGET = inkctl_tests
TEMPLATE = app

INCLUDEPATH += ../src

HEADERS += \
    ../src/backend.h \
    ../src/cli.h \
    ../src/cupsrunner.h \
    ../src/escp2.h \
    ../src/theme.h \
    ../src/translator.h

SOURCES += \
    inkctl_tests.cpp \
    ../src/backend.cpp \
    ../src/cli.cpp \
    ../src/cupsrunner.cpp \
    ../src/escp2.cpp \
    ../src/theme.cpp \
    ../src/translator.cpp

RESOURCES += ../src/resources.qrc
