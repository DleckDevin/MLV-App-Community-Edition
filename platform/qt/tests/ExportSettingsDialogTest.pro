QT += core gui testlib widgets
CONFIG += testcase console c++11
TEMPLATE = app
TARGET = export-settings-dialog-test

INCLUDEPATH += ..
SOURCES += ExportSettingsDialogTest.cpp \
           ../ExportSettingsDialog.cpp \
           ../Scripting.cpp
HEADERS += ../ExportSettingsDialog.h \
           ../Scripting.h
FORMS += ../ExportSettingsDialog.ui
RESOURCES += ../ressources.qrc
