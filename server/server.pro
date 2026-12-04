QT += core gui widgets network

CONFIG += c++11
TEMPLATE = app
TARGET = ChatServer

include(../common/common.pri)
include(../servercore/servercore.pri)

SOURCES += \
    main.cpp \
    serverwindow.cpp

HEADERS += \
    serverwindow.h
