QT += core gui widgets printsupport sql network
CONFIG += c++17

# Built-in PDF preview (Qt 6 + Qt PDF module). Enabled automatically when the module is installed.
greaterThan(QT_MAJOR_VERSION, 5): qtHaveModule(pdfwidgets) {
    QT += pdf pdfwidgets
    DEFINES += SKYSENSE_HAS_QTPDF
}

win32-g++: QMAKE_CXXFLAGS += -finput-charset=UTF-8 -fexec-charset=UTF-8
win32-msvc*: QMAKE_CXXFLAGS += /utf-8

TEMPLATE = app
TARGET = SkySense

SOURCES += \
    main.cpp \
    skysensewindow.cpp \
    serviceui.cpp \
    servicemodel.cpp \
    connection.cpp \
    apptheme.cpp

HEADERS += \
    skysensewindow.h \
    serviceui.h \
    servicemodel.h \
    connection.h \
    apptheme.h

FORMS += skysensewindow.ui
RESOURCES += resources.qrc
