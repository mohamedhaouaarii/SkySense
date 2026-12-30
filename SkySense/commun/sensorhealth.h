#pragma once
#include "connection.h"
#include "stationlink.h"
#include "monitoring.h"
#include <QHBoxLayout>
#include <QLabel>
#include <QShowEvent>
#include <QSqlQuery>
#include <QTimer>
#include <array>

// Observations only. The equipment's administrative state remains editable.
class SensorHealth final : public QWidget {
public:
    enum State { Live, Missing, Stale, Stationary, Unavailable, Waiting };
    using States = std::array<State,3>;
    QString signalFor(const QString &tag) const {
        static const QStringList tags{"AR-DHT11","AR-MH-RD","AR-RPM"};
        const int i=tags.indexOf(tag);
        return i<0 ? QString() : boxes[i]->text().section(" · ",1);
    }
    static States evaluate(bool fresh, bool temperature, bool humidity,
                           const QString &rain, double rpm) {
        if (!fresh) return {Stale,Stale,Stale};
        return {temperature && humidity ? Live : Missing,
                rain=="OUI" || rain=="NON" ? Live : Missing,
                rpm<0 ? Missing : rpm==0 ? Stationary : Live};
    }
    explicit SensorHealth(QWidget *parent=nullptr):QWidget(parent) {
        setObjectName("arianaSensorHealth");
        auto *line=new QHBoxLayout(this);
        line->setContentsMargins(0,4,0,4);
        line->setSpacing(8);
        line->addWidget(new QLabel("Ariana · Live signals",this));
        for(auto &box:boxes) {
            box=new QLabel(this);
            box->setAlignment(Qt::AlignCenter);
            box->setWordWrap(true);
            line->addWidget(box,1);
        }
        render({Waiting,Waiting,Waiting});
        connect(Monitoring::updates(),&Monitoring::Updates::synchronized,this,[this]{
            if(isVisible() && (StationLink::recentlyUnplugged() || showingLoss)) refresh();
        });
        timer.setInterval(1000);
        connect(&timer,&QTimer::timeout,this,[this]{ refresh(); });
    }
protected:
    void showEvent(QShowEvent *event) override {
        QWidget::showEvent(event);
        refresh();
        timer.start();
    }
    void hideEvent(QHideEvent *event) override {
        timer.stop();
        QWidget::hideEvent(event);
    }
private:
    QTimer timer;
    bool showingLoss=false;
    std::array<QLabel*,3> boxes{};
    void refresh() {
        showingLoss=StationLink::recentlyUnplugged();
        if(showingLoss){render({Stale,Stale,Stale});return;}
        auto db=Connection::createInstance().database();
        if(!db.isOpen()) { render({Unavailable,Unavailable,Unavailable}); return; }
        QSqlQuery q(db);
        // Oracle's clock avoids skew between the workstation and the database.
        if(!q.exec("SELECT CASE WHEN DATE_RELEVE >= LOCALTIMESTAMP - INTERVAL '6' SECOND "
                   "THEN 1 ELSE 0 END, NVL(TEMPERATURE_C,-999), NVL(HUMIDITE_PCT,-1), "
                   "PLUIE, NVL(VITESSE_RPM,-1), TO_CHAR(DATE_RELEVE,'HH24:MI:SS') FROM "
                   "(SELECT DATE_RELEVE,TEMPERATURE_C,HUMIDITE_PCT,PLUIE,VITESSE_RPM "
                   "FROM RELEVE_METEO WHERE ID_STATION=(SELECT ID_STATION FROM STATION "
                   "WHERE UPPER(TRIM(NOM_STATION))='STATION ARIANA') "
                   "ORDER BY DATE_RELEVE DESC,ID_RELEVE DESC) WHERE ROWNUM=1")) {
            render({Unavailable,Unavailable,Unavailable}); return;
        }
        if(!q.next()) { render({Waiting,Waiting,Waiting}); return; }
        render(evaluate(q.value(0).toInt()==1,q.value(1).toDouble()!=-999,
                        q.value(2).toDouble()>=0,q.value(3).toString(),q.value(4).toDouble()),
               q.value(5).toString());
    }
    void render(const States &states, const QString &time={}) {
        const QStringList names{"DHT11","Rain","Speed"};
        const QStringList labels{"Online","Offline","No signal","0 RPM","DB unavailable","No readings"};
        const QStringList notes{"Valid reading received. This does not verify calibration.",
            "Missing or invalid measurement in the latest station reading.",
            "Station disconnected or readings interrupted. Check the connection and Oracle.",
            "No pulses. Rotate the sensor to check it. A stopped rotor can be normal.",
            "Cannot read the station history from Oracle.","No measurements recorded for Station Ariana."};
        for(int i=0;i<3;++i) {
            auto s=states[i];
            auto *box=boxes[i];
            const auto message=names[i]+" · "+labels[s];
            box->setToolTip(notes[s]+(time.isEmpty()?QString():"\nLast reading: "+time));
            if(box->text()==message) continue;
            box->setText(message);
            const QString ink=s==Live?"#08634a":s==Missing?"#a12234":s==Stationary?"#185899":"#854709";
            const QString fill=s==Live?"#d6f6e9":s==Missing?"#ffe3e7":s==Stationary?"#dfedff":"#fff1cf";
            box->setStyleSheet(QString("QLabel {color:%1;background:%2;border-radius:8px;"
                                       "padding:7px 4px;font-size:12px;font-weight:600;}").arg(ink,fill));
        }
    }
};
