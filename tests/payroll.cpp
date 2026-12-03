#include "staffpayroll.h"
#include "staffpayrollui.h"
#include "staffmail.h"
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
using namespace StaffPayroll;

class PayrollTests:public QObject {
 Q_OBJECT
 Person person()const {Person p;p.id="TEST-A";p.name="Daniel Kim";p.email="daniel@example.com";p.function="Technical Specialist";p.status="Active";p.joined=QDate(2022,1,15);p.salarySet=true;p.salary=3000000;p.allowanceSet=true;p.annualAllowance=30;return p;}
 Period period(QDate a,QDate b,bool paid=false,QString kind="Leave")const {Period p;p.id="TEST-A";p.start=a;p.end=b;p.paid=paid;p.kind=kind;return p;}
 Snapshot fixture()const {
   Snapshot s;s.people={person()};Person b=person();b.id="TEST-B";b.name="Olivia Davis";s.people.append(b);Person c=person();c.id="TEST-C";c.name="Alex Martin";s.people.append(c);
   for(int i=1;i<=11;++i){auto p=period(QDate(2026,i,2),QDate(2026,i,4));s.periods.append(p);p.id="TEST-B";p.end=p.start.addDays(1);p.paid=true;s.periods.append(p);p.id="TEST-C";p.end=p.start;p.kind="Absence";s.periods.append(p);}return s;
 }
private slots:
 void initTestCase(){QCoreApplication::setApplicationName("SkySensePayrollTests");QCoreApplication::setOrganizationName("SkySenseTests");AppTheme::instance()->initialize(false);}
 void proportionalAndFixed(){auto p=person();auto days=QVector<Period>{period({2026,4,10},{2026,4,12})};auto pay=calculate(p,days,{2026,4,1},{},{2026,5,1});QCOMPARE(pay.unpaidDays,3);QCOMPARE(pay.percent,10.0);QCOMPARE(pay.net,2700000LL);Rules rule;rule.method="Fixed";pay=calculate(p,days,{2026,4,1},rule,{2026,5,1});QCOMPARE(pay.percent,7.5);QCOMPARE(pay.deduction,225000LL);QCOMPARE(pay.net,2775000LL);}
 void overlappingAndPaid(){QVector<Period> days{period({2024,2,28},{2024,3,2}),period({2024,2,29},{2024,2,29}),period({2024,2,27},{2024,2,29},true,"Absence")};auto pay=calculate(person(),days,{2024,2,1},{},{2025,1,1});QCOMPARE(pay.unpaidDays,2);QCOMPARE(pay.leaveDays,0);QCOMPARE(pay.absenceDays,3);QCOMPARE(pay.deduction,206897LL);QCOMPARE(calculate(person(),days,{2024,3,1},{},{2025,1,1}).unpaidDays,2);}
 void futureAndEmployment(){auto p=person();p.joined={2026,4,12};auto days=QVector<Period>{period({2026,4,1},{2026,4,30})};auto pay=calculate(p,days,{2026,4,1},{},{2026,4,15});QCOMPARE(pay.unpaidDays,4);QVERIFY(qAbs(pay.accrued-30.0/12*4/30)<0.00001);QCOMPARE(calculate(p,days,{2026,5,1},{},{2026,4,15}).unpaidDays,0);}
 void stableIdsRoundingAndCap(){auto p=person();Person other=p;other.id="OTHER";auto days=QVector<Period>{period({2026,4,1},{2026,4,3})};QCOMPARE(calculate(other,days,{2026,4,1},{},{2026,5,1}).unpaidDays,0);p.salary=123456;Rules r;r.method="Fixed";auto pay=calculate(p,days,{2026,4,1},r,{2026,5,1});QCOMPARE(pay.deduction,9259LL);QCOMPARE(calculate(p,days,{2026,4,1},r,{2026,5,1}).net,pay.net);r.dailyPercent=75;pay=calculate(p,days,{2026,4,1},r,{2026,5,1});QCOMPARE(pay.percent,100.0);QCOMPARE(pay.net,0LL);}
 void missingSalaryAndAuthorization(){auto p=person();p.salarySet=false;QString e;QVERIFY(!StaffPayrollUi::writePayslip("unconfigured.pdf",calculate(p,{},QDate(2026,4,1),{}),{},e));AppSession::clear();QVERIFY(!saveCompensation(p.id,1000,30,e));QVERIFY(!saveRules({},e));}
 void messageEncoding(){auto data=StaffMail::message("hr@example.com","person@example.com","Leave confirmation","Hello\n.Name\nUTF-8: é");QVERIFY(data.contains("Content-Transfer-Encoding: base64"));QVERIFY(data.endsWith(".\r\n"));QVERIFY(StaffMail::message("hr@example.com\r\nBcc: other@example.com","p@example.com","Test","x").isEmpty());QVERIFY(StaffMail::message("hr@example.com","p@example.com","x\nBcc: a","x").isEmpty());}
 void tlsRequired(){
   QVERIFY2(QSslSocket::supportsSsl(),"Qt TLS backend is missing");
   QTcpServer server;QVERIFY(server.listen(QHostAddress::LocalHost,0));QByteArray received;int step=0;
   connect(&server,&QTcpServer::newConnection,&server,[&]{auto *client=server.nextPendingConnection();client->write("220 Test TLS server\r\n");connect(client,&QTcpSocket::readyRead,&server,[&,client]{auto bytes=client->readAll();received+=bytes;if(step==0){++step;client->write("250-localhost\r\n250 STARTTLS\r\n");}else if(step==1){++step;client->write("220 Begin TLS\r\n");}else client->disconnectFromHost();});});
   StaffMail::Settings settings;settings.host="127.0.0.1";settings.port=server.serverPort();settings.sender="hr@example.com";settings.username="fixture";settings.password="never-send-plaintext";
   StaffMail::SmtpJob job;QSignalSpy spy(&job,&StaffMail::SmtpJob::finished);job.start(settings,"staff@example.com","Test","Test");QTRY_COMPARE_WITH_TIMEOUT(spy.size(),1,5000);QVERIFY(!spy[0][0].toBool());QVERIFY(!received.contains("AUTH LOGIN"));QVERIFY(!received.contains(settings.password.toUtf8().toBase64()));
 }
 void smtp_data(){QTest::addColumn<int>("mode");QTest::newRow("accepted")<<0;QTest::newRow("auth-rejected")<<1;QTest::newRow("disconnect-after-data")<<2;}
 void smtp(){QFETCH(int,mode);QTcpServer server;QVERIFY(server.listen(QHostAddress::LocalHost,0));auto received=std::make_shared<QByteArray>();auto step=std::make_shared<int>(0);auto buffer=std::make_shared<QByteArray>();
   connect(&server,&QTcpServer::newConnection,&server,[&]{auto *client=server.nextPendingConnection();client->write("220 Local test server\r\n");connect(client,&QTcpSocket::readyRead,&server,[=]{*buffer+=client->readAll();while(buffer->contains('\n')){int end=buffer->indexOf('\n');auto line=buffer->left(end+1);buffer->remove(0,end+1);if(*step>=7){*received+=line;if(line==".\r\n"){if(mode==2)client->disconnectFromHost();else client->write("250 Accepted\r\n");*step=99;}continue;}switch((*step)++){case 0:client->write("250-localhost\r\n250 AUTH LOGIN\r\n");break;case 1:client->write("334 username\r\n");break;case 2:client->write("334 password\r\n");break;case 3:client->write(mode==1?"535 Authentication failed\r\n":"235 Authentication OK\r\n");break;case 4:client->write("250 Sender OK\r\n");break;case 5:client->write("250 Recipient OK\r\n");break;case 6:client->write("354 Send message\r\n");break;}
   }});});
   // Handle DATA separately from the six envelope/authentication responses.
   connect(&server,&QTcpServer::newConnection,&server,[]{});
   StaffMail::Settings settings;settings.host="127.0.0.1";settings.port=server.serverPort();settings.sender="hr@example.com";settings.username="test";settings.password="fixture";
   StaffMail::SmtpJob job;job.localTest=true;QSignalSpy spy(&job,&StaffMail::SmtpJob::finished);
   // The DATA prompt is recognized in the captured stream before body collection.
   job.start(settings,"staff@example.com","Leave confirmation","Approved from 01 Apr to 03 Apr.");QTRY_COMPARE_WITH_TIMEOUT(spy.size(),1,5000);QCOMPARE(spy[0][0].toBool(),mode==0);QCOMPARE(spy[0][1].toBool(),mode==2);if(mode==0)QVERIFY(received->contains("Subject: =?UTF-8?B?"));
 }
 void oracleRoundTrip(){const QString password=qEnvironmentVariable("SKYSENSE_TEST_DB_PASSWORD");if(password.isEmpty())QSKIP("Set SKYSENSE_TEST_DB_PASSWORD for Oracle integration.");auto &connection=Connection::createInstance();QVERIFY2(connection.createConnection(password),qPrintable(connection.lastConnectionError()));QString e;Snapshot before;QVERIFY2(load(before,e),qPrintable(e));QVERIFY2(AppSession::signIn("admin@skysense.com",qEnvironmentVariable("SKYSENSE_TEST_ADMIN_PASSWORD"),e),qPrintable(e));auto db=QSqlDatabase::database();QVERIFY(db.transaction());auto rollback=qScopeGuard([&]{db.rollback();AppSession::clear();});const QString key="PAYTEST-"+QUuid::createUuid().toString(QUuid::WithoutBraces);
   QSqlQuery q;q.prepare("INSERT INTO PERSONNEL(STAFF_KEY,NOM,PRENOM,EMAIL,FONCTION,STATUT,DATE_ENTREE,DATE_DEBUT_INDISPONIBILITE,DATE_FIN_INDISPONIBILITE) VALUES(?,?,?,?,?,'Active',DATE '2020-01-01',DATE '2026-04-01',DATE '2026-04-03')");for(auto value:QStringList{key,"Fixture","Payroll","payroll.fixture@example.com","Staff"})q.addBindValue(value);QVERIFY2(q.exec(),qPrintable(q.lastError().text()));QVERIFY2(saveCompensation(key,3000000,30,e),qPrintable(e));Snapshot after;QVERIFY2(load(after,e),qPrintable(e));Period found;bool exists=false;for(auto p:after.periods)if(p.id==key){found=p;exists=true;}QVERIFY(exists);QVERIFY2(classify(found,"Absence",true,e),qPrintable(e));QVERIFY2(load(after,e),qPrintable(e));for(auto p:after.periods)if(p.id==key){QCOMPARE(p.kind,QString("Absence"));QVERIFY(p.paid);found=p;}QVERIFY(!claimEmail(found,e));QVERIFY2(classify(found,"Leave",false,e),qPrintable(e));QVERIFY2(claimEmail(found,e),qPrintable(e));QVERIFY(!claimEmail(found,e));QVERIFY2(emailResult(found,"Sent","",e),qPrintable(e));QVERIFY(!claimEmail(found,e));
   q.prepare("UPDATE PERSONNEL SET NOM=NOM WHERE STAFF_KEY=?");q.addBindValue(key);QVERIFY(q.exec());QVERIFY2(load(after,e),qPrintable(e));for(auto p:after.periods)if(p.id==key)QCOMPARE(p.emailState,QString("Sent"));
   StaffMail::Settings mail;mail.password="temporary-test-password";QVERIFY2(StaffMail::saveSettings(mail,e),qPrintable(e));QCOMPARE(StaffMail::settings().password,mail.password);AppSession::clear();QVERIFY(StaffMail::settings().password.isEmpty());QVERIFY2(AppSession::signIn("admin@skysense.com",qEnvironmentVariable("SKYSENSE_TEST_ADMIN_PASSWORD"),e),qPrintable(e));QVERIFY(StaffMail::settings().password.isEmpty());
   QVERIFY(db.rollback());QVERIFY2(load(after,e),qPrintable(e));QCOMPARE(after.people.size(),before.people.size());
 }
 void renderedScreens(){QString out=qEnvironmentVariable("SKYSENSE_TEST_ARTIFACTS");if(out.isEmpty())QSKIP("Set SKYSENSE_TEST_ARTIFACTS to render screenshots.");QDir().mkpath(out);auto s=fixture();s.people[0].id="126";for(auto &period:s.periods)if(period.id=="TEST-A")period.id="126";auto pay=calculate(s.people[0],s.periods,{2026,4,1},s.rules,{2026,5,1});QString e;QVERIFY2(StaffPayrollUi::writePayslip(out+"/payslip-example.pdf",pay,s.rules,e),qPrintable(e));
   for(bool dark:{false,true}){AppTheme::instance()->setDark(dark);QString suffix=dark?"dark":"light";QVector<QDialog*> windows{StaffPayrollUi::statisticsDialog(nullptr,s,"126",{2026,4,1}),StaffPayrollUi::emailDialog(nullptr,s,"126"),StaffPayrollUi::payslipDialog(nullptr,s,"126",{2026,4,1})};QStringList names{"statistics","email","payslip"};for(int i=0;i<windows.size();++i){auto *d=windows[i];if(i==0){auto *grid=d->findChild<QTableWidget*>("payrollTable");QVERIFY(grid);QCOMPARE(grid->item(0,0)->text(),QString("STF-126"));QCOMPARE(grid->item(0,0)->data(Qt::UserRole).toString(),QString("126"));}if(i==2){auto *combo=d->findChild<QComboBox*>("payslipPerson");QVERIFY(combo);QVERIFY(combo->currentText().endsWith("STF-126"));QCOMPARE(combo->currentData().toString(),QString("126"));}d->show();QTest::qWait(200);QVERIFY(d->grab().save(out+"/"+names[i]+"-"+suffix+".png"));QVERIFY(d->findChild<QDialogButtonBox*>());d->close();delete d;}}
 }
};
QTEST_MAIN(PayrollTests)
#include "payroll.moc"
