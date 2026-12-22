/* Regles de partie en plus : ressources sans fin, population maximale sans maisons.
 *
 * Chaque joueur calcule toute la partie de son cote. Une regle ne doit donc jamais etre active chez
 * l'un et pas chez l'autre. Pour cela :
 *  - les deux regles sont dans un octet des options de partie que le jeu n'utilise pas, mais qu'il
 *    recopie et enregistre deja (sauvegardes, parties enregistrees) ;
 *  - en ligne, elles passent par les messages d'options du jeu, avec des numeros qu'il ne connait
 *    pas : un joueur sans ce module les ignore ;
 *  - ce module se signale a l'hote en arrivant dans le salon. L'hote ne peut ni cocher une regle ni
 *    lancer la partie avec elle tant qu'un joueur ne s'est pas signale.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include "regles.h"

#define RULES            (*(volatile BYTE *)(OPTIONS + OPTIONS_RULES))
#define RULE_RESOURCES   1
#define RULE_POPULATION  2

/* Options de la partie : 16 joueurs de 0x44 octets, puis les reglages. */
#define OPTIONS          ((BYTE *)0x0099F480)
#define OPTIONS_TYPE     0x4C0                    /* 0 = carte aleatoire */
#define TYPE_SAVED       2
#define OPTIONS_RULES    0x501                    /* octet libre */
#define SAVED_OPTIONS    ((BYTE *)0x0099C1D0)     /* les memes, relues dans une sauvegarde */
#define OPTIONS_LOCK     (*(void **)0x0099F938)
#define SLOT_SIZE        0x44
#define SLOT_COUNT       16
#define SLOT_NAME        0x0C
#define SLOT_READY       0x41
#define COUNTDOWN        (*(volatile BYTE *)0x009D14F8)

/* Joueur, une fois la partie lancee. */
#define POPULATION_LIMIT 0x005CCC94               /* fonction du jeu */
#define POPULATION_PER_PLAYER ((volatile int *)0x0099EF38)
#define MAX_POPULATION   40000                    /* affiche a l'ecran, pour toutes les civilisations */
#define MAX_AI_CITIZENS  60                       /* plafond prevu par les developpeurs pour un ordinateur */
#define PLAYER_POWERS    0xD08
#define PLAYER_CIV       0xD58
#define PLAYER_HOUSES    0xE9C
#define PLAYER_POP_BONUS 0xF20
#define PLAYER_HOUSE_BONUS 0xF24
#define CIV_NEEDS_HOUSES 0x6C

/* Partie en reseau, ou son equivalent en solo. */
#define NETWORK          (*(BYTE **)0x0099FD8C)
#define NET_IS_HOST      4
#define NET_SEND         5
#define EVERYONE         0xFF

/* Message "une option a change". */
#define MESSAGE_SIZE     0x2C
#define MESSAGE_SENDER   0x0A
#define MESSAGE_ID       0x10
#define MESSAGE_VALUE    0x28
#define ID_HELLO         0x5B01                   /* invite : j'ai ce module, valeur = version */
#define ID_RULES         0x5B02                   /* hote : voici les regles */
#define PROTOCOL         2                        /* a changer si le calcul d'une regle change */

/* Ecran de creation : deux cases que le jeu contient mais n'affiche jamais. */
#define SCREENS          (*(void **)0x0099FCD0)
#define FORM_CONTROLS    0x2B0
#define BOX_CHECKED      0x154
#define BOX_SHOW         (0x74 / 4)
#define ID_HELP_BOX      2399
#define ID_BOX_RESOURCES 2095
#define ID_BOX_POPULATION 1332
#define INDEX_RESOURCES  276
#define INDEX_POPULATION 220
#define TEXT_RESOURCES       61001
#define TEXT_POPULATION      61002
#define TEXT_RESOURCES_HELP  61003
#define TEXT_POPULATION_HELP 61004
#define EVENT_CHECKED    0x3E9
#define EVENT_UNCHECKED  0x3EA

#define IMPORT(at)       (*(void **)(at))
typedef struct { BYTE bytes[32]; } Text;          /* UWideString, 20 octets */
typedef void  (__thiscall *Void0_t)(void *);
typedef void *(__thiscall *FromChars_t)(void *, const char *);
typedef void *(__thiscall *FromText_t)(void *, const void *);
typedef void  (__thiscall *SetEvent_t)(void *, DWORD, void *);
typedef void  (__thiscall *SetFlag_t)(void *, int);
typedef BYTE  (__thiscall *Ask_t)(void *);
typedef void  (__thiscall *Send_t)(void *, void *, DWORD);
typedef void *(__thiscall *Message_t)(void *, DWORD, DWORD, void *);
typedef BYTE  (__thiscall *SlotClient_t)(void *, DWORD);
typedef void *(__thiscall *Box_t)(void *, void *, int, int, int, int, int);
typedef int   (__thiscall *Take_t)(void *, int);
typedef int   (__thiscall *Count_t)(void *);

#define text_from_chars  ((FromChars_t)IMPORT(0x007E48AC))
#define text_free        ((Void0_t)IMPORT(0x007E48A8))
#define write_lock       ((Void0_t)IMPORT(0x007E30F4))
#define write_unlock     ((Void0_t)IMPORT(0x007E30F0))
#define event_create     ((Void0_t)IMPORT(0x007E32B0))
#define event_release    ((Void0_t)IMPORT(0x007E4884))
#define set_event        ((SetEvent_t)IMPORT(0x007E3298))
#define set_disabled     ((SetFlag_t)IMPORT(0x007E43B4))
#define game_new         ((void *(__cdecl *)(SIZE_T))0x007D49B6)
#define option_message   ((Message_t)0x00500299)
#define option_receive   ((Void0_t)0x005002F0)
#define lobby_receive    ((Void0_t)0x004FFCC8)
#define lobby_changed()  ((Void0_t)0x00788A21)(*(void **)0x0099FCA0)
#define refresh_screen   ((void (__cdecl *)(BYTE *, BYTE *))0x0068F843)
#define attach_events    ((void (__cdecl *)(BYTE *))0x0068CFBD)
#define can_start        ((BYTE (__cdecl *)(void))0x0068BC31)
#define show_checked     ((void (__cdecl *)(void *, int))0x00690AE2)
#define message_box      ((Box_t)0x0077DF2B)
#define slot_client      ((SlotClient_t)0x00512E35)
#define take_resource    ((Take_t)0x006F3EE0)
#define citizen_target   ((Count_t)0x004B0FB2)
#define civilization     ((BYTE *(__cdecl *)(DWORD))0x00417A99)

static volatile BYTE g_known[256];                /* version annoncee par chaque joueur connecte */
static void *g_event_table[5];
static BOOL g_installed;

static void poke(DWORD at, const void *bytes, SIZE_T n)
{
    DWORD old;
    if (VirtualProtect((void *)at, n, PAGE_EXECUTE_READWRITE, &old)) {
        memcpy((void *)at, bytes, n);
        VirtualProtect((void *)at, n, old, &old);
        FlushInstructionCache(GetCurrentProcess(), (void *)at, n);
    }
}

/* ---- Effet des regles dans la partie ---- */

/* Une sauvegarde rapporte ses propres options, sans toucher a celles du salon. */
static BYTE active_rules(void)
{
    return *(volatile DWORD *)(OPTIONS + OPTIONS_TYPE) == TYPE_SAVED ? SAVED_OPTIONS[OPTIONS_RULES] : RULES;
}

/* Recolte : le gisement garde ce qu'il contient, le joueur recoit la meme chose que d'habitude. */
static int __fastcall my_take(void *source, void *unused, int amount)
{
    (void)unused;
    return active_rules() & RULE_RESOURCES ? 0 : take_resource(source, amount);
}

/* Population maximale d'un joueur. Remplace la fonction du jeu, reprise ici a l'identique :
 * reglage de la partie plus bonus, puis limite des maisons si la civilisation en a besoin. */
static int __fastcall my_population_limit(BYTE *player, void *unused, int without_houses)
{
    int bonus = *(int *)(player + PLAYER_HOUSE_BONUS), houses;
    int limit = *(int *)(player + PLAYER_POP_BONUS) + *POPULATION_PER_PLAYER + bonus;
    (void)unused;
    if (active_rules() & RULE_POPULATION) limit = MAX_POPULATION, without_houses = 1;
    /* Ce pouvoir fait compter chaque unite pour moitie : le jeu double la limite et divise l'affichage. */
    if ((*(BYTE **)(player + PLAYER_POWERS))[6] & 0x10) limit = 2 * limit - 1;
    if ((BYTE)without_houses || !civilization(*(DWORD *)(*(BYTE **)(player + PLAYER_CIV) + 0x16D4))[CIV_NEEDS_HOUSES])
        return limit;
    houses = *(int *)(player + PLAYER_HOUSES) + bonus;
    return limit < houses ? limit : houses;
}

/* Paysans voulus par un ordinateur : une part de sa population maximale. Avec 40 000, il en voulait 200
 * et les entassait sur un gisement qui ne se vide plus. */
static int __fastcall my_citizen_target(void *ai)
{
    int wanted = citizen_target(ai);
    return active_rules() & RULE_POPULATION && wanted > MAX_AI_CITIZENS ? MAX_AI_CITIZENS : wanted;
}

/* ---- Salon ---- */

static BOOL is_host(void)
{
    BYTE *net = NETWORK;
    return net && ((Ask_t)(*(void ***)net)[NET_IS_HOST])(net);
}

static void send_option(DWORD id, DWORD value)
{
    BYTE *net = NETWORK;
    void *message = net ? game_new(MESSAGE_SIZE) : NULL;
    Text empty;
    if (!message) return;
    text_from_chars(&empty, "");
    option_message(message, id, value, &empty);
    text_free(&empty);
    ((Send_t)(*(void ***)net)[NET_SEND])(net, message, EVERYONE);
}

static void __fastcall my_option_receive(BYTE *message)
{
    DWORD id = *(DWORD *)(message + MESSAGE_ID), value = *(DWORD *)(message + MESSAGE_VALUE);
    if (id == ID_HELLO) {
        if (!is_host()) return;
        g_known[message[MESSAGE_SENDER]] = (BYTE)value;
        send_option(ID_RULES, RULES);
    } else if (id == ID_RULES) {
        if (is_host()) return;                    /* l'hote a deja la bonne valeur */
        write_lock(OPTIONS_LOCK);
        RULES = (BYTE)value;
        write_unlock(OPTIONS_LOCK);
        lobby_changed();
    } else {
        option_receive(message);
    }
}

/* L'hote envoie toutes les options a un joueur qui arrive. */
static void __fastcall my_lobby_receive(void *message)
{
    if (!is_host()) RULES = 0;
    lobby_receive(message);
    if (!is_host()) send_option(ID_HELLO, PROTOCOL);
}

static void __cdecl forget_player(DWORD client)
{
    g_known[(BYTE)client] = 0;
}

static void __cdecl forget_everyone(void)
{
    memset((void *)g_known, 0, sizeof g_known);
}

static void *g_server_leave = (void *)0x00512348, *g_server_free = (void *)0x00511507;

static __attribute__((naked)) void my_server_leave(void)
{
    __asm__("pushl %%ecx\n pushl 8(%%esp)\n call %P0\n addl $4, %%esp\n popl %%ecx\n jmp *%1"
            :: "i"(forget_player), "m"(g_server_leave));
}

static __attribute__((naked)) void my_server_free(void)
{
    __asm__("pushl %%ecx\n call %P0\n popl %%ecx\n jmp *%1" :: "i"(forget_everyone), "m"(g_server_free));
}

/* Premier joueur qui n'a pas la meme version du module, ou NULL. */
static BYTE *player_without_module(void)
{
    int i;
    for (i = 1; i < SLOT_COUNT; i++) {
        BYTE *slot = OPTIONS + i * SLOT_SIZE;
        DWORD type = *(DWORD *)slot;
        if ((type == 1 || type == 2) && g_known[slot_client(NETWORK, i)] != PROTOCOL) return slot;
    }
    return NULL;
}

static void warn_missing(BYTE *slot)
{
    static FromText_t add_text;
    static FromChars_t add_chars;
    Text message;
    HMODULE engine = GetModuleHandleA("Low-Level Engine.dll");
    if (!add_text) add_text = (FromText_t)(void *)GetProcAddress(engine, "??YUWideString@@QAEAAV0@ABV0@@Z");
    if (!add_chars) add_chars = (FromChars_t)(void *)GetProcAddress(engine, "??YUWideString@@QAEAAV0@PBD@Z");
    if (!add_text || !add_chars) return;
    text_from_chars(&message, "Unlimited Resources and 40,000 Population need the same game module on every PC. Missing for: ");
    add_text(&message, slot + SLOT_NAME);
    add_chars(&message, ". Update that player's module or untick these options.");
    message_box(SCREENS, &message, 2, 0, 0, 1, 0);
    text_free(&message);
}

/* Verification du jeu avant le compte a rebours, puis juste avant le lancement. */
static BYTE __cdecl my_can_start(void)
{
    BYTE *missing = RULES ? player_without_module() : NULL;
    if (missing) {
        warn_missing(missing);
        return 0;
    }
    return can_start();
}

/* ---- Cases a cocher ---- */

static BYTE *box_of(BYTE *form, int index)
{
    BYTE **controls = form ? *(BYTE ***)(form + FORM_CONTROLS) : NULL;
    return controls ? controls[index] : NULL;
}

static int __fastcall on_click(void *event, void *unused, BYTE *form, BYTE *box)
{
    BYTE rule = box == box_of(form, INDEX_RESOURCES) ? RULE_RESOURCES : RULE_POPULATION;
    BYTE wanted = box[BOX_CHECKED] == 1 ? RULES | rule : RULES & ~rule;
    BYTE *missing;
    (void)event; (void)unused;
    if (wanted == RULES || !is_host()) return 0;
    missing = wanted & rule ? player_without_module() : NULL;
    if (missing) {
        show_checked(box, 0);
        warn_missing(missing);
        return 0;
    }
    write_lock(OPTIONS_LOCK);
    RULES = wanted;
    write_unlock(OPTIONS_LOCK);
    send_option(ID_RULES, wanted);
    show_checked(box, (wanted & rule) != 0);
    return 0;
}

static void __cdecl my_attach_events(BYTE *form)
{
    static const int boxes[] = { INDEX_RESOURCES, INDEX_POPULATION };
    int i;
    attach_events(form);
    for (i = 0; i < 2; i++) {
        BYTE *box = box_of(form, boxes[i]);
        void **event = game_new(12);
        if (!box || !event) continue;
        event_create(event);
        *event = g_event_table;
        set_event(box, EVENT_CHECKED, event);
        set_event(box, EVENT_UNCHECKED, event);
        event_release(event);
    }
}

static void show_box(BYTE *form, int index, int checked, int locked)
{
    BYTE *box = box_of(form, index);
    if (!box) return;
    show_checked(box, checked);
    set_disabled(box, locked);
    ((SetFlag_t)(*(void ***)box)[BOX_SHOW])(box, 1);
}

static void __cdecl my_refresh_screen(BYTE *options, BYTE *slot)
{
    typedef void *(__thiscall *Form_t)(void *, DWORD);
    void *manager = SCREENS;
    BYTE *form;
    int locked;
    refresh_screen(options, slot);
    form = ((Form_t)IMPORT(0x007E480C))(manager, 0x1A);
    if (form != ((BYTE *(__thiscall *)(void *))IMPORT(0x007E4810))(manager)) return;
    locked = *(DWORD *)(options + OPTIONS_TYPE) != 0 || !is_host() || slot[SLOT_READY] || COUNTDOWN;
    show_box(form, INDEX_RESOURCES, (options[OPTIONS_RULES] & RULE_RESOURCES) != 0, locked);
    show_box(form, INDEX_POPULATION, (options[OPTIONS_RULES] & RULE_POPULATION) != 0, locked);
}

/* Place les deux cases sous les autres et raccourcit d'autant le cadre d'aide. */
static void place(BYTE *r, float left, float right, float bottom, float top)
{
    float rect[4] = { left, right, bottom, top };
    memcpy(r + 632, rect, sizeof rect);
}

static void place_box(BYTE *r, float left, float right, DWORD text, DWORD help)
{
    place(r, left, right, 0.8090f, 0.7660f);
    *(DWORD *)(r + 720) = text;
    *(DWORD *)(r + 876) = *(DWORD *)(r + 900) = help;
    *(DWORD *)(r + 904) = 13;
    *(DWORD *)(r + 928) = 1;
}

void regles_ui_record(unsigned char *r)
{
    DWORD id = *(DWORD *)(r + 656);
    if (!g_installed) return;
    if (id == ID_HELP_BOX && !strcmp((char *)r, "M-SS Help Text Box"))
        place(r, 0.515f, 0.976f, 0.894f, 0.815f);
    else if (id == ID_BOX_RESOURCES && !strcmp((char *)r, "M-SS Game Op State of Peace Check Box"))
        place_box(r, 0.515f, 0.744f, TEXT_RESOURCES, TEXT_RESOURCES_HELP);
    else if (id == ID_BOX_POPULATION && !strcmp((char *)r, "M-SS Game Op Victory Check Box"))
        place_box(r, 0.748f, 0.976f, TEXT_POPULATION, TEXT_POPULATION_HELP);
}

const char *regles_text(unsigned id)
{
    switch (id) {
    case TEXT_RESOURCES:       return "Unlimited Resources";
    case TEXT_POPULATION:      return "40,000 Population";
    case TEXT_RESOURCES_HELP:  return "Mines, trees, farms and other resources never run out.";
    case TEXT_POPULATION_HELP: return "Every player can have 40,000 population from the start, whatever the Population Limit. No houses needed.";
    }
    return NULL;
}

/* ---- Installation ---- */

static const struct { DWORD at, from; void *to; } calls[] = {
    { 0x006ED8C6, 0x006F3EE0, my_take },          /* recolte normale */
    { 0x006EDA98, 0x006F3EE0, my_take },          /* perte quand trop d'ouvriers recoltent */
    { 0x006DD8C5, 0x006F3EE0, my_take },          /* mines automatiques */
    { 0x00439DDC, 0x004B0FB2, my_citizen_target },
    { 0x0047AAC0, 0x004B0FB2, my_citizen_target },
    { 0x004B33D7, 0x004B0FB2, my_citizen_target },
    { 0x0068BB67, 0x0068BC31, my_can_start },
    { 0x0068C286, 0x0068BC31, my_can_start },
    { 0x0068CBF1, 0x0068CFBD, my_attach_events },
    { 0x0068F824, 0x0068F843, my_refresh_screen },
    { 0x00690C08, 0x0068F843, my_refresh_screen },
    { 0x0069212D, 0x0068F843, my_refresh_screen },
};
static const struct { DWORD at, from; void *to; } methods[] = {
    { 0x007ECB60 + 4 * 10, 0x005002F0, my_option_receive },
    { 0x007ECB2C + 4 * 10, 0x004FFCC8, my_lobby_receive },
    { 0x007ED080 + 4 * 9,  0x00512348, my_server_leave },
    { 0x007ED080,          0x00511507, my_server_free },
};

static const BYTE limit_start[] = { 0x56, 0x8B, 0xF1, 0x8B, 0x86, 0x08, 0x0D, 0x00, 0x00 };

/* Tout ou rien : une regle a moitie installee ferait diverger les parties en ligne. */
void regles_setup(void)
{
    unsigned i;
    DWORD rel;
    if (memcmp((void *)POPULATION_LIMIT, limit_start, sizeof limit_start)) return;
    for (i = 0; i < sizeof calls / sizeof *calls; i++)
        if (*(BYTE *)calls[i].at != 0xE8 || calls[i].at + 5 + *(DWORD *)(calls[i].at + 1) != calls[i].from) return;
    for (i = 0; i < sizeof methods / sizeof *methods; i++)
        if (*(DWORD *)methods[i].at != methods[i].from) return;

    memcpy(g_event_table, (void *)0x007F62D4, sizeof g_event_table);
    g_event_table[1] = (void *)on_click;
    for (i = 0; i < sizeof calls / sizeof *calls; i++) {
        rel = (DWORD)calls[i].to - (calls[i].at + 5);
        poke(calls[i].at + 1, &rel, 4);
    }
    for (i = 0; i < sizeof methods / sizeof *methods; i++) poke(methods[i].at, &methods[i].to, 4);
    rel = (DWORD)my_population_limit - (POPULATION_LIMIT + 5);
    poke(POPULATION_LIMIT + 1, &rel, 4);
    poke(POPULATION_LIMIT, "\xE9", 1);
    g_installed = TRUE;
}
