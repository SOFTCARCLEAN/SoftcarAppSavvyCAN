# Changelog

## 26.12.07

### Nouveautés

- **Autoscroll sur les graphes** : nouvelle case « Autoscroll » dans les fenêtres Graphing et Temporal Graph, mémorisée d'une session à l'autre. Elle est décochée par défaut dans Graphing et cochée dans Temporal Graph.
- **Temporal Graph en direct** : les trames reçues s'affichent au fur et à mesure. Le fond coloré se met à jour à la réouverture de la fenêtre.
- **Chargement en ASC par défaut** : le type « CANalyzer Ascii Log » est présélectionné. Si la lecture ne donne rien, le format est détecté automatiquement. Pour parcourir d'autres extensions, changer de type dans la liste.

### Corrections

- Le suivi de la fin du graphe se cale sur la donnée la plus récente de toutes les courbes visibles, et non plus sur la dernière courbe ajoutée.
- Affichage du temps en horloge : les points ajoutés en direct ne sont plus arrondis à la seconde (tracé en escalier).
- Chargement ASC : la première trame d'un fichier enregistré par SavvyCAN n'est plus perdue.
