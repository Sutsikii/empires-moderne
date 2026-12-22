#!/usr/bin/env python3
"""Verifie qu'une partie rejouee donne exactement les memes calculs que l'originale.

Le jeu calcule a chaque tour une somme de controle : en ligne, c'est elle qui detecte une
desynchronisation. En solo il la calcule aussi quand « Record Game » est coche.

  essai_synchro.py noter ECRAN SECONDES partie.txt    pendant la partie (jeu sous Wine, DISPLAY=:ECRAN)
  essai_synchro.py noter ECRAN SECONDES rejouee.txt   pendant « Replay Recorded Game »
  essai_synchro.py comparer partie.txt rejouee.txt

La somme ne compte pas le contenu des gisements : « noter » releve aussi le nombre d'habitants.
"""
import os, struct, sys, time

SOMME, RESEAU, JOUEURS = 0x9A0158, 0x99FD8C, 0x99EED8


def memoire(ecran):
    for p in filter(str.isdigit, os.listdir("/proc")):
        try:
            if open(f"/proc/{p}/cmdline", "rb").read().startswith(b"Empires_DMW.exe") and \
               f"DISPLAY=:{ecran}\0".encode() in open(f"/proc/{p}/environ", "rb").read():
                return open(f"/proc/{p}/mem", "rb", buffering=0)
        except OSError:
            pass
    raise SystemExit("jeu introuvable")


def noter(ecran, secondes, fichier):
    mem, fin, avant = memoire(ecran), time.time() + float(secondes), None

    def entier(a):
        mem.seek(a)
        return struct.unpack("<I", mem.read(4))[0]
    with open(fichier, "w", buffering=1) as f:
        while time.time() < fin:
            try:
                somme, reseau = entier(SOMME), entier(RESEAU)
                if somme != avant and somme and reseau:
                    avant = somme
                    print(entier(reseau + 0x10), somme, *(entier(entier(JOUEURS + 4 * i) + 0xF14) for i in (1, 2)), file=f)
            except (OSError, struct.error, ValueError):
                pass
            time.sleep(0.01)


def comparer(a, b):
    a, b = ([tuple(map(int, l.split()[:2])) for l in open(f)] for f in (a, b))
    tour, somme = {s: t for t, s in a}, dict(a)
    ecart = next((tour[s] - t for t, s in b if s in tour), None)  # les tours ne partent pas du meme numero
    if ecart is None:
        raise SystemExit("ECHEC : aucune somme commune")
    communs = [(t + ecart, s == somme[t + ecart]) for t, s in b if t + ecart in somme]
    faux = [t for t, bon in communs if not bon]
    print(f"{len(communs)} tours compares, de {communs[0][0]} a {communs[-1][0]} : {len(faux)} differents"
          + (f", le premier au tour {faux[0]}" if faux else ""))
    sys.exit(bool(faux))


if __name__ == "__main__":
    {"noter": noter, "comparer": comparer}[sys.argv[1]](*sys.argv[2:])
