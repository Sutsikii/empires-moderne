# Participer

## Tester

Le plus utile en ce moment : essayer le module et ouvrir une issue avec le modèle « Retour d'essai ». Dis ta version de Windows, ta résolution, ta mise à l'échelle et ce que tu as vu.

## Coder

1. Choisis un chantier dans [docs/chantiers.md](docs/chantiers.md) et ouvre une issue pour dire que tu le prends.
2. Travaille dans une branche, puis propose une pull request.
3. Une pull request traite un seul chantier et explique comment tu l'as testée.

## Règles du module

- Ne modifie aucun fichier du jeu sur le disque. Les corrections se font en mémoire.
- Vérifie les octets attendus avant d'écrire à une adresse. Si la version du jeu est différente, ne fais rien.
- Chaque changement visible a un réglage pour le couper.
- Ne modifie pas la table de fonctions (vtable) de Direct3D. La couche de compatibilité de Windows, `apphelp`, la modifie déjà, et les deux finissent par s'appeler sans fin. C'était la cause du premier plantage.

## Ce qu'on n'accepte jamais

- Un fichier du jeu : programme, DLL, image, son, vidéo, texte.
- Du code décompilé, même un extrait. Décris ce que fait la fonction avec tes mots et donne son adresse.
- Une clé de jeu, ou de quoi contourner une protection.

Un contrôle automatique refuse les fichiers binaires. Il ne remplace pas ta relecture.
