# SkySense — projet complet intégré

Ouvrir **SkySense.pro** dans Qt Creator, sélectionner **Desktop Qt 6.7.3 MinGW 64-bit** et cliquer sur **Exécuter**. Sur le poste de Donia, le projet et son schéma Oracle sont déjà installés.

La connexion utilise la source ODBC **SKYSENSE** et le mot de passe Oracle habituel. Se connecter ensuite avec le compte applicatif Staff existant. Sous **Staff**, sélectionner une fiche puis **Access** pour administrer les comptes. Le menu du profil contient aussi **Manage manager accounts**.

### Connexion Qt / Oracle avec le Singleton de Meyers

Sur le poste qui exécute Qt, ouvrir **Sources de données ODBC (64 bits)** et tester le DSN `SKYSENSE` avec le pilote Oracle 64 bits et l'utilisateur Oracle `SKYSENSE`. Avec Oracle XE 21c installé sur ce poste, le service utilisé est `//localhost:1521/XEPDB1`. Pour une base hébergée ailleurs, utiliser son serveur dans le DSN. Le message `ORA-01017` indique qu'Oracle a refusé l'identification sur ce service.

Comme aux diapositives 23 à 29 de l'atelier, la classe `Connection` a un constructeur privé et interdit la copie. Sa méthode `createInstance()` retourne une référence vers son unique instance statique locale. Avant de construire la fenêtre, `main.cpp` appelle `createConnection()`. Le Singleton ouvre la connexion `QODBC`. Le compte applicatif et les six modules utilisent cette même session Oracle. Le mot de passe Oracle est saisi au lancement.

## Sources

Les modules Stations, Équipement, Maintenance, Services et Dashboard proviennent du [commit d’intégration de l’équipe](https://github.com/mohamedhaouaarii/SkySense/commit/350310f9a53537f66bba53480715471e1de78eb9). Le dossier `staff/` contient les fonctionnalités de l'application locale SkySense-Integrated. Les six modules partagent une fenêtre, un menu, une session et une connexion Oracle.

## Oracle

L'application lit et écrit dans le schéma défini par le [script d’installation Oracle](database/install_integration.sql). Ce schéma contient une copie des fiches et des comptes Staff à la date d’installation ainsi que les données de démonstration de l’équipe. Chaque personne conserve son identifiant Staff et possède une clé numérique pour les affectations des autres modules. Lorsqu'une adresse mail figure dans les deux jeux de données, les informations de la fiche Staff sont conservées. Les vérifications de disponibilité lisent les affectations des tables **AFFECTER** et **REALISER**.

Les deux applications évoluent indépendamment après cette copie. Pour installer sur un autre poste disposant du schéma Staff d'origine **SKYSENSE** (`PERSONNEL`, `PERSONNEL_SEQ`, `STAFF_ACCOUNT`), un DBA peut lancer `database/install_integration.sql` avec F5 sur Oracle XE 21c. Ce script lit les données source et crée un nouveau schéma sans compte de connexion. Il s'arrête si la destination existe déjà.

## Vérification

Pour lancer l’application dans Qt Creator, ouvrir `SkySense.pro` avec la configuration habituelle. Pour construire les tests d’intégration, utiliser le même fichier dans un dossier de compilation séparé et ajouter `CONFIG+=skysense_integration_tests` aux arguments de qmake. Le programme de vérification lit le mot de passe Oracle sur son entrée standard et utilise le même schéma isolé que l'application. Pour vérifier la connexion et la navigation, définir `SKYSENSE_TEST_ADMIN_PASSWORD` dans l'environnement avec le mot de passe du compte administrateur de test. `SKYSENSE_TEST_ADMIN_EMAIL` permet de sélectionner son adresse si elle diffère de `admin@skysense.com`.



## Bootstrap administrator / migration (non-destructive)

The archive includes `database/09_staff_accounts.sql`. Run it **after** installing
`database/install_integration.sql`, with Oracle SQL Developer (Run Script/F5)
connected to the correct PDB as the integrated schema owner or an appropriately
privileged DBA. **Do not rerun `install_integration.sql` on an existing schema**:
it is an initial-install script, not an upgrade. The account migration only
inserts a dedicated active PERSONNEL row when necessary and one administrator
login. It never drops or overwrites existing records, accounts, or passwords.
An existing Administrator role is retained, even when its email differs from
the requested bootstrap email. Conflicting staff or email associations abort
with an explicit error. For fresh databases, the new credentials are
`admin@skysense.com` / `sky123`; change this shared bootstrap password before
production and restrict access to the SQL script because its bootstrap verifier
is embedded in the SQL statement.

The migration expects the integration tables `PERSONNEL`, `STAFF_ACCOUNT` and
its unique single-admin index to already exist. When migrating from a legacy
schema with different tables, back up and adapt the schema first: do not run
the initial-install script over live tables.

## Role/login regression checks

In Qt Creator, configure Qt 6.7.3 MinGW 64-bit and use a separate build with
`CONFIG+=skysense_integration_tests`. Set `SKYSENSE_TEST_ADMIN_PASSWORD` and
feed the **Oracle** password via standard input (not the application password).
Run the integration executable against a test clone. It checks account
creation, each manager role and denied modules, unchanged password on role
change, manager denied account management, inactive account rejection, session
invalidation, administrator navigation, and the Access panel across themes.
Its SQL work is rolled back in cleanup. Also manually verify the sign-out
confirmation in the GUI: the automated test has no sign-out-click assertion.

**Security boundary**: role checks are enforced by the Qt application and its
account SQL; the shared underlying Oracle DB credentials are not separate
per-manager database users. A malicious user with direct access to the shared
Oracle connection could bypass Qt authorization. For production, move privileged
account mutation into a database package or service with exclusive grants and
never distribute a privileged Oracle password to clients.

## Staff form input rules (November 2026)

In the Oracle Staff Add/Edit form, the generated Staff ID is hidden from the form (Oracle still assigns it on save); the CIN label reads `CIN`. First and last name inputs accept Unicode letters, spaces, apostrophes and hyphens; phone input accepts digits only. For new staff records, entering first and last names proposes `firstname.lastname@skysense.com`, while a manually entered email is respected; newly entered/changed emails must follow that pattern. Function is a fixed dropdown, including existing positions and catalog entries. Previously stored field values can be retained unchanged when editing legacy records. No database migration is necessary for these UI-only changes.

## Automatic Staff IDs (Oracle, non-destructive)

When adding a staff member, the Staff ID is hidden in the editor and allocated
from Oracle `PERSONNEL_SEQ` in the form `STF-YYYY-NNN` (e.g. `STF-2026-013`),
using **Oracle's current year** and zero-padding the sequence value to at
least three digits. Once the number reaches 1000, it continues as four digits
so IDs remain unique; the sequence is not reset each year. The existing
`STAFF_PERSONNEL` view maps `ID_PERSONNEL` to `PERSONNEL.STAFF_KEY`, so the
formatted ID is saved in the database, not generated only for the UI.

The internal numeric `PERSONNEL.ID_PERSONNEL` identity key remains unchanged
for relational foreign keys. Existing Staff IDs, accounts and assignments are
not rewritten. No database migration, sequence reset or installation script
is required on the integrated schema. The app skips historical IDs that happen
to collide with a newly generated formatted ID.

Read-only database check (run in SQL Developer):

```sql
SELECT ID_PERSONNEL, STAFF_KEY, NOM, PRENOM
FROM SKYSENSE_MERIEM_STAFF.PERSONNEL
ORDER BY ID_PERSONNEL DESC FETCH FIRST 20 ROWS ONLY;
```


## Staff header background Light/Dark fix

In `staff/staffui.cpp`, the StaffCanvas custom-painted weather background now follows `AppTheme::dark()` instead of being permanently light. In dark mode, the header artwork is attenuated over a navy background (`#101c2e`); in light mode the original pale artwork remains. The canvas connects to the theme change signal for immediate repaint. No SQL migrations or Staff-alert changes.
