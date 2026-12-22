QT += core
CONFIG += console c++17
CONFIG -= app_bundle
TEMPLATE = app
TARGET = qt_fcpxml_test

SOURCES += qa_fcpxml_test.cpp
HEADERS += ../platform/qt/FcpxmlClips.h
