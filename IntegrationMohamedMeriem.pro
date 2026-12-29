# Qt Creator source browser project for the selected modules.
# This project is for opening and browsing the files; it does not build the full app.
TEMPLATE = aux
CONFIG += c++17

DISTFILES += \
    assets/backgrounds/login_background.jpg \
    assets/backgrounds/login_background.png \
    assets/backgrounds/services_alps.png \
    assets/icons/chevron_down.svg \
    assets/logo/skysense_logo.png \
    assets/logo/skysense_logo_login_hd.png \
    assets/sounds/button_click.wav \
    assets/sounds/ui_click.wav \
    commun/appsession.h \
    commun/apptheme.cpp \
    commun/apptheme.h \
    commun/clicksound.cpp \
    commun/clicksound.h \
    commun/connection.cpp \
    commun/connection.h \
    dashboard/dashboarddata.cpp \
    dashboard/dashboarddata.h \
    dashboard/dashboardui.cpp \
    dashboard/dashboardui.h \
    dashboard/weatherdata.cpp \
    dashboard/weatherdata.h \
    equipement/equipement.cpp \
    equipement/equipement.h \
    equipement/equipmentdata.cpp \
    equipement/equipmentdata.h \
    equipement/equipmentreport.cpp \
    equipement/equipmentui.cpp \
    equipement/equipmentui.h \
    fenetre/loginatmosphere.h \
    fenetre/sidebar.cpp \
    fenetre/sidebar.h \
    fenetre/skysensewindow.cpp \
    fenetre/skysensewindow.h \
    fenetre/skysensewindow.ui \
    service/servicemodel.cpp \
    service/servicemodel.h \
    service/serviceui.cpp \
    service/serviceui.h \
    styles/equipment.qss \
    styles/services.qss \
    styles/skysense.qss
