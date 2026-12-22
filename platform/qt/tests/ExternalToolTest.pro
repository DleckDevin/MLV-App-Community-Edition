QT += core testlib
CONFIG += testcase console c++11
TEMPLATE = app
TARGET = external-tool-test

INCLUDEPATH += ..
SOURCES += ExternalToolTest.cpp \
           ../ExternalTool.cpp
HEADERS += ../ExternalTool.h
