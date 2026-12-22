QT += core gui widgets
CONFIG += console c++17
CONFIG -= app_bundle
TEMPLATE = app
TARGET = qt_session_model_test

SOURCES += \
    qa_session_model_test.cpp \
    ../platform/qt/SessionModel.cpp \
    ../platform/qt/ClipInformation.cpp \
    ../platform/qt/ReceiptSettings.cpp \
    ../platform/qt/QRecentFilesMenu.cpp

HEADERS += \
    ../platform/qt/SessionModel.h \
    ../platform/qt/ClipInformation.h \
    ../platform/qt/ReceiptSettings.h \
    ../platform/qt/QRecentFilesMenu.h
