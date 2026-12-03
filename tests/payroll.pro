QT += core gui widgets sql network printsupport testlib
CONFIG += c++17 console
CONFIG -= app_bundle
TEMPLATE = app
TARGET = SkySensePayrollTests
DEFINES += SKYSENSE_SMTP_TEST
INCLUDEPATH += ../staff ../commun
win32-g++: QMAKE_CXXFLAGS += -finput-charset=UTF-8 -fexec-charset=UTF-8
SOURCES += payroll.cpp ../staff/staffpayroll.cpp ../staff/staffmail.cpp ../staff/staffpayrollui.cpp ../commun/apptheme.cpp ../commun/appsession.cpp ../commun/connection.cpp ../staff/staffaccounts.cpp
HEADERS += ../staff/staffmail.h ../commun/apptheme.h
RESOURCES += ../resources.qrc
