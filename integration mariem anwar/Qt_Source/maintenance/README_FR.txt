Gestion Maintenance intégrée — schéma Oracle SKYSENSE existant
==============================================================

La page utilise la fenêtre, la session et le Singleton Connection de SkySense.
Le CRUD persiste les colonnes disponibles de MAINTENANCE et les techniciens
dans REALISER; les opérations multi-table sont transactionnelles. Le PDF et
les statistiques utilisent les enregistrements chargés depuis Oracle.

Limite du modèle physique actuel : MAINTENANCE ne contient pas de colonne
ID_STATION ni de lien vers EQUIPEMENT. Elle contient CODE, TITRE, DATE_PREVUE,
DATE_REALISEE, PRIORITE, STATUT, DESCRIPTION et COMPTE_RENDU. Les contrôles
Station et Équipement restent visibles mais désactivés pour éviter de faire
croire qu'ils sont enregistrés. Les dates de fin prévue et de début réel ne
sont pas stockées dans cette table.

Aucun script de migration n'est requis ou lancé. Ne pas ajouter de colonnes
ou de tables à cette base sans validation du modèle physique par l'enseignante.
