#include "servicemodel.h"

#include "connection.h"

#include <QDate>
#include <QHash>
#include <QLocale>
#include <QRegularExpression>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTime>
#include <QVariant>
#include <QVector>

namespace {
const QString dateFormat = QStringLiteral("MMM dd, yyyy");   // format used by the Service screen

QSqlDatabase connectedDatabase(QString *error)
{
    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isValid() || !db.isOpen()) {
        if (error)
            *error = QStringLiteral("The Oracle connection is not open.");
        return {};
    }
    return db;
}

void setSqlError(QString *error, const QSqlQuery &query)
{
    if (error)
        *error = query.lastError().text();
}

QDate parseScreenDate(const QString &text)
{
    QDate d = QDate::fromString(text, dateFormat);                 // same locale as the form
    if (!d.isValid())
        d = QLocale::c().toDate(text, dateFormat);                 // "Oct 20, 2026"
    return d;
}

QString checklistToText(const QStringList &items)
{
    return items.join(QLatin1Char('\n'));
}

QString doneToText(const QVector<bool> &done)
{
    QStringList parts;
    for (bool b : done)
        parts << (b ? QStringLiteral("1") : QStringLiteral("0"));
    return parts.join(QLatin1Char(','));
}

int minutesBetween(const QString &from, const QString &to)
{
    const QTime start = QTime::fromString(from, QStringLiteral("HH:mm"));
    const QTime end = QTime::fromString(to, QStringLiteral("HH:mm"));
    if (!start.isValid() || !end.isValid())
        return 0;
    int minutes = start.msecsTo(end) / 60000;
    if (minutes < 0)
        minutes += 24 * 60;
    return minutes;
}

QVariant positiveDurationValue(int minutes)
{
    return minutes > 0 ? QVariant(minutes) : QVariant(QMetaType::fromType<int>());
}

void bindCommonValues(QSqlQuery &q, const ServiceRecord &r)
{
    // Order must match the SQL in insert() / update() (everything except the ID).
    q.addBindValue(r.title.trimmed());
    q.addBindValue(r.type);
    q.addBindValue(r.stationCode);
    q.addBindValue(r.stationName);
    q.addBindValue(r.assignee.left(120));   // text copy of all assignees (column is 120 chars)
    q.addBindValue(parseScreenDate(r.date).toString(QStringLiteral("yyyy-MM-dd")));
    q.addBindValue(r.startTime);
    q.addBindValue(r.endTime);
    const int estimatedMinutes = minutesBetween(r.startTime, r.endTime);
    const int actualMinutes = minutesBetween(r.startTime, r.actualEndTime);
    // CK_SERVICE_DUREES permits NULL or a positive duration; zero is invalid.
    q.addBindValue(positiveDurationValue(estimatedMinutes));
    q.addBindValue(positiveDurationValue(actualMinutes));
    q.addBindValue(r.priority);
    q.addBindValue(r.status);
    q.addBindValue(r.description.trimmed());
    q.addBindValue(checklistToText(r.checklist));
    q.addBindValue(doneToText(r.checklistDone));
    q.addBindValue(r.actualEndTime);
    q.addBindValue(r.stationId);
    q.addBindValue(r.personnelIds.isEmpty() ? r.personnelId : r.personnelIds.first());
    q.addBindValue(r.unitPrice);            // PRIX in DT
}

// The service entity follows the supplied Oracle schema. The extra display columns
// retain station, time and checklist details used by this service-only screen.
void ensurePriceColumn(QSqlDatabase &db)
{
    static bool checked = false;
    if (checked)
        return;
    QSqlQuery exists(db);
    if (exists.exec(QStringLiteral("SELECT COUNT(*) FROM USER_TABLES WHERE TABLE_NAME = 'SERVICE'"))
        && exists.next() && exists.value(0).toInt() == 0) {
        QSqlQuery create(db);
        if (!create.exec(QStringLiteral(
                "CREATE TABLE SERVICE (ID_SERVICE NUMBER(10) NOT NULL, TITRE VARCHAR2(150 BYTE) NOT NULL, "
                "TYPE_SERVICE VARCHAR2(50 BYTE), DESCRIPTION CLOB, DATE_PREVUE TIMESTAMP, "
                "DUREE_ESTIMEE NUMBER(6), DUREE_REELLE NUMBER(6), PRIORITE VARCHAR2(20 BYTE), "
                "STATUT VARCHAR2(30 BYTE), PRIX NUMBER(10,2), "
                "CONSTRAINT PK_SERVICE PRIMARY KEY (ID_SERVICE))")))
            return;
    }
    const struct { const char *name; const char *definition; } wanted[] = {
        {"TITRE", "VARCHAR2(150 CHAR)"},
        {"TYPE_SERVICE", "VARCHAR2(50 CHAR)"},
        {"STATION_CODE", "VARCHAR2(30 CHAR)"},
        {"STATION_NAME", "VARCHAR2(120 CHAR)"},
        {"ASSIGNEE", "VARCHAR2(120 CHAR)"},
        {"DATE_PREVUE", "DATE"},
        {"DUREE_ESTIMEE", "NUMBER(6) DEFAULT 0"},
        {"DUREE_REELLE", "NUMBER(6) DEFAULT 0"},
        {"START_TIME", "VARCHAR2(8 CHAR)"},
        {"END_TIME", "VARCHAR2(8 CHAR)"},
        {"PRIORITE", "VARCHAR2(20 CHAR)"},
        {"STATUT", "VARCHAR2(30 CHAR)"},
        {"DESCRIPTION", "CLOB"},
        {"ACTUAL_END_TIME", "VARCHAR2(8 CHAR)"},
        {"CHECKLIST_TEXT", "CLOB"},
        {"CHECKLIST_DONE", "CLOB"},
        {"STATION_ID", "NUMBER(10)"},
        {"PERSONNEL_ID", "NUMBER(10)"},
        {"PRIX", "NUMBER(10,2) DEFAULT 0"},
    };
    bool allGood = true;
    for (const auto &column : wanted) {
        QSqlQuery q(db);
        q.prepare(QStringLiteral("SELECT COUNT(*) FROM USER_TAB_COLUMNS "
                                 "WHERE TABLE_NAME = 'SERVICE' AND COLUMN_NAME = ?"));
        q.addBindValue(QString::fromLatin1(column.name));
        if (!q.exec() || !q.next()) {
            allGood = false;
            continue;
        }
        if (q.value(0).toInt() == 0) {
            QSqlQuery alter(db);
            if (!alter.exec(QStringLiteral("ALTER TABLE SERVICE ADD (%1 %2)")
                                .arg(QString::fromLatin1(column.name), QString::fromLatin1(column.definition))))
                allGood = false;
        }
    }
    checked = allGood;
}

// Association "affecter": one service can be assigned to several people.
// Table AFFECTER (ID_SERVICE, ID_PERSONNEL), matching the supplied schema.
bool saveAssignees(QSqlDatabase &db, const ServiceRecord &r, QString *error)
{
    QSqlQuery del(db);
    if (!del.prepare(QStringLiteral("DELETE FROM AFFECTER WHERE ID_SERVICE = ?"))) {
        setSqlError(error, del);
        return false;
    }
    del.addBindValue(r.id);
    if (!del.exec()) {
        setSqlError(error, del);
        return false;
    }
    QVector<int> ids = r.personnelIds;
    if (ids.isEmpty() && r.personnelId > 0)
        ids.append(r.personnelId);
    QVector<int> done;
    for (int personnelId : ids) {
        if (personnelId <= 0 || done.contains(personnelId))
            continue;
        done.append(personnelId);
        QSqlQuery ins(db);
        if (!ins.prepare(QStringLiteral(
                "INSERT INTO AFFECTER (ID_SERVICE, ID_PERSONNEL) VALUES (?, ?)"))) {
            setSqlError(error, ins);
            return false;
        }
        ins.addBindValue(r.id);
        ins.addBindValue(personnelId);
        if (!ins.exec()) {
            setSqlError(error, ins);
            return false;
        }
    }
    return true;
}

// Creates AFFECTER the first time it is needed (same as service_sqlplus.sql),
// so nothing has to be run by hand. Existing services keep their single assignee.
void ensureAffecterTable(QSqlDatabase &db)
{
    static bool checked = false;
    if (checked)
        return;
    QSqlQuery q(db);
    if (!q.exec(QStringLiteral("SELECT COUNT(*) FROM USER_TABLES WHERE TABLE_NAME = 'AFFECTER'")) || !q.next())
        return;
    if (q.value(0).toInt() == 0) {
        QSqlQuery create(db);
        if (!create.exec(QStringLiteral(
                "CREATE TABLE AFFECTER ("
                "ID_SERVICE NUMBER(10) NOT NULL, "
                "ID_PERSONNEL NUMBER(10) NOT NULL, "
                "CONSTRAINT PK_AFFECTER PRIMARY KEY (ID_PERSONNEL, ID_SERVICE), "
                "CONSTRAINT FK_AFFECTER_SERVICE FOREIGN KEY (ID_SERVICE) "
                "REFERENCES SERVICE (ID_SERVICE) ON DELETE CASCADE, "
                "CONSTRAINT FK_AFFECTER_PERSONNEL FOREIGN KEY (ID_PERSONNEL) "
                "REFERENCES PERSONNEL (ID_PERSONNEL))")))
            return;   // saveAssignees() will report the problem
        QSqlQuery copy(db);
        copy.exec(QStringLiteral(
            "INSERT INTO AFFECTER (ID_SERVICE, ID_PERSONNEL) "
            "SELECT ID_SERVICE, PERSONNEL_ID FROM SERVICE "
            "WHERE PERSONNEL_ID IS NOT NULL AND PERSONNEL_ID > 0"));
    }
    checked = true;
}

// Make the eight staff shown in the Staff screen available to Services. New
// sample staff get clearly marked demo CIN values; existing personnel are kept.
bool ensureServiceAssignees(QSqlDatabase &db, QString *error)
{
    struct Person { const char *first; const char *last; };
    static const Person people[] = {
        {"Alex","Martin"},{"Sophia","Chen"},{"James","Wilson"},{"Emma","Thompson"},
        {"Daniel","Kim"},{"Olivia","Davis"},{"Ryan","Patel"},{"Isabella","Garcia"}
    };
    QSqlQuery nextIdQuery(db);
    if (!nextIdQuery.exec(QStringLiteral("SELECT NVL(MAX(ID_PERSONNEL),0)+1 FROM PERSONNEL")) || !nextIdQuery.next()) {
        setSqlError(error, nextIdQuery);
        return false;
    }
    int nextId = nextIdQuery.value(0).toInt();
    for (const Person &person : people) {
        QSqlQuery find(db);
        find.prepare(QStringLiteral("SELECT ID_PERSONNEL FROM PERSONNEL WHERE UPPER(PRENOM)=UPPER(?) AND UPPER(NOM)=UPPER(?)"));
        find.addBindValue(QString::fromLatin1(person.first));
        find.addBindValue(QString::fromLatin1(person.last));
        if (!find.exec()) { setSqlError(error, find); return false; }
        if (find.next()) {
            QSqlQuery update(db);
            update.prepare(QStringLiteral("UPDATE PERSONNEL SET STATUT='Active', FONCTION='Service Assignee' WHERE ID_PERSONNEL=?"));
            update.addBindValue(find.value(0));
            if (!update.exec()) { setSqlError(error, update); return false; }
            continue;
        }
        QSqlQuery insert(db);
        insert.prepare(QStringLiteral(
            "INSERT INTO PERSONNEL (ID_PERSONNEL,CIN,NOM,PRENOM,FONCTION,STATUT) VALUES (?,?,?,?,?,?)"));
        insert.addBindValue(nextId);
        insert.addBindValue(QStringLiteral("DEMO-ASG-%1").arg(nextId, 4, 10, QLatin1Char('0')));
        insert.addBindValue(QString::fromLatin1(person.last));
        insert.addBindValue(QString::fromLatin1(person.first));
        insert.addBindValue(QStringLiteral("Service Assignee"));
        insert.addBindValue(QStringLiteral("Active"));
        if (!insert.exec()) { setSqlError(error, insert); return false; }
        ++nextId;
    }
    return true;
}

// Populate the supplied screenshot examples on first launch against an empty
// SERVICE table. Existing rows are never changed or duplicated.
bool seedExampleServices(QSqlDatabase &db, QString *error)
{
    QSqlQuery count(db);
    if (!count.exec(QStringLiteral("SELECT COUNT(*) FROM SERVICE")) || !count.next()) {
        setSqlError(error, count);
        return false;
    }
    if (count.value(0).toInt() != 0)
        return true;

    struct Example {
        int id; const char *title; const char *type; const char *description;
        const char *dateTime; int estimated; int actual; const char *priority;
        const char *status; double price; const char *stationCode;
        const char *stationName; const char *assignee; const char *start;
        const char *end; const char *actualEnd; const char *checklistDone;
        const char *personFirst; const char *personLast; int stationId;
    };
    static const Example examples[] = {
        {1,"Routine Maintenance","Maintenance","Routine maintenance at Alpine Ridge","2025-04-24 09:00",180,0,"High","In Progress",180.00,"ALP-03","Alpine Ridge","James Wilson","09:00","12:00","","0,0,0","James","Wilson",1},
        {2,"Sensor Calibration","Calibration","Sensor calibration at Coastal Bay","2025-04-24 12:30",150,0,"Medium","Scheduled",125.00,"COA-01","Coastal Bay","Sophia Chen","12:30","15:00","","0,0,0","Sophia","Chen",2},
        {3,"Camera Inspection","Inspection","Camera inspection at Pine Forest","2025-04-25 09:00",180,150,"Low","Completed",95.00,"FOR-12","Pine Forest","Alex Martin","09:00","12:00","11:30","1,1,1","Alex","Martin",3},
        {4,"Weather Station Repair","Repair","Weather station repair at Green Valley","2025-04-25 14:00",180,0,"High","Overdue",240.00,"VAL-07","Green Valley","Emma Thompson","14:00","17:00","","0,0,0","Emma","Thompson",4},
        {5,"Data Connectivity Check","Connectivity","Connectivity check at Alpine Ridge","2025-04-25 10:00",120,0,"Medium","Scheduled",110.00,"ALP-03","Alpine Ridge","Ryan Patel","10:00","12:00","","0,0,0","Ryan","Patel",1},
        {6,"Software Update","Software","Software update at Desert View","2025-04-26 13:00",180,0,"Low","Scheduled",85.00,"DES-05","Desert View","Olivia Davis","13:00","16:00","","0,0,0","Olivia","Davis",5}
    };

    const bool transaction = db.transaction();
    QHash<int, int> personnelByService;
    for (const Example &example : examples) {
        QSqlQuery person(db);
        person.prepare(QStringLiteral("SELECT ID_PERSONNEL FROM PERSONNEL WHERE UPPER(PRENOM)=UPPER(?) AND UPPER(NOM)=UPPER(?)"));
        person.addBindValue(QString::fromLatin1(example.personFirst));
        person.addBindValue(QString::fromLatin1(example.personLast));
        if (!person.exec() || !person.next()) {
            setSqlError(error, person);
            if (transaction) db.rollback();
            return false;
        }
        const int personnelId = person.value(0).toInt();
        QSqlQuery insert(db);
        if (!insert.prepare(QStringLiteral(
                "INSERT INTO SERVICE (ID_SERVICE,TITRE,TYPE_SERVICE,DESCRIPTION,DATE_PREVUE,DUREE_ESTIMEE,DUREE_REELLE,"
                "PRIORITE,STATUT,PRIX,STATION_CODE,STATION_NAME,ASSIGNEE,START_TIME,END_TIME,ACTUAL_END_TIME,"
                "CHECKLIST_TEXT,CHECKLIST_DONE,STATION_ID,PERSONNEL_ID) "
                "VALUES (?,?,?,?,TO_TIMESTAMP(?,'YYYY-MM-DD HH24:MI'),?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)"))) {
            setSqlError(error, insert);
            if (transaction) db.rollback();
            return false;
        }
        insert.addBindValue(example.id);
        insert.addBindValue(QString::fromLatin1(example.title));
        insert.addBindValue(QString::fromLatin1(example.type));
        insert.addBindValue(QString::fromLatin1(example.description));
        insert.addBindValue(QString::fromLatin1(example.dateTime));
        insert.addBindValue(example.estimated);
        insert.addBindValue(example.actual > 0 ? QVariant(example.actual) : QVariant());
        insert.addBindValue(QString::fromLatin1(example.priority));
        insert.addBindValue(QString::fromLatin1(example.status));
        insert.addBindValue(example.price);
        insert.addBindValue(QString::fromLatin1(example.stationCode));
        insert.addBindValue(QString::fromLatin1(example.stationName));
        insert.addBindValue(QString::fromLatin1(example.assignee));
        insert.addBindValue(QString::fromLatin1(example.start));
        insert.addBindValue(QString::fromLatin1(example.end));
        insert.addBindValue(QString::fromLatin1(example.actualEnd));
        insert.addBindValue(QStringLiteral("Inspect equipment\nCheck communication\nValidate readings"));
        insert.addBindValue(QString::fromLatin1(example.checklistDone));
        insert.addBindValue(example.stationId);
        insert.addBindValue(personnelId);
        if (!insert.exec()) {
            setSqlError(error, insert);
            if (transaction) db.rollback();
            return false;
        }
        personnelByService.insert(example.id, personnelId);
    }

    for (const Example &example : examples) {
        const int personnelId = personnelByService.value(example.id);
        QSqlQuery link(db);
        link.prepare(QStringLiteral(
            "INSERT INTO AFFECTER (ID_PERSONNEL,ID_SERVICE) "
            "SELECT ?,? FROM PERSONNEL p WHERE p.ID_PERSONNEL=? "
            "AND NOT EXISTS (SELECT 1 FROM AFFECTER a WHERE a.ID_PERSONNEL=? AND a.ID_SERVICE=?)"));
        link.addBindValue(personnelId);
        link.addBindValue(example.id);
        link.addBindValue(personnelId);
        link.addBindValue(personnelId);
        link.addBindValue(example.id);
        if (!link.exec()) {
            setSqlError(error, link);
            if (transaction) db.rollback();
            return false;
        }
    }
    if (transaction && !db.commit()) {
        if (error) *error = db.lastError().text();
        db.rollback();
        return false;
    }
    return true;
}

QString affecterHint(const QString &sqlError)
{
    return sqlError + QStringLiteral("\n\nThe assignees are stored in the table AFFECTER. "
                                    "The app tries to create it automatically; if that is not allowed, run service_sqlplus.sql once in SQL*Plus.");
}
}

QString ServiceModel::validate(const ServiceRecord &item)
{
    if (item.id.trimmed().isEmpty() || item.id.trimmed().size() > 30)
        return QStringLiteral("The service ID is required (maximum 30 characters).");
    if (item.title.trimmed().isEmpty() || item.title.trimmed().size() > 150)
        return QStringLiteral("The service title is required (maximum 150 characters).");
    static const QRegularExpression titleRule(QStringLiteral("^\\p{L}+( \\p{L}+)*$"));
    if (!titleRule.match(item.title.trimmed()).hasMatch())
        return QStringLiteral("The service title can only contain letters and single spaces (no numbers or symbols).");
    if (item.type.size() > 50 || item.stationCode.size() > 30 || item.stationName.size() > 120)
        return QStringLiteral("A field exceeds its maximum length.");
    if (item.priority != QLatin1String("High") && item.priority != QLatin1String("Medium")
        && item.priority != QLatin1String("Low"))
        return QStringLiteral("Invalid service priority.");
    if (item.status != QLatin1String("Scheduled") && item.status != QLatin1String("In Progress")
        && item.status != QLatin1String("Completed") && item.status != QLatin1String("Overdue"))
        return QStringLiteral("Invalid service status.");
    if (item.unitPrice < 0.0 || item.unitPrice > 99999999.99)
        return QStringLiteral("The price must be between 0 and 99 999 999.99 DT.");
    if (item.startTime.size() > 8 || item.endTime.size() > 8 || item.actualEndTime.size() > 8)
        return QStringLiteral("A time value is too long.");
    return {};
}

int ServiceModel::nextNumber() const
{
    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isValid() || !db.isOpen())
        return 1;
    QSqlQuery q(db);
    if (q.exec(QStringLiteral("SELECT NVL(MAX(ID_SERVICE), 0) FROM SERVICE"))
        && q.next())
        return q.value(0).toInt() + 1;
    return 1;
}

bool ServiceModel::loadAll(QVector<ServiceRecord> &items, QString *error) const
{
    QSqlDatabase db = connectedDatabase(error);
    if (!db.isValid())
        return false;

    ensurePriceColumn(db);
    ensureAffecterTable(db);
    if (!ensureServiceAssignees(db, error))
        return false;
    if (!seedExampleServices(db, error))
        return false;
    QSqlQuery q(db);
    if (!q.exec(QStringLiteral(
            "SELECT ID_SERVICE, TITRE, TYPE_SERVICE, STATION_CODE, STATION_NAME, ASSIGNEE, "
            "TO_CHAR(DATE_PREVUE, 'YYYY-MM-DD'), START_TIME, END_TIME, PRIORITE, STATUT, "
            "DESCRIPTION, CHECKLIST_TEXT, CHECKLIST_DONE, ACTUAL_END_TIME, "
            "STATION_ID, PERSONNEL_ID, NVL(PRIX, 0) "
            "FROM SERVICE ORDER BY ID_SERVICE"))) {
        setSqlError(error, q);
        return false;
    }

    QVector<ServiceRecord> loaded;
    while (q.next()) {
        ServiceRecord r;
        r.id = q.value(0).toString();
        r.title = q.value(1).toString();
        r.type = q.value(2).toString();
        r.stationCode = q.value(3).toString();
        r.stationName = q.value(4).toString();
        r.assignee = q.value(5).toString();
        const QDate d = QDate::fromString(q.value(6).toString(), QStringLiteral("yyyy-MM-dd"));
        r.date = d.isValid() ? d.toString(dateFormat) : QString();
        r.startTime = q.value(7).toString();
        r.endTime = q.value(8).toString();
        r.priority = q.value(9).toString();
        r.status = q.value(10).toString();
        r.description = q.value(11).toString();
        const QString checklistText = q.value(12).toString();
        r.checklist = checklistText.isEmpty() ? QStringList()
                                              : checklistText.split(QLatin1Char('\n'));
        const QStringList done = q.value(13).toString().split(QLatin1Char(','), Qt::SkipEmptyParts);
        for (int i = 0; i < r.checklist.size(); ++i)
            r.checklistDone.append(i < done.size() && done.at(i) == QLatin1String("1"));
        r.actualEndTime = q.value(14).toString();
        r.stationId = q.value(15).toInt();
        r.personnelId = q.value(16).toInt();
        r.unitPrice = q.value(17).toDouble();
        if (r.personnelId > 0)
            r.personnelIds.append(r.personnelId);   // older rows: single assignee
        loaded.append(r);
    }

    // Every assignee of every service (table AFFECTER). If the table does not
    // exist yet, the single PERSONNEL_ID of each row is used instead.
    QSqlQuery links(db);
    if (links.exec(QStringLiteral("SELECT ID_SERVICE, ID_PERSONNEL FROM AFFECTER ORDER BY ID_SERVICE, ID_PERSONNEL"))) {
        QHash<QString, QVector<int>> byService;
        while (links.next())
            byService[links.value(0).toString()].append(links.value(1).toInt());
        for (ServiceRecord &r : loaded) {
            if (byService.contains(r.id)) {
                r.personnelIds = byService.value(r.id);
                r.personnelId = r.personnelIds.first();
            }
        }
    }

    items = loaded;
    if (error)
        error->clear();
    return true;
}

bool ServiceModel::insert(const ServiceRecord &item, QString *error) const
{
    const QString problem = validate(item);
    if (!problem.isEmpty()) {
        if (error)
            *error = problem;
        return false;
    }
    QSqlDatabase db = connectedDatabase(error);
    if (!db.isValid())
        return false;

    ensurePriceColumn(db);
    QSqlQuery q(db);
    if (!q.prepare(QStringLiteral(
            "INSERT INTO SERVICE "
            "(ID_SERVICE, TITRE, TYPE_SERVICE, STATION_CODE, STATION_NAME, ASSIGNEE, "
            "DATE_PREVUE, START_TIME, END_TIME, DUREE_ESTIMEE, DUREE_REELLE, PRIORITE, STATUT, DESCRIPTION, "
            "CHECKLIST_TEXT, CHECKLIST_DONE, ACTUAL_END_TIME, STATION_ID, PERSONNEL_ID, PRIX) "
            "VALUES (?, ?, ?, ?, ?, ?, TO_DATE(?, 'YYYY-MM-DD'), ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"))) {
        setSqlError(error, q);
        return false;
    }
    // The ID is the first "?", then the 19 common values (the last one is the PRICE).
    // addBindValue is positional, so bind the ID first.
    q.addBindValue(item.id);
    bindCommonValues(q, item);
    ensureAffecterTable(db);
    const bool inTransaction = db.transaction();
    if (!q.exec()) {
        setSqlError(error, q);
        if (inTransaction)
            db.rollback();
        return false;
    }
    QString linkError;
    if (!saveAssignees(db, item, &linkError)) {
        if (inTransaction)
            db.rollback();
        else {
            QSqlQuery undo(db);
            undo.prepare(QStringLiteral("DELETE FROM SERVICE WHERE ID_SERVICE = ?"));
            undo.addBindValue(item.id);
            undo.exec();
        }
        if (error)
            *error = affecterHint(linkError);
        return false;
    }
    if (inTransaction && !db.commit()) {
        if (error)
            *error = db.lastError().text();
        db.rollback();
        return false;
    }
    if (error)
        error->clear();
    return true;
}

bool ServiceModel::update(const ServiceRecord &item, QString *error) const
{
    const QString problem = validate(item);
    if (!problem.isEmpty()) {
        if (error)
            *error = problem;
        return false;
    }
    QSqlDatabase db = connectedDatabase(error);
    if (!db.isValid())
        return false;

    ensurePriceColumn(db);
    QSqlQuery q(db);
    if (!q.prepare(QStringLiteral(
            "UPDATE SERVICE SET TITRE = ?, TYPE_SERVICE = ?, STATION_CODE = ?, "
            "STATION_NAME = ?, ASSIGNEE = ?, DATE_PREVUE = TO_DATE(?, 'YYYY-MM-DD'), "
            "START_TIME = ?, END_TIME = ?, DUREE_ESTIMEE = ?, DUREE_REELLE = ?, PRIORITE = ?, STATUT = ?, DESCRIPTION = ?, "
            "CHECKLIST_TEXT = ?, CHECKLIST_DONE = ?, ACTUAL_END_TIME = ?, STATION_ID = ?, "
            "PERSONNEL_ID = ?, PRIX = ? WHERE ID_SERVICE = ?"))) {
        setSqlError(error, q);
        return false;
    }
    bindCommonValues(q, item);
    q.addBindValue(item.id);
    ensureAffecterTable(db);
    const bool inTransaction = db.transaction();
    if (!q.exec()) {
        setSqlError(error, q);
        if (inTransaction)
            db.rollback();
        return false;
    }
    if (q.numRowsAffected() == 0) {
        if (error)
            *error = QStringLiteral("The service no longer exists in Oracle.");
        if (inTransaction)
            db.rollback();
        return false;
    }
    QString linkError;
    if (!saveAssignees(db, item, &linkError)) {
        if (inTransaction)
            db.rollback();
        if (error)
            *error = affecterHint(linkError);
        return false;
    }
    if (inTransaction && !db.commit()) {
        if (error)
            *error = db.lastError().text();
        db.rollback();
        return false;
    }
    if (error)
        error->clear();
    return true;
}

bool ServiceModel::remove(const QString &id, QString *error) const
{
    QSqlDatabase db = connectedDatabase(error);
    if (!db.isValid())
        return false;

    const bool inTransaction = db.transaction();
    QSqlQuery tableCheck(db);
    const bool hasAffecter = tableCheck.exec(QStringLiteral(
        "SELECT COUNT(*) FROM USER_TABLES WHERE TABLE_NAME='AFFECTER'"))
        && tableCheck.next() && tableCheck.value(0).toInt() > 0;
    if (hasAffecter) {
        QSqlQuery links(db);
        if (!links.prepare(QStringLiteral("DELETE FROM AFFECTER WHERE ID_SERVICE = ?"))) {
            setSqlError(error, links);
            if (inTransaction) db.rollback();
            return false;
        }
        links.addBindValue(id);
        if (!links.exec()) {
            setSqlError(error, links);
            if (inTransaction) db.rollback();
            return false;
        }
    }
    QSqlQuery q(db);
    if (!q.prepare(QStringLiteral("DELETE FROM SERVICE WHERE ID_SERVICE = ?"))) {
        setSqlError(error, q);
        if (inTransaction) db.rollback();
        return false;
    }
    q.addBindValue(id);
    if (!q.exec()) {
        setSqlError(error, q);
        if (inTransaction) db.rollback();
        return false;
    }
    if (q.numRowsAffected() == 0) {
        if (error)
            *error = QStringLiteral("The service no longer exists in Oracle.");
        if (inTransaction) db.rollback();
        return false;
    }
    if (inTransaction && !db.commit()) {
        if (error) *error = db.lastError().text();
        db.rollback();
        return false;
    }
    if (error)
        error->clear();
    return true;
}
