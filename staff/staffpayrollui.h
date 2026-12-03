#pragma once
#include "staffpayroll.h"
#include <QIcon>
class QWidget;class QDialog;class QPainter;
namespace StaffPayrollUi {
QIcon mailIcon();
void statistics(QWidget *,const QString &selectedId,QDate month);
void payslip(QWidget *,const QString &selectedId,QDate month);
void emails(QWidget *,const QString &selectedId);
QDialog *statisticsDialog(QWidget *,const StaffPayroll::Snapshot &,const QString &,QDate);
QDialog *payslipDialog(QWidget *,const StaffPayroll::Snapshot &,const QString &,QDate);
QDialog *emailDialog(QWidget *,const StaffPayroll::Snapshot &,const QString &);
void paintPayslip(QPainter &,const StaffPayroll::Pay &,const StaffPayroll::Rules &);
bool writePayslip(const QString &,const StaffPayroll::Pay &,const StaffPayroll::Rules &,QString &error);
QString summary(const QString &id,QDate month);
}
