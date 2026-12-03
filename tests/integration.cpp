#include "skysensewindow.h"
#include "connection.h"
#include "appsession.h"
#include "apptheme.h"
#include "staffaccounts.h"
#include "staffaccountpanel.h"
#include "personnel.h"
#include "staffid.h"
#include "planningpersonnel.h"
#include "stationdata.h"
#include "dashboarddata.h"
#include "equipement.h"
#include "servicemodel.h"
#include "maintenancemodel.h"
#include <QtWidgets>
#include <QtTest>
#include <QScopeGuard>
#include <QSqlQuery>
#include <iostream>
#include <memory>

class Integration : public QObject {
    Q_OBJECT
public:
    QString databasePassword;
private:
    QString adminEmail() const {return qEnvironmentVariable("SKYSENSE_TEST_ADMIN_EMAIL","admin@skysense.com");}
    QString adminPassword() const {return qEnvironmentVariable("SKYSENSE_TEST_ADMIN_PASSWORD");}
private slots:
    void initTestCase() {
        Connection &connection = Connection::createInstance();
        QCOMPARE(&connection, &Connection::createInstance());
        QVERIFY2(connection.createConnection(databasePassword), qPrintable(connection.lastConnectionError()));
        const QStringList sessions = QSqlDatabase::connectionNames();
        QCOMPARE(sessions.size(), 1);
        QCOMPARE(connection.database().connectionName(), QSqlDatabase::database().connectionName());
        QVERIFY(connection.createConnection());
        QCOMPARE(QSqlDatabase::connectionNames(), sessions);
        QSqlQuery q;QVERIFY(q.exec("SELECT SYS_CONTEXT('USERENV','CURRENT_SCHEMA') FROM dual"));QVERIFY(q.next());
        QCOMPARE(q.value(0).toString(),QString("SKYSENSE_MERIEM_STAFF"));
        AppTheme::instance()->initialize(false);
    }
    void cleanup() {QSqlDatabase::database().rollback();AppSession::clear();}
    void cleanupTestCase() {databasePassword.clear();}
    void staffCrudOracle() {
        // Observe commits through a second Oracle session, as SQL*Plus would.
        const QString observerName="StaffCrudObserver";
        auto observerCleanup=qScopeGuard([&]{QSqlDatabase::removeDatabase(observerName);});
        auto observer=QSqlDatabase::addDatabase("QODBC",observerName);
        observer.setDatabaseName("SKYSENSE");observer.setUserName("SKYSENSE");
        QVERIFY2(observer.open(observer.userName(),databasePassword),qPrintable(observer.lastError().text()));
        QSqlQuery seen(observer);
        QVERIFY(seen.exec("ALTER SESSION SET CURRENT_SCHEMA=SKYSENSE_MERIEM_STAFF"));
        QVERIFY(seen.exec("SELECT COUNT(*) FROM PERSONNEL"));QVERIFY(seen.next());
        const int countBefore=seen.value(0).toInt();seen.finish();
        QVERIFY(seen.exec("SELECT STAFF_FORMAT_KEY(1), STAFF_FORMAT_KEY(999), STAFF_FORMAT_KEY(1000) FROM DUAL"));
        QVERIFY(seen.next());QCOMPARE(seen.value(0).toString(),QString("STF-001"));
        QCOMPARE(seen.value(1).toString(),QString("STF-999"));QCOMPARE(seen.value(2).toString(),QString("STF-1000"));seen.finish();
        QCOMPARE(StaffId::display("126"),QString("STF-126"));QCOMPARE(StaffId::display("1"),QString("STF-001"));
        QCOMPARE(StaffId::display("1000"),QString("STF-1000"));
        QCOMPARE(StaffId::display("STF-2025-012"),QString("STF-2025-012"));
        const QString token=QUuid::createUuid().toString(QUuid::Id128);
        const QStringList emails{token+".first@example.com",token+".second@example.com",token+".direct@example.com",token+".duplicate@example.com"};
        auto fixtureCleanup=qScopeGuard([&]{
            for(const auto &email:emails){QSqlQuery q;q.prepare("DELETE FROM PERSONNEL WHERE EMAIL=?");q.addBindValue(email);if(!q.exec())qWarning()<<"Fixture cleanup failed:"<<q.lastError();}
        });
        QString cin;
        for(int attempt=0;attempt<100;++attempt){cin=QString::number(QRandomGenerator::global()->bounded(90000000u)+10000000u);seen.prepare("SELECT 1 FROM PERSONNEL WHERE CIN=?");seen.addBindValue(cin);QVERIFY(seen.exec());if(!seen.next())break;cin.clear();}
        QVERIFY(!cin.isEmpty());seen.finish();
        Personnel first({},cin,"Fixture","First",emails[0],"12345678","Meteorologist","Active",QDate::currentDate());
        QVERIFY2(first.ajouter(),qPrintable(first.derniereErreur()));
        const auto idPattern=QRegularExpression("^STF-[0-9]{3,}$");
        QVERIFY(idPattern.match(first.getId()).hasMatch());
        seen.prepare("SELECT ID_PERSONNEL,STAFF_KEY,NOM,PRENOM,EMAIL FROM PERSONNEL WHERE STAFF_KEY=?");seen.addBindValue(first.getId());
        QVERIFY2(seen.exec(),qPrintable(seen.lastError().text()));QVERIFY(seen.next());
        QVERIFY(seen.value(0).toLongLong()>0);QCOMPARE(seen.value(1).toString(),first.getId());
        QCOMPARE(seen.value(2).toString(),first.getNom());QCOMPARE(seen.value(3).toString(),first.getPrenom());QCOMPARE(seen.value(4).toString(),emails[0]);seen.finish();
        Personnel second({},{},"Fixture","Second",emails[1],"12345678","Meteorologist","Active",QDate::currentDate());
        QVERIFY2(second.ajouter(),qPrintable(second.derniereErreur()));QVERIFY(idPattern.match(second.getId()).hasMatch());
        bool firstOk=false,secondOk=false;const auto firstNumber=StaffId::number(first.getId(),&firstOk),secondNumber=StaffId::number(second.getId(),&secondOk);
        QVERIFY(firstOk && secondOk && secondNumber>firstNumber);
        std::unique_ptr<QSqlQueryModel> rows(first.afficher());QVERIFY2(rows,qPrintable(first.derniereErreur()));
        while(rows->canFetchMore())rows->fetchMore();
        bool found=false;
        for(int i=0;i<rows->rowCount();++i)if(rows->data(rows->index(i,0)).toString()==first.getId()){found=true;QCOMPARE(rows->data(rows->index(i,4)).toString(),emails[0]);}
        QVERIFY(found);rows.reset();
        first.setTelephone("87654321");first.setStatut("Inactive");
        QVERIFY2(first.modifier(),qPrintable(first.derniereErreur()));
        seen.prepare("SELECT TELEPHONE,STATUT FROM PERSONNEL WHERE STAFF_KEY=?");seen.addBindValue(first.getId());QVERIFY(seen.exec());QVERIFY(seen.next());
        QCOMPARE(seen.value(0).toString(),QString("87654321"));QCOMPARE(seen.value(1).toString(),QString("Inactive"));seen.finish();
        Personnel duplicate({},cin,"Fixture","Duplicate",emails[3],{},"Meteorologist","Active",QDate::currentDate());
        QVERIFY(!duplicate.ajouter());QVERIFY2(duplicate.derniereErreur().contains("CIN"),qPrintable(duplicate.derniereErreur()));
        QSqlQuery direct;direct.prepare("INSERT INTO PERSONNEL(NOM,PRENOM,EMAIL,FONCTION,STATUT,DATE_ENTREE) VALUES('Fixture','Direct',?,'Meteorologist','Active',SYSDATE)");direct.addBindValue(emails[2]);
        QVERIFY2(direct.exec(),qPrintable(direct.lastError().text()));direct.finish();
        seen.prepare("SELECT STAFF_KEY FROM PERSONNEL WHERE EMAIL=?");seen.addBindValue(emails[2]);QVERIFY(seen.exec());QVERIFY(seen.next());
        const QString directId=seen.value(0).toString();QVERIFY(idPattern.match(directId).hasMatch());seen.finish();
        QVERIFY2(first.supprimer(first.getId()),qPrintable(first.derniereErreur()));
        seen.prepare("SELECT COUNT(*) FROM PERSONNEL WHERE STAFF_KEY=?");seen.addBindValue(first.getId());QVERIFY(seen.exec());QVERIFY(seen.next());QCOMPARE(seen.value(0).toInt(),0);seen.finish();
        QVERIFY2(second.supprimer(second.getId()),qPrintable(second.derniereErreur()));
        QVERIFY2(first.supprimer(directId),qPrintable(first.derniereErreur()));
        QVERIFY(seen.exec("SELECT COUNT(*) FROM PERSONNEL"));QVERIFY(seen.next());QCOMPARE(seen.value(0).toInt(),countBefore);seen.finish();
        qInfo().noquote()<<"Oracle CRUD verified from independent session; temporary IDs:"<<first.getId()<<second.getId()<<directId<<"; remaining staff:"<<countBefore;
    }
    void modulesAndAssignments() {
        QString error;DashboardSnapshot dashboard;
        QVERIFY2(loadDashboardSnapshot(QSqlDatabase::database(),&dashboard,&error),qPrintable(error));
        QVERIFY(dashboard.available && dashboard.equipment>=8);
        QVector<StationRecord> stations;
        QVERIFY2(StationModel().afficher(&stations,&error),qPrintable(error));QVERIFY(stations.size()>=6);
        std::unique_ptr<QSqlQueryModel> equipment(Equipement().afficher(&error));
        QVERIFY2(equipment && !equipment->lastError().isValid(),qPrintable(error));QVERIFY(equipment->rowCount()>=8);
        QVector<ServiceRecord> services;
        QVERIFY2(ServiceModel().loadAll(services,&error),qPrintable(error));QVERIFY(services.size()>=6);
        QVector<Intervention> jobs;
        QVERIFY2(MaintenanceModel().loadAll(jobs,&error),qPrintable(error));QVERIFY(jobs.size()>=5);
        Personnel personnel;std::unique_ptr<QSqlQueryModel> rows(personnel.afficher());
        QVERIFY2(rows && rows->rowCount()>=13,qPrintable(personnel.derniereErreur()));
        // The same individual is referenced by a numeric department ID and by the original Staff ID.
        QSqlQuery q;QVERIFY(q.exec("SELECT p.STAFF_KEY FROM PERSONNEL p JOIN EQUIPEMENT e ON p.ID_PERSONNEL=e.ID_PERSONNEL WHERE e.IDENTIFIANT_EQUIPEMENT='EQP-001'"));
        QVERIFY(q.next());QCOMPARE(q.value(0).toString(),QString("STF-2025-012"));
        PlanningPersonnel::Bilan result;QDate serviceDay(2026,10,21);
        QVERIFY2(PlanningPersonnel::analyser("MER-002",serviceDay,serviceDay,result,error),qPrintable(error));
        QVERIFY(result.affectations.join(" ").contains("Sensor Calibration"));
        QDate maintenanceDay(2026,10,29);
        QVERIFY2(PlanningPersonnel::analyser("MER-002",maintenanceDay,maintenanceDay,result,error),qPrintable(error));
        QVERIFY(result.affectations.join(" ").contains("Anemometer inspection"));
    }
    void departmentWrites() {
        QString error;
        const QString token="QA-"+QUuid::createUuid().toString(QUuid::Id128).left(12).toUpper();
        StationModel stations;StationRecord station;station.id=token;station.name=token;station.status="Online";
        QVERIFY2(stations.ajouter(station,&error),qPrintable(error));
        auto stationCleanup=qScopeGuard([&]{stations.supprimer(station.id);});
        station.name+=" updated";QVERIFY2(stations.modifier(station,token,&error),qPrintable(error));
        QVERIFY2(stations.supprimer(token,&error),qPrintable(error));stationCleanup.dismiss();
        Equipement equipment;equipment.setId(token);equipment.setSerialNumber(token);
        equipment.setType("Anemometer");equipment.setModel("QA sensor");equipment.setStatus("Online");
        equipment.setUpdated(QDateTime::currentDateTime().toString(Qt::ISODate));equipment.setPersonnelId(1);
        QVERIFY2(equipment.ajouter(&error),qPrintable(error));
        auto equipmentCleanup=qScopeGuard([&]{equipment.supprimer(token);});
        equipment.setModel("Integration test");QVERIFY2(equipment.modifier(token,&error),qPrintable(error));
        QVERIFY2(equipment.supprimer(token,&error),qPrintable(error));equipmentCleanup.dismiss();
        ServiceModel services;QVector<ServiceRecord> serviceRows;
        QVERIFY2(services.loadAll(serviceRows,&error) && !serviceRows.isEmpty(),qPrintable(error));
        ServiceRecord service=serviceRows.first();service.id.clear();service.title=token;service.personnelIds={1};
        QVERIFY2(services.insert(service,&error),qPrintable(error));
        auto serviceCleanup=qScopeGuard([&]{services.remove(service.id);});
        service.title+=" updated";QVERIFY2(services.update(service,&error),qPrintable(error));
        QVERIFY2(services.remove(service.id,&error),qPrintable(error));serviceCleanup.dismiss();
        MaintenanceModel maintenance;QVector<Intervention> jobs;
        QVERIFY2(maintenance.loadAll(jobs,&error) && !jobs.isEmpty(),qPrintable(error));
        Intervention job=jobs.first();job.id.clear();job.databaseId=0;job.title=token;job.technicianId=1;job.technicianIds={1};
        QVERIFY2(maintenance.insert(job,&error),qPrintable(error));
        auto maintenanceCleanup=qScopeGuard([&]{maintenance.remove(job);});
        job.title+=" updated";QVERIFY2(maintenance.update(job,&error),qPrintable(error));
        QVERIFY2(maintenance.remove(job,&error),qPrintable(error));maintenanceCleanup.dismiss();
    }
    void staffAndLogin() {
        QVERIFY2(!adminPassword().isEmpty(), "Set SKYSENSE_TEST_ADMIN_PASSWORD before running the login test.");
        QVERIFY(QSqlDatabase::database().transaction());
        QString error;QVERIFY2(AppSession::signIn(adminEmail(),adminPassword(),error),qPrintable(error));
        const QString token=QUuid::createUuid().toString(QUuid::Id128);
        Personnel member({},{},"Integration","Test",token+"@example.com",{},"Meteorologist","Active",QDate::currentDate());
        QVERIFY2(member.ajouter(),qPrintable(member.derniereErreur()));
        // The public Staff ID is STAFF_KEY; the numeric ID belongs to PERSONNEL.
        QVERIFY(!member.getId().isEmpty());
        QSqlQuery assignedId;assignedId.prepare("SELECT ID_PERSONNEL FROM PERSONNEL WHERE STAFF_KEY=?");
        assignedId.addBindValue(member.getId());QVERIFY(assignedId.exec());QVERIFY(assignedId.next());
        QVERIFY(assignedId.value(0).toLongLong()>0);
        member.setTelephone("12345678");QVERIFY2(member.modifier(),qPrintable(member.derniereErreur()));
        QVERIFY2(StaffAccounts::save(member.getId(),{},member.getEmail(),"Staff",token,error),qPrintable(error));
        StaffAccounts::Account saved;QVERIFY(StaffAccounts::forMember(member.getId(),saved,error));
        QVERIFY(StaffAccounts::save(member.getId(),saved,member.getEmail(),"Equipment",{},error));
        // Every department role has access only to Dashboard and its own module.
        const QStringList roles=StaffAccounts::managerRoles();
        const QStringList modules{"Stations","Equipment","Maintenance","Staff","Services"};
        for (int i=0;i<roles.size();++i) {
            QVERIFY2(AppSession::signIn(adminEmail(),adminPassword(),error),qPrintable(error));
            QVERIFY(StaffAccounts::forMember(member.getId(),saved,error));
            QVERIFY(StaffAccounts::save(member.getId(),saved,member.getEmail(),roles[i],{},error));
            // Blank password during role change must retain the original credential.
            QVERIFY2(AppSession::signIn(member.getEmail(),token,error),qPrintable(error));
            QVERIFY(!AppSession::isAdministrator());
            QVERIFY(AppSession::canOpen("Dashboard"));
            for (int j=0;j<modules.size();++j)
                QCOMPARE(AppSession::canOpen(modules[j]),i==j);
            QVERIFY(!StaffAccounts::save(member.getId(),saved,member.getEmail(),"Staff","newpassword",error));
            QVERIFY(!StaffAccounts::remove(member.getId(),saved,error));
        }
        member.setStatut("Inactive");QVERIFY(member.modifier());
        QVERIFY(!AppSession::stillValid());
        QVERIFY(!AppSession::signIn(member.getEmail(),token,error));
        AppSession::clear();QVERIFY(!AppSession::active());
        QVERIFY(!AppSession::canOpen("Dashboard"));
        QVERIFY(AppSession::signIn(adminEmail(),adminPassword(),error));
        QVERIFY(StaffAccounts::forMember(member.getId(),saved,error));QVERIFY(StaffAccounts::remove(member.getId(),saved,error));
        QVERIFY2(member.supprimer(member.getId()),qPrintable(member.derniereErreur()));
    }
    void staffAccountCreationUi() {
        QVERIFY2(!adminPassword().isEmpty(),"Set SKYSENSE_TEST_ADMIN_PASSWORD before running the account test.");
        QString error;QVERIFY2(AppSession::signIn(adminEmail(),adminPassword(),error),qPrintable(error));
        auto db=QSqlDatabase::database();QVERIFY(db.transaction());
        auto rollback=qScopeGuard([&]{db.rollback();AppSession::clear();});
        QSqlQuery admin;QVERIFY(admin.exec("SELECT ID_PERSONNEL,LOGIN_EMAIL,REVISION FROM STAFF_ACCOUNT WHERE ACCOUNT_ROLE='Administrator'"));
        QVERIFY(admin.next());const QString administratorId=admin.value(0).toString();
        const QString administratorEmail=admin.value(1).toString();const int administratorRevision=admin.value(2).toInt();admin.finish();
        const QString token=QUuid::createUuid().toString(QUuid::Id128);
        Personnel member({},{},"Fixture","Login",token+"@example.com",{},"Meteorologist","Active",QDate::currentDate());
        QVERIFY2(member.ajouter(),qPrintable(member.derniereErreur()));
        StaffAccountPanel panel(nullptr);panel.resize(760,330);
        QFile sheet(":/styles/staff.qss");QVERIFY(sheet.open(QIODevice::ReadOnly));panel.setStyleSheet(QString::fromUtf8(sheet.readAll()));
        panel.selectMember(administratorId,"SkySense Administrator",administratorEmail,true);panel.show();QTest::qWait(60);
        auto *create=panel.findChild<QPushButton*>("saveManagerAccount");QVERIFY(create && create->isVisible() && create->isEnabled());
        QCOMPARE(create->text(),QString("Create login"));QVERIFY(panel.findChild<QLineEdit*>("accountEmail")->isReadOnly());
        for(int attempt=0;attempt<3;++attempt) {
            const bool save=attempt==2;AppTheme::instance()->setDark(attempt!=0);QTest::qWait(40);
            bool opened=false,completed=false;
            QTimer::singleShot(100,&panel,[&]{
                auto *dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
                auto close=qScopeGuard([&]{if(dialog && dialog->isVisible())dialog->reject();});
                QVERIFY(dialog && dialog->objectName()=="staffCreateLoginDialog");opened=true;
                auto *selector=dialog->findChild<QComboBox*>("createLoginMember");QVERIFY(selector);
                QCOMPARE(selector->findData(administratorId),-1);QVERIFY(selector->findData(member.getId())>=0);
                auto *submit=dialog->findChild<QPushButton*>("saveManagerAccount");QVERIFY(submit && !submit->isEnabled());
                selector->setCurrentIndex(selector->findData(member.getId()));
                auto *role=dialog->findChild<QComboBox*>("accountRole");auto *email=dialog->findChild<QLineEdit*>("accountEmail");
                auto *password=dialog->findChild<QLineEdit*>("accountPassword");auto *feedback=dialog->findChild<QLabel*>("accountFeedback");
                QVERIFY(role && email && password && feedback);QCOMPARE(email->text(),member.getEmail());
                QCOMPARE(role->count(),5);for(int i=0;i<role->count();++i)QCOMPARE(role->itemText(i),StaffAccounts::managerRoles()[i]);
                QVERIFY(submit->isEnabled());QCOMPARE(submit->text(),QString("Create login"));
                const auto out=qEnvironmentVariable("SKYSENSE_ACCOUNT_PREVIEW");
                if(!out.isEmpty() && !save){QDir().mkpath(out);QVERIFY(dialog->grab().save(out+QString(attempt?"/create-login-dark.png":"/create-login-light.png")));QVERIFY(panel.grab().save(out+QString(attempt?"/access-admin-dark.png":"/access-admin-light.png")));}
                if(save){role->setCurrentText("Staff");submit->click();QVERIFY(feedback->text().contains("password"));
                    password->setText(token);submit->click();QVERIFY(!dialog->isVisible());}
                completed=true;
            });
            create->click();QVERIFY(opened && completed);
            StaffAccounts::Account created;QVERIFY2(StaffAccounts::forMember(member.getId(),created,error),qPrintable(error));
            QCOMPARE(created.id!=0,save);
        }
        StaffAccounts::Account account;QVERIFY(StaffAccounts::forMember(member.getId(),account,error));
        QCOMPARE(account.email,member.getEmail());QCOMPARE(account.role,QString("Staff"));
        QList<StaffAccounts::LoginCandidate> candidates;QVERIFY(StaffAccounts::membersWithoutLogin(candidates,error));
        for(const auto &candidate:candidates)QVERIFY(candidate.id!=member.getId() && candidate.id!=administratorId);
        QVERIFY(admin.exec("SELECT LOGIN_EMAIL,REVISION FROM STAFF_ACCOUNT WHERE ACCOUNT_ROLE='Administrator'"));QVERIFY(admin.next());
        QCOMPARE(admin.value(0).toString(),administratorEmail);QCOMPARE(admin.value(1).toInt(),administratorRevision);QVERIFY(!admin.next());admin.finish();
        QVERIFY2(AppSession::signIn(member.getEmail(),token,error),qPrintable(error));
        QVERIFY(AppSession::canOpen("Dashboard") && AppSession::canOpen("Staff"));QVERIFY(!AppSession::canOpen("Equipment"));
        QVERIFY(!StaffAccounts::membersWithoutLogin(candidates,error));
        panel.selectMember(member.getId(),"Fixture Login",member.getEmail(),true);QVERIFY(!create->isEnabled());
        member.setStatut("Inactive");QVERIFY(member.modifier());QVERIFY(!AppSession::signIn(member.getEmail(),token,error));
        QVERIFY(db.rollback());
    }
    void windowNavigation() {
        QVERIFY2(!adminPassword().isEmpty(), "Set SKYSENSE_TEST_ADMIN_PASSWORD before running the navigation test.");
        SkySenseWindow window;window.resize(1440,900);window.show();QTest::qWait(80);
        window.findChild<QLineEdit*>("emailInput")->setText(adminEmail());
        window.findChild<QLineEdit*>("passwordInput")->setText(adminPassword());
        window.findChild<QPushButton*>("signInButton")->click();
        QVERIFY(AppSession::isAdministrator());
        auto *pages=window.findChild<QStackedWidget*>("workspaceModulePages");
        auto *sidebar=window.findChild<QWidget*>("servicesSidebar");
        QVERIFY(pages && sidebar);QCOMPARE(pages->count(),6);
        const QStringList names{"Dashboard","Stations","Equipment","Maintenance","Staff","Services"};
        for (int i=0;i<names.size();++i) {
            QPushButton *nav=nullptr;
            for(auto *b:sidebar->findChildren<QPushButton*>()) if(b->property("nav").toBool() && b->text()==names[i])nav=b;
            QVERIFY2(nav && nav->isEnabled(),qPrintable(names[i]));nav->click();QCOMPARE(pages->currentIndex(),i);
            auto *module=qobject_cast<QWidget*>(pages->currentWidget()->property("protectedModuleWidget").value<QObject*>());
            QVERIFY(module && module->isEnabled());QTest::qWait(40);
        }
        window.findChild<QAction*>("manageManagerAccounts")->trigger();QCOMPARE(pages->currentIndex(),4);
        auto *root=window.findChild<QWidget*>("staffRoot");auto *canvas=root->property("staffCanvas").value<QWidget*>();
        QTRY_VERIFY(canvas->findChild<QWidget*>("staffAccountPanel")->isVisible());
        auto *search=window.findChild<QLineEdit*>("workspaceSearch");
        search->setText("STF-126");
        auto *directory=canvas->findChild<QTableWidget*>("staffTable");
        QTRY_COMPARE(directory->rowCount(),1);
        QCOMPARE(directory->item(0,1)->text(),QString("STF-126"));
        QCOMPARE(directory->item(0,1)->data(Qt::UserRole).toString(),QString("126"));
        directory->clearSelection();directory->selectRow(0);
        QVERIFY(canvas->findChild<QLabel*>("staffDetailName")->text()!="No staff selected");
        window.findChild<QAction*>("manageManagerAccounts")->trigger();
        QTRY_VERIFY(canvas->findChild<QWidget*>("staffAccountPanel")->isVisible());
        search->setText("STF-2025-012");QCOMPARE(canvas->findChild<QLabel*>("staffDetailName")->text(),QString("Alex Martin"));
        for(auto *b:canvas->findChildren<QPushButton*>())if(b->property("tab").toBool() && b->text()=="Overview"){b->click();break;}
        AppTheme::instance()->setDark(true);QTest::qWait(50);
        QVERIFY(canvas->findChild<QWidget*>("staffAccountPanel"));
        AppTheme::instance()->setDark(false);QTest::qWait(50);
        // Exercise the actual Staff entry points, including their modal close actions.
        const QStringList reports{"staffAlerteEffectif","exportStaffPdf","staffStatistics"};
        for(const auto &name:reports) {
            auto *trigger=window.findChild<QPushButton*>(name);
            if(!trigger)trigger=canvas->findChild<QPushButton*>(name);
            QVERIFY2(trigger,qPrintable(name));bool opened=false;
            QTimer::singleShot(150,&window,[&]{
                auto *dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
                if(!dialog)return;
                opened=dialog->objectName()==(name=="staffAlerteEffectif"?"staffLeaveDialog":"staffHrDialog");
                dialog->reject();
            });
            trigger->click();QTest::qWait(180);QVERIFY2(opened,qPrintable(name));
        }
        // The existing profile menu provides personal leave access in every module.
        bool leaveOpened=false;
        QTimer::singleShot(100,&window,[&]{
            auto *dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if(!dialog)return;
            leaveOpened=dialog->objectName()=="staffLeaveDialog";
            dialog->reject();
        });
        window.findChild<QAction*>("myLeaveRequests")->trigger();QVERIFY(leaveOpened);
        const auto out=qEnvironmentVariable("SKYSENSE_INTEGRATION_PREVIEW");
        if(!out.isEmpty()) QVERIFY(window.grab().save(out));
        // Log out through the existing profile menu action.
        QTimer::singleShot(100,&window,[]{
            auto *confirmation=qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
            if(confirmation)confirmation->done(QMessageBox::Yes);
        });
        window.findChild<QAction*>("workspaceHeaderSignOutAction")->trigger();
        QVERIFY(!AppSession::active());QVERIFY(window.findChild<QPushButton*>("signInButton")->isVisible());
    }
};
int main(int argc,char **argv) {
    QApplication app(argc,argv);app.setStyle("Fusion");app.setApplicationName("SkySense integration check");
    std::string password;std::getline(std::cin,password);
    Integration checks;checks.databasePassword=QString::fromStdString(password);password.clear();
    return QTest::qExec(&checks,argc,argv);
}
#include "integration.moc"

