#include "staffleave.h"
#include "staffleaveui.h"
#include "staffaccounts.h"
#include "staffpayroll.h"
#include "planningpersonnel.h"
#include "personnel.h"
#include "connection.h"
#include "appsession.h"
#include "apptheme.h"
#include <QtTest>
#include <QtWidgets>
#include <QTcpServer>
#include <QSqlQuery>
#include <QSqlError>
#include <QScopeGuard>
#include <memory>

// No message leaves this process: the SMTP endpoint listens on loopback only.
class LocalMailServer : public QTcpServer {
public:
    int mode=0, connections=0;
    QByteArray received;
    LocalMailServer() {
        listen(QHostAddress::LocalHost,0);
        connect(this,&QTcpServer::newConnection,this,[this]{
            ++connections;
            auto *client=nextPendingConnection();
            auto step=std::make_shared<int>(0);
            auto buffer=std::make_shared<QByteArray>();
            client->write("220 Local fixture\r\n");
            connect(client,&QTcpSocket::readyRead,this,[=]{
                *buffer+=client->readAll();
                while(buffer->contains('\n')) {
                    int end=buffer->indexOf('\n');auto line=buffer->left(end+1);buffer->remove(0,end+1);
                    if(*step==99)continue;
                    if(*step>=7) {
                        received+=line;
                        if(line==".\r\n") {
                            *step=99;
                            if(mode==2)client->disconnectFromHost();else client->write("250 Accepted\r\n");
                        }
                        continue;
                    }
                    switch((*step)++) {
                    case 0:client->write("250-localhost\r\n250 AUTH LOGIN\r\n");break;
                    case 1:client->write("334 Username\r\n");break;
                    case 2:client->write("334 Password\r\n");break;
                    case 3:client->write(mode==1?"535 Authentication failed\r\n":"235 Authentication OK\r\n");break;
                    case 4:client->write("250 Sender OK\r\n");break;
                    case 5:client->write("250 Recipient OK\r\n");break;
                    case 6:client->write("354 Send message\r\n");break;
                    }
                }
            });
        });
    }
    QString plainBody() const {
        int begin=received.indexOf("Content-Type: text/plain;");
        begin=received.indexOf("\r\n\r\n",begin)+4;
        int end=received.indexOf("\r\n--",begin);
        return QString::fromUtf8(QByteArray::fromBase64(received.mid(begin,end-begin)));
    }
};

class LeaveTests:public QObject {
    Q_OBJECT
    Personnel member, other;
    QString password,error;
    QDate from;
    bool administrator() {return AppSession::signIn("admin@skysense.com",qEnvironmentVariable("SKYSENSE_TEST_ADMIN_PASSWORD"),error);}
    StaffLeave::Request requestById(qint64 id) {
        QList<StaffLeave::Request> rows;
        if(StaffLeave::load(rows,error))for(const auto &r:rows)if(r.id==id)return r;
        return {};
    }
    bool mailSettings(LocalMailServer &server) {
        StaffMail::Settings s;s.host="127.0.0.1";s.port=server.serverPort();s.sender="hr@example.com";
        s.username="fixture";s.password="local-test-only";
        return StaffMail::saveSettings(s,error);
    }
    void screenshot(QDialog *dialog,const QString &name) {
        const auto folder=qEnvironmentVariable("SKYSENSE_TEST_ARTIFACTS");
        if(folder.isEmpty())return;
        QDir().mkpath(folder);QVERIFY(dialog->grab().save(folder+"/"+name+".png"));
    }
private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName("SkySenseTests");QCoreApplication::setApplicationName("SkySenseLeaveTests");
        QCoreApplication::instance()->setProperty("leaveSmtpLocalTest",true);
        auto &connection=Connection::createInstance();
        QVERIFY2(connection.createConnection(qEnvironmentVariable("SKYSENSE_TEST_DB_PASSWORD")),qPrintable(connection.lastConnectionError()));
        AppTheme::instance()->initialize(false);
    }
    void init() {
        QSettings().clear();error.clear();
        QVERIFY2(administrator(),qPrintable(error));
        QVERIFY(QSqlDatabase::database().transaction());
        password=QUuid::createUuid().toString(QUuid::Id128);
        from=QDate::currentDate().addMonths(2);from=QDate(from.year(),from.month(),5);
        member=Personnel({}, {},"Fixture","Leave",password+"@example.com","12345678","Meteorologist","Active",QDate(2020,1,1));
        other=Personnel({}, {},"Fixture","Other",password+".other@example.com","12345678","Meteorologist","Active",QDate(2020,1,1));
        QVERIFY2(member.ajouter(),qPrintable(member.derniereErreur()));
        QVERIFY2(other.ajouter(),qPrintable(other.derniereErreur()));
        QVERIFY2(StaffAccounts::save(member.getId(),{},member.getEmail(),"Station",password,error),qPrintable(error));
    }
    void cleanup() {
        AppSession::clear();QVERIFY(QSqlDatabase::database().rollback());QSettings().clear();
    }
    void employeeScopeAndValidation() {
        QVERIFY2(AppSession::signIn(member.getEmail(),password,error),qPrintable(error));
        QVERIFY(AppSession::canOpen("Stations"));QVERIFY(!AppSession::canOpen("Staff"));
        QList<StaffLeave::Member> people;QVERIFY(StaffLeave::members(people,error));QCOMPARE(people.size(),1);QCOMPARE(people[0].id,member.getId());
        qint64 id=0;
        QVERIFY(!StaffLeave::submit(other.getId(),from,from,"Vacation",id,error));
        QVERIFY(!StaffLeave::submit(member.getId(),from,from,{},id,error));
        QVERIFY(!StaffLeave::submit(member.getId(),from,from.addDays(-1),"Vacation",id,error));
        QVERIFY(!StaffLeave::submit(member.getId(),QDate::currentDate().addDays(-1),from,"Vacation",id,error));
        QVERIFY2(StaffLeave::submit(member.getId(),from,from.addDays(2),"Vacation",id,error),qPrintable(error));
        auto r=requestById(id);QCOMPARE(r.status,QString("Pending"));QCOMPARE(r.emailState,QString("NotReady"));QCOMPARE(r.email,member.getEmail());
        qint64 duplicate=0;QVERIFY(!StaffLeave::submit(member.getId(),from.addDays(1),from.addDays(4),"Overlap",duplicate,error));
        QVERIFY(!StaffLeave::decide(r,true,{},false,error));
        QVERIFY(!StaffMail::saveSettings({},error));
        bool completed=false;StaffLeave::sendDecision(id,[&](bool ok,QString){QVERIFY(!ok);completed=true;});QVERIFY(completed);
        QVERIFY(administrator());qint64 otherId=0;QVERIFY(StaffLeave::submit(other.getId(),from,from,"Other employee",otherId,error));
        QVERIFY(AppSession::signIn(member.getEmail(),password,error));QList<StaffLeave::Request> rows;QVERIFY(StaffLeave::load(rows,error));QCOMPARE(rows.size(),1);QCOMPARE(rows[0].id,id);
        QSqlQuery q;q.prepare("UPDATE PERSONNEL SET STATUT='Inactive' WHERE STAFF_KEY=?");q.addBindValue(member.getId());QVERIFY(q.exec());
        QVERIFY(!StaffLeave::submit(member.getId(),from.addDays(8),from.addDays(8),"Inactive",id,error));
        QVERIFY(!AppSession::signIn(member.getEmail(),password,error));AppSession::clear();QVERIFY(!StaffLeave::load(rows,error));
    }
    void decisionsPlanningAndPayroll() {
        qint64 id=0;QVERIFY2(StaffLeave::submit(member.getId(),from,from.addDays(2),"Annual break",id,error),qPrintable(error));
        PlanningPersonnel::Bilan report;QVERIFY(PlanningPersonnel::analyser(member.getId(),from,from.addDays(2),report,error));QVERIFY(report.motifs.isEmpty());
        StaffPayroll::Snapshot snapshot;QVERIFY(StaffPayroll::load(snapshot,error));for(const auto &p:snapshot.periods)QVERIFY(p.id!=member.getId());
        auto pending=requestById(id);QVERIFY2(StaffLeave::decide(pending,true,"Enjoy your leave.",false,error),qPrintable(error));
        QVERIFY(!StaffLeave::decide(pending,false,"Changed",false,error));
        auto approved=requestById(id);QCOMPARE(approved.status,QString("Approved"));QCOMPARE(approved.emailState,QString("Pending"));QCOMPARE(approved.revision,1);
        QVERIFY(PlanningPersonnel::analyser(member.getId(),from,from.addDays(2),report,error));QVERIFY(!report.motifs.isEmpty());
        QVERIFY(StaffPayroll::load(snapshot,error));StaffPayroll::Person person;for(auto p:snapshot.people)if(p.id==member.getId())person=p;person.salary=3000000;
        auto pay=StaffPayroll::calculate(person,snapshot.periods,from,{},from.addMonths(1));QCOMPARE(pay.leaveDays,3);QCOMPARE(pay.unpaidDays,3);QVERIFY(pay.net<person.salary);
        bool missing=false;StaffLeave::sendDecision(id,[&](bool ok,QString message){QVERIFY(!ok);QVERIFY(message.contains("SMTP"));missing=true;});QVERIFY(missing);QCOMPARE(requestById(id).emailState,QString("Pending"));
        qint64 refused=0;QVERIFY(StaffLeave::submit(member.getId(),from.addDays(5),from.addDays(6),"Second break",refused,error));
        auto r=requestById(refused);QVERIFY(!StaffLeave::decide(r,false,{},false,error));
        QVERIFY(StaffLeave::decide(r,false,"Coverage is required.",false,error));QCOMPARE(requestById(refused).status,QString("Rejected"));
        QVERIFY(PlanningPersonnel::analyser(member.getId(),from.addDays(5),from.addDays(6),report,error));QVERIFY(report.motifs.isEmpty());
        qint64 paid=0;QVERIFY(StaffLeave::submit(member.getId(),from.addDays(5),from.addDays(6),"Revised request",paid,error));
        QVERIFY2(StaffLeave::decide(requestById(paid),true,{},true,error),qPrintable(error));
        QVERIFY(StaffPayroll::load(snapshot,error));pay=StaffPayroll::calculate(person,snapshot.periods,from,{},from.addMonths(1));QCOMPARE(pay.leaveDays,5);QCOMPARE(pay.unpaidDays,3);
        for(auto p:snapshot.periods)if(p.id==member.getId())QVERIFY(!StaffPayroll::classify(p,"Absence",false,error));
    }
    void smtpOutbox_data() {
        QTest::addColumn<bool>("approve");QTest::addColumn<int>("mode");
        QTest::newRow("approval")<<true<<0;QTest::newRow("refusal")<<false<<0;
        QTest::newRow("smtp-failure-and-retry")<<true<<1;QTest::newRow("uncertain-delivery-review")<<false<<2;
    }
    void smtpOutbox() {
        QFETCH(bool,approve);QFETCH(int,mode);
        LocalMailServer server;QVERIFY(server.isListening());server.mode=mode;QVERIFY(mailSettings(server));
        qint64 id=0;QVERIFY(StaffLeave::submit(member.getId(),from,from.addDays(2),"Family leave",id,error));
        QVERIFY(StaffLeave::decide(requestById(id),approve,"Decision note for the employee.",false,error));
        bool done=false,ok=false;StaffLeave::sendDecision(id,[&](bool result,QString){done=true;ok=result;});
        bool duplicate=false;StaffLeave::sendDecision(id,[&](bool result,QString){QVERIFY(!result);duplicate=true;});QVERIFY(duplicate);
        QTRY_VERIFY_WITH_TIMEOUT(done,7000);QCOMPARE(ok,mode==0);
        QCOMPARE(requestById(id).emailState,QString(mode==0?"Sent":mode==1?"Failed":"Unknown"));
        if(mode==2) {
            bool prevented=false;StaffLeave::sendDecision(id,[&](bool result,QString){QVERIFY(!result);prevented=true;});QVERIFY(prevented);QCOMPARE(server.connections,1);
            QVERIFY(StaffLeave::resolveDelivery(id,false,error));QCOMPARE(requestById(id).emailState,QString("Pending"));
        }
        if(mode!=0) {server.mode=0;done=false;StaffLeave::sendDecision(id,[&](bool result,QString){done=true;ok=result;});QTRY_VERIFY_WITH_TIMEOUT(done,7000);QVERIFY(ok);QCOMPARE(requestById(id).emailState,QString("Sent"));}
        QVERIFY(server.received.contains("To: <"+member.getEmail().toUtf8()+">"));
        const auto body=server.plainBody();QVERIFY2(body.contains(approve?"approved":"declined"),qPrintable(body));
        QVERIFY(body.contains(from.toString("dd MMM yyyy")));QVERIFY(body.contains(from.addDays(2).toString("dd MMM yyyy")));QVERIFY(body.contains("Decision note for the employee."));
        const int count=server.connections;done=false;StaffLeave::sendDecision(id,[&](bool result,QString){QVERIFY(!result);done=true;});QVERIFY(done);QCOMPARE(server.connections,count);
        AppSession::clear();QVERIFY(StaffMail::settings().password.isEmpty());
    }
    void uiRequestAndDecisions() {
        LocalMailServer server;QVERIFY(server.isListening());
        QVERIFY(AppSession::signIn(member.getEmail(),password,error));
        bool submitted=false;
        QTimer::singleShot(100,[&]{
            auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());
            auto close=qScopeGuard([&]{if(d && d->isVisible())d->reject();});
            QVERIFY(d && d->objectName()=="leaveRequestDialog");
            auto *memberBox=d->findChild<QComboBox*>("leaveRequestMember");QVERIFY(memberBox && !memberBox->isEnabled());
            d->findChild<QDateEdit*>("leaveRequestStart")->setDate(from);
            d->findChild<QDateEdit*>("leaveRequestEnd")->setDate(from.addDays(2));
            auto *send=d->findChild<QPushButton*>("submitLeaveRequest");send->click();QVERIFY(d->isVisible());
            d->findChild<QPlainTextEdit*>("leaveRequestReason")->setPlainText("Family leave");
            for(bool dark:{false,true}){AppTheme::instance()->setDark(dark);screenshot(d,dark?"request-dark":"request-light");}
            send->click();submitted=!d->isVisible();
        });
        QVERIFY(StaffLeaveUi::request(nullptr));QVERIFY(submitted);
        std::unique_ptr<QDialog> own(StaffLeaveUi::dialog(nullptr));own->show();QTest::qWait(50);
        QVERIFY(!own->findChild<QPushButton*>("approveLeave")->isVisible());QCOMPARE(own->findChild<QTableWidget*>("leaveRequestsTable")->rowCount(),1);own.reset();
        QVERIFY(administrator());QVERIFY(mailSettings(server));
        std::unique_ptr<QDialog> hub(StaffLeaveUi::dialog(nullptr,member.getId()));hub->show();QTest::qWait(100);
        auto *table=hub->findChild<QTableWidget*>("leaveRequestsTable");QVERIFY(table && table->rowCount()>0);qint64 id=table->item(table->currentRow(),0)->data(Qt::UserRole).toLongLong();
        bool decided=false;QTimer::singleShot(100,[&]{
            auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());auto close=qScopeGuard([&]{if(d && d->isVisible())d->reject();});
            QVERIFY(d && d->objectName()=="leaveDecisionDialog");d->findChild<QPlainTextEdit*>("leaveDecisionNote")->setPlainText("Approved. Enjoy your leave.");
            d->findChild<QCheckBox*>("leaveDecisionPaid")->setChecked(true);d->findChild<QPushButton*>("confirmLeaveDecision")->click();decided=!d->isVisible();
        });
        hub->findChild<QPushButton*>("approveLeave")->click();QVERIFY(decided);
        QTRY_COMPARE_WITH_TIMEOUT(requestById(id).emailState,QString("Sent"),7000);
        QVERIFY(!hub->findChild<QPushButton*>("approveLeave")->isEnabled());
        for(bool dark:{false,true}){AppTheme::instance()->setDark(dark);QTest::qWait(70);screenshot(hub.get(),dark?"leave-admin-dark":"leave-admin-light");
            bool seen=false;QTimer::singleShot(100,[&]{auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());QVERIFY(d);screenshot(d,dark?"mail-settings-dark":"mail-settings-light");seen=true;d->reject();});
            hub->findChild<QPushButton*>("leaveEmailSettingsButton")->click();QVERIFY(seen);
        }
        hub.reset();QVERIFY(AppSession::signIn(member.getEmail(),password,error));
        own.reset(StaffLeaveUi::dialog(nullptr));own->show();QTest::qWait(50);table=own->findChild<QTableWidget*>("leaveRequestsTable");QCOMPARE(table->item(0,4)->text(),QString("Approved"));
        screenshot(own.get(),"employee-decision-dark");
    }
};
QTEST_MAIN(LeaveTests)
#include "leave.moc"
