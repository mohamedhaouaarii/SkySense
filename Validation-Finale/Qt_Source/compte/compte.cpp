#include "compte.h"
#include <QCryptographicHash>
#include <QRandomGenerator>

namespace {
constexpr int iterationsHash = 20000;
} // namespace

QString Compte::nouveauSel()
{
    QByteArray octets(16, Qt::Uninitialized);
    for (char &octet : octets)
        octet = static_cast<char>(QRandomGenerator::system()->bounded(256));
    return QString::fromLatin1(octets.toHex());
}

QString Compte::hacher(const QString &motDePasse, const QString &sel)
{
    const QByteArray secret = motDePasse.toUtf8();
    QByteArray empreinte = sel.toLatin1() + secret;
    for (int i = 0; i < iterationsHash; ++i)
        empreinte = QCryptographicHash::hash(empreinte + sel.toLatin1() + secret, QCryptographicHash::Sha256);
    return QString::fromLatin1(empreinte.toHex());
}
