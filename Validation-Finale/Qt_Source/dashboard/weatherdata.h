#pragma once

#include <QDateTime>
#include <QString>
#include <QVector>

struct WeatherStation {
    QString id;
    QString name;
};

struct WeatherReading {
    bool fresh = false;
    QDateTime measuredAt;
    bool hasTemperature = false;
    double temperatureC = 0.0;
    bool hasHumidity = false;
    double humidityPct = 0.0;
    QString rain = QStringLiteral("NA");
    double speedRpm = -1.0;
};

// Oracle persistence for Arduino weather readings.
class WeatherData final {
public:
    static bool syncSensorStatus(QString *error);
    bool stations(QVector<WeatherStation> *records, QString *error = nullptr) const;
    bool insertReading(const QString &stationId, const WeatherReading &reading,
                       QString *error = nullptr) const;
    bool recentReadings(const QString &stationId, QVector<WeatherReading> *records,
                        QString *error = nullptr) const;
};
