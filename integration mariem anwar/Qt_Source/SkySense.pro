QT += core gui widgets printsupport sql network serialport
CONFIG += c++17
TEMPLATE = app
TARGET = SkySense
win32-g++: QMAKE_CXXFLAGS += -finput-charset=UTF-8 -fexec-charset=UTF-8
win32-msvc*: QMAKE_CXXFLAGS += /utf-8
win32-g++: LIBS += -ladvapi32
win32-msvc*: LIBS += Advapi32.lib

INCLUDEPATH += commun fenetre dashboard equipement maintenance service compte
SOURCES += main.cpp commun/connection.cpp commun/appsession.cpp commun/apptheme.cpp commun/clicksound.cpp commun/accountstore.cpp
HEADERS += commun/connection.h commun/appsession.h commun/apptheme.h commun/clicksound.h commun/accountstore.h commun/workspacedesign.h
SOURCES += fenetre/skysensewindow.cpp fenetre/sidebar.cpp compte/compte.cpp
HEADERS += fenetre/skysensewindow.h fenetre/sidebar.h fenetre/loginatmosphere.h compte/compte.h
FORMS += fenetre/skysensewindow.ui
SOURCES += dashboard/dashboarddata.cpp dashboard/dashboardui.cpp dashboard/weatherdata.cpp
HEADERS += dashboard/dashboarddata.h dashboard/dashboardui.h dashboard/weatherdata.h
SOURCES += equipement/equipement.cpp equipement/equipmentdata.cpp equipement/equipmentreport.cpp equipement/equipmentui.cpp
HEADERS += equipement/equipement.h equipement/equipmentdata.h equipement/equipmentui.h
SOURCES += maintenance/maintenancemodel.cpp maintenance/mainwindow.cpp maintenance/maintenanceui.cpp
HEADERS += maintenance/intervention.h maintenance/maintenancemodel.h maintenance/mainwindow.h maintenance/maintenanceui.h
SOURCES += service/servicemodel.cpp service/serviceui.cpp
HEADERS += service/servicemodel.h service/serviceui.h
RESOURCES += resources.qrc
qtHaveModule(multimedia) {
    QT += multimedia
    DEFINES += SKYSENSE_MULTIMEDIA
} else:win32 {
    LIBS += -lwinmm
}