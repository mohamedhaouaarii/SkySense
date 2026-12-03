#pragma once
#include "staffmail.h"
#include <QDateTime>
#include <QList>

namespace StaffLeave {
struct Member { QString id,name,email; QDate joined; };
struct Request {
    qint64 id=0;
    QString staffId,name,email,reason,status,note,emailState,emailError;
    QDate start,end;
    QDateTime submittedAt,decidedAt;
    int revision=0;
    bool paid=false;
};
bool members(QList<Member> &,QString &error);
bool load(QList<Request> &,QString &error);
bool submit(const QString &staffId,QDate start,QDate end,const QString &reason,qint64 &id,QString &error);
bool decide(const Request &,bool approve,const QString &note,bool paid,QString &error);
bool conflicts(const Request &,QStringList &,QString &error);
QString subject(const Request &,const StaffMail::Settings &);
QString body(const Request &,const StaffMail::Settings &);
QString preview(const Request &,const StaffMail::Settings &,bool dark);
void sendDecision(qint64 requestId,StaffMail::Completion);
bool resolveDelivery(qint64 requestId,bool delivered,QString &error);
}
