#ifndef INTERVENTION_H
#define INTERVENTION_H

#include <QDateTime>
#include <QString>
#include <QVector>

// Oracle stores the equipment link and all four schedule/realization times.
// The checklist remains available only in the standalone preview UI.
struct Intervention {
    QString id;                 // Human-readable CODE stored in MAINTENANCE.
    qint64 databaseId = 0;      // Numeric ID_MAINTENANCE primary key.
    QString equipId;            // IDENTIFIANT_EQUIPEMENT foreign key.
    QString stationId;          // ID_STATION foreign key.
    QString stationName;        // Display value loaded from STATION.
    QString title;
    QString tech;
    int technicianId = 0;
    QVector<int> technicianIds; // Preserve all REALISER rows when editing one technician.
    QString priority;
    QString status;
    QString desc;
    QString report;
    QDateTime plannedStart;     // DATE_PREVUE
    QDateTime plannedEnd;       // DATE_FIN_PREVUE
    QDateTime realStart;        // DATE_DEBUT_REALISEE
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
