# Les chantiers

Constats tirés de la lecture du code, sauf mention contraire. Ce fichier est produit par `outils/chantiers.py`.

## 1. Fenêtré sans bord

**État :** Validé

**Le problème.** Le jeu ne propose que le plein écran, et Alt+Tab est pénible.

**Dans le code.** Le mode fenêtré existe déjà dans le code, sous le réglage caché Full Screen Mode. Il n'est dans aucun menu.

**La suite.** Un module ajouté à côté du jeu active ce mode, retire le cadre et ajoute une case dans Game Settings, onglet Video. Validé en jeu sous Windows 11 en 1920x1080, avec deux écrans.

**Cases concernées :** `DX8Screen`, `DX8TnLScreen`, `GEWindow`, `EEUIEGSEVideoTab`

## 2. Écrans larges et mini-carte

**État :** Validé

**Le problème.** La liste des résolutions ne montre que le 4:3, une partie plante au-dessus de 1200 lignes, par exemple en 2560x1440, et la mini-carte est fausse en écran large.

**Dans le code.** Un test écrit en dur écarte tout ce qui n'est pas en 4:3. La mini-carte est dessinée dans une image de 256 x 256 pixels. En 1920x1080, son cadre fait 308 x 230 : le jeu écrase alors le terrain et les points de 10 % en hauteur, mais pas le cadre de vue ni les clics.

**La suite.** Le module lève le filtre 4:3 et rend à la mini-carte sa forme carrée. Essai automatique sous Wine (tests/essai_jeu.py) en 1920x1080 : un clic tombait jusqu'à 10,7 cases à côté, contre moins d'une case maintenant. Mini-carte validée en jeu sous Windows 11.

**Cases concernées :** `EEUIEGSEVideoTab`, `UIControlsTable`, `EEUIMiniMap`, `EEMiniMap`

## 3. Souris figée ou imprécise

**État :** Validé

**Le problème.** Des joueurs voient le curseur se figer quand l'affichage Windows est à plus de 100 %.

**Dans le code.** Le jeu lit la position du curseur de Windows, mais prend la souris en exclusivité quand il est en fenêtre, ce qui fige ce curseur.

**La suite.** Le module passe la souris en mode partagé et la rend dès qu'on quitte le jeu. Validé en jeu sous Windows 11. Pas essayé avec un affichage Windows à plus de 100 %.

**Cases concernées :** `DX8Rasterizer`, `ISMouse`, `Réglages du registre (nom d'origine inconnu)`

[Témoignages sur le forum GOG](https://www.gog.com/forum/empires_dawn_of_the_modern_world/mouse_cursor_doesnt_move)

## 4. Règles de partie en plus

**État :** Écrit, à valider

**Le problème.** Les ressources s'épuisent, et il faut des maisons pour agrandir son armée.

**Dans le code.** L'écran de création contient des cases jamais affichées, et les options de partie ont un octet libre que le jeu recopie déjà. La limite de population passe par une seule fonction.

**La suite.** Deux cases en plus : Unlimited Resources, et 40,000 Population. Une première partie en ligne, avec deux ordinateurs, s'est désynchronisée après une vingtaine de minutes. Cause pas encore trouvée : voir docs/regles-partie.md.

**Cases concernées :** `EEGameOptions`, `EEMGameOptions`, `EEMFullGameOptions`, `EEPlayer`, `EEUGGather`

## 5. Mémoire limitée à 2 Go

**État :** Écrit, à valider

**Le problème.** Le jeu ne peut utiliser que 2 Go, même sur un PC qui en a 32.

**Dans le code.** L'en-tête de Empires_DMW.exe ne porte pas l'autorisation « grandes adresses ». En multijoueur, le jeu contrôle Low-Level Engine.dll, sxlrt233.dll, TCP Protocol.dll et une partie du dossier Data, mais Empires_DMW.exe n'est pas dans cette liste.

**La suite.** Le script memoire/Activer-4Go.ps1 crée une copie du programme qui accepte 4 Go, sans toucher à l'original. Reste à jouer une longue partie avec cette copie.

**Cases concernées :** `EpicEngine`

## 6. Réglages automatiques de 2003

**État :** À faire

**Le problème.** Quand il se règle tout seul, le jeu fait comme sur un PC de 2003.

**Dans le code.** Le code choisit entre deux résolutions seulement, 800x600 et 1024x768, en couleurs 16 bits. Notre module corrige déjà la résolution et les couleurs en mode sans bord.

**La suite.** Étendre la correction à la qualité graphique, et au plein écran.

**Cases concernées :** `EpicEngine`, `Réglages du registre (nom d'origine inconnu)`

## 7. Zoom et champ de vision

**État :** Validé

**Le problème.** Même au maximum du dézoom, la vue reste très proche du sol.

**Dans le code.** Le recul maximal de la caméra (10,54) et la distance d'affichage (26,29) sont écrits en dur. L'éditeur de cartes a déjà une vue deux fois plus lointaine. Seul l'affichage lit ces deux valeurs.

**La suite.** Le module les multiplie par le réglage Dezoom de SansBord.ini (3 par défaut, 4 au maximum). Validé en jeu sous Windows 11. En ligne, chaque joueur a déjà son propre zoom, mais voir plus loin est un avantage : à décider entre joueurs.

**Cases concernées :** `EECameraControl`, `EEROUserInterface`, `GEViewport`, `Réglages du registre (nom d'origine inconnu)`

## 8. Textes trop petits en 1440p et 4K

**État :** À faire

**Le problème.** Certains textes risquent de rester minuscules sur un écran très défini.

**Dans le code.** Une partie des polices prend une taille fixe en pixels, l'autre s'adapte à la hauteur de l'écran.

**La suite.** Agrandir les tailles fixes selon la résolution, puis comparer chaque écran du jeu.

**Cases concernées :** `GEFont`, `UIFontTable`

## 9. Anticrénelage

**État :** À faire

**Le problème.** Les bords des unités et des bâtiments sont en escalier.

**Dans le code.** SetAntiAliasing est prévue dans le module d'affichage mais ne contient aucun code.

**La suite.** Demander l'anticrénelage à DirectX quand le jeu crée son affichage, depuis notre module.

**Cases concernées :** `DX8Rasterizer`, `DX8TnLRasterizer`

## 10. Synchronisation verticale

**État :** À faire

**Le problème.** L'image peut se déchirer, et la carte graphique tourne à fond.

**Dans le code.** Le réglage Wait for VSync est enregistré, mais je n'ai retrouvé aucun code qui s'en sert ensuite.

**La suite.** Appliquer ce choix dans notre module, avec une limite d'images par seconde.

**Cases concernées :** `GERasterizer`, `Réglages du registre (nom d'origine inconnu)`

## 11. Jouer en ligne

**État :** Validé

**Le problème.** Les serveurs GameSpy ont fermé en 2014, donc les écrans en ligne ne mènent nulle part.

**Dans le code.** Les adresses gamespy.com sont écrites dans le programme.

**La suite.** EE2.eu fournit un remplaçant gratuit pour la version GOG 1.3. Il faut un compte chez eux, et que chaque joueur l'installe. Une partie de plus de 30 minutes à deux a été jouée avec notre module, sans coupure.

**Cases concernées :** `EEGameSpy`, `SDK GameSpy et code du compilateur`, `EEUIEGSCLSE*`

[Page du projet EE2.eu](https://www.ee2.eu/download/multiplayer/)

## 12. Rejoindre un ami en direct

**État :** Mis de côté

**Le problème.** Lancer une partie à deux demande de passer par plusieurs écrans.

**Dans le code.** Le programme comprend hostgame et joinbyip au lancement, avec un nom de joueur et un mot de passe.

**La suite.** Un relais avec un code de partie est écrit (module/potes.c et relais/). Il est mis de côté : le jeu refuse deux joueurs qui ont la même clé, et EE2.eu suffit pour jouer entre amis.

**Cases concernées :** `Ligne de commande (nom d'origine inconnu)`, `TCPProtocol`, `EEClient`, `EEServer`

## 13. Vidéos et codecs

**État :** À faire

**Le problème.** Une vidéo qui ne trouve pas son codec peut bloquer ou ralentir le jeu.

**Dans le code.** Le module d'affichage lit les vidéos avec DirectShow. L'une des deux vidéos d'intro utilise Cinepak, un format des années 90.

**La suite.** Vérifier la lecture sous Windows 11, et permettre de passer les intros.

**Cases concernées :** `DX8Movie`

## 14. Traduction française

**État :** Mis de côté

**Le problème.** Le jeu est entièrement en anglais.

**Dans le code.** Les textes sont dans deux fichiers à part, Language.dll et Language2.dll. Ceux des campagnes sont ailleurs et restent à compter.

**La suite.** Une option de langue et des textes traduits sont écrits dans une branche à part. Le travail est arrêté : les voix restent en anglais, et c'était le plus intéressant.

**Cases concernées :** `Textes : Language.dll`, `Textes : Language2.dll`, `UResourceFile`
