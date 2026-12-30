#include "equipement.h"
#include "connection.h"

#include <QByteArray>
#include <QDateTime>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlQueryModel>
#include <QSqlRecord>
#include <QVariant>
#include <algorithm>
#include <memory>

namespace
{
QVariant nullableString(const QString &value)
{
    return value.trimmed().isEmpty() ? QVariant(QMetaType::fromType<QString>()) : QVariant(value.trimmed());
}

QVariant nullablePhoto(const QString &photoBase64)
{
    return photoBase64.isEmpty() ? QVariant(QMetaType::fromType<QByteArray>())
                                 : QVariant(QByteArray::fromBase64(photoBase64.toLatin1()));
}

QVariant updateDate(const QString &value)
{
    const QDateTime date = QDateTime::fromString(value, Qt::ISODate);
    return date.isValid() ? QVariant(date) : QVariant(QMetaType::fromType<QDateTime>());
}

QSqlDatabase database(QString *error)
{
    Connection &connection = Connection::createInstance();
    if (!connection.isConnected())
    {
        if (error)
            *error = QStringLiteral("Oracle is not connected. Reopen the application and connect with the "
                                    "SKYSENSE ODBC data source.");
        return {};
    }
    return connection.database();
}

void setQueryError(QString *error, const QSqlQuery &query)
{
    if (!error)
        return;

    const QString databaseError = query.lastError().text();
    const QString normalizedError = databaseError.toUpper();

    // Oracle returns technical constraint names.  The UI must give the
    // operator a useful action instead of displaying ORA-xxxxx only.
    if (normalizedError.contains(QStringLiteral("ORA-00001")))
    {
        if (normalizedError.contains(QStringLiteral("NUMERO_SERIE")) ||
            normalizedError.contains(QStringLiteral("EQUIPEMENT_UK1")))
        {
            *error = QStringLiteral("This serial number already exists. Enter a unique serial number.");
        }
        else if (normalizedError.contains(QStringLiteral("IDENTIFIANT_EQUIPEMENT")) ||
                 normalizedError.contains(QStringLiteral("PK_EQUIPEMENT")))
        {
            *error = QStringLiteral("The generated equipment identifier already exists. Refresh the inventory and retry.");
        }
        else
        {
            *error = QStringLiteral("A unique equipment value already exists. Check the serial number and retry.");
        }
        return;
    }

    if (normalizedError.contains(QStringLiteral("ORA-02291")))
    {
        *error = QStringLiteral("The selected staff member no longer exists. Refresh the staff list and retry.");
        return;
    }

    if (normalizedError.contains(QStringLiteral("ORA-02292")))
    {
        *error = QStringLiteral("This equipment cannot be deleted because another record still refers to it.");
        return;
    }

    if (normalizedError.contains(QStringLiteral("ORA-02290")) &&
        normalizedError.contains(QStringLiteral("CK_EQUIPEMENT_DISPONIBILITE")))
    {
        *error = QStringLiteral("Oracle rejected the equipment availability value. No changes were saved. "
                                "Use the updated SkySense build; if this message appears again, the live Oracle "
                                "availability constraint needs a read-only check.");
        return;
    }

    *error = databaseError;
}

void bindRecord(QSqlQuery &query, const EquipmentRecord &record)
{
    query.bindValue(QStringLiteral(":serial"), record.serialNumber.trimmed());
    query.bindValue(QStringLiteral(":identifier"), record.id.trimmed());
    query.bindValue(QStringLiteral(":type"), record.storedType().trimmed());
    query.bindValue(QStringLiteral(":model"), record.model.trimmed());
    query.bindValue(QStringLiteral(":unit"), record.unit.trimmed());
    query.bindValue(QStringLiteral(":location"), nullableString(record.location));
    query.bindValue(QStringLiteral(":status"), record.status.trimmed());
    const QString availability = record.availability.trimmed();
    // Bind the Unicode label exactly as shown in the form so it matches the
    // existing Oracle CHECK constraint (Affecté, En réserve, Indisponible).
    query.bindValue(QStringLiteral(":availability"), availability);
    query.bindValue(QStringLiteral(":updated"), updateDate(record.updated));
    query.bindValue(QStringLiteral(":photo"), nullablePhoto(record.photoBase64));
    query.bindValue(QStringLiteral(":personnel"), record.personnelId > 0 ? QVariant(record.personnelId)
                                                                       : QVariant(QMetaType::fromType<int>()));
    query.bindValue(QStringLiteral(":station_id"), nullableString(record.stationId));
}

QString insertSql()
{
    return QStringLiteral(
        "INSERT INTO EQUIPEMENT (IDENTIFIANT_EQUIPEMENT, NUMERO_SERIE, TYPE_EQUIPEMENT, MODELE, UNITE, "
        "EMPLACEMENT, STATUT, DISPONIBILITE, DATE_DERNIERE_MAJ, PHOTO, ID_PERSONNEL, ID_STATION) "
        "VALUES (:identifier, :serial, :type, :model, :unit, :location, :status, :availability, :updated, :photo, "
        ":personnel, :station_id)");
}
} // namespace

bool Equipement::charger(QVector<EquipmentRecord> *records, QString *error) const
{
    if (!records)
    {
        if (error)
            *error = QStringLiteral("The equipment list destination is invalid.");
        return false;
    }
    const QSqlDatabase db = database(error);
    if (!db.isValid() || !db.isOpen())
        return false;

    std::unique_ptr<QSqlQueryModel> model(afficher(error));
    if (!model)
        return false;
    while (model->canFetchMore())
        model->fetchMore();
    QVector<EquipmentRecord> loaded;
    for (int rowIndex = 0; rowIndex < model->rowCount(); ++rowIndex)
    {
        const QSqlRecord query = model->record(rowIndex);
        EquipmentRecord record;
        record.id = query.value(0).toString();
        record.readType(query.value(1).toString());
        record.station = query.value(2).toString();
        record.location = query.value(3).toString();
        record.unit = query.value(4).toString();
        const QDateTime date = query.value(5).toDateTime();
        record.updated = date.isValid() ? date.toString(Qt::ISODate) : QString();
        record.status = query.value(6).toString();
        record.availability = query.value(7).toString();
        if (record.availability.contains(QChar(0x00c3))) {
            const QString decoded = QString::fromUtf8(record.availability.toLatin1());
            if (!decoded.contains(QChar::ReplacementCharacter)) record.availability = decoded;
        }
        if (record.availability.trimmed().isEmpty())
            record.availability = QStringLiteral("Affecté");
        record.model = query.value(8).toString();
        record.serialNumber = query.value(9).toString();
        const QByteArray photo = query.value(10).toByteArray();
        record.photoBase64 = photo.isEmpty() ? QString() : QString::fromLatin1(photo.toBase64());
        record.personnelId = query.value(11).isNull() ? 0 : query.value(11).toInt();
        record.stationId = query.value(12).toString();
        record.stationName = query.value(13).toString();
        loaded.append(record);
    }
    *records = loaded;
    if (error)
        error->clear();
    return true;
}

namespace
{
bool requireFollower(const EquipmentRecord &record, QString *error)
{
    if (record.personnelId > 0)
        return true;
    if (error)
        *error = QStringLiteral("Select the staff member who follows this equipment (SUIVRE is mandatory, 1,1).");
    return false;
}
} // namespace

bool Equipement::ajouter(QString *error) const
{
    const EquipmentRecord &record = getDonnees();
    if (!requireFollower(record, error))
        return false;
    const QString validation = validateEquipment({record});
    if (!validation.isEmpty())
    {
        if (error)
            *error = validation;
        return false;
    }
    const QSqlDatabase db = database(error);
    if (!db.isValid() || !db.isOpen())
        return false;
    QSqlQuery query(db);
    if (!query.prepare(insertSql()))
    {
        setQueryError(error, query);
        return false;
    }
    bindRecord(query, record);
    if (!query.exec())
    {
        setQueryError(error, query);
        return false;
    }
    if (error)
        error->clear();
    return true;
}

bool Equipement::modifier(const QString &originalId, QString *error) const
{
    const EquipmentRecord &record = getDonnees();
    if (!requireFollower(record, error))
        return false;
    const QString validation = validateEquipment({record});
    if (!validation.isEmpty())
    {
        if (error)
            *error = validation;
        return false;
    }
    const QSqlDatabase db = database(error);
    if (!db.isValid() || !db.isOpen())
        return false;
    QSqlQuery query(db);
    if (!query.prepare(
            QStringLiteral("UPDATE EQUIPEMENT SET NUMERO_SERIE=:serial, TYPE_EQUIPEMENT=:type, MODELE=:model, "
                           "UNITE=:unit, EMPLACEMENT=:location, STATUT=:status, DISPONIBILITE=:availability, DATE_DERNIERE_MAJ=:updated, "
                           "PHOTO=:photo, ID_PERSONNEL=:personnel, ID_STATION=:station_id WHERE IDENTIFIANT_EQUIPEMENT=:identifier")))
    {
        setQueryError(error, query);
        return false;
    }
    if (record.id.trimmed().compare(originalId.trimmed(), Qt::CaseInsensitive) != 0)
    {
        if (error)
            *error = QStringLiteral("The equipment identifier is the primary key and cannot be changed.");
        return false;
    }
    bindRecord(query, record);
    if (!query.exec())
    {
        setQueryError(error, query);
        return false;
    }
    if (query.numRowsAffected() == 0)
    {
        if (error)
            *error = QStringLiteral("The equipment was not found in Oracle; refresh the list and try again.");
        return false;
    }
    if (error)
        error->clear();
    return true;
}

bool Equipement::supprimer(const QString &identifier, QString *error) const
{
    const QSqlDatabase db = database(error);
    if (!db.isValid() || !db.isOpen())
        return false;
    QSqlQuery query(db);
    if (!query.prepare(QStringLiteral("DELETE FROM EQUIPEMENT WHERE IDENTIFIANT_EQUIPEMENT=:identifier")))
    {
        setQueryError(error, query);
        return false;
    }
    query.bindValue(QStringLiteral(":identifier"), identifier.trimmed());
    if (!query.exec())
    {
        setQueryError(error, query);
        return false;
    }
    if (query.numRowsAffected() == 0)
    {
        if (error)
            *error = QStringLiteral("The equipment was not found in Oracle; refresh the list and try again.");
        return false;
    }
    if (error)
        error->clear();
    return true;
}

bool Equipement::personnel(QVector<EquipmentPersonChoice> *people, QString *error) const
{
    if (!people)
    {
        if (error)
            *error = QStringLiteral("The staff list destination is invalid.");
        return false;
    }
    const QSqlDatabase db = database(error);
    if (!db.isValid() || !db.isOpen())
        return false;
    QSqlQuery query(db);
    if (!query.exec(QStringLiteral("SELECT ID_PERSONNEL, PRENOM, NOM FROM PERSONNEL "
        "WHERE UPPER(TRIM(STATUT)) IN ('ACTIVE','ACTIF','ACTIF(VE)') "
        "AND (UPPER(TRIM(ROLE)) IN ('EQUIPEMENT','MAINTENANCE') OR "
        "REGEXP_LIKE(FONCTION,'technici|technica|maintenance|equipement|equipment|instrumentation|équipement','i')) "
        "ORDER BY UPPER(PRENOM), UPPER(NOM)")))
    {
        setQueryError(error, query);
        return false;
    }
    QVector<EquipmentPersonChoice> loaded;
    while (query.next())
        loaded.append({query.value(0).toInt(),
                       (query.value(1).toString() + QLatin1Char(' ') + query.value(2).toString()).trimmed()});
    *people = loaded;
    if (error)
        error->clear();
    return true;
}

bool Equipement::stations(QVector<EquipmentStationChoice> *stations, QString *error) const
{
    if (!stations)
    {
        if (error)
            *error = QStringLiteral("The station list destination is invalid.");
        return false;
    }
    const QSqlDatabase db = database(error);
    if (!db.isValid() || !db.isOpen())
        return false;
    QSqlQuery query(db);
    if (!query.exec(QStringLiteral("SELECT ID_STATION, NOM_STATION FROM STATION ORDER BY UPPER(NOM_STATION)")))
    {
        setQueryError(error, query);
        return false;
    }
    QVector<EquipmentStationChoice> loaded;
    while (query.next())
        loaded.append({query.value(0).toString(), query.value(1).toString()});
    *stations = loaded;
    if (error)
        error->clear();
    return true;
}

QSqlQueryModel *Equipement::afficher(QString *error) const
{
    auto *model = new QSqlQueryModel();
    if (!Connection::createInstance().isConnected())
    {
        if (error)
            *error = QStringLiteral("Oracle is not connected.");
        delete model;
        return nullptr;
    }
    // SUIVRE : responsable par #ID_PERSONNEL. The deployment station is read through #ID_STATION.
    model->setQuery(QStringLiteral("SELECT E.IDENTIFIANT_EQUIPEMENT, E.TYPE_EQUIPEMENT, "
                                   "TRIM(P.PRENOM || ' ' || P.NOM), E.EMPLACEMENT, E.UNITE, E.DATE_DERNIERE_MAJ, "
                                    "E.STATUT, E.DISPONIBILITE, E.MODELE, E.NUMERO_SERIE, E.PHOTO, E.ID_PERSONNEL, E.ID_STATION, S.NOM_STATION FROM EQUIPEMENT E "
                                   "LEFT JOIN PERSONNEL P ON P.ID_PERSONNEL=E.ID_PERSONNEL "
                                   "LEFT JOIN STATION S ON S.ID_STATION=E.ID_STATION "
                                   "ORDER BY E.IDENTIFIANT_EQUIPEMENT"),
                    Connection::createInstance().database());
    if (model->lastError().isValid())
    {
        if (error)
            *error = model->lastError().text();
        delete model;
        return nullptr;
    }
    model->setHeaderData(0, Qt::Horizontal, QStringLiteral("Identifiant"));
    model->setHeaderData(1, Qt::Horizontal, QStringLiteral("Type"));
    model->setHeaderData(2, Qt::Horizontal, QStringLiteral("Responsable (suivre)"));
    model->setHeaderData(3, Qt::Horizontal, QStringLiteral("Emplacement"));
    model->setHeaderData(4, Qt::Horizontal, QStringLiteral("Unite"));
    model->setHeaderData(5, Qt::Horizontal, QStringLiteral("Derniere mise a jour"));
    model->setHeaderData(6, Qt::Horizontal, QStringLiteral("Statut"));
    model->setHeaderData(7, Qt::Horizontal, QStringLiteral("Disponibilite"));
    model->setHeaderData(8, Qt::Horizontal, QStringLiteral("Modele"));
    model->setHeaderData(9, Qt::Horizontal, QStringLiteral("Numero de serie"));
    model->setHeaderData(10, Qt::Horizontal, QStringLiteral("Photo"));
    model->setHeaderData(11, Qt::Horizontal, QStringLiteral("ID personnel"));
    if (error)
        error->clear();
    return model;
}

namespace
{
bool sameEquipmentRecord(const EquipmentRecord &a, const EquipmentRecord &b)
{
    return a.id == b.id && a.storedType() == b.storedType() && a.station == b.station && a.unit == b.unit &&
           a.updated == b.updated && a.status == b.status && a.model == b.model &&
           a.serialNumber == b.serialNumber && a.photoBase64 == b.photoBase64 && a.location == b.location &&
            a.personnelId == b.personnelId && a.availability == b.availability &&
            a.stationId == b.stationId && a.stationName == b.stationName;
}
} // namespace

bool Equipement::enregistrerListe(const QVector<EquipmentRecord> &previous,
                                  const QVector<EquipmentRecord> &records, QString *error) const
{
    QSqlDatabase db = Connection::createInstance().database();
    if (!db.transaction())
    {
        if (error)
            *error = db.lastError().text();
        return false;
    }
    Equipement model;
    auto fail = [&](const QString &message)
    {
        db.rollback();
        if (error)
            *error = message;
        return false;
    };
    // Serialize writes from this application and reject a stale generated identifier.
    QSqlQuery lock(db);
    if (!lock.exec(QStringLiteral("LOCK TABLE EQUIPEMENT IN EXCLUSIVE MODE")))
        return fail(lock.lastError().text());
    for (const EquipmentRecord &candidate : records) {
        const bool existed = std::any_of(previous.cbegin(), previous.cend(), [&](const EquipmentRecord &old) {
            return old.id.compare(candidate.id, Qt::CaseInsensitive) == 0;
        });
        if (!existed) {
            QSqlQuery check(db);
            if (!check.prepare(QStringLiteral("SELECT COUNT(*) FROM EQUIPEMENT WHERE UPPER(IDENTIFIANT_EQUIPEMENT)=UPPER(:id)")))
                return fail(check.lastError().text());
            check.bindValue(QStringLiteral(":id"), candidate.id);
            if (!check.exec() || !check.next()) return fail(check.lastError().text());
            if (check.value(0).toInt() != 0) return fail(QStringLiteral("Generated equipment ID already exists. Refresh the list and retry."));
        }
    }
    for (const EquipmentRecord &oldRecord : previous)
    {
        const bool stillExists =
            std::any_of(records.cbegin(), records.cend(), [&](const EquipmentRecord &record)
                        { return record.id.compare(oldRecord.id, Qt::CaseInsensitive) == 0; });
        if (!stillExists)
        {
            QString dbError;
            if (!model.supprimer(oldRecord.id, &dbError))
                return fail(dbError);
        }
    }
    for (const EquipmentRecord &record : records)
    {
        const auto old =
            std::find_if(previous.cbegin(), previous.cend(), [&](const EquipmentRecord &candidate)
                         { return candidate.id.compare(record.id, Qt::CaseInsensitive) == 0; });
        QString dbError;
        if (old == previous.cend())
        {
            if (!Equipement(record).ajouter(&dbError))
                return fail(dbError);
        }
        else if (!sameEquipmentRecord(*old, record))
        {
            if (!Equipement(record).modifier(old->id, &dbError))
                return fail(dbError);
        }
    }
    if (!db.commit())
        return fail(db.lastError().text());
    if (error)
        error->clear();
    return true;
}

Equipement::Equipement(const EquipmentRecord &valeur)
{
    this->id = valeur.id;
    this->type = valeur.type;
    this->intendedUse = valeur.intendedUse;
    this->station = valeur.station;
    this->unit = valeur.unit;
    this->updated = valeur.updated;
    this->status = valeur.status;
    this->model = valeur.model;
    this->serialNumber = valeur.serialNumber;
    this->photoBase64 = valeur.photoBase64;
    this->location = valeur.location;
    this->personnelId = valeur.personnelId;
    this->availability = valeur.availability;
    this->stationId = valeur.stationId;
    this->stationName = valeur.stationName;
}

EquipmentRecord Equipement::getDonnees() const
{
    EquipmentRecord valeur;
    valeur.id = this->id;
    valeur.type = this->type;
    valeur.intendedUse = this->intendedUse;
    valeur.station = this->station;
    valeur.unit = this->unit;
    valeur.updated = this->updated;
    valeur.status = this->status;
    valeur.model = this->model;
    valeur.serialNumber = this->serialNumber;
    valeur.photoBase64 = this->photoBase64;
    valeur.location = this->location;
    valeur.personnelId = this->personnelId;
    valeur.availability = this->availability;
    valeur.stationId = this->stationId;
    valeur.stationName = this->stationName;
    return valeur;
}

void Equipement::setDonnees(const EquipmentRecord &valeur)
{
    this->id = valeur.id;
    this->type = valeur.type;
    this->intendedUse = valeur.intendedUse;
    this->station = valeur.station;
    this->unit = valeur.unit;
    this->updated = valeur.updated;
    this->status = valeur.status;
    this->model = valeur.model;
    this->serialNumber = valeur.serialNumber;
    this->photoBase64 = valeur.photoBase64;
    this->location = valeur.location;
    this->personnelId = valeur.personnelId;
    this->availability = valeur.availability;
    this->stationId = valeur.stationId;
    this->stationName = valeur.stationName;
}

// Lecture seule pour le tableau de bord (meme principe que afficher()).
QSqlQueryModel *Equipement::statistiques(QString *error) const
{
    auto *model = new QSqlQueryModel();
    if (!Connection::createInstance().isConnected())
    {
        if (error)
            *error = QStringLiteral("Oracle is not connected.");
        delete model;
        return nullptr;
    }
    model->setQuery(QStringLiteral("SELECT E.STATUT, (SELECT COUNT(*) FROM GERER G WHERE G.ID_PERSONNEL=E.ID_PERSONNEL), "
                                   "E.IDENTIFIANT_EQUIPEMENT, E.TYPE_EQUIPEMENT, TRIM(P.PRENOM || ' ' || P.NOM), "
                                   "E.DATE_DERNIERE_MAJ, E.MODELE, E.DISPONIBILITE, E.ID_STATION FROM EQUIPEMENT E LEFT JOIN PERSONNEL P ON P.ID_PERSONNEL=E.ID_PERSONNEL"), Connection::createInstance().database());
    if (model->lastError().isValid())
    {
        if (error)
            *error = model->lastError().text();
        delete model;
        return nullptr;
    }
    while (model->canFetchMore())
        model->fetchMore();
    if (error)
        error->clear();
    return model;
}
