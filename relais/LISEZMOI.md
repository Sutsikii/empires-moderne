# Jouer entre potes avec un code

Un joueur héberge depuis le menu du jeu et donne son code à six chiffres. Les autres le tapent, et c'est parti. Personne n'ouvre de port chez soi et personne n'installe de VPN : seul le relais doit être joignable depuis Internet.

**État : prototype.** Testé avec le vrai module réseau du jeu et des joueurs simulés, pas encore dans une vraie partie.

## Pour jouer

1. Chaque joueur a le jeu, avec `d3d8.dll` et `SansBord.ini` à côté de `Empires_DMW.exe`.
2. Dans `SansBord.ini`, `Relais=` contient l'adresse du relais. Elle est la même pour tout le monde, donc un joueur peut donner son `SansBord.ini` aux autres.
3. L'hôte crée une partie réseau. « Show my IP address » affiche son code, qui reste le même d'une fois sur l'autre.
4. Les autres choisissent « Join By IP Address » et tapent ce code.

Si l'hôte s'en va, le jeu choisit un nouvel hôte et les autres le rejoignent par le relais.

## Installer le relais

Il faut une machine allumée pendant les parties, avec le port **33330 ouvert en UDP et en TCP**.

```sh
cd relais
docker compose up -d --build
```

Sans Docker : `python3 relais.py` (Python 3.9 ou plus, aucune dépendance).

`MOT_DE_PASSE` (16 caractères au plus) réserve le relais à ceux qui ont la même valeur dans `SansBord.ini`. Il circule en clair : n'y mets pas un mot de passe que tu utilises ailleurs.

## Ce que le relais permet, et rien d'autre

- Il ne fait suivre des données qu'entre deux joueurs de la même partie.
- Chez un joueur, un paquet reçu ne peut aller que vers les ports du jeu, jamais vers un autre programme.
- Le nombre de joueurs, le débit et les essais de codes sont limités.
- Les données du jeu ne sont pas chiffrées, comme dans le jeu d'origine.

Le protocole est décrit en tête de `relais.py`, et le côté joueur dans `module/potes.c`. Tests : `cd relais && python3 -m unittest`.
