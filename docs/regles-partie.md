# Règles de partie en plus

Deux cases sur l'écran de création, en solo et en réseau. Source : `module/regles.c`.

- **Unlimited Resources** : le joueur récolte comme d'habitude, mais le gisement ne se vide pas. Un arbre doit toujours être abattu avant d'être récolté.
- **40,000 Population** : chaque joueur a 40 000 de population dès le départ, sans maisons, quelle que soit la « Population Limit » choisie. Pour les civilisations dont les unités comptent pour moitié, le jeu double la limite en interne et divise l'affichage : le module fait pareil.

## Pourquoi c'est sûr en ligne

Chaque PC calcule toute la partie. Une règle active chez un seul joueur désynchroniserait la partie.

- Les règles sont dans un octet des options de partie que le jeu recopie et enregistre sans s'en servir. Elles suivent donc les sauvegardes et les parties enregistrées.
- L'hôte les envoie avec les messages d'options du jeu, sous des numéros que le jeu d'origine ignore.
- En arrivant dans le salon, le module se signale à l'hôte avec sa version. Tant qu'un joueur ne s'est pas signalé, l'hôte ne peut ni cocher une règle ni lancer la partie avec elle : un message nomme ce joueur.
- Si le calcul d'une règle change, il faut augmenter `PROTOCOL` dans `regles.c`.

Limite connue : le contrôle porte sur les règles du salon. Pour reprendre à plusieurs une **sauvegarde** faite avec ces règles, tout le monde doit avoir le module, et rien ne le vérifie.

## Désynchronisation du 22/12, pas reproduite

Une partie en ligne à deux joueurs et deux ordinateurs, avec les deux règles, s'est désynchronisée après une vingtaine de minutes. Une partie sans ordinateurs ni règles avait tenu plus de 30 minutes.

Les fichiers `OOS ….log` des deux PC portent sur le même instant, avec le même tirage au hasard et le même nombre d'ordres. Une trentaine d'éléments sur 821 diffèrent, surtout dans une foule de 140 paysans d'un ordinateur, entassés sur un seul gisement, avec des positions qui diffèrent au centième.

Établi :

- Un ordinateur veut une part de sa population maximale en paysans, 200 au plus. Avec 40 000 de population il visait ces 200, et un gisement sans fin ne les disperse jamais. Le module arrête maintenant leur production à partir de 60, le plafond prévu dans les réglages du jeu. Mesuré depuis une sauvegarde où il en avait 112 : il y reste, alors que sans ce plafond il continue de monter (132 au relevé suivant).
- La simulation utilise une multiplication de matrices que le jeu choisit selon le processeur (3DNow!, SSE2, SSE ou calcul classique). Avec deux choix différents, une position change dans la minute. Le module cache 3DNow!, donc tous les processeurs avec SSE2 font le même choix.

Pas établi : que l'un des deux soit la cause. Rejouée dans deux jeux à la fois, la même foule ne diverge pas, même avec un autre joueur local, une autre vue et une souris très active.

## Vérifier

`tests/essai_synchro.py` compare la somme de contrôle du jeu, tour par tour, entre une partie enregistrée et sa relecture.
