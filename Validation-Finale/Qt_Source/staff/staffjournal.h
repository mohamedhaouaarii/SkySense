#pragma once
#include <QtSql>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include "appsession.h"

// Reuse the existing activity array. All writers lock the employee before editing.
namespace StaffJournal {
struct Person {
    QString id,name,role;
    bool active=false;
    QJsonArray log;
    QJsonObject last(const QString &kind) const {
        for(int i=log.size()-1;i>=0;--i){
            auto e=log.at(i).toObject();
            if(e["kind"].toString()==kind)return e;
        }
        return {};
    }
    bool present() const {return active && last("scan")["entry"].toBool();}
    void append(QString kind,QString action,QJsonObject fields){
        fields.insert("kind",kind);
        fields.insert("at",QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs));
        fields.insert("actor",AppSession::displayName());
        fields.insert("action",action);
        log.append(fields);
    }
};
inline bool read(QList<Person> &people,QString &error,bool lock=false,QString id={}){
    people.clear();error.clear();
    auto db=QSqlDatabase::database();
    QSqlQuery q(db);
    QString sql="SELECT ID_PERSONNEL,PRENOM,NOM,FONCTION,STATUT,JOURNAL_ACTIVITE FROM PERSONNEL";
    if(!id.isEmpty())sql+=" WHERE ID_PERSONNEL=?";
    sql+=" ORDER BY ID_PERSONNEL";
    if(lock && db.driverName()!="QSQLITE")sql+=" FOR UPDATE WAIT 3";
    if(!q.prepare(sql)){error=q.lastError().text();return false;}
    if(!id.isEmpty())q.addBindValue(id);
    if(!q.exec()){error=q.lastError().text();return false;}
    while(q.next()){
        Person person{q.value(0).toString(),(q.value(1).toString()+" "+q.value(2).toString()).trimmed(),
                      q.value(3).toString(),q.value(4).toString().trimmed().compare("Active",Qt::CaseInsensitive)==0,{}};
        const auto raw=q.value(5).toString().trimmed();
        if(!raw.isEmpty()){
            const auto doc=QJsonDocument::fromJson(raw.toUtf8());
            if(!doc.isArray()){error="Cannot read staff activity. No changes saved.";return false;}
            person.log=doc.array();
        }
        people.append(person);
    }
    if(q.lastError().isValid()){error=q.lastError().text();return false;}
    return true;
}
template<typename Change> bool changeInTransaction(QString id,QString &error,Change update){
    auto db=QSqlDatabase::database();
    QList<Person> people;
    if(!read(people,error,true,id)){return false;}
    const int index=update(people,error);
    if(index<0||index>=people.size()){return false;}
    const Person &p=people.at(index);
    QSqlQuery q(db);
    if(!q.prepare("UPDATE PERSONNEL SET JOURNAL_ACTIVITE=? WHERE ID_PERSONNEL=?")){
        error=q.lastError().text();return false;
    }
    q.addBindValue(QString::fromUtf8(QJsonDocument(p.log).toJson(QJsonDocument::Compact)));
    q.addBindValue(p.id);
    if(!q.exec() || q.numRowsAffected()!=1){
        error=q.lastError().isValid()?q.lastError().text():"Employee changed. Refresh.";return false;
    }
    q.finish();
    return true;
}
template<typename Change> bool change(QString id,QString &error,Change update){
    auto db=QSqlDatabase::database();
    if(!db.transaction()){error=db.lastError().text();return false;}
    if(!changeInTransaction(id,error,update)){db.rollback();return false;}
    if(!db.commit()){error=db.lastError().text();db.rollback();return false;}
    return true;
}
}
