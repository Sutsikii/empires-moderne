/* Regles de partie en plus, a cocher sur l'ecran de creation. Voir regles.c. */
#ifndef REGLES_H
#define REGLES_H

#define UI_RECORD_SIZE 944   /* une fiche de dbuicontrols.dat */

void regles_setup(void);
void regles_ui_record(unsigned char *record);   /* fiche d'interface que le jeu vient de lire */
const char *regles_text(unsigned id);           /* NULL si ce texte n'est pas a nous */

#endif
