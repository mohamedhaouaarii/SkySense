#include "staffpayroll.h"
#include "appsession.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QSet>
#include <QLocale>
#include <cmath>
#include <algorithm>

namespace StaffPayroll {
static bool fail(const QSqlQuery &q,QString &error) {
    error=q.lastError().text().section(QChar::Null,0,0).trimmed();
    return false;
}
bool allowed(QString &error) {
    if (AppSession::active() && AppSession::stillValid() && AppSession::canOpen("Staff")) return true;
    error="Sign in as the administrator or Staff manager to make this change.";return false;
}
Pay calculate(const Person &person,const QVector<Period> &periods,QDate month,const Rules &rules,QDate asOf) {
    Pay result;result.person=person;
    if(!month.isValid() || !asOf.isValid()) return result;
    result.month=QDate(month.year(),month.month(),1);
    result.through=qMin(result.month.addMonths(1).addDays(-1),asOf);
    const QDate begin=qMax(result.month,person.joined.isValid()?person.joined:result.month);
    QSet<QDate> leave,absence,unpaid;
    for(const auto &period:periods) {
        if(period.id!=person.id || !period.start.isValid() || period.end<period.start) continue;
        for(QDate d=qMax(begin,period.start),end=qMin(result.through,period.end);d<=end;d=d.addDays(1)) {
            if(period.kind=="Absence") absence.insert(d); else leave.insert(d);
            if(!period.paid) unpaid.insert(d);
        }
    }
    // A date is counted once, even for legacy overlaps. Absence takes display precedence.
    leave.subtract(absence);
    result.leaveDays=leave.size();result.absenceDays=absence.size();result.unpaidDays=unpaid.size();
    result.percent=qBound(0.0,rules.method=="Fixed"?unpaid.size()*rules.dailyPercent:100.0*unpaid.size()/month.daysInMonth(),100.0);
    result.deduction=qMin(person.salary,qint64(std::llround(person.salary*result.percent/100.0)));
    result.net=person.salary-result.deduction;
    if(person.allowanceSet && begin<=result.through)
        result.accrued=person.annualAllowance/12.0*double(begin.daysTo(result.through)+1)/month.daysInMonth();
    return result;
}
QString money(qint64 amount,const Rules &rules) {
    return QLocale(QLocale::English,QLocale::UnitedKingdom).toString(amount/1000.0,'f',3)+" "+rules.currency;
}
bool load(Snapshot &s,QString &error) {
    s={};error.clear();QSqlQuery q;
    if(!q.exec("SELECT STAFF_KEY,PRENOM || ' ' || NOM,EMAIL,FONCTION,STATUT,CIN,DATE_ENTREE,SALAIRE,ANNUAL_LEAVE_DAYS FROM PERSONNEL ORDER BY NOM,PRENOM,STAFF_KEY")) {
        fail(q,error);error="Payroll data unavailable. Run database/10_staff_payroll.sql on the integrated schema.\n"+error;return false;
    }
    while(q.next()) {
        Person p;p.id=q.value(0).toString();p.name=q.value(1).toString();p.email=q.value(2).toString();p.function=q.value(3).toString();p.status=q.value(4).toString();p.cin=q.value(5).toString();p.joined=q.value(6).toDate();
        p.salarySet=!q.value(7).isNull();p.salary=std::llround(q.value(7).toDouble()*1000);
        p.allowanceSet=!q.value(8).isNull();p.annualAllowance=q.value(8).toDouble();s.people.append(p);
    }
    if(!q.exec("SELECT STAFF_KEY,DATE_DEBUT,DATE_FIN,LEAVE_KIND,IS_PAID,EMAIL_STATE,EMAIL_ERROR,0 FROM STAFF_LEAVE_HISTORY "
               "UNION ALL SELECT STAFF_KEY,DATE_DEBUT,DATE_FIN,'Leave',IS_PAID,EMAIL_STATE,EMAIL_ERROR,REQUEST_ID FROM STAFF_LEAVE_REQUEST WHERE STATUS='Approved' ORDER BY 2")) return fail(q,error);
    while(q.next()) { Period p;p.id=q.value(0).toString();p.start=q.value(1).toDate();p.end=q.value(2).toDate();p.kind=q.value(3).toString();p.paid=q.value(4).toInt()!=0;p.emailState=q.value(5).toString();p.emailError=q.value(6).toString();p.requestId=q.value(7).toLongLong();s.periods.append(p); }
    if(!q.exec("SELECT METHOD,DAILY_PERCENT,CURRENCY FROM STAFF_PAYROLL_SETTINGS WHERE CONFIG_ID=1")) return fail(q,error);
    if(!q.next()){error="Payroll calculation settings are missing.";return false;}
    s.rules.method=q.value(0).toString();s.rules.dailyPercent=q.value(1).toDouble();s.rules.currency=q.value(2).toString();return true;
}
bool saveCompensation(const QString &id,qint64 salary,double allowance,QString &error) {
    if(!allowed(error))return false;
    if(salary<0 || salary>999999999999LL || !std::isfinite(allowance) || allowance<0 || allowance>366){error="Enter a valid salary and annual leave allowance (0 to 366 days).";return false;}
    QSqlQuery q;q.prepare("UPDATE PERSONNEL SET SALAIRE=?,ANNUAL_LEAVE_DAYS=? WHERE STAFF_KEY=?");q.addBindValue(salary/1000.0);q.addBindValue(allowance);q.addBindValue(id);
    if(!q.exec())return fail(q,error);
    if(q.numRowsAffected()!=1){error="This staff record no longer exists.";return false;}return true;
}
bool saveRules(const Rules &r,QString &error) {
    if(!allowed(error))return false;
    if((r.method!="Calendar" && r.method!="Fixed") || !std::isfinite(r.dailyPercent) || r.dailyPercent<0 || r.dailyPercent>100){error="Invalid deduction rule.";return false;}
    QSqlQuery q;q.prepare("UPDATE STAFF_PAYROLL_SETTINGS SET METHOD=?,DAILY_PERCENT=? WHERE CONFIG_ID=1");q.addBindValue(r.method);q.addBindValue(r.dailyPercent);
    if(!q.exec())return fail(q,error);
    if(q.numRowsAffected()!=1){error="Payroll settings changed or are missing. Reload Statistics.";return false;}
    return true;
}
static void bindPeriod(QSqlQuery &q,const Period &p) { q.addBindValue(p.id);q.addBindValue(p.start);q.addBindValue(p.end); }
bool classify(const Period &p,const QString &kind,bool paid,QString &error) {
    if(!allowed(error))return false;
    if(p.requestId){error="This leave was approved through Leave requests. Its paid/unpaid classification is part of that decision.";return false;}
    if(kind!="Leave" && kind!="Absence"){error="Invalid period type.";return false;}
    QSqlQuery q;q.prepare("UPDATE STAFF_LEAVE_HISTORY SET LEAVE_KIND=?,IS_PAID=? WHERE STAFF_KEY=? AND DATE_DEBUT=? AND DATE_FIN=? AND LEAVE_KIND=? AND IS_PAID=?");
    q.addBindValue(kind);q.addBindValue(paid?1:0);bindPeriod(q,p);q.addBindValue(p.kind);q.addBindValue(p.paid?1:0);
    if(!q.exec())return fail(q,error);
    if(q.numRowsAffected()!=1){error="This period changed. Reload the history.";return false;}return true;
}
bool claimEmail(const Period &p,QString &error) {
    if(!allowed(error))return false;
    QSqlQuery q;q.prepare("UPDATE STAFF_LEAVE_HISTORY SET EMAIL_STATE='Sending',EMAIL_ERROR=NULL WHERE STAFF_KEY=? AND DATE_DEBUT=? AND DATE_FIN=? AND LEAVE_KIND='Leave' AND EMAIL_STATE IN ('Pending','Failed')");bindPeriod(q,p);
    if(!q.exec())return fail(q,error);
    if(q.numRowsAffected()!=1){error="This confirmation was already submitted or its delivery state needs review.";return false;}return true;
}
bool emailResult(const Period &p,const QString &state,const QString &message,QString &error) {
    if(state!="Sent" && state!="Failed" && state!="Unknown"){error="Invalid email state.";return false;}
    QSqlQuery q;q.prepare("UPDATE STAFF_LEAVE_HISTORY SET EMAIL_STATE=?,EMAIL_ERROR=?,EMAIL_SENT_AT=CASE WHEN ?='Sent' THEN CURRENT_TIMESTAMP ELSE EMAIL_SENT_AT END WHERE STAFF_KEY=? AND DATE_DEBUT=? AND DATE_FIN=? AND EMAIL_STATE='Sending'");
    q.addBindValue(state);q.addBindValue(message.left(1000));q.addBindValue(state);bindPeriod(q,p);
    if(!q.exec())return fail(q,error);
    if(q.numRowsAffected()!=1){error="The saved period changed while sending. Check delivery before retrying.";return false;}return true;
}
}
