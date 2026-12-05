#ifndef STATIONDATA_H
#define STATIONDATA_H

#include <QString>
#include <QVector>

// Pure C++ model for the STATION entity. Database statements stay outside the UI.
struct StationRecord {
    QString id;
    QString name;
    QString type;
    QString cityRegion;
    int equipment = 0;
    int availability = 0;
    QString status;
    QString lastUpdate;
};

// Etat d'un equipement rattache a une station (lecture seule, aucune colonne ajoutee en base).
// Rattachement : STATION -GERER- PERSONNEL -SUIVRE- EQUIPEMENT.
// Un equipement est "disponible" quand son STATUT Oracle est Online (meme regle que la disponibilite
// de la page Stations), sinon "non disponible".
struct EquipmentStateRecord {
    QString stationId;
    QString equipmentId;
    QString type;
    QString model;
    QString location;
    QString status;
    QString lastUpdate;   // EQUIPEMENT.DATE_DERNIERE_MAJ (yyyy-MM-dd HH:mm:ss), vide si inconnue
    bool available = false;
};

class StationModel final {
public:
    // Equipements de toutes les stations avec leur etat (disponible / non disponible).
    bool etatEquipements(QVector<EquipmentStateRecord> *records, QString *error = nullptr) const;
    // Affecte l'etat d'un equipement : disponible -> STATUT 'Online', non disponible -> 'Offline'
    // (colonnes existantes de EQUIPEMENT, aucun changement de schema).
    bool modifierEtatEquipement(const QString &equipmentId, bool available,
                                QString *error = nullptr) const;
    // Regles automatiques : un equipement Online passe en 'Offline' (non disponible) si
    //  - stationHorsLigne : une station qui le concerne est Offline ;
    //  - miseAJourAncienne : sa DATE_DERNIERE_MAJ est absente ou plus vieille que 'jours' jours.
    // changed recoit le nombre d'equipements modifies.
    bool appliquerReglesEquipements(bool stationHorsLigne, bool miseAJourAncienne, int jours,
                                    int *changed = nullptr, QString *error = nullptr) const;
    // Decision I1 : applique la decision a une station dans Oracle. newStatus non vide -> le STATUT
    // change (Online / Maintenance / Offline) ; dans tous les cas DATE_MISE_A_JOUR est mise a l'instant.
    bool changerStatutStation(const QString &stationId, const QString &newStatus,
                              QString *error = nullptr) const;
    bool ensureSchema(QString *error = nullptr) const;
    bool afficher(QVector<StationRecord> *records, QString *error = nullptr) const;
    // L'identifiant est genere par Oracle (sequence SEQ_STATION + trigger TRG_STATION_ID) ;
    // generatedId, s'il est fourni, recoit l'identifiant attribue.
    bool ajouter(const StationRecord &record, QString *error = nullptr,
                 QString *generatedId = nullptr) const;
    bool modifier(const StationRecord &record, const QString &originalId,
                  QString *error = nullptr) const;
    // Nombre de membres du personnel qui gerent la station (lignes GERER).
    bool nombreGestionnaires(const QString &stationId, int *count, QString *error = nullptr) const;
    // Supprime la station et ses lignes GERER (meme transaction) ; le personnel est conserve.
    bool supprimer(const QString &stationId, QString *error = nullptr) const;
};

#endif // STATIONDATA_H
