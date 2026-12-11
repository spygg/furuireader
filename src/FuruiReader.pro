# qmake 兼容入口（Qt 5 Android / 老工具链）；桌面首选 CMake
QT += core gui network qml quick quickcontrols2 concurrent
CONFIG += c++14
CONFIG -= app_bundle

TARGET = FuruiReader
TEMPLATE = app

INCLUDEPATH += $$PWD/core $$PWD/ui

SOURCES += \
    ui/main.cpp \
    ui/PlatformAdapter.cpp \
    core/Settings.cpp \
    core/Types.cpp \
    core/JsonStore.cpp \
    core/HttpClient.cpp \
    core/RuleEngine.cpp \
    core/BookSourceManager.cpp \
    core/ReplaceRule.cpp \
    core/LocalBook.cpp \
    core/AppController.cpp

HEADERS += \
    ui/PlatformAdapter.h \
    core/Version.h \
    core/Settings.h \
    core/Types.h \
    core/JsonStore.h \
    core/HttpClient.h \
    core/RuleEngine.h \
    core/BookSourceManager.h \
    core/ReplaceRule.h \
    core/LocalBook.h \
    core/AppController.h

RESOURCES += core/core.qrc ui/qml.qrc
win32: RC_ICONS = platform/windows/furui-reader.ico
