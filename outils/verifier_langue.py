#!/usr/bin/env python3
"""Vérifie un fichier de langue du module : numéros, caractères et longueur des textes.

Usage : verifier_langue.py module/Langues/Francais.txt [autre.txt ...]
"""
import re
import sys

LONGUEUR_MAX = 4480          # tampon du jeu, en octets

# Textes à laisser en anglais : le jeu ne fait pas que les afficher.
A_GARDER = {
    30679: "nom de fichier", 30680: "nom de fichier", 30681: "nom de fichier",
    20535: "nom de joueur", 20553: "nom de joueur",       # comparés entre joueurs en ligne
    29050: "nom de joueur", 29057: "nom de joueur",
}


def erreurs(chemin):
    vus = {}
    for n, ligne in enumerate(open(chemin, encoding="utf-8"), 1):
        ligne = ligne.rstrip("\n")
        m = re.match(r"([012]):(\d+)=(.*)$", ligne)
        if not m:
            if ligne and not ligne.startswith("#"):
                yield n, "ligne illisible"
            continue
        cle, texte = (m[1], int(m[2])), m[3]
        if cle[1] > 0xFFFF:
            yield n, "numéro trop grand"
        if cle[0] == "1" and cle[1] in A_GARDER:
            yield n, f"à laisser en anglais ({A_GARDER[cle[1]]})"
        if cle in vus:
            yield n, f"même numéro qu'à la ligne {vus[cle]}"
        vus[cle] = n
        if re.search(r"(?<!\\)(\\\\)*\\([^n\\]|$)", texte):
            yield n, "barre oblique inverse seule"
        try:
            if len(texte.encode("cp1252")) >= LONGUEUR_MAX:
                yield n, "texte trop long"
        except UnicodeEncodeError as e:
            yield n, f"caractère que le jeu n'affiche pas : {texte[e.start]!r}"


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    total = 0
    for f in sys.argv[1:]:
        for n, quoi in erreurs(f):
            print(f"{f}:{n}: {quoi}")
            total += 1
    sys.exit(bool(total))
