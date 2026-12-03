#include "apptheme.h"
#include "connection.h"
#include "stationui.h"

#include <QApplication>
#include <QIcon>
#include <QInputDialog>
#include <QLineEdit>
#include <QMainWindow>
#include <QMessageBox>
#include <QScreen>
#include <QSettings>

// Connexion Oracle via la source ODBC (meme principe que l'application complete).
// Si elle echoue ou est annulee, la page Stations s'ouvre en mode apercu (donnees temporaires).
static void tryOracleConnection(const QApplication &app)
{
    if (app.arguments().contains("--skip-oracle"))
        return;

    QSettings settings;
    bool accepted = false;
    const QString dsn = QInputDialog::getText(
        nullptr, "Oracle connection", "ODBC data source name:", QLineEdit::Normal,
        settings.value("oracle/dsn", "SKYSENSE").toString(), &accepted).trimmed();
    if (!accepted)
        return;
    const QString userName = QInputDialog::getText(
        nullptr, "Oracle connection", "Oracle user name:", QLineEdit::Normal,
        settings.value("oracle/user", "SKYSENSE").toString(), &accepted).trimmed();
    if (!accepted)
        return;
    const QString password = QInputDialog::getText(
        nullptr, "Oracle connection", "Oracle password:", QLineEdit::Password,
        QString(), &accepted);
    if (!accepted)
        return;

    settings.setValue("oracle/dsn", dsn);
    settings.setValue("oracle/user", userName);

    QString error;
    if (!Connection::createInstance().createConnection(dsn, userName, password, &error)) {
        QMessageBox::warning(nullptr, "Oracle connection failed",
                             "Could not connect through the selected ODBC data source.\n\n" + error
                             + "\n\nThe application will open in preview mode; its sample data remain temporary.");
    }
}

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("SkySense");
    app.setOrganizationName("CoreVision");
    app.setStyle("Fusion");
    AppTheme::instance()->initialize();

    tryOracleConnection(app);

    QMainWindow window;
    window.setWindowTitle("SkySense - Stations");
    window.setWindowIcon(QIcon(":/assets/logo/skysense_logo_login_hd.png"));
    auto *stationPage = new QWidget;
    setupStationUi(stationPage);
    window.setCentralWidget(stationPage);

    const QRect available = app.primaryScreen()->availableGeometry();
    window.resize(qMin(1440, available.width() - 48), qMin(900, available.height() - 80));
    window.show();
    return app.exec();
}
