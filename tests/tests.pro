QT += core network testlib

CONFIG += console c++11 testcase
TEMPLATE = app
TARGET = tst_ChatServer

include(../common/common.pri)
include(../servercore/servercore.pri)

SOURCES += tst_chatserver.cpp
