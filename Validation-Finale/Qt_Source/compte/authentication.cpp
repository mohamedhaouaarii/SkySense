#include "authentication.h"
#include "compte.h"
#include "connection.h"

#include <QSqlDatabase>
#include <QSqlQuery>

namespace Authentication {
namespace {
QString dbRole(const QString &role)
{
    if (role == "Administrator") return "ADMIN";
    if (role == "Station") return "STATION";
    if (role == "Equipment") return "EQUIPEMENT";
    if (role == "Maintenance") return "MAINTENANCE";
    if (role == "Staff") return "PERSONNEL";
    if (role == "Services") return "SERVICE";
    return {};
}

QString uiRole(const QString &role)
{
    if (role == "ADMIN") return "Administrator";
    if (role == "STATION") return "Station";
    if (role == "EQUIPEMENT") return "Equipment";
    if (role == "MAINTENANCE") return "Maintenance";
    if (role == "PERSONNEL") return "Staff";
    if (role == "SERVICE") return "Services";
    return {};
}

bool sameDigest(const QByteArray &left, const QByteArray &right)
{
    if (left.size() != 32 || right.size() != 32) return false;
    unsigned difference = 0;
    for (int i = 0; i < 32; ++i)
        difference |= static_cast<unsigned char>(left[i] ^ right[i]);
    return difference == 0;
}
}

bool authenticate(const QString &email, const QString &password, Identity &identity, QString &error)
{
    identity = {};
    const auto db = Connection::createInstance().database();
    if (!db.isOpen()) {
        error = "Sign-in requires a connection to the SkySense Oracle database.";
        return false;
    }

    QSqlQuery query(db);
    if (!query.prepare("SELECT ID_PERSONNEL,NVL(ACCOUNT_REVISION,1),EMAIL,ROLE,SEL,MOT_DE_PASSE_HASH,PRENOM,NOM,STATUT "
                       "FROM PERSONNEL WHERE LOWER(EMAIL)=LOWER(?) AND ROLE IS NOT NULL")) {
        error = "Could not prepare account verification.";
        return false;
    }
    query.addBindValue(email.trimmed());
    if (!query.exec()) {
        error = "Could not verify your account with Oracle.";
        return false;
    }

    const bool found = query.next();
    const QString salt = found ? query.value(4).toString() : QString(32, QLatin1Char('0'));
    const QByteArray expected = found ? QByteArray::fromHex(query.value(5).toByteArray()) : QByteArray(32, '\0');
    const QByteArray actual = QByteArray::fromHex(Compte::hacher(password, salt).toLatin1());
    const QString role = found ? uiRole(query.value(3).toString()) : QString();
    if (!found || !sameDigest(actual, expected) || role.isEmpty() ||
        query.value(8).toString().compare("Active", Qt::CaseInsensitive) != 0) {
        error = "Sign-in failed. Check your email and password or contact the administrator.";
        return false;
    }

    identity = {query.value(0).toLongLong(), query.value(1).toInt(), query.value(2).toString(),
                (query.value(6).toString() + " " + query.value(7).toString()).trimmed(), role};
    if (!identity.id || !current(identity.id, identity.revision, identity.role)) {
        identity = {};
        error = "Sign-in failed. Please try again.";
        return false;
    }
    error.clear();
    return true;
}

bool current(qint64 id, int revision, const QString &role)
{
    QSqlQuery query(Connection::createInstance().database());
    if (!query.prepare("SELECT 1 FROM PERSONNEL WHERE ID_PERSONNEL=? AND NVL(ACCOUNT_REVISION,1)=? "
                       "AND ROLE=? AND UPPER(STATUT)='ACTIVE'"))
        return false;
    query.addBindValue(QString::number(id));
    query.addBindValue(revision);
    query.addBindValue(dbRole(role));
    return query.exec() && query.next();
}
}
