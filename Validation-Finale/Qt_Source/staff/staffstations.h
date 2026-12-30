#pragma once
#include "rfid.h"
#include "personnel.h"
#include <functional>
#include <algorithm>
#include "stationdata.h"
#include "connection.h"
#include "appsession.h"
#include <QtSql>
#include <QtWidgets>

namespace StaffStations {
inline bool allowed(){return AppSession::canOpen("Staff") && AppSession::stillValid();}

inline bool assigned(const QString &staffKey,QSet<QString> &ids,QString &error){
    ids.clear();
    if(!allowed()){error="Staff access required.";return false;}
    QSqlQuery q(Connection::createInstance().database());
    q.prepare("SELECT g.ID_STATION FROM PERSONNEL p LEFT JOIN GERER g ON g.ID_PERSONNEL=p.ID_PERSONNEL "
              "WHERE p.ID_PERSONNEL=?");
    q.addBindValue(staffKey);
    if(!q.exec() || !q.next()){error="Cannot read staff assignments. "+q.lastError().text();return false;}
    do{if(!q.value(0).isNull())ids.insert(q.value(0).toString());}while(q.next());
    if(q.lastError().isValid()){error=q.lastError().text();return false;}
    return true;
}

// The caller owns the transaction. Lock the employee and reject stale edits.
inline bool apply(const QString &key,const QSet<QString> &before,const QSet<QString> &after,QString &error){
    if(after.size()>1){error="Choose only one station.";return false;}
    if(!allowed()){error="Staff access required.";return false;}
    QSqlQuery q(Connection::createInstance().database());
    q.prepare("SELECT ID_PERSONNEL FROM PERSONNEL WHERE ID_PERSONNEL=? FOR UPDATE WAIT 3");
    q.addBindValue(key);
    if(!q.exec() || !q.next()){error="Cannot lock the employee. "+q.lastError().text();return false;}
    const auto id=q.value(0);q.finish();
    QSet<QString> current;
    if(!assigned(key,current,error))return false;
    if(current!=before){error="Assignments changed. Reopen the list before saving.";return false;}
    for(bool add:{false,true}){
        const auto changes=add?after-before:before-after;
        for(const auto &station:changes){
            q.prepare(add?"INSERT INTO GERER (ID_PERSONNEL,ID_STATION) VALUES (?,?)":
                          "DELETE FROM GERER WHERE ID_PERSONNEL=? AND ID_STATION=?");
            q.addBindValue(id);q.addBindValue(station);
            if(!q.exec() || q.numRowsAffected()!=1){error="Cannot save station assignments. "+q.lastError().text();return false;}
            q.finish();
        }
    }
    return true;
}

struct Directory {
    QMap<QString,QString> names;
    QMap<QString,QSet<QString>> links;
    QString label(const QString &key) const {
        const auto all=links.value(key);
        if(all.isEmpty())return "Unassigned";
        QStringList labels;
        for(const auto &id:all)labels<<names.value(id,id);
        labels.sort(Qt::CaseInsensitive);
        return labels.join(", ");
    }
    QString bucket(const QString &key) const {
        const auto ids=links.value(key);
        return ids.size()==1?*ids.constBegin():QString();
    }
    bool load(QString &error){
        QVector<StationRecord> records;
        if(!allowed() || !StationModel().afficher(&records,&error))return false;
        Directory next;
        for(const auto &r:records)next.names.insert(r.id,r.name);
        QSqlQuery q(Connection::createInstance().database());
        if(!q.exec("SELECT p.ID_PERSONNEL,g.ID_STATION FROM PERSONNEL p JOIN GERER g ON g.ID_PERSONNEL=p.ID_PERSONNEL")){
            error=q.lastError().text();return false;
        }
        while(q.next())next.links[q.value(0).toString()].insert(q.value(1).toString());
        if(q.lastError().isValid()){error=q.lastError().text();return false;}
        *this=std::move(next);return true;
    }
};
inline void fill(QComboBox *box,const Directory &data,QString selected,bool filter){
    QSignalBlocker block(box);
    box->clear();
    box->addItem(filter?"All stations":"Select a station",QString());
    QStringList ids=data.names.keys();
    std::sort(ids.begin(),ids.end(),[&](const QString &a,const QString &b){
        return data.names.value(a).localeAwareCompare(data.names.value(b))<0;
    });
    for(const auto &id:ids)box->addItem(data.names.value(id),id);
    box->setCurrentIndex(qMax(0,box->findData(selected)));
}
class Selector final: public QComboBox {
public:
    std::function<void()> sync;
    using QComboBox::QComboBox;
    void showPopup() override {if(sync)sync();QComboBox::showPopup();}
};

inline bool save(Personnel &person,bool adding,const QSet<QString> &before,const QString &id,QString &error,const QString &badgeUid={}){
    if(id.isEmpty() || !allowed()){error="Select an assigned station and check your permissions.";return false;}
    auto db=Connection::createInstance().database();
    if(!db.transaction()){error=db.lastError().text();return false;}
    // The station must still exist when the transaction starts.
    QSqlQuery check(db);
    check.prepare("SELECT ID_STATION FROM STATION WHERE ID_STATION=? FOR UPDATE WAIT 3");
    check.addBindValue(id);
    if(!check.exec() || !check.next()){
        error="Station no longer available. Refresh the list and choose again.";check.finish();db.rollback();return false;
    }
    check.finish();
    if(!(adding?person.ajouter(false):person.modifier(false))){
        error=person.derniereErreur();db.rollback();return false;
    }
    if(!apply(person.getId(),before,{id},error)){db.rollback();return false;}
    if(adding && !badgeUid.isEmpty() && !Rfid::pair(person.getId(),badgeUid,error,true)){
        db.rollback();return false;
    }
    if(!db.commit()){error=db.lastError().text();db.rollback();return false;}
    return true;
}
inline bool remove(Personnel &person,const QString &key,QString &error){
    auto db=Connection::createInstance().database();
    if(!allowed()){error="Staff access required.";return false;}
    if(!db.transaction()){error=db.lastError().text();return false;}
    QSet<QString> before;
    if(!assigned(key,before,error) || !apply(key,before,{},error)){db.rollback();return false;}
    QList<StaffJournal::Person> staff;
    if(!StaffJournal::read(staff,error,false,key) || staff.size()!=1){db.rollback();return false;}
    for(const auto &value:staff.first().log){
        const auto event=value.toObject();
        if(event["kind"]=="report" && event["state"]!="Sent"){
            error="Resolve pending reports before deleting this employee.";db.rollback();return false;
        }
    }
    if(!person.supprimer(key)){error=person.derniereErreur();db.rollback();return false;}
    if(!db.commit()){error=db.lastError().text();db.rollback();return false;}
    return true;
}

inline bool statistics(QTableWidget *grid,const QList<StaffJournal::Person> &people,QString &error){
    Directory data;
    if(!data.load(error))return false;
    QMap<QString,QPair<int,int>> counts;
    for(const auto &p:people){
        auto &n=counts[data.bucket(p.id)];
        if(p.present())++n.first;else ++n.second;
    }
    grid->setRowCount(0);
    auto row=[&](const QString &id,const QString &label){
        const auto n=counts.value(id);
        const int r=grid->rowCount();grid->insertRow(r);
        const QStringList cells{label,QString::number(n.first),QString::number(n.second),QString::number(n.first+n.second)};
        for(int c=0;c<4;c++){
            auto *item=new QTableWidgetItem(cells[c]);item->setToolTip(cells[c]);
            if(c)item->setTextAlignment(Qt::AlignCenter);
            if(c==1 || c==2)item->setForeground(QBrush(c==1?QColor("#159968"):QColor("#dc4b55")));
            grid->setItem(r,c,item);
        }
    };
    for(auto it=data.names.cbegin();it!=data.names.cend();++it)row(it.key(),it.value());
    if(counts.contains(QString()))row(QString(),"Unassigned / multiple stations");
    return true;
}
}
