#ifndef INTERVENTION_H
#define INTERVENTION_H

#include <QDateTime>
#include <QString>
#include <QVector>

// The existing Oracle table stores the code, title, planned/completion dates,
// priority, status, description and report. Technician links use REALISER.
// Equipment, station, planned end, actual start and checklist are not columns
// in the current schema and must not be presented as persisted data.
struct Intervention {
    QString id;                 // Human-readable CODE stored in MAINTENANCE.
    qint64 databaseId = 0;      // Numeric ID_MAINTENANCE primary key.
    QString equipId;            // Not persisted by the current MAINTENANCE schema.
    QString stationId;          // Not persisted by the current MAINTENANCE schema.
    QString stationName;        // Not persisted by the current MAINTENANCE schema.
    QString title;
    QString tech;
    int technicianId = 0;
    QVector<int> technicianIds; // Preserve all REALISER rows when editing one technician.
    QString priority;
    QString status;
    QString desc;
    QString report;
    QDateTime plannedStart;     // DATE_PREVUE
    QDateTime plannedEnd;       // Display-only: no matching Oracle column.
    QDateTime realStart;        // Display-only: no matching Oracle column.
    QDateTime realEnd;          // DATE_REALISEE (actual end)
    int actionsMask = 0;        // Preview-only; no checklist column in Oracle.
};

struct EquipmentChoice {
    QString id;
    QString type;
    QString model;
    QString location;
    QString status;
    int maintenanceIntervalDays = 0;
};

struct StationChoice {
    QString id;
    QString name;
};

struct Technician {
    QString name;
    bool active = true;
    bool certified = false;    // Certification is not a PERSONNEL column.
    int id = 0;
};

#endif // INTERVENTION_H
