#ifndef COMPTE_H
#define COMPTE_H

#include <QString>

// Password hashing helpers used by workspace sign-in.
class Compte
{
  public:
    static QString nouveauSel();
    static QString hacher(const QString &motDePasse, const QString &sel);
};

#endif // COMPTE_H
