# Comment la carte est faite

1. Copier les programmes du jeu, depuis ta propre installation, dans `travail/bin/`.
2. Les décompiler avec [REA](https://github.com/morluto/rea) et Ghidra : `outils/run.sh "Empires_DMW.exe" exe`. Le programme principal prend environ 11 minutes.
3. `python3 outils/rtti.py` retrouve les noms des classes restés dans les programmes.
4. `python3 outils/strs.py` relie les textes aux fonctions qui les utilisent.
5. `python3 outils/build.py` range chaque fonction et écrit `carte/carte.json` et `carte/fonctions.json`.

Lancer les scripts depuis la racine du dépôt. Pour ranger `travail/` ailleurs, définir `EMPIRES_WORK`. Les scripts Python demandent `pefile`.

| Programme | Nom à donner à `run.sh` |
|---|---|
| Empires_DMW.exe | exe |
| Low-Level Engine.dll | engine |
| DX8HRTnLDisplay.dll | dx8tnl |
| DX8HRDisplay.dll | dx8 |
| Default.dll | default |
| TCP Protocol.dll | tcp |
| Miles Sound System Mixer.dll | miles |
| EDMW_ResSet.exe | resset |
| fixreg.exe | fixreg |

## Fiabilité

42 % des fonctions sont rattachées à leur classe par une preuve : un nom exporté, ou la table de la classe. Les autres, marquées `~`, le sont d'après leur position, car le compilateur a gardé ensemble les fonctions d'un même fichier. Une case « Repéré » n'a pas encore été relue.

`python3 outils/build.py 0x58270e` dit à quelle case appartient une adresse. L'état d'une case et le texte des chantiers se changent dans `outils/desc.py`.
