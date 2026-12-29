# SkySense | Equipment et Dashboard

## Démo en une minute

1. Dans Equipment, ajouter une Sky Camera, modèle OV7670, avec un numéro de série unique. Choisir une station et un responsable, puis Assigned et Offline. Pour cette caméra, le statut est saisi manuellement.
2. Sélectionner la caméra et ouvrir Find Replacement. Montrer les deux compteurs de stock interne, sur place et en réserve centrale. Si les deux valent zéro, la fenêtre indique Out of stock.
3. Cliquer sur Compare suppliers. Le programme déduit le modèle et le type. La recherche est automatique.
4. Sélectionner une offre et cliquer sur API response. Montrer la requête GET et l’objet JSON du produit. Open product page permet de comparer avec la fiche du vendeur.

## Questions possibles

**Quelle API utilisez-vous ?**  
L’API publique WooCommerce Store API des boutiques SELI, HobbyStart et Didactico. Qt envoie des requêtes HTTPS GET sans clé payante. Exemple de chemin pour la catégorie caméra
`/wp-json/wc/store/v1/products?search=camera&per_page=30`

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

**Pourquoi le prix affiché sur la carte du fournisseur peut-il être plus bas que celui de la recommandation ?**  
La carte montre le prix fixe le plus bas disponible chez ce fournisseur parmi les résultats reçus. La recommandation donne priorité à la disponibilité puis à la compatibilité avant de comparer les prix. In stock only exclut les produits sans stock confirmé.

## Où montrer le code dans Qt_Source

- equipement/equipmentui.cpp — sélection de la catégorie, fournisseurs, GET, JSON et conversion du prix en millimes.
- Même fichier — classement et filtrage. fenêtre API response. comparaison des offres. stock et comparaison.
- dashboard/dashboardui.cpp — réception série et mise à jour des écrans.
- dashboard/readingchart.h — courbe et gestion des valeurs absentes.
- dashboard/weatherdata.cpp — règles des trois capteurs.
- equipement/monitoring.cpp — notification et sons.

[Documentation WooCommerce](https://developer.woocommerce.com/docs/apis/store-api/resources-endpoints/products/)

