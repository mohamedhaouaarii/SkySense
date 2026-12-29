#include "staffprofile.h"
#include "appsession.h"
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace StaffProfile {
namespace {
int mask(const QList<bool> &rights) { int value=0;for(int i=0;i<rights.size();++i)if(rights[i])value|=1<<i;return value; }
bool parseHistory(const QString &text,QJsonArray &array,QString &error) {
    if(text.trimmed().isEmpty()) {array={};return true;}
    QJsonParseError parse;
    const auto doc=QJsonDocument::fromJson(text.toUtf8(),&parse);
    if(parse.error!=QJsonParseError::NoError || !doc.isArray()) {error="The staff activity log is invalid; no changes were saved.";return false;}
    array=doc.array();return true;
}
QString eventJson(QJsonArray array,const QString &action,const QString &details) {
    QJsonObject event;
    event.insert("at",QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs));
    event.insert("actor",AppSession::active()?AppSession::displayName():QStringLiteral("SkySense"));
    event.insert("action",action);event.insert("details",details);
    array.append(event);return QString::fromUtf8(QJsonDocument(array).toJson(QJsonDocument::Compact));
}
}
bool load(QHash<QString,QList<bool>> &permissions,QList<Staff::AuditEntry> &history,QString &error) {
    QHash<QString,QList<bool>> loaded;QList<Staff::AuditEntry> events;QSqlQuery q;
    if(!q.exec("SELECT ID_PERSONNEL, PRENOM, NOM, DROITS_MODULES, JOURNAL_ACTIVITE FROM PERSONNEL")) {error=q.lastError().text();return false;}
    while(q.next()) {
        const QString id=q.value(0).toString();
        if(!q.value(3).isNull()) {const int v=q.value(3).toInt();loaded.insert(id,{bool(v&1),bool(v&2),bool(v&4),bool(v&8)});}
        QJsonArray list;if(!parseHistory(q.value(4).toString(),list,error))return false;
        for(const auto &entry:list) {
            if(!entry.isObject()) {error="Invalid staff activity entry.";return false;}
            const auto e=entry.toObject();
            events.append({e.value("at").toString(),e.value("actor").toString(),id,
                           q.value(1).toString()+" "+q.value(2).toString(),e.value("action").toString(),e.value("details").toString()});
        }
    }
    if(q.lastError().isValid()){error=q.lastError().text();return false;}
    permissions.swap(loaded);history.swap(events);error.clear();return true;
}
bool appendEvent(const QString &id,const QString &action,const QString &details,QString &error) {
    QSqlQuery q;
    if(!q.prepare("SELECT JOURNAL_ACTIVITE FROM PERSONNEL WHERE ID_PERSONNEL=? FOR UPDATE")){error=q.lastError().text();return false;}
    q.addBindValue(id);
    if(!q.exec() || !q.next()){error=q.lastError().isValid()?q.lastError().text():QStringLiteral("Staff record not found.");return false;}
    QJsonArray list;if(!parseHistory(q.value(0).toString(),list,error))return false;q.finish();
    QSqlQuery update;
    if(!update.prepare("UPDATE PERSONNEL SET JOURNAL_ACTIVITE=? WHERE ID_PERSONNEL=?")){error=update.lastError().text();return false;}
    update.addBindValue(eventJson(list,action,details));update.addBindValue(id);
    if(!update.exec() || update.numRowsAffected()!=1){error=update.lastError().isValid()?update.lastError().text():QStringLiteral("Staff record changed.");return false;}
    error.clear();return true;
}
bool saveGrants(const QString &id,const QList<bool> &previous,const QList<bool> &grants,QString &error) {
    if(grants.size()!=4){error="Select permissions for the four modules.";return false;}
    QSqlDatabase db=QSqlDatabase::database();
    if(!db.isOpen() || !db.transaction()){error="Could not start the staff profile transaction.";return false;}
    QSqlQuery q(db);
    if(!q.prepare("UPDATE PERSONNEL SET DROITS_MODULES=? WHERE ID_PERSONNEL=? AND NVL(DROITS_MODULES,-1)=?")) {error=q.lastError().text();db.rollback();return false;}
    q.addBindValue(mask(grants));q.addBindValue(id);q.addBindValue(previous.isEmpty()?-1:mask(previous));
    if(!q.exec() || q.numRowsAffected()!=1){error=q.lastError().isValid()?q.lastError().text():QStringLiteral("This profile changed. Review its current permissions and try again.");db.rollback();return false;}
    QStringList names;const QStringList modules{"Stations","Equipment","Maintenance","Services"};
    for(int i=0;i<4;++i)if(grants[i])names<<modules[i];
    if(!appendEvent(id,"Access changed",names.isEmpty()?QStringLiteral("No modules granted"):QStringLiteral("Granted: ")+names.join(", "),error)){db.rollback();return false;}
    if(!db.commit()){error="Could not commit the staff profile changes.";db.rollback();return false;}
    error.clear();return true;
}
}