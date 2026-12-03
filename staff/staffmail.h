#pragma once
#include "staffpayroll.h"
#include <QObject>
#include <QSslSocket>
#include <QTimer>
#include <functional>

namespace StaffMail {
struct Settings {
    bool automatic=true, implicitTls=false;
    QString host, sender, username, password;
    int port=587;
    QString subject="Confirmation of your leave request";
    QString body="Hello {{name}},\n\nYour leave request from {{start_date}} to {{end_date}} has been approved.\n\nWe wish you a pleasant leave.\n\nKind regards,\nSkySense HR Department";
    QString rejectedSubject="Your leave request has been declined";
    QString rejectedBody="Hello {{name}},\n\nYour leave request from {{start_date}} to {{end_date}} has been declined.\n\nReason: {{decision_note}}\n\nPlease contact the administrator if you need further information.\n\nKind regards,\nSkySense HR Department";
};
Settings settings();
void clearSession();
bool saveSettings(const Settings &,QString &error);
QString expand(QString,const StaffPayroll::Person &,const StaffPayroll::Period &);
QString preview(const Settings &,const StaffPayroll::Person &,const StaffPayroll::Period &,bool dark=false);
bool validAddress(const QString &);
QByteArray message(const QString &sender,const QString &recipient,const QString &subject,const QString &body);
class SmtpJob final : public QObject {
    Q_OBJECT
public:
    explicit SmtpJob(QObject *parent=nullptr);
    void start(const Settings &,const QString &recipient,const QString &subject,const QString &body);
    void cancel();
#ifdef SKYSENSE_SMTP_TEST
    bool localTest=false;
#endif
signals:
    void finished(bool submitted,bool uncertain,const QString &error);
private:
    QSslSocket socket;
    QTimer timer;
    Settings config;
    QString recipient,subject,body;
    QByteArray buffer;
    int stage=0;
    bool done=false,bodySent=false;
    void reply(int code);
    void send(const QByteArray &,int next);
    void finish(bool ok,const QString &error);
};
using Completion=std::function<void(bool,const QString &)>;
void sendConfirmation(const StaffPayroll::Person &,const StaffPayroll::Period &,Completion);
void afterLeaveSaved(const QString &id,QDate start,QDate end);
}
