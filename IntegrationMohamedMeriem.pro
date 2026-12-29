# Qt Creator project view for the selected SkySense modules.
# This source subset is for browsing; the complete application needs other modules.
TEMPLATE = aux
CONFIG += c++17
QT += core gui widgets sql network printsupport serialport

INCLUDEPATH += commun fenetre dashboard equipement service

SOURCES += \
    commun/apptheme.cpp \
    commun/clicksound.cpp \
    commun/connection.cpp \
    dashboard/dashboarddata.cpp \
    dashboard/dashboardui.cpp \
    dashboard/weatherdata.cpp \
    equipement/equipement.cpp \
    equipement/equipmentdata.cpp \
    equipement/equipmentreport.cpp \
    equipement/equipmentui.cpp \
    fenetre/sidebar.cpp \
    fenetre/skysensewindow.cpp \
    service/servicemodel.cpp \
    service/serviceui.cpp

HEADERS += \
    commun/appsession.h \
    commun/apptheme.h \
    commun/clicksound.h \
    commun/connection.h \
    dashboard/dashboarddata.h \
    dashboard/dashboardui.h \
    dashboard/weatherdata.h \
    equipement/equipement.h \
    equipement/equipmentdata.h \
    equipement/equipmentui.h \
    fenetre/loginatmosphere.h \
    fenetre/sidebar.h \
    fenetre/skysensewindow.h \
    service/servicemodel.h \
    service/serviceui.h

FORMS += fenetre/skysensewindow.ui

DISTFILES += \
    assets/backgrounds/login_background.jpg \
    assets/backgrounds/login_background.png \
    assets/backgrounds/services_alps.png \
    assets/icons/chevron_down.svg \
    assets/logo/skysense_logo.png \
    assets/logo/skysense_logo_login_hd.png \
    assets/sounds/button_click.wav \
    assets/sounds/ui_click.wav \
    styles/equipment.qss \
    styles/services.qss \
    styles/skysense.qss
