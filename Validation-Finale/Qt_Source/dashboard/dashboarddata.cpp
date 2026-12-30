#include "appsession.h"
#include <QSqlQuery>
#include <QSqlError>
#include "stationlink.h"
#include "dashboarddata.h"
#include "equipement.h"
#include <QHash>
#include <QSet>
#include <QSqlQueryModel>
#include <QSqlRecord>
#include <QVariant>
#include <algorithm>
#include <memory>

// One row per permitted module. A failed query leaves only that module unavailable.
static void loadOperations(const QSqlDatabase &db,DashboardSnapshot &snapshot){
    for(const QString &module:QStringList{"Services","Maintenance","Stations","Staff"}){
        if(!AppSession::canOpen(module))continue;
        auto &out=snapshot.operations[module];
        QSqlQuery q(db);
        if(module=="Staff"){
            out.primaryLabel="unavailable today";out.secondaryLabel="active accounts";
            if(!q.prepare(R"SQL(SELECT COUNT(*),
                COUNT(CASE WHEN UPPER(TRIM(STATUT)) IN ('ACTIVE','ACTIF')
                  AND DATE_DEBUT_INDISPONIBILITE < ? AND DATE_FIN_INDISPONIBILITE >= ? THEN 1 END),
                COUNT(CASE WHEN UPPER(TRIM(STATUT)) IN ('ACTIVE','ACTIF') THEN 1 END),
                COUNT(DISTINCT CASE WHEN UPPER(TRIM(STATUT)) IN ('ACTIVE','ACTIF') THEN UPPER(TRIM(FONCTION)) END)
                FROM PERSONNEL)SQL"))continue;
            const auto today=QDate::currentDate();
            q.addBindValue(today.addDays(1));q.addBindValue(today);
            if(!q.exec() || !q.next())continue;
            out.detail=QString("%1 active roles").arg(q.value(3).toInt());
        }else if(module=="Stations"){
            out.primaryLabel="offline";out.secondaryLabel="online";
            if(!q.exec("SELECT ID_STATION,NOM_STATION FROM STATION"))continue;
            const auto live=StationLink::onlineId();
            while(q.next()){
                ++out.total;
                if(StationLink::connected(q.value(0).toString(),live)){
                    ++out.secondary;
                    out.detail=q.value(1).toString()+" · Online";
                }else if(q.value(0).toString()==StationLink::arianaId()){
                    out.detail=q.value(1).toString()+" · Offline";
                }
            }
            out.loaded=!q.lastError().isValid();
            out.primary=out.total-out.secondary;
            if(out.detail.isEmpty())out.detail=out.total?"No live connection":"No stations";
            continue;
        }else{
            const bool services=module=="Services";
            out.primaryLabel=services?"overdue":"open · high priority";
            out.secondaryLabel="in progress";
            const QString table=services?"SERVICE":"MAINTENANCE";
            const QString key=services?"ID_SERVICE":"ID_MAINTENANCE";
            const QString focus=services?"STATUT='Overdue'":"STATUT IN ('Planned','In Progress') AND PRIORITE='High'";
            const QString secondary="STATUT='In Progress'";
            const QString date="DATE_PREVUE", name="TITRE";
            const QString pending=services?"STATUT='Scheduled'":"STATUT='Planned'";
            const QString sql=QString(R"SQL(SELECT n, urgent, ongoing, item_name, item_date, item_status FROM (
                SELECT COUNT(*) OVER () n, COUNT(CASE WHEN %1 THEN 1 END) OVER () urgent,
                COUNT(CASE WHEN %2 THEN 1 END) OVER () ongoing, %3 item_name, %4 item_date, STATUT item_status,
                ROW_NUMBER() OVER (ORDER BY CASE WHEN %1 THEN 0 WHEN %5 THEN 1 WHEN %2 THEN 2 ELSE 3 END,
                    %4 ASC NULLS LAST, %6) rn FROM %7) WHERE rn=1)SQL").arg(focus,secondary,name,date,pending,key,table);
            if(!q.exec(sql))continue;
            if(!q.next()){out.loaded=!q.lastError().isValid();out.detail="No records";continue;}
            const auto state=q.value(5).toString().trimmed();
            if(state=="Completed")out.detail="No open work";
            else {
                const auto when=q.value(4).toDateTime();
                out.detail=(when.isValid()?when.toString("dd MMM")+" · ":QString())+q.value(3).toString().simplified();
            }
        }
        out.total=q.value(0).toInt();out.primary=q.value(1).toInt();out.secondary=q.value(2).toInt();
        out.loaded=true;
        if(!out.total)out.detail="No records";
    }
}

bool loadDashboardSnapshot(const QSqlDatabase &db, DashboardSnapshot *result, QString *error)
{
    *result = {};
    if (error) error->clear();
    if (!db.isValid() || !db.isOpen()) {
        if (error) *error = "Connect to Oracle to load the dashboard.";
        return false;
    }
    loadOperations(db,*result);
    std::unique_ptr<QSqlQueryModel> equipment(Equipement().statistiques(error));
    if (!equipment) return false;

    DashboardSnapshot next;
    next.operations=result->operations;
    const QDate today = QDate::currentDate();
    QHash<QString, int> perType;
    QSet<QString> followers;
    for (int row = 0; row < equipment->rowCount(); ++row) {
        const QSqlRecord r = equipment->record(row);
        DashboardEquipment item;
        item.status = r.value(0).toString().trimmed();
        item.id = r.value(2).toString();
        EquipmentRecord device;
        device.readType(r.value(3).toString());
        device.status=item.status;
        device.availability=r.value(7).toString().trimmed();
        device.stationId=r.value(8).toString().trimmed();
        item.type = device.type;
        item.follower = r.value(4).toString().trimmed();
        item.updated = r.value(5).toDateTime();
        item.model = r.value(6).toString();
        item.ageDays = item.updated.isValid() ? int(item.updated.date().daysTo(today)) : -1;

        ++next.equipment;
        if (!item.type.isEmpty()) ++perType[item.type];
        if (!item.follower.isEmpty()) followers.insert(item.follower);
        if(device.retired()){++next.retired;continue;}
        if(device.reserve()){++next.reserve;continue;}
        const QString status = item.status.toCaseFolded();
        item.unavailable=status=="online" && device.effectiveAvailability()=="Indisponible";
        if(item.unavailable)++next.unavailableOnline;
        if (status == "online") ++next.online;
        else if (status == "offline") ++next.offline;
        else if (status == "maintenance") ++next.servicing;
        else ++next.other;
        const bool stale = item.ageDays < 0 || item.ageDays >= staleDays;
        next.stale += stale;
        item.attention = status != "online" || stale || item.unavailable;
        next.attention += item.attention;
        if (item.attention) next.watchList.append(item);
    }
    next.followers = int(followers.size());
    for (auto it = perType.cbegin(); it != perType.cend(); ++it) next.types.append({it.key(), it.value()});
    std::sort(next.types.begin(), next.types.end(), [](const auto &a, const auto &b) {
        return a.count != b.count ? a.count > b.count : a.type < b.type;
    });
    // Hors ligne d'abord, puis maintenance, puis les mises a jour les plus anciennes.
    auto rank = [](const DashboardEquipment &e) {
        const QString s = e.status.toCaseFolded();
        return s == "offline" ? 0 : s == "maintenance" ? 1 : 2;
    };
    std::stable_sort(next.watchList.begin(), next.watchList.end(), [&](const auto &a, const auto &b) {
        if (rank(a) != rank(b)) return rank(a) < rank(b);
        return a.ageDays > b.ageDays;
    });
    next.available = true;
    next.refreshed = QDateTime::currentDateTime();
    *result = next;
    return true;
}
