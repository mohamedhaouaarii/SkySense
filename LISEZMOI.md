# SkySense - version "Station seule"

Contient uniquement la gestion des stations (aucun login, dashboard ni equipement).

- Ouvrir `SkySense.pro` dans Qt Creator (Qt 6 : widgets, sql, printsupport) puis Build / Run.
- Au demarrage : saisir la source ODBC / utilisateur / mot de passe Oracle (ou annuler pour le mode apercu).
- Base Oracle : `database/skysense_schema_profa.sql` (inchange). Tables utilisees : STATION, GERER, EQUIPEMENT (lecture pour le calcul).

Corrections du formulaire Station (fichier `station/stationui.cpp`) :
- ID auto-incremente PAR ORACLE (sequence SEQ_STATION + trigger TRG_STATION_ID) : STN-01, STN-02...
  Base existante : executer UNE FOIS `database/ajout_id_auto_station.sql` (connecte en SKYSENSE).
  Base neuve : `skysense_schema_profa.sql` contient deja la sequence et le trigger.
- Nom, ville : lettres uniquement (pas de chiffres).
- Type de station : liste deroulante de types definis. Region : liste des gouvernorats de Tunisie.
- Erreurs Oracle traduites en messages clairs (details techniques dans "Show Details").

Modifications recentes (station/stationui.cpp) :
- Recherche / tri : plus d'ID (ni dans le champ de recherche, ni dans "Sort by").
- B3 Export PDF : uniquement "Gestion de la maintenance", sans colonne ID.
- Service : plus de PDF ; la station selectionnee indique dans l'interface (carte "Station situation") si elle doit passer par le service.
- I1 Decision : plus de fichier .txt ; le bouton ouvre une fenetre avec le tableau des stations a traiter (motif, action
  recommandee). Chaque ligne propose une decision enregistree dans Oracle (table STATION, colonnes existantes) :
  Offline -> "Passer en Maintenance" (STATUT=Maintenance) ; Maintenance -> "Remettre en service" (STATUT=Online) ;
  mise a jour ancienne/inconnue -> "Confirmer la mise a jour" (DATE_MISE_A_JOUR = maintenant).
  Boutons "Appliquer la decision" (ligne selectionnee) et "Tout appliquer" ; la liste et la page Stations sont rafraichies.

Nouveau metier (station/stationui.cpp, station/stationdata.cpp) :
- Bouton "Etat d'equipement" : fenetre qui affiche, pour chaque station, chaque equipement (type/modele, emplacement,
  derniere mise a jour de l'equipement = EQUIPEMENT.DATE_DERNIERE_MAJ, en rouge si ancienne) avec son etat
  "Disponible" (STATUT = Online) ou "Non disponible" (Maintenance / Offline), filtre par station et compteurs.
- Affectation manuelle : selectionner un equipement puis "Marquer disponible" (UPDATE STATUT='Online') ou
  "Marquer non disponible" (UPDATE STATUT='Offline') ; DATE_DERNIERE_MAJ est mise a jour.
- "Appliquer les regles" : un equipement Online passe en Offline (non disponible) si sa station est Offline
  et/ou si sa derniere mise a jour est absente ou plus ancienne que N jours (regles cochables).
- Apres chaque changement, la disponibilite (%) des stations est recalculee et la page Stations est rafraichie.
- Aucun changement de schema Oracle : seules les colonnes existantes STATUT et DATE_DERNIERE_MAJ de EQUIPEMENT
  sont modifiees. En mode apercu (sans Oracle), le meme comportement est simule en memoire.
