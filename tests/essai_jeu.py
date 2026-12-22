#!/usr/bin/env python3
"""Essai de bout en bout : lance le vrai jeu sous Wine, ouvre une sauvegarde et mesure la mini-carte
et le dezoom dans la memoire du jeu.

Usage : essai_jeu.py DOSSIER_DU_JEU PREFIXE_WINE [--taille 1920x1080] [--ecran 21] [--sauvegarde 0]
                     [--capture image.png] [--sans-controle]

Il faut Linux, Wine 32 bits, Xvfb, xdotool, ImageMagick, et un prefixe Wine ou le jeu a deja ete ouvert
puis ferme une fois par son menu. Le module teste est le d3d8.dll place dans le dossier du jeu.
Le dossier du jeu n'est pas fourni : il faut sa propre copie.
"""
import argparse, math, os, struct, subprocess, sys, time

CAMERA, MINIMAP, FENETRE = 0x99FA60, 0x9D4404, 0x99FCD4


class Jeu:
    def __init__(self, a):
        self.a = a
        self.l, self.h = map(int, a.taille.split("x"))
        self.x = {"DISPLAY": f":{a.ecran}", "PATH": "/usr/bin:/bin"}
        self.env = {**self.x, "HOME": os.environ.get("HOME", "/root"), "WINEPREFIX": a.prefixe,
                    "WINEDEBUG": "-all", "WINEDLLOVERRIDES": "d3d8=n,b;mscoree,mshtml=",
                    "LIBGL_ALWAYS_SOFTWARE": "1"}

    def lance(self):
        subprocess.run(["wineserver", "-k"], env=self.env, stderr=subprocess.DEVNULL)
        muet = dict(stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)
        # Plus grand que la fenetre : sinon Wine montre une barre des taches par-dessus le jeu.
        self.xvfb = subprocess.Popen(["Xvfb", f":{self.a.ecran}", "-screen", "0", "2688x1568x24"], **muet)
        time.sleep(1)
        self.wine = subprocess.Popen(["wine", "explorer", f"/desktop=essai{self.a.ecran},{self.a.taille}",
                                      "Empires_DMW.exe"], cwd=self.a.jeu, env=self.env, **muet)
        self.mem = None
        for _ in range(80):
            time.sleep(0.5)
            if not self.mem:
                self.mem = self._memoire()
            elif self._pret():
                break
        else:
            raise SystemExit("le menu du jeu ne s'est pas ouvert")
        time.sleep(2)

    def _memoire(self):
        for p in filter(str.isdigit, os.listdir("/proc")):
            try:
                if open(f"/proc/{p}/cmdline", "rb").read().startswith(b"Empires_DMW.exe") and \
                   f"DISPLAY=:{self.a.ecran}\0".encode() in open(f"/proc/{p}/environ", "rb").read():
                    return open(f"/proc/{p}/mem", "rb", buffering=0)
            except OSError:
                pass

    def _pret(self):                          # le menu est affiche quand l'image n'est plus noire
        r = subprocess.run(["import", "-window", "root", "-crop", f"{self.l // 4}x{self.h // 4}+{self.l // 3}+{self.h // 3}",
                            "+repage", "-format", "%[fx:mean]", "info:"], env=self.x, capture_output=True, text=True)
        try:
            return self.entier(self.entier(FENETRE) + 0x14) == self.l and 0.2 < float(r.stdout) < 0.7
        except (ValueError, OSError, struct.error):
            return False

    def ferme(self):
        subprocess.run(["wineserver", "-k"], env=self.env, stderr=subprocess.DEVNULL)
        self.xvfb.terminate()

    def lit(self, adresse, n):
        self.mem.seek(adresse)
        return struct.unpack(f"<{n}f", self.mem.read(4 * n))

    def entier(self, adresse):
        self.mem.seek(adresse)
        return struct.unpack("<I", self.mem.read(4))[0]

    def souris(self, *suite):
        subprocess.run(["xdotool", *map(str, suite)], env=self.x, check=True)

    def clic(self, x, y):
        self.souris("mousemove", round(x) - 3, round(y)); time.sleep(0.2)
        self.souris("mousemove", round(x), round(y)); time.sleep(0.4)
        self.souris("mousedown", 1); time.sleep(0.15)
        self.souris("mouseup", 1); time.sleep(0.3)

    def menu(self, x, y, pause=1.5):          # position dans un menu de 1024x768
        self.clic(x * self.l / 1024, y * self.h / 768); time.sleep(pause)

    def ouvre(self, ligne):
        self.menu(512, 340); self.menu(752, 581); self.menu(260, 198 + 22 * ligne); self.menu(155, 715, 0)
        for _ in range(24):
            time.sleep(0.5)
            if self.entier(MINIMAP) and self.entier(self.entier(MINIMAP) + 0x168) > 8:
                time.sleep(4)
                self.souris("mousemove", self.l // 2, self.h // 3)
                return True
        return False

    def capture(self, fichier):
        subprocess.run(["import", "-window", "root", "-crop", f"{self.l}x{self.h}+0+0", "+repage", fichier], env=self.x)


def applique(m, x, y):                        # matrice du jeu : lignes, translation en 12 et 13
    return x * m[0] + y * m[4] + m[12], x * m[1] + y * m[5] + m[13]


def inverse(m, u, v):
    d = m[0] * m[5] - m[4] * m[1]
    u, v = u - m[12], v - m[13]
    return (u * m[5] - v * m[4]) / d, (v * m[0] - u * m[1]) / d


def controle_minicarte(j, note):
    """Clique partout sur la mini-carte. La camera doit aller a l'endroit dessine sous la souris."""
    carte = j.entier(MINIMAP)
    bas, gauche, droite, haut = j.lit(carte + 0x1023C, 4)
    dessin = j.lit(carte + 0xBC, 16)                                # monde -> image de la carte
    l, h = droite - gauche, bas - haut                              # au-dela de 256 pixels, le jeu etire l'image
    ex, ey = (l / 256, h / 256) if max(l, h) > 256 else (1, 1)
    note(abs((droite - gauche) - (bas - haut)) <= 3, f"cadre {droite - gauche + 1:.0f} x {bas - haut + 1:.0f} pixels, carre")
    pire = 0
    for a in (0.12, 0.3, 0.5, 0.7, 0.88):
        for b in (0.12, 0.5, 0.88):
            px, py = gauche + a * (droite - gauche), haut + b * (bas - haut)
            attendu = inverse(dessin, (round(px) - gauche) / ex, (round(py) - haut) / ey)
            j.clic(px, py); time.sleep(0.5)
            pire = max(pire, math.dist(attendu, j.lit(CAMERA + 0x98, 2)))
    note(pire <= 2, f"15 clics, ecart le plus grand : {pire:.1f} cases")
    return pire


def controle_dezoom(j, note, attendu):
    j.souris("mousemove", j.l // 2, j.h // 3)
    for _ in range(14):
        j.souris("click", 5); time.sleep(0.12)
    time.sleep(1.5)
    recul = -j.lit(CAMERA + 0x90, 1)[0]
    note(abs(recul / 10.54 - attendu) < 0.02, f"dezoom maximal : {recul / 10.54:.2f} fois celui d'origine")
    quad = j.lit(j.entier(MINIMAP) + 0x1C, 8)
    note(all(math.isfinite(v) for v in quad), "cadre de vue valide")


def main():
    p = argparse.ArgumentParser()
    p.add_argument("jeu"); p.add_argument("prefixe")
    p.add_argument("--taille", default="1920x1080"); p.add_argument("--ecran", type=int, default=21)
    p.add_argument("--sauvegarde", type=int, default=0); p.add_argument("--dezoom", type=float, default=3)
    p.add_argument("--capture"); p.add_argument("--sans-controle", action="store_true")
    a = p.parse_args()
    j, echecs = Jeu(a), []

    def note(ok, texte):
        print(("ok     " if ok else "ECHEC  ") + texte, flush=True)
        if not ok:
            echecs.append(texte)
    try:
        for essai in range(3):                # sous Wine, le jeu plante parfois pendant le chargement
            j.lance()
            if j.ouvre(a.sauvegarde):
                break
            print("chargement rate sous Wine, on recommence", flush=True)
            j.ferme()
        else:
            sys.exit("la partie ne s'est pas ouverte")
        print(f"-- {a.taille}")
        controle_dezoom(j, note, a.dezoom)
        if a.capture:
            j.capture(a.capture)
        controle_minicarte(j, note)
        note(j.wine.poll() is None and j._memoire() is not None, "le jeu tourne toujours")
    finally:
        j.ferme()
    sys.exit(bool(echecs) and not a.sans_controle)


if __name__ == "__main__":
    main()
