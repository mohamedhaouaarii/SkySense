#pragma once
#include <QDateTime>
#include <QString>
#include <QVector>
class QWidget;
class QDialog;

namespace StaffSchedule {
struct Task {
    QString id, type, title, status;
    QDateTime start, end;
    QString timeText(QDate day) const;
};
struct Person {
    QString id, name, function, status;
    QVector<Task> tasks;
};
struct Snapshot {
    QDate day;
    QDateTime generated;
    QVector<Person> people;
};
bool load(QDate day, Snapshot &result, QString &error);
bool writePdf(const QString &path, const Snapshot &snapshot, QString &error);
QDialog *dialog(QWidget *parent, QDate day, const QString &staffId = {});
void show(QWidget *parent, QDate day, const QString &staffId = {});
}
