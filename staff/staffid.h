#pragma once
#include <QString>
#include <QRegularExpression>

namespace StaffId {
// Format legacy numeric IDs only for display; database keys must stay unchanged.
inline QString display(const QString &key) {
    static const QRegularExpression numeric("^[0-9]+$");
    return numeric.match(key).hasMatch()?QStringLiteral("STF-")+key.rightJustified(3,QLatin1Char('0')):key;
}
inline qulonglong number(const QString &key,bool *ok) {
    return (key.startsWith("STF-")?key.mid(4):key).toULongLong(ok);
}
}
