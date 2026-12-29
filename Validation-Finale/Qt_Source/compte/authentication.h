#pragma once

#include <QString>

namespace Authentication {
struct Identity {
    qint64 id = 0;
    int revision = 0;
    QString email, name, role;
};

bool authenticate(const QString &email, const QString &password, Identity &identity, QString &error);
bool current(qint64 id, int revision, const QString &role);
}
