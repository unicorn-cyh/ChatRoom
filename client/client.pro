QT += core gui widgets network

CONFIG += c++11
TEMPLATE = app
TARGET = ChatClient

include(../common/common.pri)

SOURCES += \
    main.cpp \
    clientwindow.cpp

HEADERS += \
    clientwindow.h
