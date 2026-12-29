SKYSENSE — KIT D'INTEGRATION ARDUINO + ORACLE
============================================

Contenu
-------
Application/ : application Windows compilee (apres le build final).
Qt_Source/   : code source Qt, avec le panneau Arduino dans le dashboard.
Arduino/     : firmware Uno avec ecran LCD et capteurs.
Database/    : migration additive pour enregistrer les mesures Oracle.

Ce que fait l'integration
-------------------------
Le dashboard lit les lignes serie envoyees par l'Arduino, affiche temperature,
humidite, pluie et vitesse en RPM, puis enregistre chaque lecture valide dans la table
RELEVE_METEO pour la station choisie. Le tableau affiche les 20 dernieres
mesures de cette station. La date de derniere mise a jour de STATION est aussi
actualisee dans la meme transaction Oracle.

Prerequis du PC
---------------
- Windows 64 bits.
- Oracle Database installee localement, ou acces reseau a une base Oracle.
- Pilote Oracle ODBC 64 bits et DSN ODBC nomme SKYSENSE, pointe vers le service
  de la base et le schema utilises par l'application.
- Schema SkySense existant, avec les tables STATION, EQUIPEMENT, PERSONNEL,
  MAINTENANCE, SERVICE, GERER, AFFECTER et REALISER.
- Arduino IDE pour compiler/televerser le firmware; bibliotheques Arduino
  "DHT sensor library" et "Adafruit Unified Sensor".

Oracle n'est pas inclus dans cette archive: l'installateur Oracle est un
composant separe, volumineux, et chaque PC/base necessite sa propre configuration.
Telechargement Oracle Database Free: https://www.oracle.com/database/free/
Guide officiel XE 21c Windows: https://docs.oracle.com/en/database/oracle/database/21/xeinw/installing-oracle-database-xe.html

Preparation Oracle (une seule fois par schema)
----------------------------------------------
1. Sauvegarder la base avant toute migration.
2. Dans SQL Developer, se connecter comme proprietaire du schema de l'application
   (SKYSENSE) et ouvrir Database/01_add_weather_readings.sql.
3. Executer le script avec F5. Il ajoute RELEVE_METEO, son index et la colonne
   VITESSE_RPM si necessaire, sans supprimer les donnees existantes.
4. Verifier que le schema contient au moins une ligne dans STATION; l'app permet
   ensuite de selectionner cette station.
5. Configurer le DSN ODBC 64 bits SKYSENSE sur chaque PC. Pour une base partagee,
   les PC doivent joindre le serveur Oracle sur le reseau; ne pas exposer Oracle
   directement sur Internet.

Les mots de passe et les donnees de votre base ne sont pas fournis dans le kit.
Pour un schema Oracle neuf, un administrateur doit installer le schema SkySense
de votre projet avant cette migration. Les anciens scripts SQL d'exemple ne
font pas partie de cette procedure et certains sont destructifs ou incompatibles.

Branchement du prototype
------------------------
- LCD 2004 parallele: RS=D7, E=D6, D4=D5, D5=D10, D6=D11, D7=D12.
- DHT11 DATA=D4; capteur pluie AO=A0; KY-040 CLK=D2; LEDs verte/rouge=D8/D9.
- Le calcul RPM suppose 20 impulsions par tour; ajuster PULSES_PER_REV au capteur reel.
- Tous les GND doivent etre relies ensemble; Arduino Uno a deux broches GND,
  elles sont communes electriquement. Alimenter les modules en 5V selon leur
  marquage. Verifier chaque module avant branchement; ne jamais relier 5V a GND.
- Le capteur pluie renvoie OUI/NON (pluie detectee ou non), pas une quantite en mm.
- Le capteur de pluie transmet aussi sa valeur brute 0 a 1023 pour faciliter le reglage du seuil.

Lancer
------
1. Installer/configurer Oracle, le pilote ODBC et le DSN SKYSENSE.
2. Executer la migration SQL ci-dessus.
3. Lancer Application/SkySense.exe et se connecter a l'application/Oracle.
4. Ouvrir Dashboard, choisir la station et le port COM de l'Uno, puis Connect Arduino.
5. Les lectures apparaissent dans les cartes et le tableau; elles sont sauvegardees
   dans Oracle. Si la table n'existe pas ou si Oracle est inaccessible, le statut
   du panneau indique l'erreur.

Televerser le firmware efface/remplace le programme actuellement dans l'Uno.
Le kit ne televerse rien automatiquement. Seuls les tests de compilation logicielle
peuvent etre confirmes ici; le branchement physique des capteurs et la connexion
a la base de chaque ami doivent etre verifies sur leur materiel.
