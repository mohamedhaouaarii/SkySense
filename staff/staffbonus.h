#pragma once
#include <QWidget>
#include <QtGlobal>
#include <QString>
#include <QSet>
#include "staffpayroll.h"
namespace StaffBonus {
inline double score(double p,double a,double t,double o){return .4*p+.3*a+.2*t+.1*o;}
inline qint64 amount(qint64 salary,double s){return qRound64(salary*.20*s/100.0);}
inline QSet<QDate> absenceDates(const StaffPayroll::Person &person,
        const QVector<StaffPayroll::Period> &periods, QDate month, QDate through) {
    const QDate first(month.year(),month.month(),1);
    const QDate start=qMax(first,person.joined.isValid()?person.joined:first);
    const QDate end=qMin(first.addMonths(1).addDays(-1),through);
    QSet<QDate> absent,approved;
    for(const auto &p:periods){
        if(p.id!=person.id || !p.start.isValid() || p.end<p.start)continue;
        for(QDate d=qMax(start,p.start),last=qMin(end,p.end);d<=last;d=d.addDays(1)){
            if(p.kind=="Absence")absent.insert(d);else if(p.requestId>0)approved.insert(d);
        }
    }
    absent.subtract(approved);return absent;
}
inline int reduction(int days){return qBound(0,days,10)*10;}
void show(QWidget *parent,const QString &selectedId);
}
