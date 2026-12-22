# Règles de partie en plus

Deux cases sur l'écran de création, en solo et en réseau. Source : `module/regles.c`.

- **Unlimited Resources** : le joueur récolte comme d'habitude, mais le gisement ne se vide pas. Un arbre doit toujours être abattu avant d'être récolté.
- **40,000 Population** : chaque joueur a 40 000 de population dès le départ, sans maisons, quelle que soit la « Population Limit » choisie.

## Pourquoi c'est sûr en ligne

Chaque PC calcule toute la partie. Une règle active chez un seul joueur désynchroniserait la partie.

- Les règles sont dans un octet des options de partie que le jeu recopie et enregistre sans s'en servir. Elles suivent donc les sauvegardes et les parties enregistrées.
- L'hôte les envoie avec les messages d'options du jeu, sous des numéros que le jeu d'origine ignore.
- En arrivant dans le salon, le module se signale à l'hôte avec sa version. Tant qu'un joueur ne s'est pas signalé, l'hôte ne peut ni cocher une règle ni lancer la partie avec elle : un message nomme ce joueur.
- Si le calcul d'une règle change, il faut augmenter `PROTOCOL` dans `regles.c`.

Limite connue : le contrôle porte sur les règles du salon. Pour reprendre à plusieurs une **sauvegarde** faite avec ces règles, tout le monde doit avoir le module, et rien ne le vérifie.

## Vérifier

`tests/essai_synchro.py` compare la somme de contrôle du jeu, tour par tour, entre une partie enregistrée et sa relecture.
