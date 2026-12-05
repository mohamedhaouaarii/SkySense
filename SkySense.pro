QT += core gui widgets printsupport sql
CONFIG += c++17

win32-g++: QMAKE_CXXFLAGS += -finput-charset=UTF-8 -fexec-charset=UTF-8
win32-msvc*: QMAKE_CXXFLAGS += /utf-8

TEMPLATE = app
TARGET = SkySenseStation

# Version "Station seule" : uniquement la gestion des stations (CRUD + exports PDF),
# sans connexion utilisateur, tableau de bord ni equipements.
INCLUDEPATH += commun station

SOURCES += main.cpp

# Commun : connexion unique a Oracle (Singleton) et theme
SOURCES += commun/connection.cpp commun/apptheme.cpp
HEADERS += commun/connection.h commun/apptheme.h

# Gestion des stations
SOURCES += station/stationdata.cpp station/stationui.cpp station/localassignment.cpp
HEADERS += station/stationdata.h station/stationui.h station/localassignment.h

RESOURCES += resources.qrc
