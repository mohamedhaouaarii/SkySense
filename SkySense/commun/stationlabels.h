#pragma once
#include <QString>
#include <QRegularExpression>

// A controller name appended by the original import is not a physical location.
inline QString stationLocationLabel(QString location)
{
    static const QRegularExpression suffix(
        QStringLiteral(R"(\s*[-–—·/]\s*Arduino(?:\s+Uno)?(?:\s+R[34])?\s*$)"),
        QRegularExpression::CaseInsensitiveOption);
    location=location.trimmed();
    location.remove(suffix);
    if(location.compare("Arduino Uno",Qt::CaseInsensitive)==0 ||
       location.compare("Arduino",Qt::CaseInsensitive)==0)return QStringLiteral("Station control unit");
    return location.trimmed();
}
