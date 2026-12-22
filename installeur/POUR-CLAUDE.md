# Installer « Empires entre potes » : guide pour Claude

Ce guide accompagne un zip reçu d'un ami. La personne qui t'a demandé de le lire veut jouer avec lui à
*Empires: Dawn of the Modern World* (2003) par Internet. Elle a déjà sa propre copie du jeu.
Explique-lui ce que tu vas faire, et attends son accord avant de changer quoi que ce soit sur son PC.

## Ce que fait le module

- Il ajoute **deux fichiers** à côté de `Empires_DMW.exe` : `d3d8.dll` et `SansBord.ini`. Aucun fichier du
  jeu n'est modifié sur le disque.
- Le jeu charge cette `d3d8.dll`, qui charge ensuite la vraie, celle de Windows. En mémoire, elle active la
  fenêtre sans bord, corrige la souris et fait passer le réseau du jeu par un relais.
- Le **relais** est un petit serveur chez l'ami. Les paquets de la partie passent par lui, sans chiffrement, et
  il voit l'adresse IP des joueurs. Son adresse et son mot de passe sont dans `SansBord.ini`.
- L'installateur ajoute `HIGHDPIAWARE` pour ce programme dans `HKCU\Software\Microsoft\Windows NT\CurrentVersion\
  AppCompatFlags\Layers`, pour que le jeu voie la vraie taille d'un écran agrandi par Windows (125 %, 150 %).
- Le jeu crée aussi `%APPDATA%\Empires-entre-potes.ini`, une identité au hasard qui garde le même code.
- `d3d8.dll` n'est **pas signée**. Son code source est public : https://github.com/Sutsikii/empires-moderne/tree/entre-potes
  (dossier `module/`). SHA-256 attendu : `{{SHA256}}`.

Ne recopie pas le mot de passe dans la conversation, et ne publie ni `SansBord.ini` ni le zip.

## Installer

Il faut Windows et le zip extrait. Lance ces commandes depuis le dossier de ce guide. Tu peux lire
`fichiers\installer.ps1` avant : il est court.

1. **Regarder sans rien changer.** Le script cherche le jeu, contrôle sa version et teste le relais.
   ```
   powershell -NoProfile -ExecutionPolicy Bypass -File fichiers\installer.ps1 -Verifier -SansQuestion
   ```
   S'il trouve plusieurs copies ou aucune, demande à la personne laquelle elle utilise, puis ajoute
   `-Jeu "C:\chemin\du\jeu"` à toutes les commandes.
2. **Contrôler le fichier**, et comparer avec l'empreinte plus haut :
   ```
   powershell -NoProfile -Command "(Get-FileHash fichiers\d3d8.dll).Hash"
   ```
3. **Installer**, avec l'accord de la personne et le jeu fermé :
   ```
   powershell -NoProfile -ExecutionPolicy Bypass -File fichiers\installer.ps1 -SansQuestion
   ```
   Si le jeu est dans `Program Files`, Windows affiche une demande d'autorisation : c'est à la personne d'y
   répondre. Une ancienne `d3d8.dll` (dgVoodoo, par exemple) est gardée sous le nom `d3d8.dll.avant-potes`.
4. **Revérifier** avec la commande 1. Attendu : « Module installé », puis deux fois « Le relais répond ».
5. La personne lance le jeu comme d'habitude. Préviens-la avant de l'ouvrir toi-même.

Le code de sortie est 0 si tout va bien, 1 en cas d'erreur. Les lignes `[!]` sont des avertissements.

## Jouer

- **Rejoindre :** Multiplayer, « Join By IP Address », puis le code à six chiffres de l'ami.
- **Inviter :** créer la partie. « Show my IP address » affiche un code à six chiffres.
- Une vraie adresse IP marche toujours, pour une partie en réseau local.

## Si ça ne marche pas

| Ce qu'on voit | Cause probable | Quoi faire |
|---|---|---|
| « Ce n'est pas la version 1.3 » | Autre édition ou jeu pas à jour | Installer la version GOG ou la mise à jour 1.3. Ne pas contourner ce contrôle. |
| Les fichiers disparaissent après l'installation | Antivirus | Montrer l'alerte à la personne. C'est elle qui décide d'une exception, pour ce seul fichier. Ne pas désactiver l'antivirus. |
| « Contrôle intelligent des applications » activé | Windows bloque les DLL non signées | Le dire à la personne. Le désactiver peut être définitif : ne pas le faire à sa place. |
| « Show my IP address » affiche une IP normale | Module pas chargé, ou relais injoignable au lancement | Vérifier avec la commande 1, puis relancer le jeu. |
| Le relais ne répond pas | Serveur de l'ami arrêté, ou réseau qui bloque le port 33330 (entreprise, école) | Demander à l'ami, essayer un autre réseau. |
| Le relais refuse le mot de passe | Zip trop ancien | Demander un nouveau zip. |
| Code refusé | Ami pas encore dans le jeu, ou faute de frappe | L'ami ouvre le jeu et relit son code. |
| Le jeu parle de fichiers différents entre joueurs | Jeu modifié d'un côté | Comparer les avertissements de la commande 1 chez les deux. |
| Rien ne se passe au lancement | Un `Empires_DMW.exe` invisible est resté ouvert | Le fermer dans le Gestionnaire des tâches, avec l'accord de la personne. |
| Image ou souris bizarre | Fenêtre sans bord | `SansBord=0` dans le `SansBord.ini` du dossier du jeu remet le plein écran d'origine. |

## Revenir en arrière

```
powershell -NoProfile -ExecutionPolicy Bypass -File fichiers\installer.ps1 -Desinstaller -SansQuestion
```
Retire les deux fichiers, le dossier `Langues` et le réglage d'affichage, et remet l'ancienne `d3d8.dll` s'il y en avait une. Il reste seulement
`%APPDATA%\Empires-entre-potes.ini`, qu'on peut supprimer.

## Où en est le projet

C'est un prototype. Le réseau a été testé avec le vrai module réseau du jeu et des joueurs simulés, mais pas
encore dans une vraie partie entre deux maisons. Si ça bloque, note ce qui s'affiche des deux côtés : l'ami en
aura besoin pour corriger.
