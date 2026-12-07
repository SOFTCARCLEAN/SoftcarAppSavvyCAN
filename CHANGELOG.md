# Changelog

## 26.12.07-1

### Nouveautés
- **Panneau de droite redimensionnable** : faites glisser la séparation entre le tableau des trames et le panneau (boutons et filtres). La largeur choisie est mémorisée.
- **Filtre des trames** : défilement horizontal pour lire les noms longs, les cases à cocher restent en place.
- **Version macOS** (`.dmg`), en plus de l'installateur Windows. Mac Intel, ou Apple Silicon via Rosetta. L'application n'est pas signée par Apple : au premier lancement, autorisez-la dans *Réglages Système → Confidentialité et sécurité*.

### Corrections
- **Affichage « System Clock »** :
  - le réglage s'applique tout de suite aux connexions déjà ouvertes (il fallait les rouvrir) ;
  - les horodatages relatifs (anciens fichiers, trames normalisées) ne sont plus décalés du fuseau horaire ;
  - un « Normalize Frame Timing » ne décale plus la capture suivante après « Clear Frames ».

## 26.12.07

### Nouveautés

- **Autoscroll sur les graphes** : nouvelle case « Autoscroll » dans les fenêtres Graphing et Temporal Graph, mémorisée d'une session à l'autre. Elle est décochée par défaut dans Graphing et cochée dans Temporal Graph.
- **Temporal Graph en direct** : les trames reçues s'affichent au fur et à mesure. Le fond coloré se met à jour à la réouverture de la fenêtre.
- **Chargement en ASC par défaut** : le type « CANalyzer Ascii Log » est présélectionné. Si la lecture ne donne rien, le format est détecté automatiquement. Pour parcourir d'autres extensions, changer de type dans la liste.

### Corrections

- Le suivi de la fin du graphe se cale sur la donnée la plus récente de toutes les courbes visibles, et non plus sur la dernière courbe ajoutée.
- Affichage du temps en horloge : les points ajoutés en direct ne sont plus arrondis à la seconde (tracé en escalier).
- Chargement ASC : la première trame d'un fichier enregistré par SavvyCAN n'est plus perdue.
