/* Langue du jeu : remplace les textes anglais par ceux de Langues\<nom>.txt. Voir langue.c. */
#ifndef LANGUE_H
#define LANGUE_H

#include <windows.h>

void langue_setup(const char *ini);                    /* lit le choix du joueur et le fichier de langue */
void langue_ui_record(unsigned char *record);          /* fiche d'interface que le jeu vient de lire */
const char *langue_text(HINSTANCE from, unsigned id);  /* NULL = laisser le texte du jeu */
const char *langue_own(unsigned id, const char *english); /* texte ajoute par ce module */
void langue_show_choice(BYTE *form);                   /* a l'ouverture des reglages */
void langue_save_choice(BYTE *form);                   /* bouton OK des reglages */

#endif
