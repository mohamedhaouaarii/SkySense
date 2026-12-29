# SkySense | Equipment et Dashboard

**[Projet de validation finale](Validation-Finale/Qt_Source/SkySense.pro)** · [Guide de démonstration](Validation-Finale/Documentation/Guide-API.md)

Ouvrir le projet dans `Validation-Finale/Qt_Source` avec Qt Creator. Le projet à la racine correspond à la version précédente du module.

## Configuration locale

- Kit Desktop Qt 6.7.3 MinGW 64 bits, Release. Les exécutables et bibliothèques compilées sont exclus du dépôt.
- Utiliser le DSN Oracle ODBC 64 bits `SKYSENSE`. Le mot de passe est demandé au démarrage. [Scripts Oracle](Validation-Finale/Database/Oracle) à vérifier selon le schéma existant.
- Copier `Validation-Finale/Application/weather-usb.ini.example` vers `weather-usb.ini` dans le même dossier. Renseigner le numéro de série USB de la carte des capteurs et l’identifiant Oracle de la station.
- Dans [stationdisplay.h](Validation-Finale/Qt_Source/dashboard/stationdisplay.h), remplacer `LCD_USB_SERIAL_TO_SET` par le numéro de série USB de la carte LCD avant compilation. Dans [stationlink.h](Validation-Finale/Qt_Source/commun/stationlink.h), remplacer SENSOR_USB_SERIAL_TO_SET par le numéro USB des capteurs et vérifier que arianaId() correspond à la station en base. Les deux cartes utilisent des ports distincts à 9600 bauds.

## Parcours des mesures

1. [Acquisition](Validation-Finale/Arduino/SkySenseWeatherLCD/SkySenseWeatherLCD.ino) et réception série par [Qt](Validation-Finale/Qt_Source/dashboard/dashboardui.cpp).
2. [Enregistrement Oracle](Validation-Finale/Qt_Source/dashboard/weatherdata.cpp) dans RELEVE_METEO, validation de la transaction et relecture des mesures de la station.
3. Affichage sur le tableau de bord et envoi de la mesure relue à la [carte LCD](Validation-Finale/Arduino/SkySenseDisplay/SkySenseDisplay.ino).

La gestion des équipements et la comparaison des fournisseurs se trouvent dans [equipement](Validation-Finale/Qt_Source/equipement).
