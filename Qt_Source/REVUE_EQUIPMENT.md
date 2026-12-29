# Revue de la gestion Équipement — 6 décembre 2026

## Base utilisée

La gestion utilise les tables existantes `EQUIPEMENT`, `STATION` et
`PERSONNEL`. La clé primaire reste `IDENTIFIANT_EQUIPEMENT`; `NUMERO_SERIE`
est une valeur unique distincte de la clé primaire. La base contient aussi
la contrainte d'unicité du nom de station et les règles de disponibilité.
Le schéma n'a pas été modifié pendant cette mise à jour.

## Données actuelles

Sur la base Oracle XE `SKYSENSE`, `STATION`, `EQUIPEMENT` et `GERER` contiennent
0 ligne. Les données de test ont été effacées afin que les stations et
équipements réels soient ajoutés plus tard. Aucun exemple ni station virtuelle
n'est chargé par l'interface lorsque la base est vide.

## Vérifications réalisées

- Lecture directe Oracle des huit tables, colonnes et contraintes.
- Confirmation des contraintes d'unicité sur `EQUIPEMENT.NUMERO_SERIE` et
  `STATION.NOM_STATION`.
- Nettoyage des lignes opérationnelles avec conservation du seul compte admin.
- Build Release Qt 6.7.3 / MinGW après l'intégration des modules.

Un build réussi ne remplace pas un essai interactif de chaque formulaire avec
une station réelle. La recherche de remplacement affichera un état vide tant
qu'aucun équipement ni station n'aura été saisi.
