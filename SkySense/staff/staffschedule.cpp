#include "staffschedule.h"
#include "personnel.h"
#include "appsession.h"
#include <QSqlQuery>
#include <QSqlRecord>
#include <QSqlError>
#include <QHash>
#include <algorithm>
#include <memory>

namespace StaffSchedule {
QString Task::timeText(QDate day) const {
    auto label=[day](const QDateTime &value) {
        return value.time().toString("HH:mm") + (value.date()==day ? QString() : value.date().toString(" (dd MMM)"));
    };
    if(!start.isValid()) return (type=="Availability" || type=="Leave") ? "Not applicable" : "Time not recorded";
    return label(start)+(end.isValid()?" - "+label(end):"\nEnd not recorded");
}
bool load(QDate day,Snapshot &result,QString &error) {
    result={};error.clear();
    if(!AppSession::canOpen("Staff") || !AppSession::stillValid()) {
        error="Sign in as the administrator or Staff manager to export the staff schedule.";return false;
    }
    if(!day.isValid()){error="Choose a valid date.";return false;}
    Snapshot snapshot;snapshot.day=day;snapshot.generated=QDateTime::currentDateTime();
    Personnel model;std::unique_ptr<QSqlQueryModel> people(model.trier(Personnel::Tri::Nom));
    if(!people){error=model.derniereErreur();return false;}
    while(people->canFetchMore())people->fetchMore();
    if(people->lastError().isValid()){error=people->lastError().text();return false;}
    QHash<QString,int> positions;
    QHash<QString,QString> absences;
    for(int i=0;i<people->rowCount();++i) {
        const auto record=people->record(i);Person person;
        person.id=record.value("ID_PERSONNEL").toString();
        person.name=(record.value("NOM").toString()+" "+record.value("PRENOM").toString()).trimmed();
        person.function=record.value("FONCTION").toString();person.status=record.value("STATUT").toString();
        const QDate from=record.value("DATE_DEBUT_INDISPONIBILITE").toDate();
        const QDate to=record.value("DATE_FIN_INDISPONIBILITE").toDate();
        if(from.isValid() && to.isValid() && from<=day && day<=to) absences.insert(person.id,"Unavailable");
        const QDate joined=record.value("DATE_ENTREE").toDate();
        if(joined.isValid() && joined>day) absences.insert(person.id,"Not yet employed");
        positions.insert(person.id,snapshot.people.size());snapshot.people.append(person);
    }
    // Half-open day boundaries include overnight services without including tasks
    // that finished exactly at midnight. Parameters are bound, never interpolated.
    auto read=[&](const QString &sql,const QString &type) {
        QSqlQuery query;query.prepare(sql);
        query.addBindValue(day.addDays(1).toString(Qt::ISODate));query.addBindValue(day.toString(Qt::ISODate));
        if(!query.exec()){error=query.lastError().text().section(QChar::Null,0,0);return false;}
        while(query.next()) {
            const QString id=query.value(0).toString();if(!positions.contains(id))continue;
            Task task;task.id=query.value(1).toString();task.type=type;
            task.title=query.value(2).toString();task.status=query.value(3).toString();
            task.start=QDateTime::fromString(query.value(4).toString(),"yyyy-MM-dd HH:mm");
            if(type=="Service" && !query.value(5).isNull() && query.value(5).toLongLong()>0)
                task.end=task.start.addSecs(query.value(5).toLongLong()*60);
            snapshot.people[positions.value(id)].tasks.append(task);
        }
        if(query.lastError().isValid()){error=query.lastError().text();return false;}return true;
    };
    if(!read("SELECT TO_CHAR(p.ID_PERSONNEL),m.CODE,m.TITRE,m.STATUT,TO_CHAR(m.DATE_PREVUE,'YYYY-MM-DD HH24:MI'),NULL "
             "FROM MAINTENANCE m JOIN REALISER r ON r.ID_MAINTENANCE=m.ID_MAINTENANCE "
             "JOIN PERSONNEL p ON p.ID_PERSONNEL=r.ID_PERSONNEL "
             "WHERE m.DATE_PREVUE<TO_TIMESTAMP(?,'YYYY-MM-DD') "
             "AND m.DATE_PREVUE>=TO_TIMESTAMP(?,'YYYY-MM-DD') "
             "AND LOWER(TRIM(NVL(m.STATUT,'Planned'))) NOT IN ('cancelled','canceled')","Maintenance"))return false;
    if(!read("SELECT TO_CHAR(p.ID_PERSONNEL),TO_CHAR(s.ID_SERVICE),s.TITRE,s.STATUT,TO_CHAR(s.DATE_PREVUE,'YYYY-MM-DD HH24:MI'),s.DUREE_ESTIMEE "
             "FROM SERVICE s JOIN AFFECTER a ON a.ID_SERVICE=s.ID_SERVICE JOIN PERSONNEL p ON p.ID_PERSONNEL=a.ID_PERSONNEL "
             "WHERE s.DATE_PREVUE<TO_TIMESTAMP(?,'YYYY-MM-DD') "
             "AND (CASE WHEN NVL(s.DUREE_ESTIMEE,0)>0 THEN s.DATE_PREVUE+NUMTODSINTERVAL(s.DUREE_ESTIMEE,'MINUTE') "
             "ELSE s.DATE_PREVUE+NUMTODSINTERVAL(1,'SECOND') END)>TO_TIMESTAMP(?,'YYYY-MM-DD') "
             "AND LOWER(TRIM(NVL(s.STATUT,'Scheduled'))) NOT IN ('cancelled','canceled')","Service"))return false;
    // Leave requests are intentionally excluded. The real schema has no leave table.
    for(auto &person:snapshot.people) {
        if(!person.tasks.isEmpty())continue;
        Task task;task.id="routine-"+person.id;
        QString reason=absences.value(person.id);
        if(person.status.compare("Active",Qt::CaseInsensitive)!=0)reason="Inactive staff";
        if(!reason.isEmpty()) {
            task.type=reason=="Approved leave" ? "Leave" : "Availability";task.title=reason;task.status=reason=="Approved leave" ? "Approved" : "Unavailable";
            person.tasks.append(task);continue;
        }
        if(day.dayOfWeek()>5){task.type="Availability";task.title="No recorded weekend assignment";task.status="Not assigned";person.tasks.append(task);continue;}
        const QString role=person.function.simplified().toLower();
        task.status="Planned";
        task.start=QDateTime(day,QTime(9,0));task.end=QDateTime(day,QTime(17,0));
        if(role=="weather forecaster" || role=="meteorologist") {task.type="Monitoring";task.title="Monitor weather alerts and prepare forecasts";}
        else if(role=="station technician") {task.type="Maintenance";task.title="Inspect weather stations and calibrate sensors";}
        else if(role=="field technician") {task.type="Field Work";task.title="Check field equipment and record sensor readings";}
        else if(role=="data analyst") {task.type="Data Analysis";task.title="Validate meteorological data and prepare reports";}
        else if(role=="administrator") {task.type="Administration";task.title="Manage staff records and system access";}
        else if(role=="maintenance lead") {task.type="Coordination";task.title="Review maintenance priorities and coordinate technicians";}
        else if(role=="operations manager") {task.type="Operations";task.title="Coordinate daily operations and intervention planning";}
        else if(role=="technical specialist") {task.type="Diagnostics";task.title="Review sensor configuration and diagnose faults";}
        else if(role=="support specialist") {task.type="Support";task.title="Review support requests and document incidents";}
        else {task.type="General";task.title="Review daily responsibilities with supervisor";}
        person.tasks.append(task);
    }
    for(auto &person:snapshot.people)std::sort(person.tasks.begin(),person.tasks.end(),[](const Task &a,const Task &b){
        if(a.start!=b.start)return a.start<b.start;
        if(a.type!=b.type)return a.type<b.type;
        return a.id<b.id;
    });
    result=std::move(snapshot);return true;
}
}
