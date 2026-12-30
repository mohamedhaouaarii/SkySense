# SkySense | Equipment et Dashboard

## Démo en une minute

1. Dans Equipment, choisir Security Camera et Outdoor surveillance dans Intended use. Saisir IMOU et, si possible, la référence exacte inscrite sur l’appareil. IMOU seul indique une marque. Utiliser un numéro de série unique et renseigner la station. Pour une panne, sélectionner Offline.
2. Ouvrir Find Replacement. Vérifier la station et la réserve centrale puis ouvrir Compare suppliers.
3. Sélectionner une offre. API response montre la requête et les champs utiles de la réponse JSON. View product ou Order on site ouvre la fiche officielle. Vérifier la référence, les caractéristiques et le stock avant toute commande.

## Questions possibles

**Que fait Qt et que fait le fournisseur ?**

Qt prépare des mots-clés à partir du modèle, du type et de la fonction. Les fournisseurs renvoient des produits par HTTPS GET. Qt filtre les réponses. Pour une surveillance extérieure, il cherche une caméra complète avec une indication d’usage extérieur ou un indice IP65 à IP68. Il écarte les modules OV7670, webcams et accessoires. Une référence mentionnée est un indice de correspondance. La compatibilité technique reste à vérifier.

**Quelles API utilisez-vous ?**

Sept catalogues WooCommerce Store API et trois recherches AJAX PrestaShop sont configurés. Exemples de chemins interrogés sans clé payante

- /wp-json/wc/store/v1/products?search=imou&per_page=30
- /recherche?s=imou&ajax=1&resultsPerPage=30

La recherche demande les 30 premiers résultats par mot-clé et par boutique. Certains sites peuvent être inaccessibles. Une absence de résultat ne prouve pas une rupture de stock en Tunisie.

**Comment ajouter un type ?**

Saisir le type directement dans Type et préciser son usage. Il sera proposé tant qu’un équipement enregistré le porte. Le type et l’usage partagent le champ Oracle existant, avec une limite de 50 octets, séparateur inclus.

**D’où viennent les informations ?**  
Oracle fournit le stock interne. Les boutiques fournissent le nom, le prix, la disponibilité et le lien du produit à chaque recherche. Les coordonnées générales des boutiques sont enregistrées dans le code. Une boutique indisponible ne prouve pas une rupture de stock.

**Comment choisissez-vous une offre ?**  
On privilégie les produits disponibles, puis la proximité avec le modèle ou la fonction et enfin le prix fixe croissant en dinars, hors livraison. La recommandation porte sur les résultats reçus. Le technicien vérifie encore le connecteur, la tension et les caractéristiques. Aucun achat automatique.

**Comment fonctionne le suivi ?**  
La carte capteurs envoie une ligne METEO à Qt. Qt la lit, transmet les valeurs au LCD et les enregistre dans Oracle. Après enregistrement, Qt synchronise les états. Le suivi automatique concerne AR-DHT11, AR-MH-RD et AR-RPM à Ariana. Une valeur manquante peut signaler une anomalie. Une mesure de zéro peut être valide. Une absence de signal de plus de six secondes déclenche le statut Offline au prochain contrôle. Le suivi laisse sept secondes au démarrage. Une alerte sonore distingue la panne du rétablissement.

**Pourquoi le graphique comporte-t-il des interruptions ?**  
Le graphique affiche les 20 derniers échantillons au maximum, espacés par ordre de lecture. Un point manquant ou plus de six secondes entre deux mesures interrompt la ligne. Zéro RPM reste une valeur valide. Le mode Table montre les heures et les valeurs.

**Quelle est la différence entre les deux compteurs internes ?**  
At this station indique les appareils compatibles déjà affectés et actifs. Il faut vérifier qu’ils peuvent couvrir le besoin. Central reserve indique les pièces de réserve compatibles. La confirmation précise le changement avant son enregistrement.

## Où montrer le code dans Qt_Source

- equipement/equipmentcatalog.h — types et usages proposés.
- equipement/marketsearch.h — profileFor prépare les termes, searchMarketForReplacement envoie les requêtes, parseOffer lit les réponses, matchOffer filtre et rankOffers classe les offres.
- equipement/equipmentui.cpp — formulaire, comparaison et fenêtre API response.
- equipement/equipement.cpp — lecture et écriture Oracle.

- dashboard/dashboardui.cpp — réception série et mise à jour des écrans.
- dashboard/readingchart.h — courbe et gestion des valeurs absentes.
- dashboard/weatherdata.cpp — règles des trois capteurs.
- equipement/monitoring.cpp — notification et sons.

[Documentation WooCommerce](https://developer.woocommerce.com/docs/apis/store-api/resources-endpoints/products/)


## Validation de la gestion des équipements

1. Choisir un technicien actif dans Responsible technician. La sélection tient compte de la fonction technique ou du rôle Équipement ou Maintenance. Une ancienne affectation reste visible lors de la modification.
2. Sélectionner Offline ou Maintenance. Availability passe à Unavailable. Online indique une connexion et peut rester Unavailable si le matériel est indisponible. Stored désigne une pièce de réserve sans station. Retired conserve la fiche de l’appareil retiré du service.
3. Tester Battery avec Backup power et saisir 12V 7Ah dans Technical specifications. Vérifier la tension, la capacité, puis la chimie et les dimensions sur la fiche fournisseur. Les informations techniques sont conservées entre crochets à la fin de MODELE. La limite est de 100 octets pour l’ensemble. Les valeurs reconnues servent à filtrer les résultats. Les descriptions commerciales peuvent être incomplètes.
4. Ouvrir Find Replacement pour un appareil indisponible affecté à une station. Les pièces internes doivent partager le type, l’usage, le modèle avec les spécifications et l’unité. Les numéros de série doivent être distincts. Une pièce de réserve est affectée à la station après confirmation. Un appareil sur place peut assurer une couverture si le technicien le confirme.
5. Ouvrir Replacement history et rechercher le numéro de série. Le journal des nouveaux remplacements confirmés est conservé sur ce PC dans equipment-replacements.json, dans le répertoire de données Qt de l’utilisateur. Oracle conserve les changements d’inventaire. Le fichier local est indépendant de la transaction Oracle. Consulter une offre Internet ne crée aucune entrée.
6. Comparer les compteurs Equipment et Dashboard. Le total inclut réserve et appareils retirés. Les proportions de fonctionnement les excluent. Les mesures et courbes restent visibles. Operations permet d’ouvrir les modules autorisés. Stations utilise la même connexion en direct que la liste des stations (Ariana, dernière trame de moins de 6 secondes, déconnexion USB prise en compte). Services affiche les retards et travaux en cours. Maintenance indique les interventions prioritaires ouvertes et celles en cours. Staff compte les indisponibilités déclarées pour la journée parmi les comptes actifs. Un compte actif ne prouve pas une présence physique.
