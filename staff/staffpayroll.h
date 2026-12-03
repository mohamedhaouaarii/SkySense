#pragma once
#include <QDate>
#include <QString>
#include <QVector>
#include <QSqlDatabase>

namespace StaffPayroll {
struct Person {
    QString id, name, email, function, status, cin;
    QDate joined;
    bool salarySet=false, allowanceSet=false;
    qint64 salary=0; // thousandths of TND; all money calculations use integers
    double annualAllowance=0;
};
struct Period {
    qint64 requestId=0;
    QString id, kind="Leave", emailState="Pending", emailError;
    QDate start, end;
    bool paid=false;
};
struct Rules { QString currency="TND", method="Calendar"; double dailyPercent=2.5; };
struct Snapshot { QVector<Person> people; QVector<Period> periods; Rules rules; };
struct Pay {
    Person person;
    QDate month, through;
    int leaveDays=0, absenceDays=0, unpaidDays=0;
    double percent=0, accrued=0;
    qint64 deduction=0, net=0;
};
Pay calculate(const Person &,const QVector<Period> &,QDate month,const Rules &,QDate asOf=QDate::currentDate());
QString money(qint64 amount,const Rules &);
bool load(Snapshot &,QString &error);
bool saveCompensation(const QString &id,qint64 salary,double annualAllowance,QString &error);
bool saveRules(const Rules &,QString &error);
bool classify(const Period &,const QString &kind,bool paid,QString &error);
bool allowed(QString &error);
bool claimEmail(const Period &,QString &error);
bool emailResult(const Period &,const QString &state,const QString &message,QString &error);
}
