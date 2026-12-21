QT += core testlib
CONFIG += testcase console c++11
TEMPLATE = app
TARGET = scripting-test

INCLUDEPATH += ..
SOURCES += ScriptingTest.cpp \
           ../Scripting.cpp
HEADERS += ../Scripting.h
