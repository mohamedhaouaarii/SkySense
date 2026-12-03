#pragma once
#include <QString>
#include <QDate>
class QWidget;
class QDialog;
namespace StaffLeaveUi {
void show(QWidget *parent,const QString &selectedStaff={});
QDialog *dialog(QWidget *parent,const QString &selectedStaff={});
bool request(QWidget *parent,const QString &selectedStaff={},QDate start={},QDate end={});
}
