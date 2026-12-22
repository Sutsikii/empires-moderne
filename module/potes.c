/* Empires: Dawn of the Modern World 1.3 - jouer entre potes avec un code de partie.
 *
 * Le jeu ne sait se connecter qu'a une adresse IP, ce qui oblige l'hote a ouvrir des ports sur
 * sa box. Ici, chaque joueur recoit un code a six chiffres d'un petit relais (dossier relais/).
 * Les autres tapent ce code dans "Join By IP Address" et tout passe par le relais.
 *
 * Le jeu ne voit pas la difference : on remplace, en memoire, quelques fonctions reseau que son
 * module "TCP Protocol.dll" importe. Chaque joueur y a une adresse fictive, 240.x.x.x, faite avec
 * son code. Ces adresses n'existent pas sur Internet, donc une vraie adresse n'est jamais touchee.
 *  - un paquet envoye a une adresse fictive part vers le relais ;
 *  - un paquet du relais est remis au jeu par l'interface locale (127.0.0.1), et recvfrom lui
 *    donne l'adresse fictive de l'expediteur ;
 *  - l'envoi de fichiers (TCP 33335) suit le meme chemin.
 * Le protocole est decrit dans relais/relais.py.
 */
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "potes.h"

#define GAME_PORT     33321  /* UDP : la partie */
#define FILE_PORT     33335  /* TCP : cartes et sauvegardes envoyees par l'hote */
#define DEFAULT_RELAY "33330"
#define VERSION       1
#define TOKEN         16
#define PASSWORD      16
#define CODE_MIN      100000u
#define CODE_MAX      999999u
#define KEEPALIVE_MS  10000
#define STREAM_WAIT   15000
#define PEERS         64
#define PORTS         16

enum { HELLO = 1, WELCOME, DATA, STREAM };          /* messages UDP */
enum { OPEN = 1, ANSWER };                          /* connexions TCP */
enum { OK, NO_SUCH_CODE, BAD_PASSWORD, FULL, OTHER_VERSION };

#define HELLO_SIZE    (4 + TOKEN + PASSWORD + 4)
#define WELCOME_SIZE  13
#define DATA_OUT      (4 + TOKEN + 8)               /* en-tete vers le relais */
#define DATA_IN       (4 + 8)                       /* en-tete venant du relais */
#define STREAM_SIZE   (4 + 4 + 8)

typedef struct { SOCKET s; DWORD ip; WORD port, local; DWORD used; } Peer;

static CRITICAL_SECTION g_lock;
static HANDLE g_changed;                            /* le relais a repondu */
static struct sockaddr_in g_relay;
static SOCKET g_socket = INVALID_SOCKET;
static BYTE g_token[TOKEN];
static char g_password[PASSWORD + 1];
static DWORD g_code, g_room, g_wanted;              /* mon code, ma partie, le code demande */
static int g_status;
static LONG g_answers;
static Peer g_peers[PEERS];                         /* expediteurs vus par le jeu sur 127.0.0.1 */
static WORD g_ports[PORTS];                         /* ports du jeu qui ont parle au relais */
static struct { WORD local; DWORD ip; } g_streams[PORTS];
static BYTE *g_local_address;                       /* NPIMGetLocalAddress */

/* ---- Outils ---- */

static DWORD code_to_ip(DWORD code) { return htonl(0xF0000000u | code); }
static BOOL is_fake(DWORD ip) { return (ntohl(ip) >> 24) == 0xF0; }

static DWORD read_code(const char *s)
{
    DWORD code = 0;
    int n = 0;
    for (; *s; s++) {
        if (*s == ' ') continue;
        if (*s < '0' || *s > '9' || ++n > 6) return 0;
        code = code * 10 + (DWORD)(*s - '0');
    }
    return code >= CODE_MIN && code <= CODE_MAX ? code : 0;
}

static void header(BYTE *p, BYTE type) { p[0] = 'E'; p[1] = 'P'; p[2] = VERSION; p[3] = type; }
static void to_relay(const BYTE *p, int n)
{
    sendto(g_socket, (const char *)p, n, 0, (struct sockaddr *)&g_relay, sizeof g_relay);
}

static void hello(void)
{
    BYTE p[HELLO_SIZE];
    DWORD wanted = htonl(g_wanted);
    header(p, HELLO);
    memcpy(p + 4, g_token, TOKEN);
    memcpy(p + 4 + TOKEN, g_password, PASSWORD);
    memcpy(p + 4 + TOKEN + PASSWORD, &wanted, 4);
    to_relay(p, sizeof p);
}

/* Demande au relais et attend sa reponse. Un paquet peut se perdre : on insiste un peu. */
static BOOL ask_relay(void)
{
    LONG before = g_answers;
    int i;
    for (i = 0; i < 8; i++) {
        DWORD end = GetTickCount() + 400;
        hello();
        while ((LONG)(end - GetTickCount()) > 0) {
            if (g_answers != before) return TRUE;
            WaitForSingleObject(g_changed, 50);
        }
    }
    return FALSE;
}

static int random_bytes(BYTE *out, int n)
{
    typedef BOOLEAN (WINAPI *Random_t)(PVOID, ULONG);
    Random_t f = (Random_t)(void *)GetProcAddress(LoadLibraryA("advapi32.dll"), "SystemFunction036");
    return f && f(out, (ULONG)n);
}

/* L'identite du joueur reste sur son PC, hors du dossier du jeu : il garde le meme code a chaque
 * partie, et deux potes qui copient le meme dossier n'ont pas la meme. */
static BOOL load_token(void)
{
    char file[MAX_PATH];
    DWORD n = GetEnvironmentVariableA("APPDATA", file, MAX_PATH - 32);
    BOOL alone;
    CreateMutexA(NULL, FALSE, "EmpiresEntrePotes");
    alone = GetLastError() != ERROR_ALREADY_EXISTS;   /* un deuxieme jeu ouvert a son propre code */
    if (!alone || !n || n >= MAX_PATH - 32) return random_bytes(g_token, TOKEN);
    lstrcatA(file, "\\Empires-entre-potes.ini");
    if (GetPrivateProfileStructA("Joueur", "Identite", g_token, TOKEN, file)) return TRUE;
    if (!random_bytes(g_token, TOKEN)) return FALSE;
    WritePrivateProfileStructA("Joueur", "Identite", g_token, TOKEN, file);
    return TRUE;
}

/* ---- Fichiers (TCP) ---- */

static BOOL send_all(SOCKET s, const BYTE *p, int n)
{
    while (n > 0) {
        int k = send(s, (const char *)p, n, 0);
        if (k <= 0) return FALSE;
        p += k;
        n -= k;
    }
    return TRUE;
}

/* Ouvre une connexion au relais sur s et attend que l'autre joueur soit au bout. */
static BOOL open_stream(SOCKET s, BYTE type, const BYTE *what, int n)
{
    BYTE p[4 + TOKEN + 8], ready = 0;
    DWORD wait = STREAM_WAIT, forever = 0;
    BOOL ok;
    header(p, type);
    memcpy(p + 4, g_token, TOKEN);
    memset(p + 4 + TOKEN, 0, 8);
    memcpy(p + 4 + TOKEN, what, (size_t)n);
    if (connect(s, (struct sockaddr *)&g_relay, sizeof g_relay)) return FALSE;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (char *)&wait, sizeof wait);
    ok = send_all(s, p, sizeof p) && recv(s, (char *)&ready, 1, 0) == 1 && ready == 1;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (char *)&forever, sizeof forever);
    return ok;
}

static void splice(SOCKET a, SOCKET b)
{
    static const int size = 16384;
    BYTE *buf = HeapAlloc(GetProcessHeap(), 0, size);
    BOOL open_a = TRUE, open_b = TRUE;
    while (buf && (open_a || open_b)) {
        fd_set set;
        int n;
        FD_ZERO(&set);
        if (open_a) FD_SET(a, &set);
        if (open_b) FD_SET(b, &set);
        if (select(0, &set, NULL, NULL, NULL) <= 0) break;
        if (open_a && FD_ISSET(a, &set)) {
            n = recv(a, (char *)buf, size, 0);
            if (n < 0 || (n > 0 && !send_all(b, buf, n))) break;
            if (!n) { open_a = FALSE; shutdown(b, SD_SEND); }
        }
        if (open_b && FD_ISSET(b, &set)) {
            n = recv(b, (char *)buf, size, 0);
            if (n < 0 || (n > 0 && !send_all(a, buf, n))) break;
            if (!n) { open_b = FALSE; shutdown(a, SD_SEND); }
        }
    }
    if (buf) HeapFree(GetProcessHeap(), 0, buf);
}

typedef struct { DWORD ip; BYTE id[8]; } StreamCall;

/* Un joueur veut recevoir un fichier de nous : on relie le relais au port du jeu. */
static DWORD WINAPI answer_stream(LPVOID arg)
{
    static LONG next;
    StreamCall *call = arg;
    SOCKET out = socket(AF_INET, SOCK_STREAM, 0), in = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in me;
    int n = sizeof me;
    memset(&me, 0, sizeof me);
    me.sin_family = AF_INET;
    me.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (!bind(in, (struct sockaddr *)&me, sizeof me) && !getsockname(in, (struct sockaddr *)&me, &n)) {
        int slot = (int)((DWORD)InterlockedIncrement(&next) % PORTS);
        EnterCriticalSection(&g_lock);          /* avant connect : accept en a besoin */
        g_streams[slot].local = me.sin_port;
        g_streams[slot].ip = call->ip;
        LeaveCriticalSection(&g_lock);
        me.sin_port = htons(FILE_PORT);
        if (!connect(in, (struct sockaddr *)&me, sizeof me) && open_stream(out, ANSWER, call->id, 8))
            splice(out, in);
    }
    closesocket(out);
    closesocket(in);
    HeapFree(GetProcessHeap(), 0, call);
    return 0;
}

/* ---- Reception ---- */

static BOOL is_game_port(WORD port)
{
    int i;
    if (port == htons(GAME_PORT)) return TRUE;
    for (i = 0; i < PORTS; i++) if (port && g_ports[i] == port) return TRUE;
    return FALSE;
}

static void learn_port(WORD port)
{
    static int next;
    EnterCriticalSection(&g_lock);
    if (!is_game_port(port)) g_ports[next++ % PORTS] = port;
    LeaveCriticalSection(&g_lock);
}

/* Remet un paquet au jeu, depuis un port local propre a l'expediteur. */
static void deliver(DWORD ip, WORD from, WORD to, const BYTE *data, int n)
{
    struct sockaddr_in a;
    Peer *p = NULL;
    SOCKET s = INVALID_SOCKET;
    int i, len = sizeof a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    EnterCriticalSection(&g_lock);
    if (is_game_port(to)) {                     /* jamais vers un autre programme du PC */
        for (i = 0; i < PEERS && !p; i++)
            if (g_peers[i].local && g_peers[i].ip == ip && g_peers[i].port == from) p = &g_peers[i];
        if (!p) {
            for (p = g_peers, i = 1; i < PEERS && p->local; i++)
                if (!g_peers[i].local || (LONG)(g_peers[i].used - p->used) < 0) p = &g_peers[i];
            if (p->local) closesocket(p->s);
            p->local = 0;
            p->s = socket(AF_INET, SOCK_DGRAM, 0);
            if (!bind(p->s, (struct sockaddr *)&a, sizeof a) &&
                !getsockname(p->s, (struct sockaddr *)&a, &len)) {
                p->ip = ip;
                p->port = from;
                p->local = a.sin_port;
            } else closesocket(p->s);
        }
        if (p->local) {
            p->used = GetTickCount();
            s = p->s;
        }
    }
    if (s != INVALID_SOCKET) {
        a.sin_port = to;
        sendto(s, (const char *)data, n, 0, (struct sockaddr *)&a, sizeof a);
    }
    LeaveCriticalSection(&g_lock);
}

static void from_relay(const BYTE *p, int n)
{
    if (n < 4 || p[0] != 'E' || p[1] != 'P' || p[2] != VERSION) return;
    if (p[3] == WELCOME && n == WELCOME_SIZE) {
        DWORD code, room;
        memcpy(&code, p + 5, 4);
        memcpy(&room, p + 9, 4);
        g_status = p[4];
        if (code) g_code = ntohl(code);
        if (room) g_room = ntohl(room);
        InterlockedIncrement(&g_answers);
        SetEvent(g_changed);
    } else if (p[3] == DATA && n >= DATA_IN) {
        DWORD ip;
        WORD from, to;
        memcpy(&ip, p + 4, 4);
        memcpy(&from, p + 8, 2);
        memcpy(&to, p + 10, 2);
        deliver(ip, from, to, p + DATA_IN, n - DATA_IN);
    } else if (p[3] == STREAM && n == STREAM_SIZE) {
        static BYTE last[4][8];                 /* le relais repete l'appel tant qu'on n'a pas repondu */
        static int next;
        StreamCall *call;
        HANDLE t;
        int i;
        for (i = 0; i < 4; i++) if (!memcmp(last[i], p + 8, 8)) return;
        memcpy(last[next++ % 4], p + 8, 8);
        call = HeapAlloc(GetProcessHeap(), 0, sizeof *call);
        if (!call) return;
        memcpy(&call->ip, p + 4, 4);
        memcpy(call->id, p + 8, 8);
        t = CreateThread(NULL, 0, answer_stream, call, 0, NULL);
        if (t) CloseHandle(t);
        else HeapFree(GetProcessHeap(), 0, call);
    }
}

static DWORD WINAPI relay_thread(LPVOID unused)
{
    static BYTE buf[65536];
    DWORD last = GetTickCount() - KEEPALIVE_MS;
    (void)unused;
    for (;;) {
        struct timeval wait = { 1, 0 };
        struct sockaddr_in from;
        int len = sizeof from, n;
        fd_set set;
        if (GetTickCount() - last >= (g_code ? KEEPALIVE_MS : 2000)) {
            hello();
            last = GetTickCount();
        }
        FD_ZERO(&set);
        FD_SET(g_socket, &set);
        if (select(0, &set, NULL, NULL, &wait) <= 0) continue;
        n = recvfrom(g_socket, (char *)buf, sizeof buf, 0, (struct sockaddr *)&from, &len);
        if (n > 0 && from.sin_addr.s_addr == g_relay.sin_addr.s_addr && from.sin_port == g_relay.sin_port)
            from_relay(buf, n);
    }
    return 0;
}

/* ---- Fonctions reseau vues par le jeu ---- */

static int WSAAPI my_sendto(SOCKET s, const char *data, int n, int flags, const struct sockaddr *to, int len)
{
    const struct sockaddr_in *a = (const struct sockaddr_in *)to;
    struct sockaddr_in me;
    BYTE stack[2048], *p = stack;
    int k = sizeof me;
    if (!to || len < (int)sizeof *a || a->sin_family != AF_INET || !is_fake(a->sin_addr.s_addr))
        return sendto(s, data, n, flags, to, len);
    if (getsockname(s, (struct sockaddr *)&me, &k)) return SOCKET_ERROR;
    learn_port(me.sin_port);
    if (n + DATA_OUT > (int)sizeof stack && !(p = HeapAlloc(GetProcessHeap(), 0, (SIZE_T)n + DATA_OUT))) return n;
    header(p, DATA);
    memcpy(p + 4, g_token, TOKEN);
    memcpy(p + 4 + TOKEN, &a->sin_addr.s_addr, 4);
    memcpy(p + 8 + TOKEN, &me.sin_port, 2);
    memcpy(p + 10 + TOKEN, &a->sin_port, 2);
    memcpy(p + DATA_OUT, data, (size_t)n);
    to_relay(p, n + DATA_OUT);
    if (p != stack) HeapFree(GetProcessHeap(), 0, p);
    return n;
}

static int WSAAPI my_recvfrom(SOCKET s, char *data, int n, int flags, struct sockaddr *from, int *len)
{
    int got = recvfrom(s, data, n, flags, from, len), i;
    struct sockaddr_in *a = (struct sockaddr_in *)from;
    if (got < 0 || !from || a->sin_family != AF_INET || a->sin_addr.s_addr != htonl(INADDR_LOOPBACK)) return got;
    EnterCriticalSection(&g_lock);
    for (i = 0; i < PEERS; i++)
        if (g_peers[i].local && g_peers[i].local == a->sin_port) {
            a->sin_addr.s_addr = g_peers[i].ip;
            a->sin_port = g_peers[i].port;
            break;
        }
    LeaveCriticalSection(&g_lock);
    return got;
}

static int WSAAPI my_connect(SOCKET s, const struct sockaddr *to, int len)
{
    const struct sockaddr_in *a = (const struct sockaddr_in *)to;
    if (len < (int)sizeof *a || a->sin_family != AF_INET || !is_fake(a->sin_addr.s_addr))
        return connect(s, to, len);
    if (open_stream(s, OPEN, (const BYTE *)&a->sin_addr.s_addr, 4)) return 0;
    WSASetLastError(WSAECONNREFUSED);
    return SOCKET_ERROR;
}

static SOCKET WSAAPI my_accept(SOCKET s, struct sockaddr *from, int *len)
{
    SOCKET c = accept(s, from, len);
    struct sockaddr_in *a = (struct sockaddr_in *)from;
    int i;
    if (c == INVALID_SOCKET || !from || a->sin_addr.s_addr != htonl(INADDR_LOOPBACK)) return c;
    EnterCriticalSection(&g_lock);
    for (i = 0; i < PORTS; i++)
        if (g_streams[i].local && g_streams[i].local == a->sin_port) a->sin_addr.s_addr = g_streams[i].ip;
    LeaveCriticalSection(&g_lock);
    return c;
}

/* Le jeu cherche l'adresse de ce que le joueur a tape. */
static struct hostent *WSAAPI my_gethostbyname(const char *name)
{
    static __thread DWORD ip;
    static __thread char *list[17];
    static __thread struct hostent h;
    DWORD code = name ? read_code(name) : 0, typed = name && !code ? inet_addr(name) : 0;
    int i;
    if (!code && !is_fake(typed)) return gethostbyname(name);
    if (code) {
        if (code != g_code) {
            DWORD before = g_wanted;
            g_wanted = code;
            if (!ask_relay() || g_status != OK) {
                g_wanted = before;
                WSASetLastError(WSAHOST_NOT_FOUND);
                return NULL;
            }
        }
        typed = code_to_ip(code);
    }
    ip = typed;
    /* Le jeu prend l'adresse au rang de la carte reseau choisie dans ses options. */
    for (i = 0; i < 16; i++) list[i] = (char *)&ip;
    list[16] = NULL;
    memset(&h, 0, sizeof h);
    h.h_name = (char *)"empires";
    h.h_aliases = &list[16];
    h.h_addrtype = AF_INET;
    h.h_length = 4;
    h.h_addr_list = list;
    return &h;
}

/* "Show my IP address..." montre le code de partie a la place de l'adresse. */
static char *WSAAPI my_inet_ntoa(struct in_addr in)
{
    static __thread char text[16];
    BYTE *from = __builtin_return_address(0);
    if (!g_local_address || from < g_local_address || from >= g_local_address + 0x131) return inet_ntoa(in);
    if (!g_code) ask_relay();
    if (!g_code) return inet_ntoa(in);
    wsprintfA(text, "%lu", g_code);
    return text;
}

/* ---- Mise en place ---- */

static void hook(HMODULE mod, WORD ordinal, const char *name, void *repl)
{
    BYTE *base = (BYTE *)mod;
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    IMAGE_IMPORT_DESCRIPTOR *d =
        (IMAGE_IMPORT_DESCRIPTOR *)(base + nt->OptionalHeader.DataDirectory[1].VirtualAddress);
    for (; d->Name; d++) {
        DWORD *names, *addrs, old;
        if (lstrcmpiA((char *)base + d->Name, "WS2_32.dll") || !d->OriginalFirstThunk) continue;
        names = (DWORD *)(base + d->OriginalFirstThunk);
        addrs = (DWORD *)(base + d->FirstThunk);
        for (; *names; names++, addrs++) {
            BOOL same = *names & 0x80000000u ? (WORD)*names == ordinal
                                             : !strcmp((char *)base + *names + 2, name);
            if (same && VirtualProtect(addrs, 4, PAGE_READWRITE, &old)) {
                *addrs = (DWORD)repl;
                VirtualProtect(addrs, 4, old, &old);
            }
        }
    }
}

static BOOL start(const char *ini)
{
    char relay[256], *port;
    struct addrinfo hints, *found = NULL;
    WSADATA wsa;
    HANDLE t;
    GetPrivateProfileStringA("EntrePotes", "Relais", "", relay, sizeof relay, ini);
    GetPrivateProfileStringA("EntrePotes", "MotDePasse", "", g_password, sizeof g_password, ini);
    if (!relay[0] || WSAStartup(MAKEWORD(2, 2), &wsa)) return FALSE;
    port = strrchr(relay, ':');
    if (port) *port++ = 0;
    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(relay, port ? port : DEFAULT_RELAY, &hints, &found) || !found || !load_token()) return FALSE;
    memcpy(&g_relay, found->ai_addr, sizeof g_relay);
    freeaddrinfo(found);
    InitializeCriticalSection(&g_lock);
    g_changed = CreateEventA(NULL, FALSE, FALSE, NULL);
    g_socket = socket(AF_INET, SOCK_DGRAM, 0);
    if (g_socket == INVALID_SOCKET) return FALSE;
    t = CreateThread(NULL, 0, relay_thread, NULL, 0, NULL);
    if (!t) return FALSE;
    CloseHandle(t);
    return TRUE;
}

void potes_watch(const char *ini)
{
    static int started = -1;
    HMODULE tcp = GetModuleHandleA("TCP Protocol.dll");
    if (!tcp) return;
    if (started < 0) started = start(ini);
    if (!started) return;
    g_local_address = (BYTE *)(void *)GetProcAddress(tcp, "NPIMGetLocalAddress");
    hook(tcp, 1, "accept", my_accept);
    hook(tcp, 4, "connect", my_connect);
    hook(tcp, 12, "inet_ntoa", my_inet_ntoa);
    hook(tcp, 17, "recvfrom", my_recvfrom);
    hook(tcp, 20, "sendto", my_sendto);
    hook(tcp, 52, "gethostbyname", my_gethostbyname);
}
