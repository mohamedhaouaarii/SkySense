#pragma once
#include "weatherdata.h"
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QElapsedTimer>
#include <QStringList>

// Dedicated USB identity. Never probe another Uno by writing to its port.
class StationDisplay {
    QSerialPort port;
    QElapsedTimer received, sent, confirmed, pageClock;
    QByteArray last, pending;
    WeatherReading value;
    bool fault = false;
    bool disconnected = false;
    bool dataError = false;
    int previousMissing = 0, twiceMissing = 0, persistentMissing = 0;
    static constexpr double highTemperatureC = 35.0;
    static QByteArray row(const QString &s) { return s.toLatin1().leftJustified(16, ' ', true); }
    static QString number(double n) { return QString::number(n,'f',1); }
public:
    static QString id() { return QStringLiteral("LCD_USB_SERIAL_TO_SET"); }
    StationDisplay() {
        QObject::connect(&port,&QSerialPort::readyRead,&port,[this]{
            pending += port.readAll();
            int n;
            while ((n=pending.indexOf('\n'))>=0) {
                auto reply=pending.left(n);
                pending.remove(0,n+1);
                if(reply.endsWith('\r')) reply.chop(1);
                if(last.size()==32 && reply=="LCD16:"+last) confirmed.restart();
            }
            if(pending.size()>128) pending.clear();
        });
        QObject::connect(&port,&QSerialPort::errorOccurred,&port,[this](auto e){
            if(e!=QSerialPort::NoError && e!=QSerialPort::TimeoutError) fault=true;
        });
    }
    void dataUnavailable() {
        reset();
        dataError = true;
        send(true);
    }
    void reset() {
        dataError = false;
        disconnected = true;
        received.invalidate();
        pageClock.invalidate();
    }
    void update(const WeatherReading &r) {
        if(!received.isValid() || received.elapsed()>=6000) {
            pageClock.restart();
            previousMissing = twiceMissing = 0;
        }
        dataError = false;
        disconnected = false;
        // Require three consecutive missing readings for the same field.
        const int missing = (!r.hasTemperature ? 1 : 0) | (!r.hasHumidity ? 2 : 0)
                          | (r.rain!="OUI" && r.rain!="NON" ? 4 : 0)
                          | (r.speedRpm<0 ? 8 : 0);
        persistentMissing = missing & twiceMissing;
        twiceMissing = missing & previousMissing;
        previousMissing = missing;
        value=r;
        received.restart();
        send(true);
    }
    QByteArray screen() const {
        if(dataError) return row("DONNEES") + row("INDISPONIBLES");
        if(disconnected) return row("CONNEXION PERDUE")+row("Station meteo");
        if(!received.isValid()) return row("SkySense")+row("Attente mesures");
        if(received.elapsed()>=6000) return row("CONNEXION PERDUE")+row("Flux silencieux");
        const auto &v=value;
        const auto slot=pageClock.elapsed()/3000;
        if(v.hasTemperature && v.temperatureC>highTemperatureC && (!persistentMissing || slot%2==0))
            return row("ALERTE TEMP")+row(number(v.temperatureC)+" C > "+QString::number(highTemperatureC)+" C");
        if(persistentMissing) {
            QStringList probes;
            if(persistentMissing & 3) probes << "DHT";
            if(persistentMissing & 4) probes << "Pluie";
            if(persistentMissing & 8) probes << "RPM";
            return row("VERIF CAPTEURS")+row(probes.join("/"));
        }
        const bool dht=v.hasTemperature && v.hasHumidity;
        const bool rain=v.rain=="OUI" || v.rain=="NON";
        const bool rpm=v.speedRpm>=0;
        const int page=slot%3;
        if(page==0) return row(v.hasTemperature?"Temp: "+number(v.temperatureC)+" C":QString("Temp: absente"))
                          +row(v.hasHumidity?"Hum:  "+number(v.humidityPct)+" %":QString("Hum: absente"));
        if(page==1) return row(rain?"Pluie: "+v.rain:QString("Pluie: absente"))
                          +row(rpm?"RPM: "+number(v.speedRpm):QString("RPM: absent"));
        // A valid frame is not proof of the physical health of a probe.
        if(!dht) return row("DHT incomplet")+row("Verifier T / Hum");
        if(!rain || !rpm) return row("Mesure absente")+row(!rain && !rpm?"Pluie et RPM":!rain?"Pluie":"RPM");
        return row("DHT: donnees OK")+row("Pluie + RPM: OK");
    }
    void send(bool force=false) {
        if(!port.isOpen() || fault || port.bytesToWrite()>0) return;
        const auto frame=screen();
        if(!force && frame==last && sent.isValid() && sent.elapsed()<950) return;
        if(port.write("@"+frame+"\n")!=34) { fault=true; return; }
        last=frame;
        sent.restart();
    }
    QString tick() {
        QString name;
        for(const auto &info:QSerialPortInfo::availablePorts()) {
            if(info.serialNumber()!=id()) continue;
            if(!name.isEmpty()) { name.clear(); break; }
            name=info.portName();
        }
        if(port.isOpen() && (fault || port.portName()!=name)) port.close();
        if(name.isEmpty()) return "Station display · Offline";
        if(!port.isOpen()) {
            fault=false;
            confirmed.invalidate(); sent.invalidate(); last.clear(); pending.clear();
            port.setPortName(name);
            port.setBaudRate(9600);
            if(!port.open(QIODevice::ReadWrite)) return "Station display · Port unavailable";
        }
        send();
        return confirmed.isValid() && confirmed.elapsed()<3500?"Station display · Connected":"Station display · Awaiting confirmation";
    }
};
