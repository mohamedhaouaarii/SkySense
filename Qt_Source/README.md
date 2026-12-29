# SkySense — application intégrée à la base Oracle existante

Lire [LISEZ_MOI_ORACLE.txt](LISEZ_MOI_ORACLE.txt) avant le premier lancement.

- Projet Qt : `SkySense.pro`
- Exécutable final : `../Application_Executable/SkySense_Final.exe`
- La connexion est centralisée dans le Singleton `Connection` et utilise la source ODBC 64 bits `SKYSENSE`.
- Les exports PDF sont disponibles dans les modules concernés.

La base existante n'a reçu aucune modification de structure. Les enregistrements
de test des sept tables opérationnelles ont été supprimés; seul le compte
administrateur `admin@skysense.com` est conservé dans `PERSONNEL`. Les scripts
SQL d'exemple et de migration ne doivent pas être exécutés sur cette base.

Les champs que le schéma ne peut pas enregistrer sont désactivés dans les
formulaires Maintenance et Services. Voir le fichier de démarrage pour le détail.
