#ifndef EQUIPMENTDATA_H
#define EQUIPMENTDATA_H
#include <QString>
#include "equipmentcatalog.h"
#include <QDate>
#include <QDateTime>
#include <QVector>
#include <QStringList>
#include <QPair>

// EQUIPEMENT has one unique physical serial number. The same type/model may be
// deployed at several stations; ID_STATION identifies that deployment location.
// "station" remains the display label of the staff member responsible for SUIVRE.
struct EquipmentRecord {
    QString id, type, station, unit, updated, status, model, serialNumber;
    QString photoBase64{};
    QString location{};
    int personnelId = 0;
    // Business stock state. It is independent from the mandatory SUIVRE relation.
    QString availability = QStringLiteral("Affecté");
    QString stationId{};
    QString stationName{};
    QString intendedUse{};
    bool reserve() const {return availability=="En réserve" || status=="Stored";}
    bool retired() const {return status=="Retired";}
    bool tracked() const {return !reserve() && !retired();}
    bool readySpare() const {return reserve() && stationId.isEmpty() && (status=="Online" || status=="Stored");}
    QString displayStatus() const {
        if(retired())return "Retired";
        if(reserve())return readySpare()?"Stored":"Check stock";
        return status;
    }
    QString effectiveAvailability() const {
        if(retired() || status=="Maintenance" || status=="Offline")return "Indisponible";
        return availability;
    }
    // Keep plain legacy types unchanged. Explicit subtypes share the existing VARCHAR2(50).
    QString storedType() const {
        return intendedUse.isEmpty()?type:type+" | "+intendedUse;
    }
    void readType(const QString &stored) {
        const auto at=stored.indexOf(" | ");
        type=at<0?stored:stored.left(at);
        intendedUse=at<0?QString():stored.mid(at+3);
    }
};
inline QString availabilityLabel(const QString &value) {
    if(value==QStringLiteral("En réserve")) return QStringLiteral("In reserve");
    if(value==QStringLiteral("Indisponible")) return QStringLiteral("Unavailable");
    return value.isEmpty() || value==QStringLiteral("Affecté") ? QStringLiteral("Assigned") : value;
}
inline QString deploymentLabel(const EquipmentRecord &r) {
    if(r.availability==QStringLiteral("En réserve")) return QStringLiteral("Central reserve");
    return r.stationName.trimmed().isEmpty()?QStringLiteral("Not deployed"):r.stationName.trimmed();
}
using EquipmentPersonChoice = QPair<int, QString>;
using EquipmentStationChoice = QPair<QString, QString>;

struct EquipmentAssessment {
    int daysSinceUpdate = -1;
    bool needsReview = true;
    QString freshness;
    QString recommendation;
};

constexpr int EquipmentUpdateReviewDays = 30;

QString validateEquipment(const QVector<EquipmentRecord> &records);
EquipmentAssessment assessEquipment(const EquipmentRecord &record,
                                     const QDateTime &now = QDateTime::currentDateTime());
bool eligibleForReplacement(const EquipmentRecord &selected);
QVector<EquipmentRecord> compatibleStationReplacements(
    const QVector<EquipmentRecord> &records, const EquipmentRecord &selected);
QVector<EquipmentRecord> compatibleReserveReplacements(
    const QVector<EquipmentRecord> &records, const EquipmentRecord &selected);
QVector<EquipmentRecord> filterEquipment(const QVector<EquipmentRecord> &records,
    const QString &query, const QString &type, const QString &station, const QString &status,
    int column = 1, bool ascending = true);

class EquipmentStore {
public:
    EquipmentStore() = default;
    bool load(const QVector<EquipmentRecord> &initialRecords, QString *error);
    bool save(const QVector<EquipmentRecord> &records, QString *error);
    const QVector<EquipmentRecord> &records() const { return items; }
    QString nextId() const;
    QStringList stationNames(QString *error = nullptr) const;
    QVector<EquipmentPersonChoice> followers(QString *error = nullptr) const;
    QVector<EquipmentStationChoice> stations(QString *error = nullptr) const;
private:
    QVector<EquipmentRecord> items;
    int nextNumber = 1;
};

bool exportEquipmentPdf(const QString &filePath, const QVector<EquipmentRecord> &records,
                        const QDate &reportDate, QString *error, bool selectedOnly = false);
bool exportStockPdf(const QString &path, const QVector<EquipmentRecord> &records, const QStringList &types, const QDate &date, QString *error);
#endif
