# Empires moderne

Rendre *Empires: Dawn of the Modern World* (2003) agréable à jouer sur un PC d'aujourd'hui, sans toucher à ce qui fait le jeu.

*English: an unofficial modernization project for Empires: Dawn of the Modern World (2003). A small module sits next to your own copy of the game (GOG 1.3) and fixes what aged badly. Issues and pull requests in English are welcome.*

## Le principe

Le jeu d'origine continue de tourner. Un module à nous, posé à côté, corrige ou remplace seulement ce qui gêne. On avance un chantier à la fois, avec un jeu jouable à chaque étape.

Il faut ta propre copie du jeu, version GOG 1.3. **Ce dépôt ne contient aucun fichier du jeu**, ni programme, ni image, ni son, ni code décompilé.

## Où en est-on

Le mode sans bord marche sous Windows 11 en 1920x1080. La correction de la souris figée attend son essai sous Windows. Les autres chantiers écrits restent à valider en jeu.

| Chantier | État |
|---|---|
| Fenêtré sans bord, souris libre | validé sous Windows 11 |
| Écrans larges et mini-carte | validé sous Windows 11 |
| Dézoom jusqu'à trois fois plus loin | validé sous Windows 11 |
| Jeu en ligne avec EE2.eu | marche avec le module, à deux joueurs |
| Règles de partie en plus : ressources infinies, 40 000 de population | marche ; une désynchronisation en ligne, cause pas encore trouvée |
| Mémoire portée à 4 Go | écrit, à valider en jeu |
| Jeu entre potes par code, traduction française | mis de côté |
| Les 5 autres | à faire |

Le détail de chaque chantier est dans [docs/chantiers.md](docs/chantiers.md).

## Ce qu'il y a ici

| Dossier | Contenu |
|---|---|
| `module/` | le module `d3d8.dll` : source en C, réglages, script de compilation |
| `relais/` | jouer entre potes avec un code de partie, sans ouvrir de port (prototype) |
| `installeur/` | le zip à envoyer à un pote : installation en double-clic, et un guide pour son Claude |
| `memoire/` | le script qui crée une copie du jeu acceptant 4 Go de mémoire |
| `carte/` | la carte du code du jeu, à regarder dans un navigateur |
| `tests/` | l'essai automatique : lance le vrai jeu sous Wine et mesure la mini-carte et le dézoom (il faut sa copie du jeu) |
| `outils/` | les scripts qui fabriquent la carte |
| `docs/` | les chantiers et la méthode |

### Voir la carte

La carte montre 30 099 fonctions rangées en 2 003 cases. La couleur d'une case dit où en est le travail.

```sh
python3 -m http.server -d carte 8000
```

Puis ouvrir <http://localhost:8000>.

### Compiler et essayer le module

```sh
sudo apt install gcc-mingw-w64-i686
./module/build.sh
```

Copier ensuite `module/d3d8.dll` et `module/SansBord.ini` à côté de `Empires_DMW.exe`, dans une **copie** du dossier du jeu. Pour tout enlever, supprimer ces deux fichiers.

### Passer à 4 Go de mémoire

Ouvrir PowerShell dans le dossier du jeu, puis lancer le script en donnant son chemin :

```powershell
powershell -ExecutionPolicy Bypass -File C:\chemin\vers\Activer-4Go.ps1
```

Il crée `Empires_DMW_4Go.exe`, à lancer à la place du programme habituel. L'original n'est pas modifié. Pour revenir en arrière, supprimer la copie.

## Participer

Lire [CONTRIBUTING.md](CONTRIBUTING.md). Tester sur ton PC et raconter ce qui se passe aide déjà beaucoup.

## Droits

Notre travail est sous [licence MIT](LICENSE). Le jeu, son nom et ses fichiers appartiennent à leurs propriétaires. Ce projet n'est pas officiel et n'est lié ni à Stainless Steel Studios, ni à Activision, ni à GOG.
