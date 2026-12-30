#include "equipmentdata.h"
#include "equipement.h"
#include "connection.h"
#include <QDateTime>
#include <QCoreApplication>
#include <QRegularExpression>
#include <QCollator>
#include <QSet>
#include <algorithm>

static QString normalized(QString value)
{
    value = value.normalized(QString::NormalizationForm_D).toCaseFolded();
    value.remove(QRegularExpression(QStringLiteral("\\p{M}+")));
    return value.simplified();
}

QString validateEquipment(const QVector<EquipmentRecord> &records)
{
    QSet<QString> ids, serials;
    const QStringList statuses{"Online","Offline","Maintenance","Stored","Retired"};
    const QStringList availabilityStates{"Affecté","En réserve","Indisponible"};
    for (const auto &r : records) {
        const QString id = r.id.trimmed().toUpper();
        const QString serial = r.serialNumber.trimmed().toCaseFolded();
        if (!QRegularExpression("^[A-Z0-9][A-Z0-9_-]{1,29}$").match(id).hasMatch())
            return "Enter a valid equipment identifier (2–30 letters, digits, - or _), for example EQP-010.";
        if (ids.contains(id))
            return "This equipment identifier already exists. Each identifier must be unique.";
        if (r.model.trimmed().isEmpty() || r.model.size() > 100)
            return "Enter a model (1–100 characters).";
        if (serial.isEmpty() || r.serialNumber.size() > 80 ||
            !QRegularExpression("^[A-Za-z0-9][A-Za-z0-9._/-]{0,79}$").match(r.serialNumber.trimmed()).hasMatch())
            return "Enter a valid serial number (1–80 letters, digits, dots, hyphens, underscores or /).";
        if (serials.contains(serial)) return "This serial number already belongs to another equipment item.";
        if (r.type.trimmed().isEmpty() || r.storedType().size()>50 || !statuses.contains(r.status) ||
            !availabilityStates.contains(r.availability) || r.station.size() > 100 ||
            r.stationId.size() > 30 || r.stationName.size() > 100 ||
            r.location.size() > 150 || r.unit.size() > 20)
            return "Select valid equipment values and keep the staff, station, location and unit within their limits.";
        if (!QDateTime::fromString(r.updated, Qt::ISODate).isValid() ||
            QDateTime::fromString(r.updated, Qt::ISODate) > QDateTime::currentDateTime().addSecs(60))
            return "The equipment update date is invalid.";
        ids.insert(id); serials.insert(serial);
    }
    return {};
}

EquipmentAssessment assessEquipment(const EquipmentRecord &record, const QDateTime &now)
{
    EquipmentAssessment result;
    const QDateTime updated = QDateTime::fromString(record.updated, Qt::ISODate);
    if (!updated.isValid() || updated > now.addSecs(60)) {
        result.freshness = QStringLiteral("Update date missing or invalid");
        result.recommendation = QStringLiteral("Correct the last update date before relying on this equipment record.");
        return result;
    }

    result.daysSinceUpdate = qMax(0, updated.date().daysTo(now.date()));
    result.needsReview = result.daysSinceUpdate >= EquipmentUpdateReviewDays ||
                         record.status != QStringLiteral("Online") || record.availability == QStringLiteral("Indisponible");
    result.freshness = result.daysSinceUpdate == 0
        ? QStringLiteral("Updated today")
        : QStringLiteral("Last updated %1 day%2 ago")
              .arg(result.daysSinceUpdate)
              .arg(result.daysSinceUpdate == 1 ? QString() : QStringLiteral("s"));
    if (result.daysSinceUpdate >= EquipmentUpdateReviewDays)
        result.freshness += QStringLiteral(" · older than %1 days").arg(EquipmentUpdateReviewDays);

    if(!record.tracked()){
        result.needsReview=record.reserve() && !record.readySpare();
        result.recommendation=record.retired()?"Retired from service. Kept for traceability.":
            record.readySpare()?"Stored centrally. Check condition before installation.":"Verify stock condition and assignment.";
    }
    else if (record.status == QStringLiteral("Offline"))
        result.recommendation = QStringLiteral("Check power, reception and communication, then update the equipment status.");
    else if (record.status == QStringLiteral("Maintenance"))
        result.recommendation = QStringLiteral("Follow the maintenance intervention and update the record after the work.");
    else if (record.availability == QStringLiteral("Indisponible"))
        result.recommendation = QStringLiteral("Check why the device is unavailable before returning it to service.");
    else if (result.daysSinceUpdate >= EquipmentUpdateReviewDays)
        result.recommendation = QStringLiteral("Verify the current status and location at the next site visit.");
    else
        result.recommendation = QStringLiteral("No immediate action is indicated; review the equipment at the next scheduled check.");
    return result;
}

bool eligibleForReplacement(const EquipmentRecord &selected)
{
    if (!selected.tracked() || selected.stationId.trimmed().isEmpty())
        return false;
    if (selected.availability == QStringLiteral("Indisponible"))
        return true;
    return selected.availability == QStringLiteral("Affecté") &&
           (selected.status == QStringLiteral("Offline") || selected.status == QStringLiteral("Maintenance"));
}

namespace {
bool sameReplacementSpecification(const EquipmentRecord &candidate, const EquipmentRecord &selected)
{
    return candidate.id.compare(selected.id, Qt::CaseInsensitive) != 0 &&
           candidate.type.compare(selected.type, Qt::CaseInsensitive) == 0 &&
           candidate.intendedUse.compare(selected.intendedUse, Qt::CaseInsensitive) == 0 &&
           candidate.model.compare(selected.model, Qt::CaseInsensitive) == 0 &&
           candidate.unit.compare(selected.unit, Qt::CaseInsensitive) == 0 &&
           candidate.serialNumber.compare(selected.serialNumber, Qt::CaseInsensitive) != 0;
}
}

QVector<EquipmentRecord> compatibleStationReplacements(
    const QVector<EquipmentRecord> &records, const EquipmentRecord &selected)
{
    QVector<EquipmentRecord> result;
    if (!eligibleForReplacement(selected))
        return result;

    for (const EquipmentRecord &candidate : records) {
        if (candidate.stationId.trimmed().isEmpty() ||
            candidate.stationId.compare(selected.stationId, Qt::CaseInsensitive) != 0 ||
            candidate.availability.compare(QStringLiteral("Affecté"), Qt::CaseInsensitive) != 0 ||
            candidate.status.compare(QStringLiteral("Online"), Qt::CaseInsensitive) != 0 ||
            !sameReplacementSpecification(candidate, selected))
            continue;
        result.append(candidate);
    }
    return result;
}

QVector<EquipmentRecord> compatibleReserveReplacements(
    const QVector<EquipmentRecord> &records, const EquipmentRecord &selected)
{
    QVector<EquipmentRecord> result;
    if (!eligibleForReplacement(selected))
        return result;

    for (const EquipmentRecord &candidate : records) {
        if (!candidate.readySpare() ||
            !sameReplacementSpecification(candidate, selected))
            continue;
        result.append(candidate);
    }
    return result;
}

QVector<EquipmentRecord> filterEquipment(const QVector<EquipmentRecord> &records,
    const QString &query, const QString &type, const QString &station, const QString &status,
    int column, bool ascending)
{
    QVector<EquipmentRecord> result;
    const QStringList words = normalized(query).split(' ', Qt::SkipEmptyParts);
    for (const auto &r : records) {
        const bool reserveFilter = station == QStringLiteral("__RESERVE__");
        if ((!type.isEmpty() && r.type != type) ||
            (!station.isEmpty() && (reserveFilter ? r.availability != QStringLiteral("En réserve") : r.stationName != station)) ||
            (!status.isEmpty() && r.displayStatus() != status)) continue;
        const QString haystack = normalized(r.serialNumber + " " + r.storedType() + " " + r.model + " " + r.stationName + " " + r.location + " " + r.unit + " " + r.displayStatus() + " " + availabilityLabel(r.effectiveAvailability()) + " " + r.station);
        if (std::all_of(words.begin(), words.end(), [&](const QString &word){ return haystack.contains(word); }))
            result.append(r);
    }
    auto key = [column](const EquipmentRecord &r) {
        switch(column) {
        case 1: return r.serialNumber;
        case 2: return r.type;
        case 3: return r.stationName;
        case 4: return r.unit;
        case 5: return r.updated;
        case 6: return r.effectiveAvailability();
        case 7: return r.displayStatus();
        default: return r.serialNumber;
        }
    };
    QCollator collator; collator.setNumericMode(true); collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::stable_sort(result.begin(), result.end(), [&](const EquipmentRecord &a, const EquipmentRecord &b) {
        int order = column == 5 ? (QDateTime::fromString(a.updated,Qt::ISODate) < QDateTime::fromString(b.updated,Qt::ISODate) ? -1 :
                                  QDateTime::fromString(a.updated,Qt::ISODate) > QDateTime::fromString(b.updated,Qt::ISODate) ? 1 : 0)
                                : collator.compare(key(a),key(b));
        if (!order) order = collator.compare(a.id,b.id);
        return ascending ? order < 0 : order > 0;
    });
    return result;
}

QString EquipmentStore::nextId() const { return QString("EQP-%1").arg(nextNumber, 3, 10, QChar('0')); }

namespace {

}

bool EquipmentStore::load(const QVector<EquipmentRecord> &initialRecords, QString *error)
{
    const bool preview = QCoreApplication::instance()->property("oraclePreview").toBool();
    if (!preview && !Connection::createInstance().isConnected()) {
        items.clear();
        nextNumber = 1;
        if (error) *error = QStringLiteral("Oracle connection unavailable. Reconnect before loading equipment.");
        return false;
    }
    if (Connection::createInstance().isConnected()) {
        Equipement model;
        if (!model.charger(&items, error)) {
            items.clear();
            nextNumber = 1;
            return false;
        }
    } else {
        items = initialRecords;
        if (items.isEmpty()) items = {
            {"EQP-001","Weather Station","Alex Martin","", "2026-10-18T21:45:00","Online","Vaisala WXT536","WS536-78421",{}, {}, 0, "Affecté","ALP-03","Alpine Ridge"},
            {"EQP-002","Anemometer","Sophie Chen","m/s","2026-10-18T22:07:00","Maintenance","WindMaster Pro","ANE-20489",{}, {}, 0, "Affecté","COA-01","Coastal Bay"},
            {"EQP-003","Rain Gauge","James Wilson","mm","2026-10-12T10:20:00","Offline","RG-200","RG-20470",{}, {}, 0, "Affecté","VAL-07","Green Valley"},
            {"EQP-004","Pyranometer","Emma Davis","W/m²","2026-10-18T10:41:00","Online","SMP10","PYR-49024",{}, {}, 0, "Affecté","PLA-08","Great Plains"},
            {"EQP-005","Barometer","Alex Martin","hPa","2026-10-17T10:15:00","Maintenance","PTB110","BAR-11142",{}, {}, 0, "Affecté","DES-05","Desert View"},
            {"EQP-006","Sky Camera","Ryan Kim","","2026-10-18T10:37:00","Online","SkyCam 4K","CAM-38001",{}, {}, 0, "Affecté","COA-01","Coastal Bay"},
            {"EQP-007","Weather Station","Sophie Chen","","2026-10-18T09:32:00","Online","Vaisala WXT536","WS536-78422",{}, {}, 0, "Affecté","ALP-03","Alpine Ridge"},
            {"EQP-008","Rain Gauge","Ryan Kim","mm","2026-10-17T11:40:00","Online","RG-200","RG-20471",{}, {}, 0, "Affecté","DES-05","Desert View"},
            // Preview inventory for checking station-first and reserve replacement selection.
            {"EQP-009","Anemometer","Sophie Chen","m/s","2026-10-18T22:10:00","Online","WindMaster Pro","ANE-20490",{}, "Coastal mast, 10 m - secondary mount", 0, "Affecté","COA-01","Coastal Bay"},
            {"EQP-010","Rain Gauge","James Wilson","mm","2026-10-18T22:12:00","Online","RG-200","RG-20472",{}, "Main depot", 0, "En réserve","",""},
            {"EQP-011","Rain Gauge","James Wilson","mm","2026-12-04T10:00:00","Online","RG-200","RG-20473",{}, "Open field, north sector", 0, "Affecté","VAL-07","Green Valley"},
            {"EQP-012","Barometer","Emma Davis","hPa","2026-12-04T10:05:00","Online","PTB110","BAR-11143",{}, "Central reserve, shelf D", 0, "En réserve","",""}
        };
    }
    nextNumber = 1;
    for (const auto &item : items) nextNumber = qMax(nextNumber, item.id.section('-', -1).toInt() + 1);
    const QString validation = validateEquipment(items);
    if (!validation.isEmpty()) {
        items.clear();
        nextNumber = 1;
        if (error) *error = validation;
        return false;
    }
    if (error) error->clear();
    return true;
}

bool EquipmentStore::save(const QVector<EquipmentRecord> &records, QString *error)
{
    const QString validation = validateEquipment(records);
    if (!validation.isEmpty()) { if (error) *error = validation; return false; }

    if (!QCoreApplication::instance()->property("oraclePreview").toBool() &&
        !Connection::createInstance().isConnected()) {
        if (error) *error = QStringLiteral("Oracle connection unavailable. Equipment changes were not saved.");
        return false;
    }
    if (Connection::createInstance().isConnected()) {
        Equipement modele;
        if (!modele.enregistrerListe(items, records, error)) return false;
        return load({}, error);
    }

    items = records;
    for (const auto &item : items) nextNumber = qMax(nextNumber, item.id.section('-', -1).toInt() + 1);
    if (error) error->clear();
    return true;
}

QVector<EquipmentPersonChoice> EquipmentStore::followers(QString *error) const
{
    QVector<EquipmentPersonChoice> people;
    if (Connection::createInstance().isConnected()) {
        Equipement model;
        if (!model.personnel(&people, error)) return {};
        return people;
    }
    for (const QString &name : stationNames(error)) people.append({0, name});
    return people;
}

QVector<EquipmentStationChoice> EquipmentStore::stations(QString *error) const
{
    QVector<EquipmentStationChoice> values;
    if (Connection::createInstance().isConnected()) {
        Equipement model;
        if (!model.stations(&values, error)) return {};
        return values;
    }

    const QVector<EquipmentStationChoice> previewStations{
        {QStringLiteral("ALP-03"), QStringLiteral("Alpine Ridge")},
        {QStringLiteral("COA-01"), QStringLiteral("Coastal Bay")},
        {QStringLiteral("DES-05"), QStringLiteral("Desert View")},
        {QStringLiteral("PLA-08"), QStringLiteral("Great Plains")},
        {QStringLiteral("VAL-07"), QStringLiteral("Green Valley")},
        {QStringLiteral("FOR-12"), QStringLiteral("Pine Forest")}
    };
    if (error) error->clear();
    return previewStations;
}

QStringList EquipmentStore::stationNames(QString *error) const
{
    if (Connection::createInstance().isConnected()) {
        QStringList names;
        for (const auto &person : followers(error)) names.append(person.second);
        return names;
    }
    QStringList names;
    for (const EquipmentRecord &record : items) {
        const QString name = record.station.trimmed();
        if (!name.isEmpty() && !names.contains(name, Qt::CaseInsensitive)) names.append(name);
    }
    if (error) error->clear();
    return names;
}
