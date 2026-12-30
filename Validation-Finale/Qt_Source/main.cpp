#include "apptheme.h"
#include "appsession.h"
#include "skysensewindow.h"
#include "connection.h"
#include <QApplication>
#include <QLocale>
#include <QMessageBox>
#include <QParallelAnimationGroup>
#include <QPropertyAnimation>
#include <QScreen>
#include <QSettings>
#include <QStyle>
#include <QTemporaryDir>

#include "equipement.h"
#include "stationdata.h"
#include "maintenancemodel.h"
#include "servicemodel.h"
#include "personnel.h"
#include "staffprofile.h"
#include "dashboarddata.h"
#include <memory>

static int checkOracleReadOnly()
{
    QStringList results;
    bool ok = true;
    auto report = [&](const QString &name, bool success, int count, const QString &error) {
        ok = ok && success;
        results << (success ? QString("%1: OK (%2)").arg(name).arg(count)
                           : QString("%1: FAILED - %2").arg(name, error));
    };
    QString error;
    QVector<StationRecord> stations;
    bool success = StationModel().afficher(&stations, &error);
    report("Stations", success, stations.size(), error);
    error.clear(); QVector<EquipmentRecord> equipment;
    success = Equipement().charger(&equipment, &error);
    report("Equipment", success, equipment.size(), error);
    error.clear(); QVector<Intervention> maintenance;
    success = MaintenanceModel().loadAll(maintenance, &error);
    report("Maintenance", success, maintenance.size(), error);
    error.clear(); QVector<ServiceRecord> services;
    success = ServiceModel().loadAll(services, &error);
    report("Services", success, services.size(), error);
    Personnel personnel;
    std::unique_ptr<QSqlQueryModel> staff(personnel.afficher());
    if (staff) while (staff->canFetchMore()) staff->fetchMore();
    report("Staff", bool(staff), staff ? staff->rowCount() : 0, personnel.derniereErreur());
    error.clear(); QHash<QString,QList<bool>> permissions; QList<Staff::AuditEntry> history;
    success = StaffProfile::load(permissions, history, error);
    report("Staff profiles", success, permissions.size(), error);
    error.clear(); DashboardSnapshot snapshot;
    success = loadDashboardSnapshot(Connection::createInstance().database(), &snapshot, &error);
    report("Dashboard", success, snapshot.equipment, error);
    const QString message = QString("Read-only test: no data was modified.\n\n") + results.join("\n");
    if (ok) QMessageBox::information(nullptr, "SkySense Oracle diagnostic", message);
    else QMessageBox::warning(nullptr, "SkySense Oracle diagnostic", message);
    return ok ? 0 : 2;
}

#include "planmail.h"
int main(int argc, char *argv[])
{
    QLocale::setDefault(QLocale(QLocale::English,QLocale::UnitedStates));
    if(argc==2 && QByteArray(argv[1])=="--work-plan-delivery"){QCoreApplication worker(argc,argv);return PlanMail::backgroundMain();}
    QApplication app(argc, argv);
    app.setApplicationName("SkySense");
    app.setApplicationDisplayName("SkySense");
    app.setOrganizationName("CoreVision");
    QSettings preferences;
    if (!preferences.contains("integration/preferencesCopied")) {
        QSettings existing("CoreVision","SkySense");
        for (const QString &key:existing.allKeys())
            if (key=="appearance/darkMode" || key.startsWith("Staff/Effectifs/"))
                if (!preferences.contains(key)) preferences.setValue(key,existing.value(key));
        preferences.setValue("integration/preferencesCopied",true);
    }
    app.setStyle("Fusion");
    const bool preview = app.arguments().contains("--preview")
        || app.arguments().contains("--skip-oracle");
    app.setProperty("oraclePreview", preview);
    QTemporaryDir previewData;
    if (preview) {
        if (!previewData.isValid()) return 1;
        app.setProperty("staffStoragePath", previewData.filePath("staff.json"));
    }
    if (!app.arguments().contains("--skip-oracle")) {
        Connection &connection = Connection::createInstance();
        if (!connection.createConnection()) {
            if (!connection.lastConnectionError().isEmpty())
                QMessageBox::critical(nullptr, "Oracle connection", connection.lastConnectionError());
            return 1;
        }
    }
    if (app.arguments().contains("--check-oracle-readonly")) return checkOracleReadOnly();
    AppTheme::instance()->initialize(!preview);
    SkySenseWindow window;
    const QRect available=app.primaryScreen()->availableGeometry();
    QSize targetSize(qMin(window.width(),available.width()-48),qMin(window.height(),available.height()-80));
    targetSize.setWidth(qMax(980,targetSize.width()));
    targetSize.setHeight(qMax(640,targetSize.height()));
    const QRect finalGeometry=QStyle::alignedRect(Qt::LeftToRight,Qt::AlignCenter,targetSize,available);
    QRect startGeometry=finalGeometry;
    startGeometry.translate(0,42);
    window.setGeometry(startGeometry);
    window.setWindowOpacity(0.0);
    window.show();
    auto *intro=new QParallelAnimationGroup(&window);
    auto *fade=new QPropertyAnimation(&window,"windowOpacity",intro);
    fade->setDuration(950); fade->setStartValue(0.0); fade->setEndValue(1.0);
    fade->setEasingCurve(QEasingCurve::OutCubic);
    auto *slide=new QPropertyAnimation(&window,"geometry",intro);
    slide->setDuration(950); slide->setStartValue(startGeometry); slide->setEndValue(finalGeometry);
    slide->setEasingCurve(QEasingCurve::OutCubic);
    intro->start(QAbstractAnimation::DeleteWhenStopped);
    return app.exec();
}
