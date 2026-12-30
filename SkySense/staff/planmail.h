#pragma once
#include <QString>
#include <QDate>
#include <QFuture>
#include <QVector>
class QWidget;

namespace PlanMail {
inline const QString inboxAddress = QStringLiteral("skysensesmartweather@gmail.com");
struct Employee { QString id, first, last, email; };
struct Plan { Employee employee; QDate date; QString subject, content; };
struct Letter { QString sender, subject, date, body; };
struct Result { QString error; QVector<Letter> letters; int total=0; };
bool employees(QVector<Employee> &, QString &error);
bool validEmployeeEmail(const QString &email);
QByteArray encode(const Plan &plan);
Letter decode(const QByteArray &raw);
QString enqueue(const Plan &plan, QString &error);
QString delivery(const QString &id);
QFuture<Result> testRelay(const QString &password);
QString enableBackground(const QString &gmail,const QString &oracle);
void resumeBackground();
QString forgetBackground();
int backgroundMain();
QString dispatchOne(const QString &password);
#ifdef PLAN_WORKER_TEST
bool testVault();
#endif
QString relayStatus();
QString retryFailed();
bool hasInboxConfig();
QFuture<Result> openSavedInbox(int offset);
QFuture<Result> openInbox(const QString &password, int offset);
void show(QWidget *parent, const QString &selected={});
}
