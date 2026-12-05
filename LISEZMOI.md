# SkySense - version "Station seule"

Contient la gestion des stations (CRUD), l'etat des equipements lies aux stations, les statistiques et la decision I1 (aucun login ni dashboard).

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
- I1 Decision : plus de fichier .txt ; le bouton ouvre une fenetre avec le tableau des stations a traiter (motif, resume
  des equipements disponibles / indisponibles et action recommandee). Chaque ligne propose une decision enregistree dans
  Oracle (table STATION, colonnes existantes) :
  Offline -> "Passer en Maintenance" (STATUT=Maintenance) ; Maintenance -> "Remettre en service" (STATUT=Online) ;
  mise a jour ancienne/inconnue -> "Confirmer la mise a jour" (DATE_MISE_A_JOUR = maintenant).
  Boutons "Appliquer la decision" (ligne selectionnee) et "Tout appliquer" ; la liste et la page Stations sont rafraichies.
- Statistiques regionales : graphique en barres groupees des equipements disponibles (Online) et non disponibles
  (Maintenance / Offline), calcules par region. Les pourcentages sont lisses avec une reference de chaque categorie
  pour eviter 0 % / 100 % lorsque les regions contiennent peu d'equipements. Les nombres A/N sous chaque region
  indiquent les effectifs exacts ; reouvrir Statistiques apres un changement d'etat pour recalculer les barres.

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

## Affectations station-equipement dans un fichier local

- Le bouton **Affectations fichier** ouvre un ecran independant de la base Oracle.
- Les affectations sont enregistrees dans `affectations_station_equipement.json`, sous le dossier de donnees
  utilisateur de l'application (`QStandardPaths::AppDataLocation`). Le chemin complet est affiche dans l'ecran.
- Le fichier contient le nom de la station, le nom/type/modele/emplacement de l'equipement, son etat et la date d'affectation.
- Ajout, modification, suppression avec confirmation, actualisation et ouverture du fichier sont disponibles dans l'ecran.
- La selection de station peut reprendre une station affichee dans l'application, ou le nom peut etre saisi
  manuellement. Le nom de l'equipement sert de cle unique. Cela permet d'utiliser ces affectations sans Oracle ; au demarrage, annuler les demandes de connexion
  Oracle pour ouvrir l'application en mode apercu.
- Ces donnees locales ne modifient pas les tables Oracle `STATION`, `GERER` ou `EQUIPEMENT`.

## Corrections sur la version "stats-equipements-v2"
- Statistiques regionales : pourcentage exact (equipements disponibles / equipements de la region), sans lissage (+1 / +2).
  Les nombres A / N restent affiches sous chaque region. Ajout des cartes "Disponibles" / "Non disponibles" (stations, nombre et %).
- Affectations fichier : le type se choisit dans une liste ; le nom de l'equipement se compose seul (type — modele — emplacement).
- Plus d'identifiant technique a l'ecran (champ ID du formulaire station masque) et le mot "Oracle" retire des messages visibles.
- Etat d'equipement / I1 / statistiques restent calcules avec la base ; le fichier d'affectation est un ecran independant (affichage).
- Affectations fichier : toutes les saisies se font dans des listes (station, type, modele, emplacement, etat) ; le modele est
  propose automatiquement selon le type, et le nom de l'equipement est compose seul (type — modele — emplacement).

## Corrections finales (verification avant remise)
- Fenetre Statistiques : les cartes du haut ne coupent plus les nombres ni les textes (cartes compactes, texte sur plusieurs lignes).
- Statistiques : un equipement lie a plusieurs stations (chemin GERER -> PERSONNEL -> EQUIPEMENT) n'est plus compte deux fois
  (carte "Equipment" et pourcentages par region).
- I1 Decision : le tableau a bien 6 colonnes ; la colonne "Decision a appliquer" s'affiche.
- Modification d'une station : l'UPDATE ne touche plus ID_STATION (cle primaire generee par Oracle et referencee par GERER).
- Station sans region : elle n'apparait plus avec sa ville a la place de la region (filtre et statistiques).
- Suppression d'une station geree : ses lignes GERER sont supprimees avec elle (meme transaction, apres confirmation) ; le personnel est conserve.
- Edit / Delete agissent uniquement sur la ligne reellement selectionnee dans le tableau.
