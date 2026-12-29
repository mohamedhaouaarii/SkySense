#pragma once
#include <QWidget>
#include <functional>
class QPushButton;
class QLabel;
class QTimer;
namespace Monitoring {
class Updates final : public QObject {
    Q_OBJECT
signals:
    void readingSaved();
    void stationDisconnected();
    void synchronized();
    void inventoryRequested(QString status, QString id);
};
Updates *updates();
bool tick(QString *error);
void history(QWidget *parent, const QString &tag={});
QPushButton *bell(QWidget *parent, QWidget *workspace, std::function<void(QString)> navigate);
class Diagnostic final: public QWidget {
    QString tag, station, saved;
    QLabel *reading, *advice;
    QTimer *timer;
    void refresh();
public:
    explicit Diagnostic(QWidget *parent);
    void select(const QString &serial,const QString &location,const QString &status);
};
}
