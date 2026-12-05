#ifndef LOCALASSIGNMENT_H
#define LOCALASSIGNMENT_H

#include "stationdata.h"

#include <QVector>

class QWidget;

// Opens the local station/equipment assignment editor. Assignment data are stored
// in a JSON file and are never written to Oracle.
void showLocalEquipmentAssignments(QWidget *parent, const QVector<StationRecord> &stations);

#endif // LOCALASSIGNMENT_H
