# Connecter SkySense à Oracle et activer le CRUD Maintenance

## Diagnostic de la capture

L'erreur `ORA-00904: "M"."ID_STATION": invalid identifier` signifie que SkySense a déjà atteint Oracle, mais que la table `MAINTENANCE` du schéma utilisé par l'application ne possède pas la colonne `ID_STATION`. Le code charge les interventions avec `MAINTENANCE M LEFT JOIN STATION S ON S.ID_STATION = M.ID_STATION`.

Le SQL de création visible dans SQL Developer décrit la structure attendue; cela ne prouve pas que ce DDL a été exécuté sur la base. Pour la base existante montrée dans la capture, il faut appliquer la migration ci-dessous.

## Mettre à niveau la base existante sans effacer ses données

1. Dans SQL Developer, ouvrez la connexion **SKYSENSE** (la même base où se trouvent vos tables `MAINTENANCE`, `PERSONNEL`, `EQUIPEMENT` et `STATION`). Vérifiez l'utilisateur connecté :

   ```sql
   SELECT USER AS utilisateur, SYS_CONTEXT('USERENV', 'CURRENT_SCHEMA') AS schema_courant
   FROM DUAL;
   ```

   Pour le script fourni, connectez-vous comme propriétaire `SKYSENSE`. Il ajoute les colonnes et contraintes dans ce schéma.

2. Dans le projet, ouvrez `database/upgrade_maintenance_links.sql`.

3. Dans SQL Developer, utilisez **Exécuter le script** (F5), et non l'exécution d'une seule instruction (Ctrl+Entrée). Vérifiez que l'exécution se termine sans erreur. Le script ajoute seulement les colonnes manquantes, deux clés étrangères et des index; il conserve les lignes existantes.

   Cette migration ajoute ou vérifie les colonnes suivantes dans `MAINTENANCE` :

   - `IDENTIFIANT_EQUIPEMENT`
   - `ID_STATION`
   - `DATE_FIN_PREVUE`
   - `DATE_DEBUT_REALISEE`

4. Contrôlez le résultat avec cette requête :

   ```sql
   SELECT COLUMN_NAME, DATA_TYPE
   FROM USER_TAB_COLUMNS
   WHERE TABLE_NAME = 'MAINTENANCE'
     AND COLUMN_NAME IN (
       'IDENTIFIANT_EQUIPEMENT', 'ID_STATION',
       'DATE_FIN_PREVUE', 'DATE_DEBUT_REALISEE', 'DATE_REALISEE'
     )
   ORDER BY COLUMN_NAME;
   ```

   Les cinq colonnes doivent apparaître. Si `ID_STATION` n'apparaît pas, vérifiez que vous avez exécuté le script sur la même connexion et le même schéma que l'application.

5. Testez la requête de lecture utilisée par l'application :

   ```sql
   SELECT M.ID_MAINTENANCE, M.CODE, M.TITRE,
          M.IDENTIFIANT_EQUIPEMENT, M.ID_STATION,
          M.DATE_PREVUE, M.DATE_FIN_PREVUE,
          M.DATE_DEBUT_REALISEE, M.DATE_REALISEE,
          M.PRIORITE, M.STATUT, M.DESCRIPTION, M.COMPTE_RENDU,
          S.NOM_STATION
   FROM MAINTENANCE M
   LEFT JOIN STATION S ON S.ID_STATION = M.ID_STATION
   ORDER BY M.DATE_PREVUE, M.ID_MAINTENANCE;
   ```

   Si cette requête s'exécute, le problème `M.ID_STATION` est corrigé. Revenez dans SkySense et relancez l'application pour recharger les tables.

> **Important :** pour une base déjà remplie, n'exécutez pas `database/skysense_schema_profa.sql` ni `database/creer_tables_et_admin.sql`. Ces scripts réinitialisent les tables. Le bon fichier pour votre cas est `database/upgrade_maintenance_links.sql`.

## Connexion ODBC utilisée par l'application

SkySense utilise Qt `QODBC`. Au démarrage, l'application demande le nom d'une source ODBC, l'utilisateur Oracle et son mot de passe. La capture ORA-00904 montre que l'application a déjà réussi à envoyer une requête à Oracle; le problème affiché est la structure de la table, pas le mot de passe.

Si vous devez configurer la source sur un autre ordinateur :

1. Ouvrez **Sources de données ODBC (64 bits)** de Windows (le projet Qt est compilé en 64 bits).
2. Ajoutez une source avec le pilote Oracle ODBC 64 bits installé sur cet ordinateur.
3. Donnez-lui le nom `SKYSENSE` (ou un autre nom que vous saisirez exactement au démarrage de SkySense).
4. Renseignez le même hôte, port et nom de service/SID que dans la connexion Oracle de SQL Developer, puis utilisez **Test Connection**.
5. Dans SkySense, saisissez ce nom de source, votre compte Oracle (par exemple `SKYSENSE`) et le mot de passe correspondant.

Créer une connexion dans SQL Developer ne crée pas automatiquement une source ODBC Windows. Dans votre capture, cependant, l'erreur ORA reçue par SkySense confirme que la connexion utilisée a atteint un serveur Oracle.

## Tables utilisées par le CRUD Maintenance

- `MAINTENANCE` : création, affichage, modification et suppression de l'intervention, dates, priorité, statut et textes.
- `EQUIPEMENT` : liste des équipements proposés dans le formulaire; les lignes sont reliées via `IDENTIFIANT_EQUIPEMENT`.
- `STATION` : liste des stations; le lien est enregistré dans `ID_STATION`.
- `PERSONNEL` : techniciens actifs, lus par `ID_PERSONNEL`, `PRENOM`, `NOM` et `STATUT`.
- `REALISER` : association entre le technicien et l'intervention (`ID_PERSONNEL`, `ID_MAINTENANCE`).

Les listes Équipement, Station et Technicien se remplissent à partir des lignes existantes dans ces tables. Ajoutez ces données depuis les modules correspondants de SkySense ou dans Oracle avant de créer une intervention. Le CRUD de SkySense valide les clés, enregistre l'intervention et son affectation dans une transaction, puis fait le `COMMIT`.

Après avoir ajouté une intervention depuis l'application, vous pouvez vérifier son enregistrement avec :

```sql
SELECT M.ID_MAINTENANCE, M.CODE, M.TITRE,
       M.IDENTIFIANT_EQUIPEMENT, M.ID_STATION,
       M.DATE_PREVUE, M.DATE_FIN_PREVUE,
       M.DATE_DEBUT_REALISEE, M.DATE_REALISEE,
       M.PRIORITE, M.STATUT
FROM MAINTENANCE M
ORDER BY M.ID_MAINTENANCE DESC;

SELECT R.ID_MAINTENANCE, P.ID_PERSONNEL,
       TRIM(P.PRENOM || ' ' || P.NOM) AS TECHNICIEN
FROM REALISER R
JOIN PERSONNEL P ON P.ID_PERSONNEL = R.ID_PERSONNEL
ORDER BY R.ID_MAINTENANCE DESC;
```

## Prévision de la prochaine date de maintenance (I2)

La prévision utilise la date de fin de la dernière intervention terminée et
l'intervalle de maintenance enregistré pour l'équipement. Pour une base
existante, connectez-vous comme propriétaire `SKYSENSE`, sauvegardez la base,
puis exécutez une seule fois `database/upgrade_maintenance_prediction.sql`
avec **F5**. Le script ajoute une colonne facultative et une contrainte; il ne
supprime aucune intervention ni aucun équipement. Les anciens équipements
gardent un intervalle vide jusqu'à sa configuration.

Dans SkySense, ouvrez **Equipment → Edit Equipment** et renseignez
**Preventive interval** en jours selon les recommandations du fabricant. La
valeur `0` signifie qu'aucun cycle n'est configuré. Dans Maintenance, choisissez
une intervention liée à l'équipement, puis cliquez **Predict next date**. Si
une intervention terminée et un intervalle existent, SkySense affiche la date
estimée et propose de créer une intervention planifiée. La création n'est
enregistrée dans Oracle qu'après confirmation.

Les intervalles du script de création du schéma sont des exemples de démonstration,
pas des conseils techniques pour les équipements réels. Remplacez-les par les
cycles prescrits par leurs fabricants.
