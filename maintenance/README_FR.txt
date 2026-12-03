Gestion Maintenance intégrée
============================

La page Maintenance est accessible depuis la barre latérale SkySense. Elle
utilise la session, le thème, la recherche globale et la connexion Oracle
partagés par l'application principale.

Le CRUD en ligne utilise les tables Oracle MAINTENANCE, REALISER, EQUIPEMENT,
STATION et PERSONNEL. L'ajout, la modification et la suppression sont enregistrés dans
Oracle; la suppression retire aussi les affectations REALISER dans la même
transaction. La recherche, les filtres, les exports et les statistiques restent
disponibles.

I2 — Prévision de maintenance : l'écran calcule la prochaine date prévue à
partir de la dernière intervention terminée et de l'intervalle renseigné pour
l'équipement. Dans Equipment → Edit Equipment, configurez l'intervalle en
jours. Dans Maintenance, sélectionnez une intervention puis cliquez
« Predict next date » pour afficher la prévision et, si vous le confirmez,
créer une intervention planifiée dans Oracle.

Chaque intervention est liée à un équipement et à une station Oracle par
MAINTENANCE.IDENTIFIANT_EQUIPEMENT et MAINTENANCE.ID_STATION. Le début et la
fin prévus, le début et la fin réels, le compte rendu, la description et les
techniciens sont enregistrés dans Oracle. La checklist reste locale et n'est
pas enregistrée.

Pour une base Oracle existante, exécutez une fois
database/upgrade_maintenance_links.sql et database/upgrade_maintenance_prediction.sql
avant de lancer l'application. Les
interventions historiques restent conservées; choisissez leur équipement et
leur station lors de leur modification si ces liens manquaient.

Ouvrez SkySense.pro à la racine du projet intégré dans Qt Creator. Le schéma
Oracle et les consignes de connexion sont décrits dans database/NOTES_SCHEMA.md.
