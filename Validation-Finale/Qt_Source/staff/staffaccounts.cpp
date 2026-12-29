#include "staffaccounts.h"
#include "appsession.h"
#include "connection.h"
#include "compte.h"
#include <QCoreApplication>
#include <QRegularExpression>
#include <QSqlQuery>
#include <QSqlError>
#include <QVariant>

namespace StaffAccounts {
namespace {
QString dbRole(const QString &role) {
    if (role=="Administrator") return "ADMIN";
    if (role=="Station") return "STATION";
    if (role=="Equipment") return "EQUIPEMENT";
    if (role=="Maintenance") return "MAINTENANCE";
    if (role=="Staff") return "PERSONNEL";
    if (role=="Services") return "SERVICE";
    return {};
}
QString uiRole(const QString &role) {
    if (role=="ADMIN") return "Administrator";
    if (role=="STATION") return "Station";
    if (role=="EQUIPEMENT") return "Equipment";
    if (role=="MAINTENANCE") return "Maintenance";
    if (role=="PERSONNEL") return "Staff";
    if (role=="SERVICE") return "Services";
    return {};
}
bool sameDigest(const QByteArray &a,const QByteArray &b) {
    if (a.size()!=32 || b.size()!=32) return false;
    unsigned diff=0;
    for (int i=0;i<32;++i) diff|=static_cast<unsigned char>(a[i]^b[i]);
    return diff==0;
}
QString adminGuard() {
    return "EXISTS (SELECT 1 FROM PERSONNEL admin WHERE admin.ID_PERSONNEL=? "
           "AND NVL(admin.ACCOUNT_REVISION,1)=? AND admin.ROLE='ADMIN' AND UPPER(admin.STATUT)='ACTIVE')";
}
bool adminOnly(QString &error) {
    if (QCoreApplication::instance()->property("oraclePreview").toBool()) { error="Use the Oracle workspace to manage logins."; return false; }
    if (AppSession::isAdministrator() && current(AppSession::accountId(),AppSession::revision(),"Administrator")) return true;
    error="Only the signed-in administrator can manage accounts."; return false;
}
bool done(QSqlQuery &q,QString &error) {
    if (!q.exec()) {
        const QString detail=q.lastError().text();
        error=detail.contains("ORA-00001") ? "This email already belongs to another staff member." :
            "Oracle could not save this account. Check the connection and try again.";
        return false;
    }
    if (q.numRowsAffected()!=1) {error="The account or administrator access changed. Reopen Access and try again.";return false;}
    error.clear();return true;
}
}
QStringList managerRoles() {return {"Station","Equipment","Maintenance","Staff","Services"};}

bool authenticate(const QString &email,const QString &password,Identity &identity,QString &error) {
    identity={};
    const auto db=Connection::createInstance().database();
    if (!db.isOpen()) {error="Sign-in requires a connection to the SkySense Oracle database.";return false;}
    QSqlQuery q(db);
    if (!q.prepare("SELECT ID_PERSONNEL,NVL(ACCOUNT_REVISION,1),EMAIL,ROLE,SEL,MOT_DE_PASSE_HASH,PRENOM,NOM,STATUT "
                   "FROM PERSONNEL WHERE LOWER(EMAIL)=LOWER(?) AND ROLE IS NOT NULL")) {
        error="Could not prepare account verification.";return false;
    }
    q.addBindValue(email.trimmed());
    if (!q.exec()) {error="Could not verify your account with Oracle.";return false;}
    const bool found=q.next();
    const QString salt=found?q.value(4).toString():QString(32,QLatin1Char('0'));
    const QByteArray expected=found?QByteArray::fromHex(q.value(5).toByteArray()):QByteArray(32,'\0');
    const QByteArray actual=QByteArray::fromHex(Compte::hacher(password,salt).toLatin1());
    const QString role=found?uiRole(q.value(3).toString()):QString();
    if (!found || !sameDigest(actual,expected) || role.isEmpty() || q.value(8).toString().compare("Active",Qt::CaseInsensitive)!=0) {
        error="Sign-in failed. Check your email and password or contact the administrator.";return false;
    }
    identity={q.value(0).toLongLong(),q.value(1).toInt(),q.value(2).toString(),
              (q.value(6).toString()+" "+q.value(7).toString()).trimmed(),role};
    if (!identity.id || !current(identity.id,identity.revision,identity.role)) {identity={};error="Sign-in failed. Please try again.";return false;}
    error.clear();return true;
}
bool current(qint64 id,int revision,const QString &role) {
    QSqlQuery q(Connection::createInstance().database());
    if (!q.prepare("SELECT 1 FROM PERSONNEL WHERE ID_PERSONNEL=? AND NVL(ACCOUNT_REVISION,1)=? AND ROLE=? AND UPPER(STATUT)='ACTIVE'")) return false;
    q.addBindValue(QString::number(id));q.addBindValue(revision);q.addBindValue(dbRole(role));
    return q.exec() && q.next();
}
bool forMember(const QString &staffId,Account &account,QString &error) {
    account={};if (!adminOnly(error)) return false;
    QSqlQuery q;
    if (!q.prepare("SELECT ID_PERSONNEL,NVL(ACCOUNT_REVISION,1),EMAIL,ROLE FROM PERSONNEL WHERE ID_PERSONNEL=?")) {error="Could not prepare account lookup.";return false;}
    q.addBindValue(staffId);
    if (!q.exec()) {error="Could not load this login from Oracle.";return false;}
    if (!q.next()) {error="This staff member no longer exists.";return false;}
    const QString role=uiRole(q.value(3).toString());
    if (!role.isEmpty()) account={q.value(0).toLongLong(),q.value(1).toInt(),q.value(2).toString(),role};
    error.clear();return true;
}
bool save(const QString &staffId,const Account &previous,const QString &email,const QString &role,const QString &password,QString &error) {
    if (!adminOnly(error)) return false;
    const QString normalized=email.trimmed().toLower();
    static const QRegularExpression format(R"(^[^\s@]+@[^\s@.]+(?:\.[^\s@.]+)+$)");
    if (!format.match(normalized).hasMatch() || normalized.size()>254) {error="Enter a valid login email.";return false;}
    if (!managerRoles().contains(role) || previous.role=="Administrator") {error="Choose a department manager role.";return false;}
    if (!previous.id && password.isEmpty()) {error="Enter a password to create a manager login.";return false;}
    if (!password.isEmpty()) {const QString invalid=Compte::validerMotDePasse(password);if (!invalid.isEmpty()){error=invalid;return false;}}
    QString sql="UPDATE PERSONNEL SET EMAIL=?, ROLE=?, ACCOUNT_REVISION=NVL(ACCOUNT_REVISION,1)+1";
    if (!password.isEmpty()) sql+=", SEL=?, MOT_DE_PASSE_HASH=?";
    sql+=" WHERE ID_PERSONNEL=? AND ROLE<>'ADMIN'";
    // Oracle NULL comparisons need explicit handling for members without an account.
    sql.replace("AND ROLE<>'ADMIN'", "AND (ROLE IS NULL OR ROLE<>'ADMIN')");
    sql+=previous.id ? " AND NVL(ACCOUNT_REVISION,1)=? AND ROLE IS NOT NULL AND " : " AND ROLE IS NULL AND ";
    sql+=adminGuard();
    QSqlQuery q;
    if (!q.prepare(sql)) {error="Could not prepare the account change.";return false;}
    q.addBindValue(normalized);q.addBindValue(dbRole(role));
    if (!password.isEmpty()) {const QString salt=Compte::nouveauSel();q.addBindValue(salt);q.addBindValue(Compte::hacher(password,salt));}
    q.addBindValue(staffId);
    if (previous.id) q.addBindValue(previous.revision);
    q.addBindValue(QString::number(AppSession::accountId()));q.addBindValue(AppSession::revision());
    return done(q,error);
}
bool remove(const QString &staffId,const Account &previous,QString &error) {
    if (!adminOnly(error)) return false;
    if (!previous.id || previous.role=="Administrator") {error="The administrator account cannot be removed.";return false;}
    QSqlQuery q;
    if (!q.prepare("UPDATE PERSONNEL SET ROLE=NULL, MOT_DE_PASSE_HASH=NULL, SEL=NULL, ACCOUNT_REVISION=NVL(ACCOUNT_REVISION,1)+1 "
                   "WHERE ID_PERSONNEL=? AND NVL(ACCOUNT_REVISION,1)=? AND ROLE<>'ADMIN' AND "+adminGuard())) {
        error="Could not prepare account removal.";return false;
    }
    q.addBindValue(staffId);q.addBindValue(previous.revision);q.addBindValue(QString::number(AppSession::accountId()));q.addBindValue(AppSession::revision());
    return done(q,error);
}
}