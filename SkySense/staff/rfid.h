#pragma once
#include <QtSql>

// The validation schema has no RFID columns or attendance table. These
// helpers keep the Staff UI usable and make the pending migration explicit.
namespace Rfid {
inline QString staff() { return QStringLiteral("PERSONNEL"); }
inline QString latest() { return QStringLiteral("(SELECT CAST(NULL AS NUMBER) ID_PERSONNEL, CAST(NULL AS VARCHAR2(6)) LAST_TYPE FROM DUAL WHERE 1=0)"); }
inline QString rows() {
    return QStringLiteral("SELECT TRIM(PRENOM || ' ' || NOM), FONCTION, 'RFID migration pending' FROM PERSONNEL ORDER BY NOM, PRENOM");
}
inline QString history() {
    return QStringLiteral("SELECT TRIM(PRENOM || ' ' || NOM), CAST(NULL AS VARCHAR2(8)), CAST(NULL AS VARCHAR2(8)), ID_PERSONNEL, CAST(NULL AS VARCHAR2(6)) FROM PERSONNEL ORDER BY NOM, PRENOM, ID_PERSONNEL");
}
struct Scan { QString message; QDate day; };
inline Scan record(QSqlDatabase, const QString &) {
    return {QStringLiteral("RFID is pending. No RFID column or attendance table is authorized in this schema."), {}};
}
}
