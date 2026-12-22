/* Choix de la langue du jeu.
 *
 * Le jeu lit ses textes par numero dans Language.dll et Language2.dll. On ne touche pas a ces fichiers :
 * quand il demande un texte, on lui donne celui de Langues\<nom>.txt s'il existe, sinon l'original.
 * Seul l'affichage change. Rien n'est envoye aux autres joueurs, chacun garde donc sa langue en reseau.
 *
 * Fichier de langue, en UTF-8, une ligne par texte :
 *   1:7006=Vidéo        1 = Language.dll, 2 = Language2.dll, 0 = textes ajoutes par ce module
 * \n = retour a la ligne, \\ = barre oblique inverse. Le jeu affiche du Windows-1252.
 *
 * Le choix se fait dans Game Settings > Interface, avec une case "Weather Effects" que le jeu contient
 * mais n'affiche ni n'utilise jamais.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include "langue.h"

#define FRENCH           "Francais"
#define MAX_FILE         (4 * 1024 * 1024)

#define UI_BOX_ID        1653
#define UI_BOX_INDEX     88
#define UI_TAB_INTERFACE 3
#define TEXT_BOX         7145
#define TEXT_BOX_HELP    8597
#define FORM_CONTROLS    0x2B0
#define BOX_CHECKED      0x154

typedef struct { DWORD key; const char *text; } Entry;
typedef void (__thiscall *SetChecked_t)(void *, BOOL);

static char g_ini[MAX_PATH], g_name[64];
static Entry *g_entries;
static size_t g_count;

#define KEY(source, id) ((DWORD)(source) << 24 | (id))

static int __cdecl by_key(const void *a, const void *b)
{
    DWORD x = ((const Entry *)a)->key, y = ((const Entry *)b)->key;
    return (x > y) - (x < y);
}

static const char *find(DWORD source, unsigned id)
{
    Entry wanted = { KEY(source, id), NULL }, *e;
    if (!g_count || id > 0xFFFF) return NULL;
    e = bsearch(&wanted, g_entries, g_count, sizeof *g_entries, by_key);
    return e ? e->text : NULL;
}

/* Remplace \n et \\ sur place. */
static void unescape(char *s)
{
    char *out = s;
    for (; *s; s++) {
        if (*s == '\\' && s[1]) { s++; *out++ = *s == 'n' ? '\n' : *s; }
        else *out++ = *s;
    }
    *out = 0;
}

static void parse(char *text)
{
    size_t room = 1;
    char *p;
    for (p = text; *p; p++) room += *p == '\n';
    g_entries = malloc(room * sizeof *g_entries);
    if (!g_entries) return;
    while (*text) {
        char *line = text, *equal, *end = strchr(text, '\n');
        text = end ? end + 1 : text + strlen(text);
        if (end) *end = 0;
        line[strcspn(line, "\r")] = 0;
        if (line[0] < '0' || line[0] > '2' || line[1] != ':' || !(equal = strchr(line, '='))) continue;
        unescape(equal + 1);
        g_entries[g_count].key = KEY(line[0] - '0', (WORD)atoi(line + 2));
        g_entries[g_count++].text = equal + 1;
    }
    qsort(g_entries, g_count, sizeof *g_entries, by_key);
}

/* Lit un fichier UTF-8 et le rend en Windows-1252. Le texte reste en memoire jusqu'a la fin du jeu. */
static char *read_file(const char *path)
{
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    DWORD size, got;
    char *raw = NULL, *text = NULL;
    WCHAR *wide = NULL;
    int n;
    if (f == INVALID_HANDLE_VALUE) return NULL;
    size = GetFileSize(f, NULL);
    if (size && size <= MAX_FILE && (raw = malloc(size)) && (wide = malloc((size + 1) * sizeof *wide)) &&
        ReadFile(f, raw, size, &got, NULL) && (n = MultiByteToWideChar(CP_UTF8, 0, raw, got, wide, size)) > 0) {
        wide[n] = 0;
        text = malloc((size_t)n + 1);
        if (text && !WideCharToMultiByte(1252, 0, wide, n + 1, text, n + 1, NULL, NULL)) { free(text); text = NULL; }
    }
    CloseHandle(f);
    free(raw);
    free(wide);
    return text;
}

void langue_setup(const char *ini)
{
    char path[MAX_PATH + 80], *slash, *text;
    lstrcpynA(g_ini, ini, sizeof g_ini);
    GetPrivateProfileStringA("Langue", "Langue", "", g_name, sizeof g_name, g_ini);
    if (!g_name[0] || strpbrk(g_name, "\\/:")) { g_name[0] = 0; return; }
    lstrcpyA(path, g_ini);
    slash = strrchr(path, '\\');
    wsprintfA(slash ? slash + 1 : path, "Langues\\%s.txt", g_name);
    text = read_file(path);
    if (text) parse(text);
}

const char *langue_own(unsigned id, const char *english)
{
    const char *text = find(0, id);
    return text ? text : english;
}

const char *langue_text(HINSTANCE from, unsigned id)
{
    static HMODULE first, second;
    if (id == TEXT_BOX) return "Fran\xE7" "ais (French)";
    if (id == TEXT_BOX_HELP)
        return "Affiche le jeu en fran\xE7" "ais. Prend effet au prochain lancement.\n"
               "Shows the game in French. Takes effect the next time you start the game.";
    if (!g_count) return NULL;
    if (!first) first = GetModuleHandleA("Language.dll");
    if (!second) second = GetModuleHandleA("Language2.dll");
    return from && from == first ? find(1, id) : from && from == second ? find(2, id) : NULL;
}

/* ---- La case dans les reglages ---- */

void langue_ui_record(unsigned char *r)
{
    static const float place[4] = { 0.1885f, 0.4551f, 0.8100f, 0.7650f }; /* gauche, droite, bas, haut */
    if (*(DWORD *)(r + 656) != UI_BOX_ID || strcmp((char *)r, "GS Weather Effects Checkbox")) return;
    memcpy(r + 632, place, sizeof place);
    *(DWORD *)(r + 668) = UI_TAB_INTERFACE;
    *(DWORD *)(r + 904) = 13;                          /* memes valeurs que les cases visibles voisines */
    *(DWORD *)(r + 928) = 257;
}

static BYTE *box_of(BYTE *form)
{
    BYTE **controls = form ? *(BYTE ***)(form + FORM_CONTROLS) : NULL;
    return controls ? controls[UI_BOX_INDEX] : NULL;
}

static BOOL chosen(void)
{
    char name[sizeof g_name];
    GetPrivateProfileStringA("Langue", "Langue", "", name, sizeof name, g_ini);
    return name[0] != 0;
}

void langue_show_choice(BYTE *form)
{
    static SetChecked_t set_checked;
    BYTE *box = box_of(form);
    if (!set_checked)
        set_checked = (SetChecked_t)(void *)GetProcAddress(GetModuleHandleA("Low-Level Engine.dll"),
                                                           "?SetChecked@UICheckBox@@QAEX_N@Z");
    if (box && set_checked) set_checked(box, chosen());
}

void langue_save_choice(BYTE *form)
{
    BYTE *box = box_of(form);
    BOOL want = box && box[BOX_CHECKED];
    if (box && want != chosen())
        WritePrivateProfileStringA("Langue", "Langue", want ? g_name[0] ? g_name : FRENCH : "", g_ini);
}
