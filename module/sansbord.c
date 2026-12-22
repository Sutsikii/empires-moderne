/* Empires: Dawn of the Modern World 1.3 - fenetre sans bord.
 *
 * Ce d3d8.dll se place a cote de Empires_DMW.exe. Il charge le vrai d3d8.dll de
 * Windows et active le mode fenetre deja present dans le jeu, sans le cadre.
 * Aucun fichier du jeu n'est modifie sur le disque pour cette partie.
 * Reglages : SansBord.ini, dans le meme dossier.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "potes.h"
#include "regles.h"

#define FULLSCREEN_FLAG   ((volatile BYTE *)0x0099EA96) /* options globales, octet "Full Screen Mode" */
#define GAME_WIDTH        ((volatile DWORD *)0x0099EA2C)
#define GAME_HEIGHT       ((volatile DWORD *)0x0099EA0C)
#define GAME_DEPTH        ((volatile DWORD *)0x0099EA08)
#define ONLY_4_3_JNE      ((BYTE *)0x0067DDFF)          /* le menu cache tout ce qui n'est pas en 4:3 */
#define MAX_LIST_WIDTH    ((BYTE *)0x005A44A9)          /* largeur maximale proposee : 1600 */
#define SPLASH_END_JNE    ((BYTE *)0x0059A150)          /* fin de l'ecran de chargement */
#define AUTO_RESOLUTION   ((BYTE *)0x0059A811)          /* reglages automatiques : ecriture de la resolution */
#define MINIMAP_UNIT_Y    ((BYTE *)0x007FCE34)          /* 1/600, utilise seulement par la mini-carte */
#define MINIMAP_UNIT_X    ((BYTE *)0x007FCE38)          /* 1/800, idem */
#define ZOOM_DISTANCE     ((BYTE *)0x007EE8A0)          /* recul maximal de la camera : -10,54 */
#define ZOOM_FAR          ((BYTE *)0x007EE8A4)          /* distance d'affichage : 26,29 */
#define CAMERA_FAR        ((BYTE *)0x0099FA7C)          /* les memes, dans la camera du jeu */
#define CAMERA_DISTANCE   ((BYTE *)0x0099FA84)
#define ZOOM_MAX          4.0f                          /* au-dela, l'eau perd ses reflets */
#define WS_FRAMED         0x00CF0000u                   /* WS_OVERLAPPEDWINDOW */

typedef HRESULT (WINAPI *Reset_t)(void *, void *);
typedef HRESULT (WINAPI *EndScene_t)(void *);
typedef void *(WINAPI *Direct3DCreate8_t)(UINT);

static HMODULE g_real;
static char g_ini[MAX_PATH];
static int g_borderless, g_clip, g_desktop, g_patched;
static int g_active = 1;                                /* le jeu est l'application active */
static HWND g_window;
static WNDPROC g_game_proc;

static void poke(void *at, const void *bytes, SIZE_T n)
{
    DWORD old;
    if (VirtualProtect(at, n, PAGE_EXECUTE_READWRITE, &old)) {
        memcpy(at, bytes, n);
        VirtualProtect(at, n, old, &old);
        FlushInstructionCache(GetCurrentProcess(), at, n);
    }
}

/* Remplace une fonction importee par un module du jeu. */
static void hook_import(HMODULE mod, const char *dll, const char *name, void *repl)
{
    BYTE *base = (BYTE *)mod;
    IMAGE_NT_HEADERS *nt;
    IMAGE_IMPORT_DESCRIPTOR *d;
    if (!mod) return;
    nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    d = (IMAGE_IMPORT_DESCRIPTOR *)(base + nt->OptionalHeader.DataDirectory[1].VirtualAddress);
    for (; d->Name; d++) {
        DWORD *names, *addrs;
        if (lstrcmpiA((char *)base + d->Name, dll) || !d->OriginalFirstThunk) continue;
        names = (DWORD *)(base + d->OriginalFirstThunk);
        addrs = (DWORD *)(base + d->FirstThunk);
        for (; *names; names++, addrs++)
            if (!(*names & 0x80000000u) && !strcmp((char *)base + *names + 2, name))
                poke(addrs, &repl, sizeof repl);
    }
}

/* Centre la fenetre sur son ecran ; a la resolution du bureau elle le remplit. */
static void centre(int w, int h, int *x, int *y)
{
    MONITORINFO mi;
    POINT origin = { 0, 0 };
    HMONITOR mon = g_window ? MonitorFromWindow(g_window, MONITOR_DEFAULTTOPRIMARY)
                            : MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY);
    mi.cbSize = sizeof mi;
    GetMonitorInfoA(mon, &mi);
    *x = mi.rcMonitor.left + (mi.rcMonitor.right - mi.rcMonitor.left - w) / 2;
    *y = mi.rcMonitor.top + (mi.rcMonitor.bottom - mi.rcMonitor.top - h) / 2;
    if (*x < mi.rcMonitor.left) *x = mi.rcMonitor.left;
    if (*y < mi.rcMonitor.top) *y = mi.rcMonitor.top;
}

/* ---- Souris ----
 * Le jeu lit la position du curseur de Windows, mais en mode fenetre il prend aussi la souris en
 * exclusivite avec DirectInput, ce qui fige ce curseur au milieu de l'ecran. On utilise donc le
 * mode partage, que le jeu emploie deja en plein ecran. On rend aussi la souris quand on quitte
 * le jeu, qui essaie sinon de la reprendre a chaque image. */
#define MOUSE_REFRESH 3   /* rangs dans la table de la classe ISMouse */
#define MOUSE_RESUME  4
#define MOUSE_SUSPEND 6
#define MOUSE_SHARED(mouse) (*(int *)((BYTE *)(mouse) + 0x04)) /* 0 = exclusif, 1 = partage */
#define MOUSE_DEVICE(mouse) (*(void **)((BYTE *)(mouse) + 0x5C))
#define DEVICE_UNACQUIRE 8

typedef void (__thiscall *MouseCall_t)(void *);
typedef HRESULT (WINAPI *Unacquire_t)(void *);
static MouseCall_t g_mouse_refresh, g_mouse_resume;
static void **g_mouse; /* gISMouse */

static void clip_cursor(HWND w);

static BOOL game_in_front(void)
{
    return !g_window || (g_active && GetForegroundWindow() == g_window);
}

/* Le mode ne peut changer que souris rendue. Le jeu la reprend ensuite de lui-meme. */
static void share_mouse(void *mouse)
{
    void *device = MOUSE_DEVICE(mouse);
    if (MOUSE_SHARED(mouse)) return;
    MOUSE_SHARED(mouse) = 1;
    ((Unacquire_t)(*(void ***)device)[DEVICE_UNACQUIRE])(device);
    if (g_window) clip_cursor(g_window);
}

static void __fastcall my_mouse_refresh(void *mouse)
{
    share_mouse(mouse);
    g_mouse_refresh(mouse);
}

static void __fastcall my_mouse_resume(void *mouse)
{
    share_mouse(mouse);
    if (game_in_front()) g_mouse_resume(mouse);
}

static void watch_mouse(HMODULE engine)
{
    void **table = (void **)(void *)GetProcAddress(engine, "??_7ISMouse@@6B@");
    void *refresh = (void *)my_mouse_refresh, *resume = (void *)my_mouse_resume;
    if (g_mouse_resume || !table ||
        table[MOUSE_REFRESH] != (void *)GetProcAddress(engine, "?Refresh@ISMouse@@UAEXXZ") ||
        table[MOUSE_RESUME] != (void *)GetProcAddress(engine, "?Resume@ISMouse@@UAEXXZ") ||
        table[MOUSE_SUSPEND] != (void *)GetProcAddress(engine, "?Suspend@ISMouse@@UAEXXZ")) return;
    g_mouse = (void **)(void *)GetProcAddress(engine, "?gISMouse@@3PAVISMouse@@A");
    g_mouse_refresh = (MouseCall_t)table[MOUSE_REFRESH];
    g_mouse_resume = (MouseCall_t)table[MOUSE_RESUME];
    poke(&table[MOUSE_REFRESH], &refresh, sizeof refresh);
    poke(&table[MOUSE_RESUME], &resume, sizeof resume);
}

static void release_mouse(void)
{
    if (g_mouse_resume && g_mouse && *g_mouse) ((MouseCall_t)(*(void ***)*g_mouse)[MOUSE_SUSPEND])(*g_mouse);
    ClipCursor(NULL);
}

static void clip_cursor(HWND w)
{
    RECT r;
    if (g_clip && game_in_front() && !IsIconic(w) && GetClientRect(w, &r)) {
        MapWindowPoints(w, NULL, (POINT *)&r, 2);
        ClipCursor(&r);
    }
}

static LRESULT CALLBACK window_proc(HWND w, UINT msg, WPARAM wp, LPARAM lp)
{
    LRESULT res;
    if (msg == WM_ACTIVATEAPP) g_active = wp != 0;
    res = CallWindowProcA(g_game_proc, w, msg, wp, lp);
    switch (msg) {
    case WM_ACTIVATEAPP:
        if (wp) clip_cursor(w);
        else release_mouse();
        break;
    case WM_KILLFOCUS:
    case WM_DESTROY:          release_mouse(); break;
    case WM_SETFOCUS:
    case WM_LBUTTONDOWN:
    case WM_WINDOWPOSCHANGED: clip_cursor(w); break;
    }
    return res;
}

/* Retire le cadre de la fenetre du jeu et la suit. */
static BOOL adopt_window(HWND w)
{
    LONG style = GetWindowLongA(w, GWL_STYLE), ex;
    if (GetParent(w) || (style & WS_CHILD) || (style & WS_FRAMED) != WS_FRAMED) return FALSE;
    if ((WNDPROC)GetWindowLongA(w, GWL_WNDPROC) != window_proc) {
        g_window = w;
        g_game_proc = (WNDPROC)SetWindowLongA(w, GWL_WNDPROC, (LONG)window_proc);
    }
    ex = GetWindowLongA(w, GWL_EXSTYLE);
    SetWindowLongA(w, GWL_STYLE, (style & ~(LONG)WS_FRAMED) | (LONG)(WS_POPUP | WS_SYSMENU | WS_MINIMIZEBOX));
    SetWindowLongA(w, GWL_EXSTYLE, ex & ~(WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE | WS_EX_CLIENTEDGE | WS_EX_STATICEDGE));
    return TRUE;
}

/* Sans cadre, la fenetre a exactement la taille de l'image. */
static BOOL WINAPI my_AdjustWindowRect(LPRECT r, DWORD style, BOOL menu)
{
    return style == WS_FRAMED ? TRUE : AdjustWindowRect(r, style, menu);
}

static BOOL WINAPI my_SetWindowPos(HWND w, HWND after, int x, int y, int cx, int cy, UINT flags)
{
    if (!(flags & SWP_NOSIZE) && adopt_window(w)) flags |= SWP_FRAMECHANGED;
    if (w == g_window && !(flags & SWP_NOSIZE)) {
        centre(cx, cy, &x, &y);
        flags &= ~SWP_NOMOVE;
    }
    return SetWindowPos(w, after, x, y, cx, cy, flags);
}

/* Le jeu change de resolution avec une scene encore ouverte : on la ferme avant.
 * On remplace l'appel dans les modules du jeu et pas la table de Direct3D : la couche de
 * compatibilite de Windows (apphelp) modifie deja cette table, et les deux s'appelleraient
 * l'une l'autre sans fin. */
static HRESULT WINAPI my_Reset(void *dev, void *pp)
{
    void **vt = *(void ***)dev;
    ((EndScene_t)vt[35])(dev);
    return ((Reset_t)vt[14])(dev, pp);
}

static void redirect_reset(const char *module, DWORD rva, const BYTE *before, const BYTE *start, SIZE_T n)
{
    BYTE *p = (BYTE *)GetModuleHandleA(module), code[16];
    LONG rel;
    if (!p) return;
    p += rva;
    if (memcmp(p, before, n)) return;
    memcpy(code, start, n - 4);               /* les memes parametres, puis call my_Reset */
    rel = (LONG)((BYTE *)my_Reset - (p + n));
    memcpy(code + n - 4, &rel, 4);
    poke(p, code, n);
}

static void redirect_resets(void)
{
    /* Changement de resolution : mov ecx,[edx]; push eax; push edx; call [ecx+38h] */
    static const BYTE a[] = { 0x8B, 0x0A, 0x50, 0x52, 0xFF, 0x51, 0x38 }, a2[] = { 0x50, 0x52, 0xE8 };
    /* Retour apres une perte de l'ecran : mov edx,[eax]; add ecx,74h; push ecx; push eax; call [edx+38h] */
    static const BYTE b[] = { 0x8B, 0x10, 0x83, 0xC1, 0x74, 0x51, 0x50, 0xFF, 0x52, 0x38 },
                      b2[] = { 0x83, 0xC1, 0x74, 0x51, 0x50, 0xE8 };
    redirect_reset("DX8HRDisplay.dll", 0x2E3C7, a, a2, sizeof a);
    redirect_reset("DX8HRDisplay.dll", 0x2EDEB, b, b2, sizeof b);
    redirect_reset("DX8HRTnLDisplay.dll", 0x2E4CF, a, a2, sizeof a);
    redirect_reset("DX8HRTnLDisplay.dll", 0x32981, a, a2, sizeof a);
    redirect_reset("DX8HRTnLDisplay.dll", 0x2EEF3, b, b2, sizeof b);
}

/* ---- Case "Borderless Window" dans Game Settings > Video ----
 * Le jeu contient une case "Vertical Sync" cachee, qu'il n'utilise nulle part.
 * On la rend visible sous la liste des resolutions et on lui donne ce role. */
#define UI_VSYNC_ID      1650
#define UI_VSYNC_INDEX   85
#define UI_MINIMAP_ID    402
#define MINIMAP_MAX      254   /* pixels, marges comprises */
#define TEXT_LABEL       7195
#define TEXT_HELP        8594
#define FORM_CONTROLS    0x2B0
#define CHECKBOX_CHECKED 0x154

typedef void (__thiscall *SetChecked_t)(void *, BOOL);
typedef int (__cdecl *Apply_t)(BYTE *, void *, void *);
static const Apply_t g_apply = (Apply_t)0x0067DE41;
static void *g_populate = (void *)0x0067EABA;

static BOOL desktop_mode(DEVMODEA *dm)
{
    memset(dm, 0, sizeof *dm);
    dm->dmSize = sizeof *dm;
    return EnumDisplaySettingsA(NULL, ENUM_CURRENT_SETTINGS, dm);
}

/* La mini-carte est dessinee dans une image de 256 x 256. Le jeu etire l'interface a la forme de
 * l'ecran, et il n'a ete prevu que pour le 4:3, ou ce cadre est un carre de 256 pixels au plus.
 * - En 16:9, le cadre depasse 256 pixels en largeur seulement. Le jeu ramene alors l'image entiere
 *   dans le cadre, marge vide comprise : le terrain et les points sont ecrases en hauteur, mais pas
 *   le cadre de vue ni les clics.
 * - Au-dela de 1200 lignes, le cadre est plus haut que l'image et le jeu ecrit hors de sa memoire
 *   (plantage au debut d'une partie, par exemple en 2560x1440).
 * On rend donc au cadre sa forme carree, centree, dans la limite de l'image. Le cadre de vue, les
 * clics et les signaux passent par deux constantes (1/800 de la largeur, 1/600 de la hauteur) qui
 * ne servent qu'a la mini-carte : on les met a la meme echelle. */
static void square_minimap(float *rect) /* gauche, droite, bas, haut, en fraction de l'ecran */
{
    float sw = (float)*GAME_WIDTH, sh = (float)*GAME_HEIGHT, w, h, side, margin, unit;
    if (sw < 800.0f || sh < 600.0f) return;
    w = (rect[1] - rect[0]) * sw;
    h = (rect[2] - rect[3]) * sh;
    side = w < h ? w : h;
    if (side > MINIMAP_MAX) side = MINIMAP_MAX;
    unit = side / h / 600.0f;                  /* hauteur */
    poke(MINIMAP_UNIT_Y, &unit, 4);
    unit *= sh / sw;                           /* largeur : les memes pixels */
    poke(MINIMAP_UNIT_X, &unit, 4);
    margin = (w - side) / 2 / sw;
    rect[0] += margin;
    rect[1] -= margin;
    margin = (h - side) / 2 / sh;
    rect[2] -= margin;
    rect[3] += margin;
}

/* ---- Dezoom ----
 * La camera recule jusqu'a une distance ecrite en dur. On la multiplie, avec la distance
 * d'affichage. C'est un reglage local : chaque joueur a deja son propre zoom en ligne. */
static void set_zoom(void)
{
    static const float far_view = 26.29f, distance = -10.54f;
    char text[16];
    float k, far2, distance2;
    GetPrivateProfileStringA("Affichage", "Dezoom", "1", text, sizeof text, g_ini);
    k = (float)atof(text);
    if (!(k > 1.0f)) return;
    if (k > ZOOM_MAX) k = ZOOM_MAX;
    if (memcmp(ZOOM_FAR, &far_view, 4) || memcmp(ZOOM_DISTANCE, &distance, 4)) return;
    far2 = far_view * k;
    distance2 = distance * k;
    poke(ZOOM_FAR, &far2, 4);
    poke(ZOOM_DISTANCE, &distance2, 4);
    /* La camera du jeu a deja lu ces valeurs a son demarrage. */
    if (!memcmp(CAMERA_FAR, &far_view, 4)) poke(CAMERA_FAR, &far2, 4);
    if (!memcmp(CAMERA_DISTANCE, &distance, 4)) poke(CAMERA_DISTANCE, &distance2, 4);
}

/* Au premier lancement, le jeu choisit lui-meme ses reglages et repasse en 1024x768.
 * On garde la taille de l'ecran. */
static void keep_resolution(void)
{
    static const BYTE stores[] = { 0x89, 0x1D, 0x2C, 0xEA, 0x99, 0x00, 0xA3, 0x0C, 0xEA, 0x99, 0x00,
                                   0x89, 0x0D, 0x08, 0xEA, 0x99, 0x00 };
    BYTE nops[sizeof stores];
    if (memcmp(AUTO_RESOLUTION, stores, sizeof stores)) return;
    memset(nops, 0x90, sizeof nops);
    poke(AUTO_RESOLUTION, nops, sizeof nops);
}

static BOOL WINAPI my_ReadFile(HANDLE f, LPVOID buf, DWORD n, LPDWORD got, LPOVERLAPPED ov)
{
    BOOL ok = ReadFile(f, buf, n, got, ov);
    BYTE *r = buf;
    if (!ok || n != UI_RECORD_SIZE || !got || *got != n) return ok;
    regles_ui_record(r);
    if (*(DWORD *)(r + 656) == UI_MINIMAP_ID && !strncmp((char *)r, "SRMMiniMap", 10))
        square_minimap((float *)(r + 632));
    if (*(DWORD *)(r + 656) == UI_VSYNC_ID && !strcmp((char *)r, "GS Vsync Checkbox")) {
        static const float place[4] = { 0.1885f, 0.4551f, 0.8250f, 0.7800f }; /* gauche, droite, bas, haut */
        memcpy(r + 632, place, sizeof place);
        *(DWORD *)(r + 904) = 13;   /* memes valeurs que les cases visibles voisines */
        *(DWORD *)(r + 928) = 257;
    }
    return ok;
}

static int WINAPI my_LoadStringA(HINSTANCE inst, UINT id, LPSTR out, int max)
{
    const char *text = id == TEXT_LABEL ? "Borderless Window"
                     : id == TEXT_HELP ? "Runs the game in a window without borders. Takes effect the next time you start the game."
                     : regles_text(id);
    if (!text || !out || max <= 0) return LoadStringA(inst, id, out, max);
    lstrcpynA(out, text, max);
    return lstrlenA(out);
}

static void *settings_checkbox(BYTE *form)
{
    void **controls = form ? *(void ***)(form + FORM_CONTROLS) : NULL;
    return controls ? controls[UI_VSYNC_INDEX] : NULL;
}

static void __cdecl on_populate(BYTE *form)
{
    static SetChecked_t set_checked;
    void *box = settings_checkbox(form);
    if (!set_checked)
        set_checked = (SetChecked_t)(void *)GetProcAddress(GetModuleHandleA("Low-Level Engine.dll"),
                                                           "?SetChecked@UICheckBox@@QAEX_N@Z");
    if (box && set_checked)
        set_checked(box, GetPrivateProfileIntA("Affichage", "SansBord", 1, g_ini) != 0);
}

/* Bouton OK des options. */
static int __cdecl my_apply(BYTE *form, void *a, void *b)
{
    BYTE *box = settings_checkbox(form);
    DWORD w = *GAME_WIDTH, h = *GAME_HEIGHT;
    DEVMODEA dm;
    int result;
    if (box) {
        int want = box[CHECKBOX_CHECKED] != 0;
        if (want != (GetPrivateProfileIntA("Affichage", "SansBord", 1, g_ini) != 0))
            WritePrivateProfileStringA("Affichage", "SansBord", want ? "1" : "0", g_ini);
    }
    result = g_apply(form, a, b);
    /* Le joueur a choisi une autre resolution : on la respecte aux prochains lancements. */
    if (g_borderless && (w != *GAME_WIDTH || h != *GAME_HEIGHT) && desktop_mode(&dm))
        WritePrivateProfileStringA("Affichage", "ResolutionBureau",
                                   dm.dmPelsWidth == *GAME_WIDTH && dm.dmPelsHeight == *GAME_HEIGHT ? "1" : "0", g_ini);
    return result;
}

static __attribute__((naked)) void populate_stub(void)
{
    __asm__("pushl 4(%%esp)\n call %P0\n addl $4, %%esp\n jmp *%1" :: "i"(on_populate), "m"(g_populate));
}

static void redirect_call(DWORD at, void *from, void *to)
{
    BYTE *p = (BYTE *)at;
    LONG rel = (LONG)((BYTE *)to - (p + 5));
    if (p[0] == 0xE8 && p + 5 + *(LONG *)(p + 1) == (BYTE *)from) poke(p + 1, &rel, 4);
}

/* Le jeu charge son module reseau apres nous : on le guette. */
static HMODULE WINAPI my_LoadLibraryA(LPCSTR name)
{
    HMODULE m = LoadLibraryA(name);
    potes_watch(g_ini);
    return m;
}

static HMODULE WINAPI my_LoadLibraryExA(LPCSTR name, HANDLE file, DWORD flags)
{
    HMODULE m = LoadLibraryExA(name, file, flags);
    potes_watch(g_ini);
    return m;
}

/* Le jeu choisit ses calculs de matrices selon le processeur, et la partie en depend : deux PC qui
 * choisissent autrement se desynchronisent. On cache 3DNow!, que seuls de vieux AMD ont encore. */
static BOOL WINAPI my_IsProcessorFeaturePresent(DWORD feature)
{
    return feature != PF_3DNOW_INSTRUCTIONS_AVAILABLE && IsProcessorFeaturePresent(feature);
}

static void add_option(HMODULE engine)
{
    hook_import(GetModuleHandleA(NULL), "KERNEL32.dll", "IsProcessorFeaturePresent", my_IsProcessorFeaturePresent);
    hook_import(engine, "KERNEL32.dll", "IsProcessorFeaturePresent", my_IsProcessorFeaturePresent);
    hook_import(engine, "KERNEL32.dll", "LoadLibraryA", my_LoadLibraryA);
    hook_import(engine, "KERNEL32.dll", "LoadLibraryExA", my_LoadLibraryExA);
    potes_watch(g_ini);
    hook_import(engine, "KERNEL32.dll", "ReadFile", my_ReadFile);
    hook_import(engine, "USER32.dll", "LoadStringA", my_LoadStringA);
    if (!memcmp(ONLY_4_3_JNE, "\x75\x09\x51\x8B", 4)) poke(ONLY_4_3_JNE, "\x90\x90", 2);
    if (*(DWORD *)MAX_LIST_WIDTH == 1600) poke(MAX_LIST_WIDTH, "\x80\x07\0\0", 4); /* 1920 */
    regles_setup();
    redirect_call(0x0067D499, (void *)g_apply, my_apply);
    redirect_call(0x0067D8A8, (void *)g_apply, my_apply);
    redirect_call(0x0067E442, g_populate, populate_stub);
    redirect_call(0x0067E8C7, g_populate, populate_stub);
}

static BOOL right_game_version(void)
{
    static const BYTE splash[] = { 0x75, 0x19, 0x8B, 0x4E, 0x08 };
    IMAGE_NT_HEADERS *nt;
    BYTE *base = (BYTE *)GetModuleHandleA(NULL);
    if (base != (BYTE *)0x00400000) return FALSE;
    nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    return nt->OptionalHeader.SizeOfImage > 0x5A0000 && !memcmp(SPLASH_END_JNE, splash, sizeof splash);
}

static void setup(void)
{
    HMODULE engine = GetModuleHandleA("Low-Level Engine.dll");
    static int option_added;

    if (!option_added) {
        add_option(engine);
        option_added = 1;
        set_zoom();
    }
    if (g_borderless && !g_patched) {
        DEVMODEA dm;
        if (g_desktop && desktop_mode(&dm)) {
            *GAME_WIDTH = dm.dmPelsWidth;
            *GAME_HEIGHT = dm.dmPelsHeight;
            *GAME_DEPTH = 32;
            keep_resolution();
        }
        SetProcessDPIAware();
        if (*FULLSCREEN_FLAG) {
            /* L'ecran de chargement a ete ouvert : le jeu doit toujours le refermer. */
            poke(SPLASH_END_JNE, "\x90\x90", 2);
            *FULLSCREEN_FLAG = 0;
        }
        hook_import(engine, "USER32.dll", "AdjustWindowRect", my_AdjustWindowRect);
        hook_import(engine, "USER32.dll", "SetWindowPos", my_SetWindowPos);
        watch_mouse(engine);
        g_patched = 1;
    }
    /* Le jeu recharge ses modules video : a refaire a chaque fois. */
    if (g_borderless) {
        hook_import(GetModuleHandleA("DX8HRDisplay.dll"), "USER32.dll", "AdjustWindowRect", my_AdjustWindowRect);
        hook_import(GetModuleHandleA("DX8HRTnLDisplay.dll"), "USER32.dll", "AdjustWindowRect", my_AdjustWindowRect);
        redirect_resets();
    }
}

static BOOL load_real(void)
{
    char path[MAX_PATH];
    HMODULE self;
    UINT n;
    if (g_real) return TRUE;
    /* Le jeu charge et decharge ses modules video : celui-ci doit rester en memoire. */
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                       (LPCSTR)load_real, &self);
    n = GetSystemDirectoryA(path, MAX_PATH);
    if (!n || n > MAX_PATH - 12) return FALSE;
    lstrcatA(path, "\\d3d8.dll");
    g_real = LoadLibraryA(path);
    return g_real != NULL;
}

__declspec(dllexport) void *WINAPI Direct3DCreate8(UINT sdk)
{
    static int known = -1;
    Direct3DCreate8_t create;
    if (!load_real()) return NULL;
    create = (Direct3DCreate8_t)(void *)GetProcAddress(g_real, "Direct3DCreate8");
    if (!create) return NULL;
    /* Verifie une seule fois : setup() modifie les octets qui servent a reconnaitre la version. */
    if (known < 0) known = right_game_version();
    if (known) setup();
    return create(sdk);
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        char *slash;
        DisableThreadLibraryCalls(inst);
        GetModuleFileNameA(inst, g_ini, MAX_PATH);
        slash = strrchr(g_ini, '\\');
        lstrcpyA(slash ? slash + 1 : g_ini, "SansBord.ini");
        g_borderless = GetPrivateProfileIntA("Affichage", "SansBord", 1, g_ini) != 0;
        g_desktop = GetPrivateProfileIntA("Affichage", "ResolutionBureau", 1, g_ini) != 0;
        g_clip = GetPrivateProfileIntA("Affichage", "BloquerSouris", 1, g_ini) != 0;
    }
    return TRUE;
}
