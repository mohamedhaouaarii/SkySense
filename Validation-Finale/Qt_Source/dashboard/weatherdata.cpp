#include "weatherdata.h"
#include "stationlink.h"

#include "connection.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace {
QSqlDatabase openDatabase(QString *error)
{
    const auto db = Connection::createInstance().database();
    if (!db.isValid() || !db.isOpen()) {
        if (error) *error = QStringLiteral("Connect to the SkySense Oracle database first.");
        return {};
    }
    return db;
}

void queryError(QString *error, const QSqlQuery &query)
{
    if (error) *error = query.lastError().text();
}

QVariant nullableNumber(bool valid, double value)
{
    return valid ? QVariant(value) : QVariant(QMetaType::fromType<double>());
}
}

bool WeatherData::syncSensorStatus(QString *error)
{
    auto db = openDatabase(error);
    if (!db.isValid()) return false;
    // The last committed sample is shared across clients. Never change maintenance
    // records or devices outside the three tagged inputs at Station Ariana.
    QSqlQuery query(db);
    const QString sql=QStringLiteral(R"SQL(
MERGE INTO EQUIPEMENT target
USING (
 SELECT e.IDENTIFIANT_EQUIPEMENT AS device_id,
   CASE WHEN %1=1 OR r.DATE_RELEVE < LOCALTIMESTAMP - INTERVAL '6' SECOND THEN 'Offline'
        WHEN e.NUMERO_SERIE='AR-DHT11' AND (r.TEMPERATURE_C IS NULL OR r.HUMIDITE_PCT IS NULL) THEN 'Offline'
        WHEN e.NUMERO_SERIE='AR-MH-RD' AND NVL(r.PLUIE,'NA') NOT IN ('OUI','NON') THEN 'Offline'
        WHEN e.NUMERO_SERIE='AR-RPM' AND r.VITESSE_RPM IS NULL THEN 'Offline'
        ELSE 'Online' END AS new_state
 FROM EQUIPEMENT e JOIN (
   SELECT * FROM (
     SELECT ID_STATION,DATE_RELEVE,TEMPERATURE_C,HUMIDITE_PCT,PLUIE,VITESSE_RPM
     FROM RELEVE_METEO WHERE ID_STATION=(SELECT ID_STATION FROM STATION WHERE UPPER(TRIM(NOM_STATION))='STATION ARIANA')
     ORDER BY DATE_RELEVE DESC, ID_RELEVE DESC
   ) WHERE ROWNUM=1
 ) r ON r.ID_STATION=e.ID_STATION
 WHERE e.NUMERO_SERIE IN ('AR-DHT11','AR-MH-RD','AR-RPM')
) src ON (target.IDENTIFIANT_EQUIPEMENT=src.device_id)
WHEN MATCHED THEN UPDATE SET target.STATUT=src.new_state,target.DATE_DERNIERE_MAJ=LOCALTIMESTAMP
WHERE target.STATUT IN ('Online','Offline') AND target.STATUT<>src.new_state
)SQL").arg(StationLink::recentlyUnplugged()?1:0);
    if (!query.exec(sql)) {
        queryError(error,query);
        return false;
    }
    return true;
}

bool WeatherData::stations(QVector<WeatherStation> *records, QString *error) const
{
    if (!records) {
        if (error) *error = QStringLiteral("The station list destination is invalid.");
        return false;
    }
    records->clear();
    auto db = openDatabase(error);
    if (!db.isValid()) return false;

    QSqlQuery query(db);
    if (!query.exec(QStringLiteral("SELECT ID_STATION, NOM_STATION FROM STATION ORDER BY NOM_STATION"))) {
        queryError(error, query);
        return false;
    }
    while (query.next()) records->append({query.value(0).toString(), query.value(1).toString()});
    if (error) error->clear();
    return true;
}

bool WeatherData::insertReading(const QString &stationId, const WeatherReading &reading,
                                QString *error) const
{
    auto db = openDatabase(error);
    if (!db.isValid()) return false;
    if (stationId.trimmed().isEmpty()) {
        if (error) *error = QStringLiteral("Select a station before connecting.");
        return false;
    }
    if (!db.transaction()) {
        if (error) *error = db.lastError().text();
        return false;
    }

    QSqlQuery insert(db);
    if (!insert.prepare(QStringLiteral(
            "INSERT INTO RELEVE_METEO (ID_STATION, DATE_RELEVE, TEMPERATURE_C, HUMIDITE_PCT, PLUIE, VITESSE_RPM) "
            "VALUES (:station, SYSTIMESTAMP, :temperature, :humidity, :rain, :speed)"))) {
        queryError(error, insert);
        db.rollback();
        return false;
    }
    insert.bindValue(QStringLiteral(":station"), stationId.trimmed());
    insert.bindValue(QStringLiteral(":temperature"), nullableNumber(reading.hasTemperature, reading.temperatureC));
    insert.bindValue(QStringLiteral(":humidity"), nullableNumber(reading.hasHumidity, reading.humidityPct));
    insert.bindValue(QStringLiteral(":rain"), reading.rain);
    if (reading.speedRpm >= 0) insert.bindValue(QStringLiteral(":speed"), reading.speedRpm);
    else insert.bindValue(QStringLiteral(":speed"), QVariant(QMetaType::fromType<double>()));
    if (!insert.exec()) {
        queryError(error, insert);
        db.rollback();
        return false;
    }

    QSqlQuery stationUpdate(db);
    if (!stationUpdate.prepare(QStringLiteral(
            "UPDATE STATION SET DATE_MISE_A_JOUR=SYSTIMESTAMP WHERE ID_STATION=:station"))) {
        queryError(error, stationUpdate);
        db.rollback();
        return false;
    }
    stationUpdate.bindValue(QStringLiteral(":station"), stationId.trimmed());
    if (!stationUpdate.exec() || stationUpdate.numRowsAffected() != 1) {
        queryError(error, stationUpdate);
        db.rollback();
        return false;
    }
    if (!db.commit()) {
        if (error) *error = db.lastError().text();
        db.rollback();
        return false;
    }
    if (error) error->clear();
    return true;
}

bool WeatherData::recentReadings(const QString &stationId, QVector<WeatherReading> *records,
                                 QString *error) const
{
    if (!records) {
        if (error) *error = QStringLiteral("The readings destination is invalid.");
        return false;
    }
    records->clear();
    const auto db = openDatabase(error);
    if (!db.isValid()) return false;

    QSqlQuery query(db);
    if (!query.prepare(QStringLiteral(
            "SELECT TO_CHAR(DATE_RELEVE,'YYYY-MM-DD HH24:MI:SS'), TEMPERATURE_C, HUMIDITE_PCT, PLUIE, VITESSE_RPM, "
            "CASE WHEN DATE_RELEVE >= LOCALTIMESTAMP - INTERVAL '6' SECOND THEN 1 ELSE 0 END "
            "FROM (SELECT ID_RELEVE, DATE_RELEVE, TEMPERATURE_C, HUMIDITE_PCT, PLUIE, VITESSE_RPM "
            "FROM RELEVE_METEO WHERE ID_STATION=:station ORDER BY DATE_RELEVE DESC, ID_RELEVE DESC) WHERE ROWNUM<=20 "
            "ORDER BY DATE_RELEVE DESC, ID_RELEVE DESC"))) {
        queryError(error, query);
        return false;
    }
    query.bindValue(QStringLiteral(":station"), stationId.trimmed());
    if (!query.exec()) {
        queryError(error, query);
        return false;
    }
    while (query.next()) {
        WeatherReading record;
        record.fresh = query.value(5).toInt()==1;
        record.measuredAt = QDateTime::fromString(query.value(0).toString(), QStringLiteral("yyyy-MM-dd HH:mm:ss"));
        record.hasTemperature = !query.value(1).isNull();
        if (record.hasTemperature) record.temperatureC = query.value(1).toDouble();
        record.hasHumidity = !query.value(2).isNull();
        if (record.hasHumidity) record.humidityPct = query.value(2).toDouble();
        record.rain = query.value(3).toString();
        record.speedRpm = query.value(4).isNull() ? -1.0 : query.value(4).toDouble();
        records->append(record);
    }
    if (error) error->clear();
    return true;
}
