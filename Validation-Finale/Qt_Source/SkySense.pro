QT += core gui widgets printsupport sql network serialport
CONFIG += c++17

win32-g++: QMAKE_CXXFLAGS += -finput-charset=UTF-8 -fexec-charset=UTF-8
win32-msvc*: QMAKE_CXXFLAGS += /utf-8
win32-g++: LIBS += -ladvapi32
win32-msvc*: LIBS += Advapi32.lib

TEMPLATE = app
TARGET = SkySense

contains(CONFIG, skysense_tests): DEFINES += SKYSENSE_UI_TESTS

# Version integree : Connexion + Tableau de bord + Stations + Equipement + Maintenance + Services.
# Architecture Modele-Vue de l'atelier CRUD : un dossier par gestion.
#   Modele : classe purement C++ (attributs, constructeurs, getters/setters, requetes preparees).
#   Vue    : widgets ; aucune requete SQL, appels via l'objet du modele.
# Integration : voir INTEGRATION.md.
INCLUDEPATH += commun fenetre dashboard equipement station maintenance service staff compte

contains(CONFIG, skysense_integration_tests) {
    error(Legacy integration tests write to a different schema and are disabled. Use Tester_Oracle_Lecture_Seule.cmd.)
}
SOURCES += main.cpp

# Commun : connexion unique a la BD (Singleton), session, theme
SOURCES += commun/connection.cpp commun/appsession.cpp commun/apptheme.cpp
HEADERS += commun/connection.h commun/appsession.h commun/apptheme.h

# Fenetre principale : page de connexion, en-tete, barre de navigation
SOURCES += fenetre/skysensewindow.cpp fenetre/sidebar.cpp
HEADERS += fenetre/skysensewindow.h fenetre/loginatmosphere.h fenetre/sidebar.h
FORMS   += fenetre/skysensewindow.ui

# Tableau de bord des equipements (lecture seule, via Equipement::statistiques())
SOURCES += dashboard/dashboarddata.cpp dashboard/dashboardui.cpp
SOURCES += dashboard/weatherdata.cpp
HEADERS += dashboard/dashboarddata.h dashboard/dashboardui.h dashboard/weatherdata.h

# Gestion des equipements (CRUD complet)
SOURCES += equipement/equipement.cpp equipement/equipmentdata.cpp equipement/equipmentreport.cpp equipement/equipmentui.cpp
HEADERS += equipement/equipmentcatalog.h equipement/marketsearch.h equipement/equipement.h equipement/equipmentdata.h equipement/equipmentui.h

# Gestion des stations (CRUD complet, exports PDF) - meme connexion Oracle, meme fenetre, meme en-tete
SOURCES += station/stationdata.cpp station/stationui.cpp station/localassignment.cpp
HEADERS += station/stationdata.h station/stationui.h station/localassignment.h

# Gestion Maintenance (module repense pour les tables Oracle MAINTENANCE + REALISER)
SOURCES += maintenance/maintenancemodel.cpp maintenance/mainwindow.cpp maintenance/maintenanceui.cpp
HEADERS += maintenance/intervention.h maintenance/maintenancemodel.h maintenance/mainwindow.h maintenance/maintenanceui.h

# Gestion Services (CRUD complet sur les tables Oracle SERVICE + AFFECTER + PERSONNEL, PDF, statistiques)
SOURCES += service/servicemodel.cpp service/serviceui.cpp
HEADERS += service/servicemodel.h service/serviceui.h

RESOURCES += resources.qrc

# Staff management and the verified workspace accounts
SOURCES += staff/personnel.cpp staff/planningpersonnel.cpp staff/staffaccountpanel.cpp staff/staffaccounts.cpp staff/staffdata.cpp staff/staffprofile.cpp staff/stafftraining.cpp staff/stafftrainingdialog.cpp staff/staffui.cpp
HEADERS += staff/personnel.h staff/planningpersonnel.h staff/staffaccountpanel.h staff/staffaccounts.h staff/staffdata.h staff/staffdesign.h staff/staffprofile.h staff/staffstatisticscurve.h staff/stafftraining.h staff/staffui.h
SOURCES += commun/clicksound.cpp
HEADERS += commun/clicksound.h commun/stationlabels.h
qtHaveModule(multimedia) {
    QT += multimedia
    DEFINES += SKYSENSE_MULTIMEDIA
} else:win32 {
    LIBS += -lwinmm
}

SOURCES += compte/compte.cpp
HEADERS += compte/compte.h
SOURCES += equipement/monitoring.cpp
HEADERS += equipement/monitoring.h equipement/replacementview.h commun/sensorhealth.h

HEADERS += dashboard/stationdisplay.h dashboard/skyline.h dashboard/readingchart.h

# Validation sur ce PC : le kit Release utilise le dossier contenant les DLL et la configuration USB.
win32-g++:equals(QT_VERSION, 6.7.3):CONFIG(release, debug|release) {
    DESTDIR = "$$PWD/../Application"
}
DISTFILES += ../Application/weather-usb.ini \
             ../Arduino/SkySenseDisplay/SkySenseDisplay.ino \
             ../Arduino/SkySenseWeatherLCD/SkySenseWeatherLCD.ino \
             ../Documentation/Guide-API.md \
             ../Database/01_add_weather_readings.sql \
             $$files("$$PWD/../Database/Oracle/*.sql")

QT += concurrent
DEFINES += SKYSENSE_RFID_SERIAL
SOURCES += staff/planmail.cpp staff/planmailui.cpp staff/planworker.cpp staff/staffschedule.cpp staff/staffscheduleui.cpp
HEADERS += staff/planmail.h staff/rfid.h staff/staffid.h staff/staffschedule.h staff/staffstations.h staff/staffjournal.h
DISTFILES += ../Arduino/SkySense_RFID/SkySense_RFID.ino
