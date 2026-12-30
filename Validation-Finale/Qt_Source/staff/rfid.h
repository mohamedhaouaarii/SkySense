#pragma once
#include "staffjournal.h"
#include <QCryptographicHash>
#include <QRegularExpression>
namespace Rfid {
using StaffJournal::Person;
inline QString key(const QString &uid){
    return QString::fromLatin1(QCryptographicHash::hash(uid.toUpper().toLatin1(),QCryptographicHash::Sha256).toHex());
}
inline bool valid(const QString &uid){
    static const QRegularExpression re("^(?:[0-9A-F]{8}|[0-9A-F]{14}|[0-9A-F]{20})$");
    return re.match(uid).hasMatch();
}
inline QString parseUid(const QString &line){
    static const QRegularExpression pattern(
        R"(^(?:(?:CARD UID|UID|BADGE|RFID|ID|RFID UID)\s*[:=| ]\s*)?([0-9A-F]{2}(?:[ :-]?[0-9A-F]{2}){3,9})$)");
    auto uid=pattern.match(line.trimmed().toUpper()).captured(1);
    uid.remove(QRegularExpression("[ :-]"));
    return valid(uid)?uid:QString();
}
inline bool pair(QString id,QString uid,QString &error,bool inTransaction=false){
    if(!AppSession::isAdministrator()||!AppSession::stillValid()||id.isEmpty()||(!uid.isEmpty()&&!valid(uid))){
        error="Invalid badge or administrator session.";return false;
    }
    auto assign=[&](QList<Person>& people,QString &reason){
        int found=-1;
        for(int i=0;i<people.size();++i){
            auto &p=people[i];
            if(p.id==id)found=i;
            if(!uid.isEmpty()&&p.last("badge")["key"].toString()==key(uid)){
                reason="Badge already assigned.";return -1;
            }
        }
        if(found<0){reason="Employee no longer available.";return -1;}
        auto &p=people[found];
        if(!uid.isEmpty()&&!p.last("badge")["key"].toString().isEmpty()){
            reason="Remove the existing badge first.";return -1;
        }
        p.append("badge",uid.isEmpty()?"Badge removed":"Badge assigned",{{"key",uid.isEmpty()?QString():key(uid)}});
        return found;
    };
    return inTransaction?StaffJournal::changeInTransaction({},error,assign):StaffJournal::change({},error,assign);
}
struct Scan {QString message;QDate day;};
inline Scan record(const QString &uid){
    if(!valid(uid))return {"Invalid badge UID.",{}};
    QString error;
    Scan result;
    const bool ok=StaffJournal::change({},error,[&](QList<Person>& people,QString &reason){
        for(int i=0;i<people.size();++i){
            auto &p=people[i];
            if(p.last("badge")["key"].toString()!=key(uid))continue;
            if(!p.active){reason="Inactive employee.";return -1;}
            const auto last=p.last("scan");
            const auto now=QDateTime::currentDateTime();
            const auto previous=QDateTime::fromString(last["at"].toString(),Qt::ISODateWithMs);
            if(previous.isValid() && previous.msecsTo(now)<3000){reason="Duplicate scan ignored.";return -1;}
            bool entry=!p.present();
            p.append("scan",entry?"RFID entry":"RFID exit",{{"entry",entry}});
            result={p.name+(entry?" - Entry ":" - Exit ")+now.toString("HH:mm:ss"),now.date()};
            return i;
        }
        reason="Unknown badge. Ask an administrator to associate it.";return -1;
    });
    return ok?result:Scan{error,{}};
}
}
