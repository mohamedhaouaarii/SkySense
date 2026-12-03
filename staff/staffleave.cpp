#include "staffleave.h"
#include "appsession.h"
#include "planningpersonnel.h"
#include <QCoreApplication>
#include <QSqlQuery>
#include <QSqlError>
#include <QUuid>
#include <algorithm>

namespace StaffLeave {
namespace {
bool failure(const QSqlQuery &q,QString &error) {
    const QString detail=q.lastError().text().section(QChar::Null,0,0).trimmed();
    const auto marker=detail.indexOf("ORA-200");
    error=marker>=0?detail.mid(marker).section('\n',0,0):
        detail.contains("ORA-00054")||detail.contains("ORA-30006")?"This staff record is busy. Refresh and try again.":
        detail.contains("ORA-00942")?"Leave requests are not installed. Run database/apply_staff_leave_requests.sql.":
        "Oracle could not save or read the leave request. "+detail;
    return false;
}
bool actor(QString &staffId,QString &error,bool admin=false) {
    staffId.clear();
    if(!AppSession::active() || !AppSession::stillValid() || (admin && !AppSession::isAdministrator())) {
        error=admin?"Only the administrator can decide leave requests or send decision emails.":"Sign in with an active staff account.";return false;
    }
    QSqlQuery q;q.prepare("SELECT ID_PERSONNEL FROM STAFF_ACCOUNT WHERE ACCOUNT_ID=? AND REVISION=?");
    q.addBindValue(QString::number(AppSession::accountId()));q.addBindValue(AppSession::revision());
    if(!q.exec())return failure(q,error);
    if(!q.next()){error="Your account changed. Sign in again.";return false;}
    staffId=q.value(0).toString();return true;
}
const QString selectRequest="SELECT r.REQUEST_ID,r.STAFF_KEY,p.PRENOM || ' ' || p.NOM,r.RECIPIENT,r.DATE_DEBUT,r.DATE_FIN,"
    "r.REASON,r.STATUS,r.DECISION_NOTE,r.IS_PAID,r.REVISION,r.EMAIL_STATE,r.EMAIL_ERROR,r.SUBMITTED_AT,r.DECIDED_AT "
    "FROM STAFF_LEAVE_REQUEST r JOIN PERSONNEL p ON p.STAFF_KEY=r.STAFF_KEY ";
Request read(QSqlQuery &q) {
    Request r;r.id=q.value(0).toLongLong();r.staffId=q.value(1).toString();r.name=q.value(2).toString();r.email=q.value(3).toString();
    r.start=q.value(4).toDate();r.end=q.value(5).toDate();r.reason=q.value(6).toString();r.status=q.value(7).toString();
    r.note=q.value(8).toString();r.paid=q.value(9).toInt()!=0;r.revision=q.value(10).toInt();r.emailState=q.value(11).toString();
    r.emailError=q.value(12).toString();r.submittedAt=q.value(13).toDateTime();r.decidedAt=q.value(14).toDateTime();return r;
}
bool one(qint64 id,Request &r,QString &error) {
    QString own;if(!actor(own,error,true))return false;
    QSqlQuery q;q.prepare(selectRequest+"WHERE r.REQUEST_ID=?");q.addBindValue(QString::number(id));
    if(!q.exec())return failure(q,error);
    if(!q.next()){error="This request no longer exists.";return false;}r=read(q);return true;
}
// Revalidate the signed-in account inside the same Oracle statement as the write.
const QString actorSql="SELECT COUNT(*) INTO permitted FROM STAFF_ACCOUNT a JOIN PERSONNEL p ON p.STAFF_KEY=a.ID_PERSONNEL "
    "WHERE a.ACCOUNT_ID=? AND a.REVISION=? AND p.STATUT='Active' ";
QString expand(QString text,const Request &r) {
    StaffPayroll::Person person;person.id=r.staffId;person.name=r.name;
    StaffPayroll::Period period;period.start=r.start;period.end=r.end;
    text=StaffMail::expand(text,person,period);
    text.replace("{{decision}}",r.status.toLower());text.replace("{{decision_note}}",r.note);
    text.replace("{{request_id}}",QString::number(r.id));return text;
}
bool recordDelivery(qint64 id,const QString &token,const QString &state,const QString &message,QString &error) {
    QSqlQuery q;q.prepare("UPDATE STAFF_LEAVE_REQUEST SET EMAIL_STATE=?,EMAIL_ERROR=?,"
        "EMAIL_SENT_AT=CASE WHEN ?='Sent' THEN CURRENT_TIMESTAMP ELSE EMAIL_SENT_AT END "
        "WHERE REQUEST_ID=? AND EMAIL_STATE='Sending' AND EMAIL_TOKEN=?");
    q.addBindValue(state);q.addBindValue(message.left(1000));q.addBindValue(state);q.addBindValue(QString::number(id));q.addBindValue(token);
    if(!q.exec())return failure(q,error);
    if(q.numRowsAffected()!=1){error="The email result could not be recorded. Check delivery before retrying.";return false;}return true;
}
}
bool members(QList<Member> &result,QString &error) {
    result.clear();QString own;if(!actor(own,error))return false;
    QSqlQuery q;q.prepare("SELECT STAFF_KEY,PRENOM || ' ' || NOM,EMAIL,DATE_ENTREE FROM PERSONNEL WHERE STATUT='Active' "+
        QString(AppSession::isAdministrator()?"":"AND STAFF_KEY=? ")+"ORDER BY NOM,PRENOM");
    if(!AppSession::isAdministrator())q.addBindValue(own);
    if(!q.exec())return failure(q,error);
    while(q.next())result.append({q.value(0).toString(),q.value(1).toString(),q.value(2).toString(),q.value(3).toDate()});
    return !q.lastError().isValid() || failure(q,error);
}
bool load(QList<Request> &result,QString &error) {
    result.clear();QString own;if(!actor(own,error))return false;
    QSqlQuery q;q.prepare(selectRequest+QString(AppSession::isAdministrator()?"":"WHERE r.STAFF_KEY=? ")+"ORDER BY r.SUBMITTED_AT DESC,r.REQUEST_ID DESC");
    if(!AppSession::isAdministrator())q.addBindValue(own);
    if(!q.exec())return failure(q,error);
    while(q.next())result.append(read(q));
    return !q.lastError().isValid() || failure(q,error);
}
bool submit(const QString &staffId,QDate start,QDate end,const QString &reason,qint64 &id,QString &error) {
    id=0;QString own;if(!actor(own,error))return false;
    if(!AppSession::isAdministrator() && own!=staffId){error="You can request leave only for yourself.";return false;}
    if(!start.isValid() || !end.isValid() || end<start || start<QDate::currentDate() || start.daysTo(end)>365){error="Choose a future or current start date, an end date on or after it, and at most 366 days.";return false;}
    if(reason.trimmed().isEmpty() || reason.size()>1000){error="Enter the reason for your leave (1 to 1000 characters).";return false;}
    QList<Member> choices;if(!members(choices,error))return false;
    auto it=std::find_if(choices.cbegin(),choices.cend(),[&](const Member &m){return m.id==staffId;});
    if(it==choices.cend()){error="Select an active staff member.";return false;}
    if(!StaffMail::validAddress(it->email)){error="Update this staff member's email before requesting leave.";return false;}
    if(it->joined.isValid() && start<it->joined){error="Leave cannot start before the staff member's join date.";return false;}
    QSqlQuery next;if(!next.exec("SELECT STAFF_LEAVE_REQUEST_SEQ.NEXTVAL FROM DUAL") || !next.next())return failure(next,error);
    const qint64 allocated=next.value(0).toLongLong();
    QSqlQuery q;q.prepare("DECLARE permitted NUMBER; clashes NUMBER; staff_state VARCHAR2(20); joined DATE; BEGIN "+actorSql+
        "AND (a.ACCOUNT_ROLE='Administrator' OR a.ID_PERSONNEL=?); IF permitted<>1 THEN RAISE_APPLICATION_ERROR(-20001,'You cannot submit this request.'); END IF; "
        "SELECT STATUT,DATE_ENTREE INTO staff_state,joined FROM PERSONNEL WHERE STAFF_KEY=? FOR UPDATE WAIT 2; "
        "IF staff_state<>'Active' OR joined>? THEN RAISE_APPLICATION_ERROR(-20002,'The staff member is inactive or not yet employed.'); END IF; "
        "SELECT COUNT(*) INTO clashes FROM STAFF_LEAVE_REQUEST WHERE STAFF_KEY=? AND STATUS IN ('Pending','Approved') AND DATE_DEBUT<=? AND DATE_FIN>=?; "
        "IF clashes>0 THEN RAISE_APPLICATION_ERROR(-20003,'A pending or approved request already covers these dates.'); END IF; "
        "SELECT COUNT(*) INTO clashes FROM STAFF_LEAVE_HISTORY WHERE STAFF_KEY=? AND DATE_DEBUT<=? AND DATE_FIN>=?; "
        "IF clashes>0 THEN RAISE_APPLICATION_ERROR(-20004,'An existing absence already covers these dates.'); END IF; "
        "INSERT INTO STAFF_LEAVE_REQUEST(REQUEST_ID,STAFF_KEY,DATE_DEBUT,DATE_FIN,REASON,SUBMITTED_BY,RECIPIENT) VALUES(?,?,?,?,?,?,?); END;");
    for(const auto &v:QVariantList{QString::number(AppSession::accountId()),AppSession::revision(),staffId,staffId,start,staffId,end,start,staffId,end,start,
        QString::number(allocated),staffId,start,end,reason.trimmed(),QString::number(AppSession::accountId()),it->email})q.addBindValue(v);
    if(!q.exec())return failure(q,error);
    id=allocated;
    return true;
}
bool conflicts(const Request &r,QStringList &items,QString &error) {
    QString own;if(!actor(own,error,true))return false;
    PlanningPersonnel::Bilan report;if(!PlanningPersonnel::analyser(r.staffId,r.start,r.end,report,error))return false;
    items=report.motifs+report.affectations;return true;
}
bool decide(const Request &r,bool approve,const QString &note,bool paid,QString &error) {
    QString own;if(!actor(own,error,true))return false;
    if(note.size()>1000 || (!approve && note.trimmed().isEmpty())){error="Enter a refusal reason (maximum 1000 characters).";return false;}
    Request current;if(!one(r.id,current,error))return false;
    if(current.status!="Pending" || current.revision!=r.revision){error="This request was already decided. Refresh the list.";return false;}
    if(approve){QStringList issues;if(!conflicts(current,issues,error))return false;
        if(!issues.isEmpty()){error="Resolve these availability conflicts before approval:\n"+issues.join("\n");return false;}}
    QSqlQuery q;q.prepare("DECLARE permitted NUMBER; clashes NUMBER; staff_state VARCHAR2(20); BEGIN "+actorSql+
        "AND a.ACCOUNT_ROLE='Administrator'; IF permitted<>1 THEN RAISE_APPLICATION_ERROR(-20001,'Only the administrator may decide leave.'); END IF; "
        "SELECT STATUT INTO staff_state FROM PERSONNEL WHERE STAFF_KEY=? FOR UPDATE WAIT 2; "
        "IF ?='Approved' THEN "
        "IF staff_state<>'Active' THEN RAISE_APPLICATION_ERROR(-20002,'This staff member is inactive.'); END IF; "
        "SELECT COUNT(*) INTO clashes FROM STAFF_LEAVE_REQUEST WHERE STAFF_KEY=? AND STATUS='Approved' AND REQUEST_ID<>? AND DATE_DEBUT<=? AND DATE_FIN>=?; "
        "IF clashes>0 THEN RAISE_APPLICATION_ERROR(-20003,'An approved request already covers these dates.'); END IF; "
        "SELECT COUNT(*) INTO clashes FROM STAFF_LEAVE_HISTORY WHERE STAFF_KEY=? AND DATE_DEBUT<=? AND DATE_FIN>=?; "
        "IF clashes>0 THEN RAISE_APPLICATION_ERROR(-20004,'An existing absence already covers these dates.'); END IF; END IF; "
        "UPDATE STAFF_LEAVE_REQUEST SET STATUS=?,DECISION_NOTE=?,IS_PAID=?,DECIDED_BY=?,DECIDED_AT=CURRENT_TIMESTAMP,REVISION=REVISION+1,EMAIL_STATE='Pending' "
        "WHERE REQUEST_ID=? AND STATUS='Pending' AND REVISION=?; "
        "IF SQL%ROWCOUNT<>1 THEN RAISE_APPLICATION_ERROR(-20005,'This request was already decided. Refresh the list.'); END IF; END;");
    const QString status=approve?"Approved":"Rejected";
    for(const auto &v:QVariantList{QString::number(AppSession::accountId()),AppSession::revision(),current.staffId,status,current.staffId,QString::number(current.id),current.end,current.start,
        current.staffId,current.end,current.start,status,note.trimmed(),approve && paid?1:0,QString::number(AppSession::accountId()),QString::number(current.id),r.revision})q.addBindValue(v);
    return q.exec() || failure(q,error);
}
QString subject(const Request &r,const StaffMail::Settings &s){return expand(r.status=="Rejected"?s.rejectedSubject:s.subject,r);}
QString body(const Request &r,const StaffMail::Settings &s){
    QString text=expand(r.status=="Rejected"?s.rejectedBody:s.body,r);
    if(!r.note.isEmpty() && !text.contains(r.note))text+="\n\nAdministrator's note: "+r.note;
    return text;
}
QString preview(const Request &r,const StaffMail::Settings &s,bool dark) {
    if(r.status=="Pending")return "<p>This request is pending. An email will be prepared after the administrator's decision.</p>";
    StaffMail::Settings message=s;message.subject=subject(r,s);message.body=body(r,s);
    StaffPayroll::Person p;p.id=r.staffId;p.name=r.name;StaffPayroll::Period period;period.start=r.start;period.end=r.end;
    return StaffMail::preview(message,p,period,dark);
}
void sendDecision(qint64 id,StaffMail::Completion completion) {
    QString error;Request r;if(!one(id,r,error)){completion(false,error);return;}
    if(r.status=="Pending"){completion(false,"A pending request has no decision email.");return;}
    const auto settings=StaffMail::settings();
    if(settings.host.isEmpty() || settings.password.isEmpty() || !StaffMail::validAddress(settings.sender) || !StaffMail::validAddress(r.email)) {
        completion(false,"Decision saved. Email is pending: configure the deployment SMTP environment variables or verify the employee email.");return;
    }
    const QString token=QUuid::createUuid().toString(QUuid::Id128);
    QSqlQuery claim;claim.prepare("UPDATE STAFF_LEAVE_REQUEST SET EMAIL_STATE='Sending',EMAIL_ERROR=NULL,EMAIL_TOKEN=?,EMAIL_ATTEMPTS=EMAIL_ATTEMPTS+1,EMAIL_CLAIMED_AT=CURRENT_TIMESTAMP "
        "WHERE REQUEST_ID=? AND STATUS IN ('Approved','Rejected') AND EMAIL_STATE IN ('Pending','Failed')");
    claim.addBindValue(token);claim.addBindValue(QString::number(id));
    if(!claim.exec()){failure(claim,error);completion(false,error);return;}
    if(claim.numRowsAffected()!=1){completion(false,"This email was already sent, is being sent, or needs delivery review.");return;}
    auto *job=new StaffMail::SmtpJob(QCoreApplication::instance());
#ifdef SKYSENSE_SMTP_TEST
    job->localTest=QCoreApplication::instance()->property("leaveSmtpLocalTest").toBool();
#endif
    QObject::connect(job,&StaffMail::SmtpJob::finished,job,[=](bool ok,bool uncertain,const QString &message){
        QString e;const bool saved=recordDelivery(id,token,ok?"Sent":uncertain?"Unknown":"Failed",message,e);
        completion(ok && saved,!saved?e:ok?"Decision email accepted by the SMTP server.":message);job->deleteLater();
    });
    job->start(settings,r.email,subject(r,settings),body(r,settings));
}
bool resolveDelivery(qint64 id,bool delivered,QString &error) {
    QString own;if(!actor(own,error,true))return false;
    QSqlQuery q;q.prepare("UPDATE STAFF_LEAVE_REQUEST SET EMAIL_STATE=?,EMAIL_ERROR=?,EMAIL_TOKEN=NULL,"
        "EMAIL_SENT_AT=CASE WHEN ?=1 THEN CURRENT_TIMESTAMP ELSE EMAIL_SENT_AT END WHERE REQUEST_ID=? AND "
        "(EMAIL_STATE='Unknown' OR (EMAIL_STATE='Sending' AND EMAIL_CLAIMED_AT<CURRENT_TIMESTAMP-INTERVAL '5' MINUTE))");
    q.addBindValue(delivered?"Sent":"Pending");q.addBindValue(delivered?"Delivery checked by administrator.":"Administrator confirmed that the email was not delivered.");
    q.addBindValue(delivered?1:0);q.addBindValue(QString::number(id));if(!q.exec())return failure(q,error);
    if(q.numRowsAffected()!=1){error="Delivery is not uncertain, or sending started less than five minutes ago. Refresh first.";return false;}return true;
}
}
