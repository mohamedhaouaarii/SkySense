QT += core gui widgets sql network printsupport testlib
CONFIG += c++17 console
TEMPLATE = app
TARGET = SkySenseLeaveTests
DEFINES += SKYSENSE_SMTP_TEST
INCLUDEPATH += ../staff ../commun
win32-g++: QMAKE_CXXFLAGS += -finput-charset=UTF-8 -fexec-charset=UTF-8
SOURCES += leave.cpp ../staff/staffleave.cpp ../staff/staffleaveui.cpp \
    ../staff/staffpayroll.cpp ../staff/staffmail.cpp ../staff/planningpersonnel.cpp \
    ../staff/personnel.cpp ../staff/staffaccounts.cpp \
    ../commun/apptheme.cpp ../commun/appsession.cpp ../commun/connection.cpp
HEADERS += ../staff/staffmail.h ../commun/apptheme.h
RESOURCES += ../resources.qrc
