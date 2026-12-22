QT += core gui testlib widgets
CONFIG += testcase console c++11
TEMPLATE = app
TARGET = playback-clock-test

INCLUDEPATH += ..
SOURCES += PlaybackClockTest.cpp \
           ../JumpSlider.cpp \
           ../TimeCodeLabel.cpp
HEADERS += ../JumpSlider.h \
           ../TimeCodeLabel.h
