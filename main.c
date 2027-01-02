#define _GNU_SOURCE
// JOHNNYS SHOOTER – Ego-Shooter gegen KI und Freunde im LAN. GTK 3, Bild per OpenGL (gpu.c) oder auf dem Prozessor.
#include <gtk/gtk.h>
#include <epoxy/gl.h>
#include <epoxy/egl.h>
#include <pulse/simple.h>
#include <pulse/pulseaudio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <errno.h>
#include <stddef.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <signal.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <net/if.h>
#include <ifaddrs.h>

#define PI 3.14159265f
static int nth = 8;                                                 // Renderthreads
#define BW 24                                                       // Grundmaß der Karten; größere Fassungen entstehen in grid_of()
#define BH 19
#define MXW 52                                                      // größtes Maß
#define MXH 41
static int MW = BW, MH = BH;                                        // Maße der laufenden Karte
#define CEIL 1.25f
#define TS 2048
#define MIPS 10
#define NT 19
enum { TX_SAND = 9, TX_GRASS, TX_GRAVEL, TX_ROCK, TX_BARK, TX_CLAY, TX_WOOD, TX_STRAW, TX_WATER, TX_SOIL };
#define LM 8
#define EYE 0.62f
#define WIN_FRAGS 10
#define NNADE 12
#define BOMB_TIME 35.f
#define MAXP 8                                                      // Spieler im LAN
#define NAMELEN 24
#define MAXBOT (MAXP - 1)
#define KI 240                                                      // Bots haben die Nummern KI, KI + 1, …
#define WTEAM 230                                                   // Sieger WTEAM + 1 = Rot, WTEAM + 2 = Blau
#define NOONE 254
#define PACKED __attribute__((packed))

/* ------------------------------------------------------------- Karten
 * Zeichen draußen: O Felswand, R Fels, T Tanne, P Palme, c Kaktus, # Ruine, ~ Wasser, H Haus (3 × 3), K/k Kiste hoch/flach, b Fass, w Holzstapel,
 * l Stamm, t Stumpf, j Krug, B Boot; h Medikit, m Munition, g Granaten, s MP, f Schrotflinte, z Scharfschützengewehr; 1–6 Start, X Bombe, ( Platz A, ) Platz B */
enum { MAP_HALL, MAP_DESERT, MAP_HILLS, MAP_ISLAND, NMAP };
enum { HO_CABIN, HO_ADOBE, HO_HUT };
typedef struct { const char *name, *text; struct { guint8 type, x, y, rot; } house[3]; const char *row[BH]; } MapDef;
static const MapDef MAPS[NMAP] = {
{"Halle", "Die alte Fabrikhalle", {{0}}, {
    "MMMMMMMMMMMMMMMMMMMMMMMM",
    "M......#........#......M",
    "M......#........#......M",
    "M..TT..#..B..B..#..TT..M",
    "M.........B..B.........M",
    "M......#........#......M",
    "M###.###........###.###M",
    "M......B..T..T..B......M",
    "M......................M",
    "M..B................B..M",
    "M......................M",
    "M......B..T..T..B......M",
    "M###.###........###.###M",
    "M......#........#......M",
    "M.........B..B.........M",
    "M..TT..#..B..B..#..TT..M",
    "M......#........#......M",
    "M......#........#......M",
    "MMMMMMMMMMMMMMMMMMMMMMMM"}},
{"Wüste", "Ruinen, Lehmhäuser und eine Oase", {{HO_ADOBE, 3, 3, 0}, {HO_ADOBE, 18, 11, 1}}, {
    "OOOOOOOOOOOOOOOOOOOOOOOO",
    "O1....O..........O....2O",
    "O.....R..c.5..k..R....mO",
    "O..HHH....###......(...O",
    "O..HhH..........b......O",
    "O..HHH...k....P.....c..O",
    "O........#...P~~.......O",
    "OR..c....#..P~~~P..##..O",
    "O...........s~~...X#...O",
    "Og..b.....X..PP.......gO",
    "O...#..................O",
    "O...#m..c....##...HHH..O",
    "O..........X..#...HfH..O",
    "OR.......k........HHH..O",
    "O...)...##.....R.......O",
    "O.......#..z...R..c...bO",
    "Om......h..b......j....O",
    "O4....O...6...k..O..mh3O",
    "OOOOOOOOOOOOOOOOOOOOOOOO"}},
{"Berge", "Blockhütten zwischen Felsen und Tannen", {{HO_CABIN, 16, 3, 0}, {HO_CABIN, 4, 12, 1}}, {
    "OOOOOOOOOOOOOOOOOOOOOOOO",
    "O1..T..O...5....T..T..2O",
    "O......T..T..T.......m.O",
    "OT.(.....R......HHH...TO",
    "O....T......T...HhH.T..O",
    "O......l...X....HHH....O",
    "OR..T.....T..R.......T.O",
    "O..w....R......t...T...O",
    "Og...T....k..s....R...gO",
    "O.R......T..X..T.....R.O",
    "O...T..t......w..T.....O",
    "O.........R.l.......T..O",
    "OT..HHH......T...R.....O",
    "O...HfH.T..X....T...)..O",
    "O.m.HHH......R.........O",
    "O.......R.T....m..T...TO",
    "O..T..z......T..h..l...O",
    "O4...T..h..6..T..R..m.3O",
    "OOOOOOOOOOOOOOOOOOOOOOOO"}},
{"Insel", "Palmenstrand mit Lagune", {{HO_HUT, 6, 4, 0}, {HO_HUT, 17, 12, 1}}, {
    "~~~~~~~~~~~~~~~~~~~~~~~~",
    "~~~~~~..5......~~~~~~~~~",
    "~~~.....P..R......2.~~~~",
    "~~.1.P..........P....~~~",
    "~~....HHH..k...m.....R~~",
    "~.....HhH.....P...(...~~",
    "~..R..HHH..P.........P.~",
    "~.P.......X....R.......~",
    "~.....b.....~~~....P..g~",
    "~g..P.....~~~~~~...m...~",
    "~......R..~~~~~X...b...~",
    "~..m.......~~~.....P...~",
    "~~....P.k.....s..HHH..~~",
    "~~..)........P...HfH..~~",
    "~~......P..R.....HHH.~~~",
    "~~~4...X.......k....~~~~",
    "~~~~..B..z.P..h...3.~~~~",
    "~~~~~~~..h.6..m.~~~~~~~~",
    "~~~~~~~~~~~~~~~~~~~~~~~~"}}};
/* Fertiger Plan einer Karte in einer der drei Größen. extra: Startpunkte (1) und Fundsachen, die im Umland dazukommen */
typedef struct { int w, h, n; struct { guint8 type, x, y, rot; } house[3]; char row[MXH][MXW + 1]; struct { char c; guint8 x, y; } extra[24]; } Grid;
enum { NSIZE = 4 };                                                 // 0 = nur der handgebaute Kern, den nutzen bloß die Tests
static const int GOX[NSIZE] = {0, 4, 9, 14}, GOY[NSIZE] = {0, 3, 7, 11};      // Umland links und rechts, oben und unten
static gboolean klein;                                              // Tests mit festen Orten spielen kleine Runden auf dem Kern
static int map_size = 1, cur_size; static const Grid *cmap;             // gewünschte und geltende Größe, laufender Plan
static int size_for(int n) { return n <= 3 ? !klein : n <= 5 ? 2 : 3; }  // Teilnehmer -> Größe
static guint32 gseed; static int grnd(int n) { gseed = gseed * 1664525u + 1013904223u; return (gseed >> 12) % n; }
static gboolean gfree(const Grid *g, char (*occ)[MXW], int x, int y, int r) {
    for (int j = y - r; j <= y + r; j++) for (int i = x - r; i <= x + r; i++) if (i < 0 || j < 0 || i >= g->w || j >= g->h || occ[j][i]) return FALSE;
    return TRUE;
}
/* Die große Karte enthält die handgebaute in der Mitte. Ihr Rand fällt weg, das Umland wird mit einzeln stehenden Hindernissen gefüllt: Jedes hat
 * ringsum freie Felder, dadurch bleibt alles erreichbar. Nur ganze Zahlen und fester Startwert – auf allen Rechnern entsteht dieselbe Karte */
static const Grid *grid_of(int m, int size) {
    static Grid G[NMAP][NSIZE]; Grid *g = &G[m][size]; if (g->w) return g;
    const MapDef *d = &MAPS[m]; const int ox = GOX[size], oy = GOY[size], w = BW + 2 * ox, h = BH + 2 * oy; static char occ[MXH][MXW]; memset(occ, 0, sizeof occ);
    g->w = w; g->h = h; for (int k = 0; k < 3; k++) if (d->house[k].x) { g->house[k].type = d->house[k].type; g->house[k].x = d->house[k].x + ox; g->house[k].y = d->house[k].y + oy; g->house[k].rot = d->house[k].rot; }
    for (int j = 0; j < BH; j++) if (strlen(d->row[j]) != BW) g_error("Karte %s, Zeile %d: falsche Länge", d->name, j);
    if (!size) { for (int j = 0; j < BH; j++) memcpy(g->row[j], d->row[j], BW); return g; }
    char sea[BH][BW] = {{0}}; if (m == MAP_ISLAND) for (int q = 0; q < BW + BH; q++) for (int j = 0; j < BH; j++) for (int i = 0; i < BW; i++)      // Meer der kleinen Insel, ohne die Lagune
        if (d->row[j][i] == '~' && (!i || !j || i == BW - 1 || j == BH - 1 || sea[j - 1][i] || sea[j + 1][i] || sea[j][i - 1] || sea[j][i + 1])) sea[j][i] = 1;
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
        int a = i - ox, b = j - oy; gboolean in = a >= 0 && b >= 0 && a < BW && b < BH, rim = !i || !j || i == w - 1 || j == h - 1, brim = in && (!a || !b || a == BW - 1 || b == BH - 1); char c = in ? d->row[b][a] : '.';
        if (m == MAP_ISLAND) {
            int X = (2 * i + 1 - w) * 1000 / (w - 3), Y = (2 * j + 1 - h) * 1000 / (h - 3); X = X * X / 1000; Y = Y * Y / 1000; int v = X * X / 1000 + Y * Y / 1000 + 90 * ((i / 3 * 7 + j / 3 * 5) % 3 - 1);      // Superellipse mit Buchten
            if (!in || sea[b][a]) c = v < 1000 ? '.' : '~';
            if (rim) c = '~';
        } else if (m == MAP_HALL) {
            if (brim) c = (b >= 8 && b <= 10) || a == 11 || a == 12 || ((b == 2 || b == 16) && (!a || a == BW - 1)) ? '.' : '#';      // aus der Außenwand wird ein Gebäude mit Türen
            if (rim) c = 'M';
        } else { if (brim) c = '.'; if (rim) c = 'O'; }
        g->row[j][i] = c; occ[j][i] = c != '.' || (in && !brim && !(m == MAP_ISLAND && sea[b][a]));
    }
    gseed = 77 + m * 1000 + size;
    #define RING(x, y) ((x) < ox + 1 || (y) < oy + 1 || (x) >= ox + BW - 1 || (y) >= oy + BH - 1 || m == MAP_ISLAND)
    #define EXTRA(ch, X_, Y_) do { if (g->n < (int)G_N_ELEMENTS(g->extra)) { g->extra[g->n].c = ch; g->extra[g->n].x = X_; g->extra[g->n++].y = Y_; occ[Y_][X_] = 1; } } while (0)
    if (size >= 2 && m != MAP_HALL) for (int k = 0; k < 4000; k++) {   // drittes Haus
        int x = 2 + grnd(w - 6), y = 2 + grnd(h - 6); if (!gfree(g, occ, x + 1, y + 1, 2)) continue;
        g->house[2].type = d->house[0].type; g->house[2].x = x; g->house[2].y = y; g->house[2].rot = grnd(2); for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++) occ[y + j][x + i] = 1;
        int f = g->house[2].rot; occ[y + (f ? -1 : 1)][x + (f ? 1 : -1)] = occ[y + (f ? 3 : 1)][x + (f ? 1 : 3)] = 1; EXTRA('h', x + 1, y + 1); break;
    }
    static const guint8 SP[8][2] = {{0, 0}, {2, 2}, {2, 0}, {0, 2}, {1, 0}, {1, 2}, {0, 1}, {2, 1}};      // Startpunkte: Ecken, dann Seitenmitten
    for (int k = 0; k < MIN(size * 4, 8); k++) {
        int tx = SP[k][0] * (w - 5) / 2 + 2, ty = SP[k][1] * (h - 5) / 2 + 2, bd = 1 << 30, bx = 0, by = 0;
        for (int j = 1; j < h - 1; j++) for (int i = 1; i < w - 1; i++) { int e = (i - tx) * (i - tx) + (j - ty) * (j - ty); if (e < bd && RING(i, j) && gfree(g, occ, i, j, 0) && g->row[j][i - 1] == '.' && g->row[j][i + 1] == '.' && g->row[j - 1][i] == '.' && g->row[j + 1][i] == '.') { bd = e; bx = i; by = j; } }
        if (bx) EXTRA('1', bx, by);
    }
    for (const char *it = size == 1 ? "hmmg" : size == 2 ? "hmmmggsfz" : "hmmmggsfzhmg"; *it; it++) for (int k = 0, gap = 36; k < 6000; k++) {
        int x = 1 + grnd(w - 2), y = 1 + grnd(h - 2); gboolean ok = RING(x, y) && gfree(g, occ, x, y, 1); if (k % 500 == 499) gap = gap * 2 / 3;
        for (int i = 0; i < g->n && ok; i++) { int a = g->extra[i].x - x, b = g->extra[i].y - y; ok = a * a + b * b >= gap; }
        if (ok) { EXTRA(*it, x, y); break; }
    }
    static const char *FILL[NMAP] = {"TB#TB##", "RR##RkKbcj", "TTTTTTRRwltk", "PPPPPRRkbKk"}; const int nf = strlen(FILL[m]);
    int todo = 0; for (int j = 1; j < h - 1; j++) for (int i = 1; i < w - 1; i++) todo += RING(i, j) && !occ[j][i];
    todo = todo * 13 / 100;                                         // so dicht wie im handgebauten Teil
    for (int k = 0; k < 20000 && todo > 0; k++) {
        int x = 1 + grnd(w - 2), y = 1 + grnd(h - 2), L = 1, v = grnd(2); char c = FILL[m][grnd(nf)]; if (!RING(x, y)) continue;
        if (c == '#') L = 2 + grnd(3);                              // Mauerstücke
        gboolean ok = TRUE; for (int i = 0; i < L && ok; i++) ok = gfree(g, occ, x + (v ? 0 : i), y + (v ? i : 0), 1);
        if (ok) for (int i = 0; i < L; i++) { int a = x + (v ? 0 : i), b = y + (v ? i : 0); g->row[b][a] = c; occ[b][a] = 1; todo--; }
    }
    #undef RING
    #undef EXTRA
    return g;
}
static int cur_map, cfg_map;                                        // cfg_map = NMAP: jede Runde eine andere
#define OUTSIDE (cur_map != MAP_HALL)
/* Hindernisse draußen: Kreise (r > 0, Mitte x0/y0) und Quader; je Feld eine Liste */
typedef struct { float x0, y0, x1, y1, z0, z1, r; } Shape;
static Shape shp[900]; static int nshp;
static guint16 cellshp[MXH][MXW][12]; static guint8 ncell[MXH][MXW], nav[MXH][MXW], water[MXH][MXW], linkd[MXH][MXW], roofed[MXH][MXW];      // nav: für die Wegsuche belegt, linkd: offene Nachbarn
static const int NB[4][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};

typedef struct { float x, y, z; } V3;
static inline V3 v3(float x, float y, float z) { return (V3){x, y, z}; }
static inline V3 sub(V3 a, V3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static inline float wrap(float a) { while (a > PI) a -= 2 * PI; while (a < -PI) a += 2 * PI; return a; }

static guint32 rs = 0x9E3779B9;
static float rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (rs >> 8) / 16777216.f; }
static float rr(float a, float b) { return a + (b - a) * rnd(); }
static float gauss(void) { return (rnd() + rnd() + rnd() + rnd() - 2) * 1.73f; }

static inline int solid(int x, int y) { return x < 0 || y < 0 || x >= MW || y >= MH || nav[y][x]; }

/* ---------------------------------------------------------------- Audio */
enum { S_SHOT, S_ESHOT, S_HIT, S_HURT, S_STEP, S_RELOAD, S_PICK, S_BOOM, S_CLICK, S_ALERT, S_PISTOL, S_SMG, S_SHOTGUN, S_SNIPER, S_BEEP, S_BOUNCE, S_BIGBOOM, S_BREAK, S_N };
#define RATE 44100
static float *snd[S_N]; static int sndlen[S_N];
typedef struct { int id, pos; float l, r, az, vol; gboolean at; float s1, s2; } Voice;      // at: hat eine Richtung (az: 0 = vorn, positiv = rechts), sonst nur links/rechts
static Voice voices[24];
static GMutex amx;
static gboolean muted, audio_on;
enum { V_STEP, V_SHOT, V_REST, NVOL };                              // Geräuschgruppen mit eigenem Regler
static int cfg_snd[NVOL] = {100, 100, 100};                         // Prozent, zusätzlich zur Gesamtlautstärke
static int snd_group(int id) { return id == S_STEP ? V_STEP : id == S_SHOT || id == S_ESHOT || id == S_PISTOL || id == S_SMG || id == S_SHOTGUN || id == S_SNIPER ? V_SHOT : V_REST; }
/* Einstellungen */
static const int RES[][2] = {{640, 360}, {960, 540}, {1280, 720}, {1600, 900}, {1920, 1080}};
#define NRES ((int)G_N_ELEMENTS(RES))
static int cfg_mouse = 100;                                         // Mausgeschwindigkeit in Prozent
static int cfg_vol = 80, cfg_res = 3, cfg_tex = 0, cfg_fov = 90, cfg_bri = 100, cfg_aa = 1;            // cfg_aa: 0 aus, 1 schnell (Kantenfilter), 2 maximal (vierfache Bildpunkte + Filter)
static gboolean cfg_fps, fullscreen, cfg_gpu = TRUE;                // cfg_gpu: Bild auf der Grafikkarte rechnen
static gboolean gpu, gpu_bad;                                       // gpu: dieses Bild entsteht mit OpenGL (gpu.c), gpu_bad: Grafikkarte nicht nutzbar
static float fps;

static void synth(void) {
    static const float len[S_N] = {.28f, .26f, .09f, .22f, .08f, .75f, .3f, 1.1f, .05f, .3f, .22f, .16f, .5f, .8f, .09f, .12f, 2.4f, .5f};
    for (int s = 0; s < S_N; s++) {
        int n = sndlen[s] = len[s] * RATE;
        snd[s] = g_new0(float, n);
        float lp = 0, ph = 0;
        for (int i = 0; i < n; i++) {
            float t = (float)i / RATE, w = rnd() * 2 - 1, o = 0;
            switch (s) {
            case S_SHOT:  lp += (w - lp) * (.7f * expf(-t * 14) + .05f); ph += 2 * PI * (60 + 170 * expf(-t * 30)) / RATE;
                          o = lp * expf(-t * 15) * 1.1f + sinf(ph) * expf(-t * 17) * .8f; break;
            case S_ESHOT: lp += (w - lp) * .35f; ph += 2 * PI * (180 + 900 * expf(-t * 22)) / RATE;
                          o = lp * expf(-t * 22) * .8f + sinf(ph) * expf(-t * 16) * .6f; break;
            case S_HIT:   o = (sinf(2 * PI * 1500 * t) + .5f * sinf(2 * PI * 2330 * t)) * expf(-t * 45) * .5f; break;
            case S_HURT:  lp += (w - lp) * .12f; o = lp * expf(-t * 14) * 1.6f + sinf(2 * PI * 85 * t) * expf(-t * 13) * .7f; break;
            case S_STEP:  lp += (w - lp) * .1f; o = lp * expf(-t * 50) * 1.4f; break;
            case S_RELOAD: {
                float k = 0; const float c[3] = {.05f, .4f, .62f};
                for (int j = 0; j < 3; j++) if (t > c[j]) k += expf(-(t - c[j]) * 60);
                lp += (w - lp) * .5f; o = (lp + .4f * sinf(2 * PI * 900 * t)) * k * .5f; break; }
            case S_PICK:  o = sinf(2 * PI * (t < .1f ? 660 : 990) * t) * expf(-t * 9) * .4f; break;
            case S_BOOM:  lp += (w - lp) * (.3f * expf(-t * 4) + .02f); ph += 2 * PI * (35 + 60 * expf(-t * 8)) / RATE;
                          o = lp * expf(-t * 4) * 1.5f + sinf(ph) * expf(-t * 4) * .7f; break;
            case S_CLICK: o = w * expf(-t * 160) * .4f; break;
            case S_PISTOL: lp += (w - lp) * (.8f * expf(-t * 22) + .05f); ph += 2 * PI * (90 + 260 * expf(-t * 40)) / RATE; o = lp * expf(-t * 22) + sinf(ph) * expf(-t * 25) * .7f; break;
            case S_SMG:   lp += (w - lp) * (.8f * expf(-t * 26) + .06f); ph += 2 * PI * (110 + 200 * expf(-t * 40)) / RATE; o = lp * expf(-t * 28) * .9f + sinf(ph) * expf(-t * 32) * .5f; break;
            case S_SHOTGUN: lp += (w - lp) * (.55f * expf(-t * 8) + .04f); ph += 2 * PI * (45 + 110 * expf(-t * 20)) / RATE;
                          o = lp * expf(-t * 9) * 1.5f + sinf(ph) * expf(-t * 11) * .9f + (t > .3f ? w * expf(-(t - .3f) * 60) * .25f : 0) + (t > .4f ? w * expf(-(t - .4f) * 60) * .25f : 0); break;
            case S_SNIPER: lp += (w - lp) * (.9f * expf(-t * 9) + .025f); ph += 2 * PI * (50 + 300 * expf(-t * 25)) / RATE; o = lp * expf(-t * 6) * 1.4f + sinf(ph) * expf(-t * 9) * .8f; break;
            case S_BEEP:  o = sinf(2 * PI * 2100 * t) * (t < .07f ? .35f : 0); break;
            case S_BOUNCE: o = (sinf(2 * PI * 1250 * t) + .6f * sinf(2 * PI * 2900 * t)) * expf(-t * 55) * .3f; break;
            case S_BIGBOOM: lp += (w - lp) * (.35f * expf(-t * 2.5f) + .012f); ph += 2 * PI * (24 + 60 * expf(-t * 5)) / RATE; o = lp * expf(-t * 1.8f) * 2 + sinf(ph) * expf(-t * 2) * 1.1f; break;
            case S_BREAK: lp += (w - lp) * .55f; { float k = expf(-t * 26) * 1.2f; for (int j = 1; j < 6; j++) if (t > j * .055f) k += expf(-(t - j * .055f) * 70) * (.55f - j * .08f); o = (lp * .8f + .3f * sinf(2 * PI * 1900 * t) * sinf(2 * PI * 730 * t)) * k * .8f; } break;      // Knacken und nachfallende Stücke
            case S_ALERT: o = (sinf(2 * PI * (t < .12f ? 420 : 610) * t) > 0 ? .2f : -.2f) * expf(-t * 7); break;
            }
            snd[s][i] = o;
        }
    }
}
/* Tonmodi. Surround mischt jedes Geräusch auf die Lautsprecher in seiner Richtung. Für Dolby Digital bekommt ein Ausgang
 * sechs Kanäle, der sie selbst als AC-3 kodiert (ALSA a52, in PulseAudio und PipeWire das Profil „iec958-ac3-surround-51“). */
enum { SM_AUTO, SM_STEREO, SM_MONO, SM_PHONES, SM_51, SM_71, SM_DOLBY, NSM };
static const char *SMN[NSM] = {"Automatisch", "Stereo", "Mono", "Kopfhörer 3D", "Surround 5.1", "Surround 7.1", "Dolby Digital 5.1"};
static int cfg_smode; static char snd_info[2][128];                 // snd_info: was gerade läuft, unter dem Schutz von amx
enum { C_FL, C_FR, C_RL, C_RR, C_FC, C_LFE, C_SL, C_SR };
static void pan_speakers(float az, int ch, float *g) {              // gleiche Leistung auf die zwei benachbarten Lautsprecher verteilen
    static const float A5[] = {-110, -30, 0, 30, 110, 250}, A7[] = {-145, -95, -30, 0, 30, 95, 145, 215};
    static const int C5[] = {C_RL, C_FL, C_FC, C_FR, C_RR, C_RL}, C7[] = {C_RL, C_SL, C_FL, C_FC, C_FR, C_SR, C_RR, C_RL};
    const float *A = ch == 8 ? A7 : A5; const int *C = ch == 8 ? C7 : C5, n = ch == 8 ? 7 : 5; float a = az * 180 / PI;
    while (a < A[0]) a += 360;
    while (a >= A[0] + 360) a -= 360;
    int i = 0; while (i < n - 1 && a >= A[i + 1]) i++;
    float t = (a - A[i]) / (A[i + 1] - A[i]); g[C[i]] += cosf(t * PI / 2); g[C[i + 1]] += sinf(t * PI / 2);
}
static float snd_at(int id, float p) { int i = floorf(p); float f = p - i, a = i >= 0 && i < sndlen[id] ? snd[id][i] : 0, b = i + 1 >= 0 && i + 1 < sndlen[id] ? snd[id][i + 1] : 0; return a + (b - a) * f; }
static void mix(float *buf, int N, int mode, int ch) {              // mode: SM_STEREO, SM_MONO, SM_PHONES, SM_51 oder SM_71
    static float lp1, lp2;                                          // Tiefpass des Tieftöners, rund 120 Hz
    memset(buf, 0, N * ch * sizeof *buf);
    for (int v = 0; v < 24; v++) {
        Voice *q = &voices[v]; if (q->id < 0) continue;
        const float vol = cfg_snd[snd_group(q->id)] * .01f; float g[8] = {0};
        if (mode == SM_PHONES && q->at) {                           // Laufzeit zwischen den Ohren, abgeschattetes Ohr und Geräusche von hinten dumpfer
            const float s = sinf(q->az), back = fmaxf(0, -cosf(q->az)), dl = s > 0 ? s * 29 : 0, dr = s < 0 ? -s * 29 : 0;
            const float gl = q->vol * (.8f - .32f * s), gr = q->vol * (.8f + .32f * s), kl = 1 - .72f * fmaxf(0, s) - .25f * back * (1 - fmaxf(0, s)), kr = 1 - .72f * fmaxf(0, -s) - .25f * back * (1 - fmaxf(0, -s));
            for (int i = 0; i < N; i++) {
                if (q->pos >= sndlen[q->id] + 30) { q->id = -1; break; }
                q->s1 += (snd_at(q->id, q->pos - dl) - q->s1) * kl; q->s2 += (snd_at(q->id, q->pos - dr) - q->s2) * kr; q->pos++;
                buf[i * 2] += q->s1 * gl * vol; buf[i * 2 + 1] += q->s2 * gr * vol;
            }
            continue;
        }
        if (ch > 2) {
            if (q->at) { pan_speakers(q->az, ch, g); for (int k = 0; k < 8; k++) g[k] *= q->vol * 1.13f; } else { g[C_FL] = q->l; g[C_FR] = q->r; }
            g[C_LFE] = (q->id == S_BOOM || q->id == S_BIGBOOM ? .8f : snd_group(q->id) == V_SHOT ? .3f : 0) * (q->at ? q->vol : (q->l + q->r) / 2);
        } else if (mode == SM_MONO) g[0] = g[1] = (q->l + q->r) / 2;
        else { g[0] = q->l; g[1] = q->r; }
        for (int i = 0; i < N; i++) {
            if (q->pos >= sndlen[q->id]) { q->id = -1; break; }
            const float s = snd[q->id][q->pos++] * vol; for (int k = 0; k < ch; k++) buf[i * ch + k] += s * g[k];
        }
    }
    if (ch > 2) for (int i = 0; i < N; i++) { float *o = &buf[i * ch + C_LFE]; lp1 += (*o - lp1) * .017f; lp2 += (lp1 - lp2) * .017f; *o = lp2 * .7f; }      // Verstärker heben diesen Kanal selbst um 10 dB an
}
/* Ausgänge erfragen: Kanäle des Standardausgangs und ein Ausgang, der Dolby Digital kodiert */
typedef struct { char def[256], ac3[256]; int ch, left; gboolean def_ac3; } Sinks;
static void on_sink(pa_context *c, const pa_sink_info *i, int eol, void *d) {
    Sinks *q = d; (void)c; if (eol) { q->left = 0; return; }
    const char *pr = pa_proplist_gets(i->proplist, "device.profile.name"); gboolean ac3 = strstr(i->name, "ac3-surround") || (pr && strstr(pr, "ac3-surround")), def = !strcmp(i->name, q->def);
    if (def) { q->ch = i->sample_spec.channels; q->def_ac3 = ac3; }
    if (ac3 && (!q->ac3[0] || def)) g_strlcpy(q->ac3, i->name, sizeof q->ac3);
}
static void on_server(pa_context *c, const pa_server_info *i, void *d) {
    Sinks *q = d; if (i && i->default_sink_name) g_strlcpy(q->def, i->default_sink_name, sizeof q->def);
    pa_operation *o = pa_context_get_sink_info_list(c, on_sink, q); if (o) pa_operation_unref(o); else q->left = 0;
}
static Sinks find_sinks(void) {
    Sinks q = {.ch = 2, .left = 1}; pa_mainloop *m = pa_mainloop_new(); if (!m) return q;
    pa_context *c = pa_context_new(pa_mainloop_get_api(m), "Johnnys Shooter"); gboolean asked = FALSE; gint64 end = g_get_monotonic_time() + 2 * G_USEC_PER_SEC;
    if (c && pa_context_connect(c, NULL, PA_CONTEXT_NOAUTOSPAWN, NULL) >= 0) while (q.left && g_get_monotonic_time() < end) {
        if (pa_mainloop_prepare(m, 100000) < 0 || pa_mainloop_poll(m) < 0 || pa_mainloop_dispatch(m) < 0) break;
        pa_context_state_t st = pa_context_get_state(c); if (!PA_CONTEXT_IS_GOOD(st)) break;
        if (st == PA_CONTEXT_READY && !asked) { asked = TRUE; pa_operation *o = pa_context_get_server_info(c, on_server, &q); if (o) pa_operation_unref(o); }
    }
    if (c) { pa_context_disconnect(c); pa_context_unref(c); }
    pa_mainloop_free(m); return q;
}
static pa_simple *audio_open(int want, int *mode, int *ch) {        // liefert den wirklich gemischten Modus und die Kanalzahl
    const Sinks q = find_sinks(); const char *dev = NULL, *a = "", *b = "";
    *mode = want == SM_AUTO ? q.ch >= 8 ? SM_71 : q.ch >= 6 ? SM_51 : q.ch == 1 ? SM_MONO : SM_STEREO : want == SM_DOLBY ? SM_51 : want;
    if (want == SM_DOLBY && q.ac3[0]) dev = q.ac3;
    *ch = *mode == SM_71 ? 8 : *mode == SM_51 ? 6 : 2;
    const pa_sample_spec ss = {.format = PA_SAMPLE_FLOAT32NE, .rate = RATE, .channels = *ch}; const int fr = *ch * 4;
    const pa_channel_map cm = {.channels = *ch, .map = {PA_CHANNEL_POSITION_FRONT_LEFT, PA_CHANNEL_POSITION_FRONT_RIGHT, PA_CHANNEL_POSITION_REAR_LEFT, PA_CHANNEL_POSITION_REAR_RIGHT, PA_CHANNEL_POSITION_FRONT_CENTER, PA_CHANNEL_POSITION_LFE, PA_CHANNEL_POSITION_SIDE_LEFT, PA_CHANNEL_POSITION_SIDE_RIGHT}};
    const pa_buffer_attr ba = {.maxlength = -1, .tlength = RATE * 35 / 1000 * fr, .prebuf = -1, .minreq = -1, .fragsize = -1}; int err;
    pa_simple *pa = pa_simple_new(NULL, "Johnnys Shooter", PA_STREAM_PLAYBACK, dev, "Spiel", &ss, &cm, &ba, &err);
    const gboolean ac3 = dev || (q.def_ac3 && *ch > 2);
    if (!pa) a = "Kein Ton verfügbar.";
    else if (want == SM_DOLBY && !dev) { a = "Kein Dolby-Digital-Ausgang aktiv, es läuft normales Surround 5.1."; b = "In den Toneinstellungen „Digital Surround 5.1 (IEC958/AC3)“ wählen, dann hier neu."; }
    else if (ac3) { a = "Surround läuft, dein Digitalausgang sendet es als Dolby Digital (AC-3)."; if (*mode == SM_71) b = "Dolby Digital hat nur 5.1, das System mischt 7.1 herunter."; }
    else if (*mode == SM_PHONES) { a = "Richtung hörbar über Laufzeit und Klang, nur mit Kopfhörern sinnvoll."; }
    else if (*ch > q.ch) { a = *ch == 8 ? "Surround 7.1 läuft, dein Ausgang hat aber weniger Kanäle." : "Surround 5.1 läuft, dein Ausgang hat aber weniger Kanäle."; b = "Das System mischt herunter. Mehr Kanäle stellst du in den Toneinstellungen ein."; }
    else if (want == SM_AUTO) a = *mode == SM_71 ? "Erkannt: Ausgang mit 7.1" : *mode == SM_51 ? "Erkannt: Ausgang mit 5.1" : *mode == SM_MONO ? "Erkannt: Mono-Ausgang" : "Erkannt: Stereo-Ausgang";
    g_mutex_lock(&amx); g_strlcpy(snd_info[0], a, sizeof snd_info[0]); g_strlcpy(snd_info[1], b, sizeof snd_info[1]); g_mutex_unlock(&amx);
    return pa;
}
static gpointer audio_thread(gpointer d) {
    enum { N = 512 }; static float buf[N * 8]; pa_simple *pa = d; int cur = -1, mode = SM_STEREO, ch = 2;
    for (;;) {
        g_mutex_lock(&amx); const int want = cfg_smode; g_mutex_unlock(&amx);
        if (!pa || want != cur) {                                   // anderer Modus, oder der Tonserver war weg
            if (pa) pa_simple_free(pa);
            if (!(pa = audio_open(cur = want, &mode, &ch))) { g_usleep(G_USEC_PER_SEC); continue; }
        }
        g_mutex_lock(&amx); mix(buf, N, mode, ch); const float m = muted ? 0 : cfg_vol * .009f; g_mutex_unlock(&amx);
        for (int i = 0; i < N * ch; i++) buf[i] = tanhf(buf[i]) * m;
        if (pa_simple_write(pa, buf, N * ch * sizeof *buf, NULL) < 0) { pa_simple_free(pa); pa = NULL; }
    }
    return NULL;
}
static void audio_init(void) {
    for (int i = 0; i < 24; i++) voices[i].id = -1;
    synth(); audio_on = TRUE; g_thread_unref(g_thread_new("audio", audio_thread, NULL));
}
static void voice_add(Voice n) {
    if (!audio_on) return;
    g_mutex_lock(&amx);
    for (int i = 0; i < 24; i++) if (voices[i].id < 0) { voices[i] = n; break; }
    g_mutex_unlock(&amx);
}
static void play(int id, float l, float r) { voice_add((Voice){.id = id, .l = l, .r = r}); }
static void play_dir(int id, float az, float vol) { const float pan = sinf(az); voice_add((Voice){.id = id, .l = vol * (1 - .7f * pan) * .8f, .r = vol * (1 + .7f * pan) * .8f, .az = az, .vol = vol, .at = TRUE}); }
/* Hörprobe: ein Geräusch wandert einmal im Kreis */
static const char *TESTN[] = {"vorn", "vorn rechts", "rechts", "hinten rechts", "hinten", "hinten links", "links", "vorn links"};
static int stest = -1; static gint64 stest_t;
static void sound_test(void) {
    if (stest < 0 || g_get_monotonic_time() < stest_t) return;
    if (++stest > 8) { stest = -1; return; }
    stest_t = g_get_monotonic_time() + 650000; play_dir(S_PISTOL, (stest - 1) * PI / 4, .8f);
}

/* -------------------------------------------------------- Spielzustand */
enum { ST_PATROL, ST_COMBAT, ST_HUNT, ST_SEARCH, ST_COVER, ST_RETREAT, ST_BOMB };
static const char *STN[] = {"Patrouille", "Kampf", "Verfolgung", "Suche", "Deckung", "Rückzug", "Bombe"};
enum { W_RIFLE, W_PISTOL, W_SMG, W_SHOTGUN, W_SNIPER, NW };
enum { C_NADE = 5, C_C4 };                                          // Todesursachen nach den Waffen
typedef struct { const char *name; float dmg, head, delay, reload, spread, pspread, kick, muz, hand; int automatic, mag, max, start, pellets, snd; } Weapon;
static const Weapon WP[NW] = {
    {"Sturmgewehr", 13, 34, .115f, 1.1f, .006f, 0, .007f, .74f, .4f, 1, 24, 120, 72, 1, S_SHOT},
    {"Pistole", 15, 40, .2f, .9f, .005f, 0, .012f, .32f, .06f, 0, 12, 0, 0, 1, S_PISTOL},           // max 0 = unbegrenzt
    {"Maschinenpistole", 10, 23, .07f, 1.2f, .016f, 0, .005f, .5f, .17f, 1, 32, 160, 64, 1, S_SMG},
    {"Schrotflinte", 10, 14, .85f, 1.6f, .004f, .042f, .045f, .78f, .47f, 0, 6, 30, 12, 8, S_SHOTGUN},
    {"Scharfschützengewehr", 80, 160, 1.25f, 1.9f, .05f, 0, .05f, 1.03f, .38f, 0, 5, 20, 10, 1, S_SNIPER},
};
typedef struct {
    float x, y, z, vx, vy, vz, yaw, pitch, hp, walk, fire_cd, reload, recoil, hurt, hurt_dir, dead_t, flash, hitmark;
    int mags[NW], res[NW], weapon, lastw, own, nades, need, frags; gboolean use; gboolean alive, headmark, active;
    float tx, ty, revealed, budget, swap; guint8 epoch;
} Player;
typedef struct {
    float x, y, vx, vy, yaw, hp, walk, fire_cd, reload, flash, hurt, dead_t;
    float aware, since, engaged, lx, ly, lvx, lvy, gx, gy, strafe, strafe_t, timer, look, revealed;
    int mag, burst, state, frags, search, target, nades, site, mission; gboolean use; float nade_cd; gboolean alive, sees, has_last;
} Enemy;
typedef struct { float x, y; int kind; float t; } Item;            // 0 = Medikit, 1 = Munition, 2 = Granate, 10+n = Waffe n
typedef struct { float x, y, z, vx, vy, vz, life, max, size, r, g, b; } Part;
typedef struct { V3 a, b; float t; gboolean ki; } Tracer;

static Player pl[MAXP]; static int me;                              // pl[0] = Gastgeber
static Enemy bots[MAXBOT]; static int eb, nbots = 1;                 // eb = Bot, der gerade denkt; allein gibt es genau einen
#define E bots[eb]
#define EID (KI + eb)
static int eb_first(void) { int o = eb; eb = 0; return o; }
#define EACH_BOT for (int eb_ = eb_first(); eb < nbots || (eb = eb_, 0); eb++)      // nur ohne break und return verwenden
#define P pl[me]                                                    // der eigene Spieler
static char pname[MAXP][NAMELEN], feed[4][96]; static float feed_t, over_t; static int winner;
static gboolean client;                                             // TRUE: spielt auf einem fremden Server
static gboolean hosting, teams; static guint8 team[MAXP + MAXBOT]; static int tscore[3];      // Team je Teilnehmer: 0 = keins, 1 = Rot, 2 = Blau
static const char *TN2[] = {"Kein Team", "Rot", "Blau"};
static int home_diff;
enum { RO_CHRIS, RO_FRED, RO_ELFI, RO_CLAUDIA, RO_EIERMANN, RO_UENI, RO_ROSI, RO_RUDI, RO_SCHNECK, RO_JOHNNY, NROB };
static const struct { const char *file, *name, *text; float col[3], sh, hip; } ROB[NROB] = {   // col: Kleidung (im LAN Spielerfarbe), sh, hip: seitlicher Abstand von Schulter und Hüfte
    {"chris", "Chris", "Der bärtige Bombenleger", {.50f, .80f, .34f}, .128f, .056f}, {"fred", "Fred", "KI PromtMaster", {.86f, .42f, .1f}, .118f, .08f},
    {"elfi", "Elfi", "Das Haustier", {.12f, .5f, .72f}, .11f, .05f}, {"claudia", "Claudia", "Der Zombie", {.42f, .2f, .5f}, .102f, .046f},
    {"eiermann", "EierMann", "Der Hühnerkönig", {.68f, .07f, .12f}, .112f, .055f}, {"ueni", "Üni", "Der Photovoltaik-König", {.95f, .62f, .06f}, .118f, .052f},
    {"rosi", "Rosi", "Ganz in Rosa", {.95f, .28f, .55f}, .102f, .047f}, {"rudi", "Rudi", "Der Anwalt mit Aktenkoffer", {.17f, .2f, .3f}, .118f, .052f},
    {"schneck", "Schneckchen", "Lebt das Kiffer-Dasein", {.45f, .25f, .62f}, .114f, .052f}, {"johnny", "Johnny", "Herr der Dinge", {.1f, .3f, .2f}, .118f, .052f}};
static int cfg_rob, foes[MAXBOT]; static guint8 prob[MAXP];         // foes = Figur je Bot, prob = Figur je Spieler
/* Die acht Plätze einer Runde. Platz 0 ist der Gastgeber, ein Netzwerkspieler hat immer die Nummer seines Platzes.
 * slot = Tabelle im Menü, live = laufende Runde; übernommen wird mit jeder neuen Runde. */
enum { SL_OFF, SL_KI, SL_LAN };
typedef struct { int kind, fig, team; } Slot;                       // fig: nur für die KI, NROB = Zufall
static Slot slot[MAXP] = {{SL_LAN, NROB, 0}, {SL_KI, NROB, 0}, [2 ... MAXP - 1] = {SL_OFF, NROB, 0}}, live[MAXP] = {{SL_LAN, NROB, 0}, {SL_KI, NROB, 0}, [2 ... MAXP - 1] = {SL_OFF, NROB, 0}};
static int slot_count(const Slot *s, int kind) { int n = 0; for (int i = 0; i < MAXP; i++) n += s[i].kind == kind; return n; }
static gboolean slot_teams(const Slot *s) { for (int i = 0; i < MAXP; i++) if (s[i].kind && s[i].team) return TRUE; return FALSE; }
static int bot_slot(int b) { for (int i = 1; i < MAXP; i++) if (live[i].kind == SL_KI && !b--) return i; return 0; }      // Platz des b-ten Bots
static gboolean slots_differ(void) {                                // Tabelle geändert, seit die Runde läuft?
    for (int i = 0; i < MAXP; i++) { const Slot *a = &slot[i], *b = &live[i]; if (a->kind != b->kind || (a->kind && a->team != b->team) || (a->kind == SL_KI && a->fig != b->fig)) return TRUE; }
    return FALSE;
}
static gboolean slots_ok(void) {                                    // mindestens ein Platz, gegen den man kämpfen kann
    for (int i = 1; i < MAXP; i++) if (slot[i].kind && !(slot[i].team && slot[i].team == slot[0].team)) return TRUE;
    return FALSE;
}
static void take_slots(void);
#define foe foes[eb]
static void send_names(void);
static char cfg_name[NAMELEN] = "Spieler", cfg_ip[NAMELEN] = "";
enum { EV_SHOT = 1, EV_DIE, EV_PICK, EV_SPAWN, EV_ALERT, EV_JOIN, EV_LEAVE, EV_NADE, EV_BOOM, EV_BOMB, EV_BERRY, EV_BREAK };
typedef struct { guint8 k, a, b, c; float x, y, z, X, Y, Z; } PACKED Ev;
static void emit(Ev e);
static void net_broadcast_event(const Ev *e);
static void net_send_shot(float a, float dz);
static void net_send_throw(void);
static void select_weapon(int w);
static int humans(void);
static int nclients(void);
/* Einheitlicher Blick auf Menschen und Bots */
typedef struct { float x, y, z, vx, vy; gboolean active, alive; } Ent;
static gboolean is_ki(int i) { return i >= KI && i < KI + MAXBOT; }
static gboolean valid_id(int i) { return (i >= 0 && i < MAXP) || is_ki(i); }
static int next_id(int i) { return i == MAXP - 1 ? KI : i + 1; }
#define EACH_ID(i) for (int i = 0; i < KI + nbots; i = next_id(i))
static Ent ent(int i) {
    if (is_ki(i)) { const Enemy *b = &bots[i - KI]; gboolean on = i - KI < nbots; return (Ent){b->x, b->y, 0, b->vx, b->vy, on, on && b->alive}; }
    if (i < 0 || i >= MAXP) return (Ent){0};
    const Player *q = &pl[i]; return (Ent){q->x, q->y, q->z, q->vx, q->vy, q->active, q->active && q->alive};
}
static int grp(int i) { return !teams ? 0 : is_ki(i) ? team[MAXP + i - KI] : i >= 0 && i < MAXP ? team[i] : 0; }
static gboolean friends(int a, int b) { return a != b && grp(a) && grp(a) == grp(b); }
static int win_at(int i) { return grp(i) ? 2 * WIN_FRAGS : WIN_FRAGS; }
static gboolean won(int i) { return winner == i || (teams && grp(i) && winner == WTEAM + grp(i)); }
static gboolean lan(void);
static gboolean many(void) { return lan() || nbots != 1 || teams; }      // mehr als ein Zweikampf: Rangliste und Namen zeigen
static void set_capture(gboolean on);
static void cfg_save(void);
static Item items[32] = {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 1, 0}, {0, 0, 1, 0}, {0, 0, 1, 0}, {0, 0, 1, 0}, {0, 0, 2, 0}, {0, 0, 2, 0},      // Orte setzt set_grid()
                       {0, 0, 10 + W_SMG, 0}, {0, 0, 10 + W_SHOTGUN, 0}, {0, 0, 10 + W_SNIPER, 0}};
static int nitems = 12;                                             // die ersten zwölf hat jede Karte, der Rest kommt mit der Größe
#define NI nitems
/* Erdbeeren: wer darüberläuft, isst sie und ist kurz stärker und zäher. Der Server entscheidet, die Pflanze bleibt stehen, die Früchte wachsen nach */
#define MAXBERRY 120
#define BERRY_BACK 180.f                                            // Sekunden, bis die Früchte wieder da sind
#define BOOST_TIME 5.f
#define BOOST 1.5f                                                  // Schaden mal BOOST, erlittener Schaden durch BOOST
typedef struct { float x, y, sc, R; int seed, sit; } Deco;
static Deco berry[MAXBERRY], fly[120]; static int nberry, nfly; static float berry_t[MAXBERRY], boost_t[MAXP + MAXBOT];
static int bix(int id) { return is_ki(id) ? MAXP + id - KI : id; }
static gboolean boosted(int id) { return valid_id(id) && boost_t[bix(id)] > 0; }
typedef struct { gboolean on; int by; float x, y, z, vx, vy, vz, fuse, acc; } Nade;
static Nade nades[NNADE];
enum { B_NONE, B_LYING, B_CARRY, B_PLANTED };
typedef struct { int state, who, actor; float x, y, t, prog, beep; } Bomb;
static Bomb bomb = {.who = NOONE, .actor = NOONE};
static float SITES[2][2];                                           // Bombenplätze A und B
static float blast_x, blast_y, blast_t, blast_p;
static gboolean zoom, click;
static Part parts[2000]; static int pn;
static Tracer tracers[16]; static int trn;
static float spawns[16][2]; static int nspawn = 6;
enum { K_W, K_A, K_S, K_D, K_SHIFT, K_LEFT, K_RIGHT, K_UP, K_DOWN, K_USE, K_N };
#define NSPAWN nspawn
static gboolean keys[K_N], trigger, captured, started, over;
static int diff = 1, page;                                          // page: 0 = Hauptmenü, 1 = Einstellungen, 2 = LAN, 3 = Spiel einrichten
static const char *DN[] = {"Leicht", "Normal", "Schwer"};
static float now_t;
static float shake;

/* Strahl durch das Gitter, liefert Distanz (Einheit = Länge von d) */
static float cast(float x, float y, float dx, float dy, float maxd, int *side, int *cx, int *cy) {
    int mx = (int)x, my = (int)y, sx = dx < 0 ? -1 : 1, sy = dy < 0 ? -1 : 1, s = 0;
    float ddx = fabsf(dx) < 1e-7f ? 1e9f : fabsf(1 / dx), ddy = fabsf(dy) < 1e-7f ? 1e9f : fabsf(1 / dy);
    float tx = (dx < 0 ? x - mx : mx + 1 - x) * ddx, ty = (dy < 0 ? y - my : my + 1 - y) * ddy, t = 0;
    while (t < maxd) {
        if (tx < ty) { t = tx; tx += ddx; mx += sx; s = 0; } else { t = ty; ty += ddy; my += sy; s = 1; }
        if (solid(mx, my)) { if (side) *side = s; if (cx) { *cx = mx; *cy = my; } return t < maxd ? t : maxd; }
    }
    return maxd;
}
/* Strahl draußen: trifft er innerhalb der Höhe eines Hindernisses? walk: auch Wasser, niedrige Kisten und der Kartenrand sperren */
static gboolean ray_shape(const Shape *s, float x, float y, float dx, float dy, float z, float dz, gboolean walk, float *t) {
    float a, b;
    if (s->r > 0) {
        float ox = x - s->x0, oy = y - s->y0, A = dx * dx + dy * dy, B = ox * dx + oy * dy, h = B * B - A * (ox * ox + oy * oy - s->r * s->r);
        if (h < 0 || A < 1e-12f) return FALSE;
        h = sqrtf(h); a = (-B - h) / A; b = (-B + h) / A;
    } else {
        float ix = 1 / (fabsf(dx) < 1e-7f ? 1e-7f : dx), iy = 1 / (fabsf(dy) < 1e-7f ? 1e-7f : dy), u0 = (s->x0 - x) * ix, u1 = (s->x1 - x) * ix, v0 = (s->y0 - y) * iy, v1 = (s->y1 - y) * iy;
        a = fmaxf(fminf(u0, u1), fminf(v0, v1)); b = fminf(fmaxf(u0, u1), fmaxf(v0, v1));
        if (a > b) return FALSE;
    }
    if (a < 0) return FALSE;                                        // Start im Hindernis (Schulter an der Wand) sperrt nicht
    if (walk) { if (s->z0 >= .8f) return FALSE; *t = a; return TRUE; }
    float za = z + dz * a, zb_ = z + dz * b;
    if (za >= s->z0 && za <= s->z1) { *t = a; return TRUE; }
    if (za > s->z1 && zb_ < s->z1) { *t = (s->z1 - z) / dz; return TRUE; }
    if (za < s->z0 && zb_ > s->z0) { *t = (s->z0 - z) / dz; return TRUE; }
    return FALSE;
}
static float cast_out(float x, float y, float dx, float dy, float maxd, float z, float dz, gboolean walk) {
    int mx = floorf(x), my = floorf(y), sx = dx < 0 ? -1 : 1, sy = dy < 0 ? -1 : 1;
    float ddx = fabsf(dx) < 1e-7f ? 1e9f : fabsf(1 / dx), ddy = fabsf(dy) < 1e-7f ? 1e9f : fabsf(1 / dy);
    float tx = (dx < 0 ? x - mx : mx + 1 - x) * ddx, ty = (dy < 0 ? y - my : my + 1 - y) * ddy, t = 0;
    while (t < maxd) {
        if (mx < 0 || my < 0 || mx >= MW || my >= MH) { if (walk) return t; if ((mx < 0 && sx < 0) || (my < 0 && sy < 0) || (mx >= MW && sx > 0) || (my >= MH && sy > 0)) return maxd; }
        else {
            if (walk && water[my][mx] && t > 0) return t;
            float best = maxd, q; for (int i = 0; i < ncell[my][mx]; i++) if (ray_shape(&shp[cellshp[my][mx][i]], x, y, dx, dy, z, dz, walk, &q) && q < best) best = q;
            if (best < maxd) return best;
        }
        if (tx < ty) { t = tx; tx += ddx; mx += sx; } else { t = ty; ty += ddy; my += sy; }
    }
    return maxd;
}
static gboolean clear_line(float x, float y, float x2, float y2) {  // Sichtlinie auf Augenhöhe
    return (OUTSIDE ? cast_out(x, y, x2 - x, y2 - y, 1, .6f, 0, FALSE) : cast(x, y, x2 - x, y2 - y, 1, NULL, NULL, NULL)) >= .9999f;
}
static gboolean clear_walk(float x, float y, float x2, float y2) { return OUTSIDE ? cast_out(x, y, x2 - x, y2 - y, 1, 0, 0, TRUE) >= .9999f : clear_line(x, y, x2, y2); }
static float bullet(float x, float y, float z, float ca, float sa, float dz) {      // Reichweite eines Schusses bis Wand, Boden oder Decke
    float t = OUTSIDE ? cast_out(x, y, ca, sa, 60, z, dz, FALSE) : cast(x, y, ca, sa, 60, NULL, NULL, NULL);
    if (dz < 0) t = fminf(t, z / -dz); else if (dz > 0 && !OUTSIDE) t = fminf(t, (CEIL - z) / dz);
    return t;
}
static float shape_dist(const Shape *s, float x, float y) {
    if (s->r > 0) return hypotf(x - s->x0, y - s->y0) - s->r;
    float dx = fmaxf(0, fmaxf(s->x0 - x, x - s->x1)), dy = fmaxf(0, fmaxf(s->y0 - y, y - s->y1)); return dx || dy ? hypotf(dx, dy) : -.001f;
}
/* Granaten und Funken: Höhe zählt, Wasser und Kartenrand halten nicht auf */
static gboolean blocked_at(float x, float y, float z, float r) {
    for (int j = floorf(y - r); j <= floorf(y + r); j++) for (int i = floorf(x - r); i <= floorf(x + r); i++) if (i >= 0 && j >= 0 && i < MW && j < MH)
        for (int k = 0; k < ncell[j][i]; k++) { const Shape *s = &shp[cellshp[j][i][k]]; if (z > s->z0 && z < s->z1 && shape_dist(s, x, y) < r) return TRUE; }
    return FALSE;
}
static void span_at(float x, float y, float z, float *lo, float *hi) {   // freie Höhe über und unter einem Punkt
    int i = floorf(x), j = floorf(y); *lo = 0; *hi = 1e6f; if (i < 0 || j < 0 || i >= MW || j >= MH) return;
    for (int k = 0; k < ncell[j][i]; k++) { const Shape *s = &shp[cellshp[j][i][k]]; if (shape_dist(s, x, y) >= 0) continue; if (s->z1 <= z + .02f) *lo = fmaxf(*lo, s->z1); else if (s->z0 >= z - .02f) *hi = fminf(*hi, s->z0); }
}
static gboolean clear_wide(float x, float y, float x2, float y2) {
    float dx = x2 - x, dy = y2 - y, l = hypotf(dx, dy);
    if (l < 1e-4f) return TRUE;
    float ox = -dy / l * .23f, oy = dx / l * .23f;
    return clear_walk(x + ox, y + oy, x2 + ox, y2 + oy) && clear_walk(x - ox, y - oy, x2 - ox, y2 - oy) && (!OUTSIDE || clear_walk(x, y, x2, y2));     // Mitte: dünne Stämme passen sonst zwischen die Schultern
}
static gboolean blocked(float x, float y, float r) {
    if (OUTSIDE) {
        if (x < r || y < r || x > MW - r || y > MH - r) return TRUE;
        for (int j = (int)(y - r); j <= (int)(y + r); j++) for (int i = (int)(x - r); i <= (int)(x + r); i++) {
            if (water[j][i]) return TRUE;
            for (int k = 0; k < ncell[j][i]; k++) { const Shape *s = &shp[cellshp[j][i][k]]; if (s->z0 < .8f && shape_dist(s, x, y) < r) return TRUE; }
        }
        return FALSE;
    }
    for (int j = (int)(y - r); j <= (int)(y + r); j++)
        for (int i = (int)(x - r); i <= (int)(x + r); i++)
            if (solid(i, j)) return TRUE;
    return FALSE;
}
static gboolean move(float *x, float *y, float dx, float dy, float r) {
    gboolean hit = FALSE;
    if (OUTSIDE && blocked(*x + dx, *y + dy, r)) {                  // an Stämmen und Felsen entlanggleiten statt hängen zu bleiben
        float X = *x + dx, Y = *y + dy, bd = 1e9f, nx = 0, ny = 0;
        for (int j = MAX(0, (int)(Y - r)); j <= MIN(MH - 1, (int)(Y + r)); j++) for (int i = MAX(0, (int)(X - r)); i <= MIN(MW - 1, (int)(X + r)); i++) for (int k = 0; k < ncell[j][i]; k++) {
            const Shape *s = &shp[cellshp[j][i][k]]; float d; if (s->r <= 0 || (d = shape_dist(s, X, Y)) >= r || d > bd) continue;
            bd = d; nx = *x - s->x0; ny = *y - s->y0;
        }
        float l = hypotf(nx, ny);
        if (bd < 1e9f && l > 1e-4f) {
            nx /= l; ny /= l; float q = dx * nx + dy * ny, tx = dx - nx * q, ty = dy - ny * q, v = hypotf(dx, dy), w = hypotf(tx, ty); if (w < .35f * v) { float g = -ny * dx + nx * dy < 0 ? -.35f : .35f; tx = -ny * g * v; ty = nx * g * v; }
            tx += nx * .15f * v; ty += ny * .15f * v; if (!blocked(*x + tx, *y + ty, r)) { *x += tx; *y += ty; return TRUE; }
        }
    }
    if (!blocked(*x + dx, *y, r)) *x += dx; else hit = TRUE;
    if (!blocked(*x, *y + dy, r)) *y += dy; else hit = TRUE;
    return hit;
}
static void play_at(int id, float x, float y, float vol) {
    float dx = x - P.x, dy = y - P.y, d = hypotf(dx, dy);
    float az = atan2f(-sinf(P.yaw) * dx + cosf(P.yaw) * dy, cosf(P.yaw) * dx + sinf(P.yaw) * dy);
    vol /= 1 + d * d * .035f;
    if (!clear_line(x, y, P.x, P.y)) vol *= .55f;
    if (d > .1f) play_dir(id, az, vol); else play(id, vol * .8f, vol * .8f);
}
static void spark(V3 p, int n, float sp, float r, float g, float b, float size, float life) {
    for (int i = 0; i < n && pn < (int)G_N_ELEMENTS(parts); i++) {
        float l = life * rr(.4f, 1);
        parts[pn++] = (Part){p.x, p.y, p.z, rr(-sp, sp), rr(-sp, sp), rr(-sp * .4f, sp), l, l, size * rr(.5f, 1.2f), r, g, b};
    }
}
static void tracer(V3 a, V3 b, gboolean ki) {
    if (trn == 16) memmove(tracers, tracers + 1, sizeof(Tracer) * --trn);
    tracers[trn++] = (Tracer){a, b, .07f, ki};
}

/* ------------------------------------------------------------------ KI */
static int field[MXH][MXW];
/* Feld, von dem aus die Wegsuche beginnt: neben Baum oder Fels das nächste freie Nachbarfeld */
static gboolean cell_near(float x, float y, int *cx, int *cy) {
    int X = floorf(x), Y = floorf(y); float bd = 1e9f; *cx = X; *cy = Y; if (!solid(X, Y)) return TRUE;
    for (int j = Y - 1; j <= Y + 1; j++) for (int i = X - 1; i <= X + 1; i++) if (!solid(i, j)) { float d = hypotf(i + .5f - x, j + .5f - y) + (clear_wide(x, y, i + .5f, j + .5f) ? 0 : clear_walk(x, y, i + .5f, j + .5f) ? 1 : 4); if (d < bd) { bd = d; *cx = i; *cy = j; } }
    return bd < 1e9f;
}
static void bfs(float gx, float gy) {
    int q[MW * MH], h = 0, t = 0, x, y;
    for (int j = 0; j < MH; j++) for (int i = 0; i < MW; i++) field[j][i] = 9999;
    if (!cell_near(gx, gy, &x, &y)) return;
    field[y][x] = 0; q[t++] = y * MW + x;
    while (h < t) {
        int c = q[h++]; x = c % MW; y = c / MW;
        for (int k = 0; k < 4; k++) if (linkd[y][x] >> k & 1) {
            int nx = x + NB[k][0], ny = y + NB[k][1];
            if (field[ny][nx] == 9999) { field[ny][nx] = field[y][x] + 1; q[t++] = ny * MW + nx; }
        }
    }
}
/* Wegfindung: Distanzfeld absteigen und den weitesten direkt erreichbaren Punkt ansteuern */
static float navigate(float gx, float gy, float *dx, float *dy) {
    float tx = gx, ty = gy;
    if (!clear_wide(E.x, E.y, gx, gy)) {
        bfs(gx, gy);
        int cx, cy; cell_near(E.x, E.y, &cx, &cy);
        tx = cx + .5f; ty = cy + .5f;
        for (int s = 0; s < 24 && field[cy][cx] > 0 && field[cy][cx] < 9999; s++) {
            int bx = cx, by = cy;
            for (int k = 0; k < 4; k++) if (linkd[cy][cx] >> k & 1) {
                int nx = cx + NB[k][0], ny = cy + NB[k][1];
                if (field[ny][nx] < field[by][bx]) { bx = nx; by = ny; }
            }
            cx = bx; cy = by;
            if (clear_wide(E.x, E.y, cx + .5f, cy + .5f)) { tx = cx + .5f; ty = cy + .5f; }
        }
    }
    float l = hypotf(tx - E.x, ty - E.y);
    *dx = l > .02f ? (tx - E.x) / l : 0; *dy = l > .02f ? (ty - E.y) / l : 0;
    return hypotf(gx - E.x, gy - E.y);
}
static void random_goal(float cx, float cy, float rad) {
    for (int k = 0; k < 60; k++) {
        int x = 1 + rnd() * (MW - 2), y = 1 + rnd() * (MH - 2);
        if (!solid(x, y) && hypotf(x + .5f - cx, y + .5f - cy) < rad && hypotf(x - E.x, y - E.y) > 1.5f) { E.gx = x + .5f; E.gy = y + .5f; return; }
    }
}
/* Patrouille: systematisch dorthin, wo die KI am längsten nicht hingesehen hat */
static float seen_at[MXH][MXW];
static void look_around(void) {
    for (int j = 1; j < MH - 1; j++) for (int i = 1; i < MW - 1; i++) {
        float x = i + .5f - E.x, y = j + .5f - E.y;
        if (!solid(i, j) && fabsf(wrap(atan2f(y, x) - E.yaw)) < 1 && clear_line(E.x, E.y, i + .5f, j + .5f)) seen_at[j][i] = now_t;
    }
}
static void patrol_goal(void) {
    float best = -1e9f;
    bfs(E.x, E.y);
    for (int j = 1; j < MH - 1; j++) for (int i = 1; i < MW - 1; i++) if (!solid(i, j) && field[j][i] > 1) {
        float v = fminf(60, now_t - seen_at[j][i]) - field[j][i] * 1.2f + rr(0, 8);
        if (v > best) { best = v; E.gx = i + .5f; E.gy = j + .5f; }
    }
}
static gboolean find_cover(void) {
    bfs(E.x, E.y); Ent T = ent(E.target);
    int best = 9; gboolean ok = FALSE;
    for (int j = 1; j < MH - 1; j++) for (int i = 1; i < MW - 1; i++)
        if (field[j][i] < best && !clear_line(i + .5f, j + .5f, T.x, T.y)) { best = field[j][i]; E.gx = i + .5f; E.gy = j + .5f; ok = TRUE; }
    return ok;
}
static int find_item(int kind) {
    int b = -1, bd = 9999;
    bfs(E.x, E.y);
    for (int i = 0; i < NI; i++) if (items[i].kind == kind && items[i].t <= 0) {
        int d = field[(int)items[i].y][(int)items[i].x];
        if (d < bd) { bd = d; b = i; }
    }
    return b;
}
/* Karte aufbauen: Felder, Hindernisse, Fundorte, Wegverbindungen */
static void add_shape(Shape s) {
    if (nshp >= (int)G_N_ELEMENTS(shp)) return;
    float a = s.r > 0 ? s.x0 - s.r : s.x0, b = s.r > 0 ? s.x0 + s.r : s.x1, c = s.r > 0 ? s.y0 - s.r : s.y0, d = s.r > 0 ? s.y0 + s.r : s.y1; const float q = 1e-3f;
    for (int j = MAX(0, (int)floorf(c + q)); j <= MIN(MH - 1, (int)floorf(d - q)); j++) for (int i = MAX(0, (int)floorf(a + q)); i <= MIN(MW - 1, (int)floorf(b - q)); i++) if (ncell[j][i] < 12) cellshp[j][i][ncell[j][i]++] = nshp;
    shp[nshp++] = s;
}
static void house_shapes(float cx, float cy, int rot) {             // Maße wie in models/build_nature.py
    const float o = 1.58f, n = 1.42f, D = .36f, X = .35f;
    for (int s = -1; s <= 1; s += 2) {
        float a = s < 0 ? -o : n, b = s < 0 ? -n : o;
        const Shape w[] = {{a, -o, b, -D, 0, 1.2f, 0}, {a, D, b, o, 0, 1.2f, 0}, {a, -D, b, D, 1.05f, 1.2f, 0}, {-o, a, -X, b, 0, 1.2f, 0}, {X, a, o, b, 0, 1.2f, 0}, {-X, a, X, b, 0, .45f, 0}, {-X, a, X, b, .9f, 1.2f, 0}};
        for (int i = 0; i < 7; i++) { Shape q = w[i]; if (rot) q = (Shape){w[i].y0, w[i].x0, w[i].y1, w[i].x1, w[i].z0, w[i].z1, 0}; q.x0 += cx; q.x1 += cx; q.y0 += cy; q.y1 += cy; add_shape(q); }
    }
    add_shape((Shape){cx - o, cy - o, cx + o, cy + o, 1.2f, 1.34f, 0});
}
static float bomb_at[3][2];
static void set_grid(int m) {
    static const float hi[][2] = {{4.5f, 1.5f}, {19.5f, 17.5f}, {11.5f, 9.5f}, {19.5f, 1.5f}, {4.5f, 17.5f}, {1.5f, 9.5f}, {22.5f, 9.5f}, {15.5f, 17.5f}, {15.5f, 9.5f}, {11.5f, 3.5f}, {12.5f, 15.5f}, {8.5f, 1.5f}},
        hs[][2] = {{2.5f, 2.5f}, {21.5f, 16.5f}, {21.5f, 2.5f}, {2.5f, 16.5f}, {11.5f, 1.5f}, {11.5f, 17.5f}}, hb[][2] = {{11.5f, 6.5f}, {12.5f, 12.5f}, {11.5f, 8.5f}}, ho[][2] = {{20.5f, 4.5f}, {3.5f, 13.5f}};
    cur_map = m; cur_size = map_size; cmap = grid_of(m, cur_size); MW = cmap->w; MH = cmap->h; nspawn = 6; nitems = 12; const float gx = cmap->w / 2 - BW / 2, gy = (cmap->h - BH) / 2;
    nshp = 0; memset(ncell, 0, sizeof ncell); memset(nav, 0, sizeof nav); memset(water, 0, sizeof water); memset(roofed, 0, sizeof roofed); memset(seen_at, 0, sizeof seen_at);
    if (m == MAP_HALL) {
        for (int j = 0; j < MH; j++) for (int i = 0; i < MW; i++) nav[j][i] = cmap->row[j][i] != '.';
        for (int i = 0; i < NI; i++) { items[i].x = hi[i][0] + gx; items[i].y = hi[i][1] + gy; }
        for (int i = 0; i < 6; i++) { spawns[i][0] = hs[i][0] + gx; spawns[i][1] = hs[i][1] + gy; }
        for (int i = 0; i < 3; i++) { bomb_at[i][0] = hb[i][0] + gx; bomb_at[i][1] = hb[i][1] + gy; }
        for (int i = 0; i < 2; i++) { SITES[i][0] = ho[i][0] + gx; SITES[i][1] = ho[i][1] + gy; }
    } else {
        int nh = 0, nm = 3, ng = 7, nx = 0;
        for (int j = 0; j < MH; j++) { for (int i = 0; i < MW; i++) {
            char c = cmap->row[j][i]; float x = i + .5f, y = j + .5f; int it = -1; nav[j][i] = !!strchr("ORTPc#~KkbwltjB", c);
            #define BOXS(a, b, h) add_shape((Shape){x - (a), y - (b), x + (a), y + (b), 0, h, 0})
            #define DISC(q, h) add_shape((Shape){x, y, 0, 0, 0, h, q})
            switch (c) {
            case 'O': BOXS(.5f, .5f, 1.9f); break;
            case 'R': DISC(.48f, .85f); break;
            case 'T': DISC(.13f, 4); break;
            case 'P': DISC(.13f, 2.2f); break;
            case 'c': DISC(.15f, 1.5f); break;
            case '#': BOXS(.5f, .5f, 1.25f); break;
            case '~': water[j][i] = 1; break;
            case 'K': BOXS(.4f, .4f, .76f); break;
            case 'k': BOXS(.3f, .3f, .36f); break;
            case 'b': DISC(.21f, .36f); break;
            case 'w': BOXS(.41f, .4f, .78f); break;
            case 'l': BOXS(.46f, .17f, .32f); break;
            case 't': DISC(.19f, .33f); break;
            case 'j': DISC(.17f, .36f); break;
            case 'B': BOXS(.5f, .26f, .3f); break;
            case 'h': it = nh++; break;
            case 'm': it = nm++; break;
            case 'g': it = ng++; break;
            case 's': it = 9; break;
            case 'f': it = 10; break;
            case 'z': it = 11; break;
            case 'X': if (nx < 3) { bomb_at[nx][0] = x; bomb_at[nx++][1] = y; } break;
            case '(': case ')': SITES[c == ')'][0] = x; SITES[c == ')'][1] = y; break;
            default: if (c >= '1' && c <= '6') { spawns[c - '1'][0] = x; spawns[c - '1'][1] = y; }
            }
            #undef BOXS
            #undef DISC
            if (it >= 0 && it < NI) { items[it].x = x; items[it].y = y; }
        } }
        if (nh != 3 || nm != 7 || ng != 9 || nx != 3) g_error("Karte %s: Fundorte unvollständig", MAPS[m].name);
        for (int k = 0; k < 3; k++) if (cmap->house[k].x) { int hx = cmap->house[k].x, hy = cmap->house[k].y; house_shapes(hx + 1.5f, hy + 1.5f, cmap->house[k].rot); for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++) roofed[hy + j][hx + i] = k + 1; }
    }
    for (int k = 0; k < cmap->n; k++) {
        const float x = cmap->extra[k].x + .5f, y = cmap->extra[k].y + .5f; const char c = cmap->extra[k].c;
        if (c == '1') { if (nspawn < (int)G_N_ELEMENTS(spawns)) { spawns[nspawn][0] = x; spawns[nspawn++][1] = y; } }
        else if (nitems < (int)G_N_ELEMENTS(items)) items[nitems++] = (Item){x, y, c == 'h' ? 0 : c == 'm' ? 1 : c == 'g' ? 2 : 10 + (c == 's' ? W_SMG : c == 'f' ? W_SHOTGUN : W_SNIPER), 0};
    }
    for (int j = 0; j < MH; j++) for (int i = 0; i < MW; i++) { linkd[j][i] = 0; for (int k = 0; k < 4; k++) { int a = i + NB[k][0], b = j + NB[k][1]; if (!solid(i, j) && !solid(a, b) && (!OUTSIDE || clear_wide(i + .5f, j + .5f, a + .5f, b + .5f))) linkd[j][i] |= 1 << k; } }
}
static void set_map(int m);
static int map_gen;                                                 // zählt Kartenwechsel, damit die Grafikkarte neu lädt
/* Treffer auf Spieler und Bots: nächster Getroffener entlang des Strahls, sonst -1 */
static int ray_players(float x, float y, float z0, float ca, float sa, float dz, float *t, int by, gboolean *head) {
    int who = -1;
    EACH_ID(i) {
        Ent q = ent(i);
        if (i == by || !q.alive || friends(i, by)) continue;        // durch das eigene Team geht der Schuss hindurch
        float al = (q.x - x) * ca + (q.y - y) * sa, pe = fabsf((q.x - x) * sa - (q.y - y) * ca), z = z0 + dz * al - q.z;
        if (al <= 0 || al >= *t) continue;
        gboolean hd = pe < .11f && z > .66f && z < .9f;
        if (hd || (pe < .19f && z > 0 && z <= .67f)) { *t = al; who = i; *head = hd; }
    }
    return who;
}
/* Nur Server: Der Schuss zerstört Gegenstände auf seinem Weg bis t und fliegt weiter. Sie kommen wieder wie nach dem Aufsammeln */
static void break_items(int by, float x, float y, float z0, float ca, float sa, float dz, float t) {
    for (int i = 0; i < NI; i++) {
        Item *q = &items[i]; const gboolean gun = q->kind >= 10; float al = (q->x - x) * ca + (q->y - y) * sa, z = z0 + dz * al - (gun ? .33f : .21f);
        if (q->t > 0 || al <= 0 || al >= t || fabsf((q->x - x) * sa - (q->y - y) * ca) > (gun ? .2f : .14f) || fabsf(z) > .13f) continue;
        q->t = gun ? 25 : 15; emit((Ev){.k = EV_BREAK, .a = by, .b = i});
    }
}
static void hear(int i, float range) {
    Ent q = ent(i);
    if (client) return;
    EACH_BOT {
        if (!E.alive || i == EID || friends(i, EID) || hypotf(q.x - E.x, q.y - E.y) > range) continue;
        if (E.sees && i != E.target) continue;                      // ist gerade mit jemand anderem beschäftigt
        E.target = i;
        E.lx = q.x + rr(-.6f, .6f); E.ly = q.y + rr(-.6f, .6f); E.lvx = E.lvy = 0;
        if (solid(E.lx, E.ly)) { E.lx = q.x; E.ly = q.y; }
        E.has_last = TRUE; E.since = 0;
        if (E.state == ST_PATROL || E.state == ST_SEARCH || (E.state == ST_BOMB && E.mission < 3)) E.state = ST_HUNT;
    }
}
/* ------------------------------------------------ Granaten und C4-Bombe */
static int site_at(float x, float y) { for (int i = 0; i < 2; i++) if (hypotf(x - SITES[i][0], y - SITES[i][1]) < .95f) return i; return -1; }
static int can_bomb(int i) {                                        // 1 = legen, 2 = entschärfen
    Ent q = ent(i);
    if (bomb.state == B_CARRY && bomb.who == i) return site_at(q.x, q.y) >= 0 ? 1 : 0;
    return bomb.state == B_PLANTED && bomb.who != i && !friends(i, bomb.who) && hypotf(q.x - bomb.x, q.y - bomb.y) < .9f ? 2 : 0;
}
static void award(int who, int n) {
    if (!ent(who).active) return;
    int *f = is_ki(who) ? &bots[who - KI].frags : &pl[who].frags, g = grp(who), *t = g ? &tscore[g] : f;
    *f = MAX(0, *f + n); if (g) *t = MAX(0, *t + n);                // im Team zählt die gemeinsame Summe
    if (*t >= win_at(who) && !over) { over = TRUE; winner = g ? WTEAM + g : who; over_t = 8; }
}
static void frag(int victim, int killer, int cause) {
    if (bomb.state == B_CARRY && bomb.who == victim) { bomb.state = B_LYING; bomb.who = NOONE; bomb.prog = 0; emit((Ev){.k = EV_BOMB, .a = victim, .b = 4}); }
    award(killer, victim == killer ? -1 : 1);
    Ent q = ent(victim); emit((Ev){.k = EV_DIE, .a = victim, .b = killer, .c = cause, .x = q.x, .y = q.y});
}
static void lose_target(int id) { EACH_BOT if (E.target == id) { E.has_last = FALSE; E.aware = 0; E.sees = FALSE; E.state = ST_PATROL; random_goal(E.x, E.y, 99); } }
static void hurt_player(int i, float dmg, int by, int cause) {
    if (!pl[i].active || !pl[i].alive || over || friends(i, by)) return;
    pl[i].hp -= dmg;
    if (pl[i].hp > 0) return;
    pl[i].hp = 0; pl[i].alive = FALSE; pl[i].dead_t = 2.5f;
    lose_target(i);
    frag(i, by, cause);
}
static void hurt_enemy(float dmg, int by, int cause) {              // trifft den Bot eb
    if (!E.alive || over || friends(EID, by)) return;
    E.hp -= dmg; E.since = 0;
    if (E.target == by) E.aware = fmaxf(E.aware, .8f);
    if (E.hp <= 0) { E.alive = FALSE; E.dead_t = 2.5f; lose_target(EID); frag(EID, by, cause); }
}
static void hurt(int id, float dmg, int by, int cause) {
    if (boosted(by)) dmg *= BOOST;
    if (boosted(id)) dmg /= BOOST;
    if (!is_ki(id)) { hurt_player(id, dmg, by, cause); return; }
    int o = eb; eb = id - KI; hurt_enemy(dmg, by, cause); eb = o;
}
static void throw_nade(int by, float x, float y, float z, float yaw, float sp, float vz) {
    for (int i = 0; i < NNADE; i++) if (!nades[i].on) {
        emit((Ev){.k = EV_NADE, .a = by, .b = i, .x = x, .y = y, .z = z, .X = cosf(yaw) * sp, .Y = sinf(yaw) * sp, .Z = vz}); return;
    }
}
static void explode(float x, float y, float z, float R, float dmg, int by, int cause) {
    emit((Ev){.k = EV_BOOM, .a = by, .c = cause, .x = x, .y = y, .z = z});
    EACH_ID(i) {
        Ent q = ent(i); if (!q.alive) continue;
        float d = hypotf(q.x - x, q.y - y), k = 1.15f - d / R;
        if (k > 0 && !clear_line(x, y, q.x, q.y)) k *= cause == C_C4 ? .45f : .1f;
        if (k > 0) hurt(i, dmg * fminf(1, k), by, cause);
    }
}
static void sim_nade(Nade *n, float dt) {                           // feste Schritte: fliegt auf allen Rechnern gleich
    n->fuse -= dt; n->acc += dt;
    while (n->acc >= 1 / 120.f) {
        const float h = 1 / 120.f; n->acc -= h; n->vz -= 6.5f * h;
        float x = n->x + n->vx * h, y = n->y + n->vy * h; gboolean hit = FALSE;
        gboolean o = OUTSIDE; float lo = 0, hi = CEIL;
        if (o ? blocked_at(x, n->y, n->z, .05f) : blocked(x, n->y, .05f)) { n->vx *= -.5f; hit = TRUE; } else n->x = x;
        if (o ? blocked_at(n->x, y, n->z, .05f) : blocked(n->x, y, .05f)) { n->vy *= -.5f; hit = TRUE; } else n->y = y;
        if (o) span_at(n->x, n->y, n->z, &lo, &hi);
        n->z += n->vz * h;
        if (n->z > hi - .05f && n->vz > 0) { n->z = hi - .05f; n->vz *= -.4f; }
        if (n->z < lo + .045f) { n->z = lo + .045f; if (n->vz < -.6f) hit = TRUE; n->vz = n->vz < -.5f ? n->vz * -.42f : 0; float f = n->vz ? .75f : .965f; n->vx *= f; n->vy *= f; }
        if (hit) play_at(S_BOUNCE, n->x, n->y, .7f);
    }
}
static void place_bomb(void) {
    int i = rnd() * 3; bomb = (Bomb){.state = B_LYING, .who = NOONE, .actor = NOONE, .x = bomb_at[i][0], .y = bomb_at[i][1]};
}
static gboolean uses(int i) { return is_ki(i) ? bots[i - KI].use : i < MAXP && pl[i].use; }
static void update_bomb(float dt) {
    if (bomb.state == B_NONE) { if ((bomb.t -= dt) <= 0) place_bomb(); return; }
    if (bomb.state == B_LYING) {
        int who = NOONE;
        EACH_ID(i) { Ent q = ent(i); if (q.alive && (who == NOONE || !is_ki(i)) && hypotf(q.x - bomb.x, q.y - bomb.y) < .45f) who = i; }
        if (is_ki(who)) bots[who - KI].site = rnd() < .5f;
        if (who != NOONE) { bomb.state = B_CARRY; bomb.who = who; bomb.prog = 0; emit((Ev){.k = EV_BOMB, .a = who, .b = 1}); }
        return;
    }
    if (bomb.state == B_CARRY) {
        int w = bomb.who; Ent q = ent(w); bomb.x = q.x; bomb.y = q.y;
        float v = hypotf(q.vx, q.vy);
        if (uses(w) && v < .8f && can_bomb(w) == 1) { bomb.actor = w; bomb.prog += dt / 3; } else { bomb.prog = 0; bomb.actor = NOONE; }
        if (bomb.prog >= 1) {
            bomb.state = B_PLANTED; bomb.t = BOMB_TIME; bomb.prog = 0; bomb.actor = NOONE; bomb.beep = 0;
            emit((Ev){.k = EV_BOMB, .a = w, .b = 2, .c = site_at(bomb.x, bomb.y)});
        }
        return;
    }
    bomb.t -= dt;
    int a = NOONE;
    EACH_ID(i) { Ent q = ent(i); if (q.alive && uses(i) && hypotf(q.vx, q.vy) < .8f && can_bomb(i) == 2 && (a == NOONE || i == bomb.actor)) a = i; }
    if (a != bomb.actor) bomb.prog = 0;
    bomb.actor = a;
    if (a != NOONE && (bomb.prog += dt / 5) >= 1) {
        bomb = (Bomb){.state = B_NONE, .who = NOONE, .actor = NOONE, .t = 20};
        emit((Ev){.k = EV_BOMB, .a = a, .b = 3}); award(a, 2); return;
    }
    if (bomb.t <= 0) {
        Bomb b = bomb; bomb = (Bomb){.state = B_NONE, .who = NOONE, .actor = NOONE, .t = 20};
        explode(b.x, b.y, .15f, 6, 260, b.who, C_C4); award(b.who, 2);
    }
}
/* Auftrag der KI: 1 = Bombe holen, 2 = legen, 3 = entschärfen, 4 = in Sicherheit bringen */
static int bomb_mission(void) {
    float d = hypotf(E.x - bomb.x, E.y - bomb.y);
    gboolean own = bomb.who == EID || friends(EID, bomb.who), first = TRUE;      // first: kein Bot des eigenen Teams ist näher dran
    for (int i = 0; i < nbots; i++) if (friends(EID, KI + i) && bots[i].alive && hypotf(bots[i].x - bomb.x, bots[i].y - bomb.y) < d) first = FALSE;
    if (bomb.state == B_LYING && !first) return 0;
    if (bomb.state == B_LYING) { E.gx = bomb.x; E.gy = bomb.y; return 1; }
    if (bomb.state == B_CARRY && bomb.who == EID) { E.gx = SITES[E.site][0]; E.gy = SITES[E.site][1]; return 2; }
    if (bomb.state != B_PLANTED) return 0;
    if (!own && !first && bomb.t > 8) return 0;
    if (!own && first && (bomb.actor == EID ? bomb.t > (1 - bomb.prog) * 5 : bomb.t > 5.5f + d / 2)) { E.gx = bomb.x; E.gy = bomb.y; return 3; }
    if (own && bomb.t > 8) return 0;
    float bd = -1;
    for (int i = 0; i < NSPAWN; i++) { float q = hypotf(spawns[i][0] - bomb.x, spawns[i][1] - bomb.y); if (q > bd) { bd = q; E.gx = spawns[i][0]; E.gy = spawns[i][1]; } }
    return 4;
}
static void enemy_shoot(void) {
    static const float sig[3] = {.105f, .062f, .034f}, dmg[3] = {5, 7, 9};
    Ent T_ = ent(E.target), *T = &T_;
    E.mag--; hear(EID, 14);
    float d = hypotf(T->x - E.x, T->y - E.y);
    float s = sig[diff] * (1 + 1.2f * expf(-E.engaged * 1.3f)) + hypotf(T->vx, T->vy) * .008f;
    float a = atan2f(T->y - E.y, T->x - E.x) + gauss() * s, ca = cosf(a), sa = sinf(a);
    float z0 = .52f, dz = (T->z + .42f - z0) / d + gauss() * s * .7f;
    float t = bullet(E.x, E.y, z0, ca, sa, dz);
    gboolean head = FALSE; int hit = ray_players(E.x, E.y, z0, ca, sa, dz, &t, EID, &head); break_items(EID, E.x, E.y, z0, ca, sa, dz, t);
    if (hit >= 0) t = fmaxf(.1f, t - .15f);
    V3 m = v3(E.x + cosf(E.yaw) * .4f - sinf(E.yaw) * .07f, E.y + sinf(E.yaw) * .4f + cosf(E.yaw) * .07f, z0);
    emit((Ev){EV_SHOT, EID, hit < 0 ? NOONE : hit, hit < 0 ? 0 : 1, m.x, m.y, m.z, E.x + ca * t * .995f, E.y + sa * t * .995f, z0 + dz * t});
    if (hit >= 0) hurt(hit, dmg[diff] * rr(.8f, 1.2f), EID, W_RIFLE);
}
/* Startpunkt mit dem größten Abstand zu allen Gegnern */
static int best_spawn(int self, float jitter) {
    int best = 0; float bd = -1;
    for (int i = 0; i < NSPAWN; i++) {
        float d = 60;
        EACH_ID(j) { Ent q = ent(j); if (j == self || !q.alive) continue; float e = hypotf(spawns[i][0] - q.x, spawns[i][1] - q.y); if (!friends(self, j) || e < .8f) d = fminf(d, e); }
        d += rr(0, jitter);
        if (d > bd) { bd = d; best = i; }
    }
    return best;
}
/* Ist der Startpunkt besetzt, daneben eine freie Stelle suchen */
static void free_spot(int self, float *x, float *y) {
    float X = *x, Y = *y;
    for (int k = 0; k < 40; k++) {
        gboolean ok = TRUE; EACH_ID(j) { Ent q = ent(j); if (j != self && q.alive && hypotf(q.x - X, q.y - Y) < .6f) ok = FALSE; }
        if (ok) { *x = X; *y = Y; return; }
        float a = rr(0, 2 * PI), d = rr(.6f, 1.6f); X = *x + cosf(a) * d; Y = *y + sinf(a) * d;
        if (X < 1 || Y < 1 || X > MW - 1 || Y > MH - 1 || blocked(X, Y, .25f) || !clear_wide(*x, *y, X, Y)) { X = *x; Y = *y; }
    }
}
static void spawn_enemy(void) {
    int fr = E.frags, best = best_spawn(EID, 5), o = foe, f = live[bot_slot(eb)].fig;
    if (f == NROB) for (int k = 0; k < 50; k++) {                   // Zufall: möglichst lauter verschiedene Figuren
        foe = (int)(rnd() * NROB) % NROB; gboolean ok = TRUE; for (int i = 0; i < nbots; i++) if (i != eb && foes[i] == foe) ok = FALSE;
        if (ok) break;
    } else foe = f;
    if (foe != o) send_names();
    E = (Enemy){.x = spawns[best][0], .y = spawns[best][1], .hp = 100, .mag = 16, .alive = TRUE, .strafe = 1, .target = NOONE, .frags = fr, .nades = 1 + diff, .nade_cd = 4};
    free_spot(EID, &E.x, &E.y); E.yaw = atan2f(MH / 2.f - E.y, MW / 2.f - E.x);
    random_goal(MW / 2.f, MH / 2.f, 7);
}
static void pick_target(void) {
    int best = -1; float bs = 1e9f;
    EACH_ID(i) {
        Ent q_ = ent(i), *q = &q_;
        if (i == EID || !q->alive || friends(i, EID)) continue;
        float d = hypotf(q->x - E.x, q->y - E.y);
        gboolean v = clear_line(E.x, E.y, q->x, q->y) && (d < 1.5f || fabsf(wrap(atan2f(q->y - E.y, q->x - E.x) - E.yaw)) < 1.6f);
        float s = d + (v ? 0 : 200) - (i == E.target ? (v ? 1.5f : 100) : 0);
        if (s < bs) { bs = s; best = i; }
    }
    if (best >= 0) E.target = best; else if (friends(E.target, EID) || E.target == EID) E.target = NOONE;
}
static void update_enemy(float dt) {
    static const float react[3] = {.75f, .42f, .22f}, speed[3] = {1.9f, 2.4f, 2.8f}, turn[3] = {3.5f, 5.5f, 8};
    if (!E.alive) { if ((E.dead_t -= dt) <= 0) spawn_enemy(); return; }
    pick_target(); Ent T_ = ent(E.target), *T = &T_;
    float px = T->x - E.x, py = T->y - E.y, dist = hypotf(px, py), ap = atan2f(py, px), off = fabsf(wrap(ap - E.yaw));
    E.fire_cd -= dt; E.flash -= dt; E.hurt -= dt * 4; E.revealed -= dt; E.timer -= dt; E.strafe_t -= dt;
    if (E.reload > 0 && (E.reload -= dt) <= 0) E.mag = 16;

    /* Wahrnehmung: Sichtlinie, Sichtfeld und Reaktionszeit */
    gboolean vis = T->active && T->alive && clear_line(E.x, E.y, T->x, T->y) && (dist < 1.5f || off < (E.aware >= 1 ? 1.6f : 1.05f));
    if (vis) E.aware = fminf(1.3f, E.aware + dt / react[diff] * (dist < 4 ? 1.4f : 1));
    else E.aware = fmaxf(0, E.aware - dt * .5f);
    gboolean was = E.sees;
    E.sees = vis && E.aware >= 1;
    if (E.sees) {
        if (!was && E.since > 3) emit((Ev){.k = EV_ALERT, .a = EID});
        E.lx = T->x; E.ly = T->y; E.lvx = T->vx; E.lvy = T->vy; E.has_last = TRUE; E.since = 0; E.engaged += dt;
    } else if (vis && E.aware > .25f && (E.state == ST_PATROL || E.state == ST_SEARCH || E.state == ST_HUNT || E.state == ST_BOMB)) {
        E.lx = T->x; E.ly = T->y; E.lvx = E.lvy = 0; E.has_last = TRUE; E.since = 0; E.state = ST_HUNT;   // flüchtig gesehen: nachsehen
    } else { E.since += dt; E.engaged = fmaxf(0, E.engaged - dt); }

    /* Entscheidung */
    int med = E.hp < 40 ? find_item(0) : -1;
    if (med >= 0) { E.state = ST_RETREAT; E.gx = items[med].x; E.gy = items[med].y; }
    else if (E.state == ST_RETREAT) E.state = E.has_last ? ST_HUNT : ST_PATROL;
    if (E.state != ST_RETREAT) {
        if (E.state == ST_COVER) { if (E.reload <= 0 && E.timer <= 0) E.state = E.has_last ? ST_HUNT : ST_PATROL; }
        else if (E.reload > 0 && E.sees && dist > 1.5f && find_cover()) { E.state = ST_COVER; E.timer = E.reload; }
        else if (E.sees) E.state = ST_COMBAT;
        else if (E.state == ST_COMBAT) E.state = ST_HUNT;
    }
    E.use = FALSE; E.nade_cd -= dt;
    if (!E.sees && E.state != ST_RETREAT && E.state != ST_COVER) {
        float gx = E.gx, gy = E.gy; E.mission = bomb_mission();
        if (E.mission >= 3 || (E.mission == 2 && nbots > 1) || (E.mission && (E.state == ST_PATROL || E.state == ST_BOMB))) E.state = ST_BOMB;
        else { E.gx = gx; E.gy = gy; if (E.state == ST_BOMB) { E.state = ST_PATROL; patrol_goal(); } }
    }
    /* Granate dorthin, wo der Spieler zuletzt war */
    if (E.nades > 0 && E.nade_cd <= 0 && E.has_last && E.state != ST_BOMB && (E.sees ? dist > 3.2f && rnd() < dt * .35f : E.since > .7f && E.since < 3)) {
        float d = hypotf(E.lx - E.x, E.ly - E.y);
        if (d > 2.6f && d < 7.5f && clear_line(E.x, E.y, E.lx, E.ly)) {
            E.nades--; E.nade_cd = 6; throw_nade(EID, E.x, E.y, .6f, atan2f(E.ly - E.y, E.lx - E.x) + gauss() * .06f, clampf(d * 1.05f, 2.5f, 6.5f), 1.7f);
        }
    }
    if (E.mag <= 0 && E.reload <= 0) E.reload = 1.5f;
    if (!E.sees && E.mag < 7 && E.reload <= 0) E.reload = 1.5f;

    /* Bewegung */
    float dx = 0, dy = 0, sp = speed[diff], face = E.yaw;
    gboolean moving = TRUE;
    switch (E.state) {
    case ST_PATROL:
        sp *= .9f;
        if ((E.look -= dt) <= 0) { E.look = .1f; look_around(); }
        if (solid(E.gx, E.gy)) patrol_goal();                      // frisch eingestiegen: noch kein Ziel
        if (navigate(E.gx, E.gy, &dx, &dy) < .3f || now_t - seen_at[(int)E.gy][(int)E.gx] < 1) patrol_goal();
        break;
    case ST_COMBAT: {
        if (nbots > 1 && bomb.state == B_CARRY && bomb.who == EID && dist > 1.5f) {      // Bombenträger im Getümmel: schießend weiter zum Bombenplatz
            if (navigate(SITES[E.site][0], SITES[E.site][1], &dx, &dy) < .4f) { moving = FALSE; E.use = TRUE; }
            break;
        }
        float fx = px / dist, fy = py / dist;
        if (E.strafe_t <= 0) { E.strafe = rnd() < .5f ? -1 : 1; E.strafe_t = rr(.4f, 1.3f); }
        float f = dist > 5.5f ? .9f : dist < 2.4f ? -.8f : .1f;
        dx = fx * f - fy * E.strafe; dy = fy * f + fx * E.strafe;
        float l = hypotf(dx, dy); dx /= l; dy /= l; sp *= .85f;
        break; }
    case ST_HUNT: {
        float gx = E.lx + E.lvx * .6f, gy = E.ly + E.lvy * .6f;      // Laufrichtung des Spielers vorausahnen
        if (blocked(gx, gy, .2f)) { gx = E.lx; gy = E.ly; }
        if (!E.has_last) { E.state = ST_PATROL; break; }
        if (navigate(gx, gy, &dx, &dy) < .35f || E.since > 12) { E.state = ST_SEARCH; E.search = 4; random_goal(E.lx, E.ly, 5); }
        break; }
    case ST_SEARCH:
        sp *= .75f;
        if (navigate(E.gx, E.gy, &dx, &dy) < .3f) {
            if (--E.search <= 0) { E.state = ST_PATROL; E.has_last = FALSE; patrol_goal(); }
            else random_goal(E.lx, E.ly, 6);
        }
        break;
    case ST_COVER: if (navigate(E.gx, E.gy, &dx, &dy) < .15f) moving = FALSE; break;
    case ST_BOMB:
        if (navigate(E.gx, E.gy, &dx, &dy) < .4f && E.mission > 1) { moving = FALSE; E.use = E.mission < 4; }
        break;
    case ST_RETREAT: sp *= 1.1f; navigate(E.gx, E.gy, &dx, &dy); break;
    }
    for (int i = 0; i < NNADE && diff; i++) if (nades[i].on) {     // vor Granaten weglaufen
        float ax = E.x - nades[i].x, ay = E.y - nades[i].y, d = hypotf(ax, ay);
        if (d < 2.2f && d > .01f && clear_line(E.x, E.y, nades[i].x, nades[i].y)) { dx = ax / d; dy = ay / d; moving = TRUE; E.use = FALSE; }
    }
    if (!moving) dx = dy = 0;
    float k = fminf(1, dt * 9);
    E.vx += (dx * sp - E.vx) * k; E.vy += (dy * sp - E.vy) * k;
    float mx = E.vx * dt, my = E.vy * dt;
    float nd = hypotf(E.x + mx - T->x, E.y + my - T->y);
    if (T->alive && nd < .5f && nd < dist) mx = my = 0;
    EACH_ID(i) if (i != E.target && i != EID) {                     // anderen ausweichen statt stehen zu bleiben, sonst blockieren sich Bots im Gang
        Ent q = ent(i); float ax = E.x - q.x, ay = E.y - q.y, d = hypotf(ax, ay); if (!q.alive || d > .5f) continue;
        if (d < .01f) { ax = eb & 1 ? 1 : -1; ay = .5f; d = 1; }
        float g = fminf(1, dt * 6) * (.5f - fminf(.5f, d)) + (d == 1 ? dt : 0); mx += (ax - ay * .5f) / d * g; my += (ay + ax * .5f) / d * g;
    }
    if (move(&E.x, &E.y, mx, my, .2f) && E.state == ST_COMBAT && E.strafe_t < .9f) { E.strafe = -E.strafe; E.strafe_t = 1; }
    float v = hypotf(E.vx, E.vy), ow = E.walk;
    E.walk += v * dt * 5.5f;
    if ((int)(ow / PI) != (int)(E.walk / PI)) play_at(S_STEP, E.x, E.y, .8f);

    /* Blickrichtung */
    if (vis || E.sees) face = ap;
    else if (E.since < 1.2f && E.has_last) face = atan2f(E.ly - E.y, E.lx - E.x);
    else if (v > .2f) face = atan2f(E.vy, E.vx) + (E.state == ST_SEARCH || E.state == ST_PATROL ? sinf(now_t * 1.7f) * .6f : 0);
    float da = wrap(face - E.yaw), mt = turn[diff] * dt;
    E.yaw = wrap(E.yaw + clampf(da, -mt, mt));

    /* Feuerstöße */
    if (E.sees && E.reload <= 0 && E.mag > 0 && E.fire_cd <= 0 && fabsf(wrap(ap - E.yaw)) < .15f) {
        if (E.burst <= 0) E.burst = 3 + (int)(rnd() * 3);
        enemy_shoot();
        E.fire_cd = --E.burst > 0 ? .14f : rr(.45f, .9f) * (diff == 2 ? .6f : diff == 0 ? 1.5f : 1);
    }
}

/* ------------------------------------------------------------- Spieler */
static void spawn_player(int i) {
    int b = best_spawn(i, 4); float x = spawns[b][0], y = spawns[b][1]; free_spot(i, &x, &y);
    emit((Ev){.k = EV_SPAWN, .a = i, .b = pl[i].epoch + 1, .x = x, .y = y, .X = atan2f(MH / 2.f - y, MW / 2.f - x)});
}
static void send_names(void);
static void feed_add(const char *fmt, ...);
/* Nur Server: so viele Bots, wie die laufende Runde KI-Plätze hat */
static void sync_bots(gboolean spawn) {
    int n = slot_count(live, SL_KI), o = nbots, k = eb;
    while (nbots > n) {
        eb = nbots - 1;
        if (bomb.who == EID) { if (bomb.state == B_CARRY) { bomb.state = B_LYING; bomb.prog = 0; } bomb.who = NOONE; }
        E = (Enemy){0}; team[MAXP + eb] = 0; nbots--;
    }
    while (nbots < n) { eb = nbots++; E = (Enemy){0}; foe = NROB - 1 - eb; team[MAXP + eb] = live[bot_slot(eb)].team; if (spawn) spawn_enemy(); }
    eb = k < nbots ? k : 0; if (o != nbots) send_names();
}
static int round_size(void) { return size_for(MAXP - slot_count(slot, SL_OFF)); }      // so groß wird die nächste Runde
static void clear_marks(void);
static void new_game(void) {
    if (!client) {
        take_slots(); teams = slot_teams(live); tscore[1] = tscore[2] = 0; sync_bots(FALSE);
        if (started) pl[0].active = TRUE;
        hosting = started && slot_count(live, SL_LAN) > 1;
        for (int i = 0; i < MAXP; i++) team[i] = live[i].kind == SL_LAN ? live[i].team : 0;
        for (int i = 0; i < nbots; i++) { const Slot *q = &live[bot_slot(i)]; team[MAXP + i] = q->team; if (q->fig < NROB) foes[i] = q->fig; }
    }
    if (!client) { int m = cfg_map < NMAP ? cfg_map : started ? (cur_map + 1 + (int)(rnd() * (NMAP - 1))) % NMAP : cur_map; map_size = round_size(); set_map(m); send_names(); }
    EACH_BOT { E.frags = 0; E.alive = FALSE; }
    over = FALSE; pn = trn = 0; shake = 0; trigger = FALSE; clear_marks();
    for (int i = 0; i < NI; i++) items[i].t = 0;
    memset(berry_t, 0, sizeof berry_t); memset(boost_t, 0, sizeof boost_t);
    memset(nades, 0, sizeof nades); blast_t = 0; zoom = click = FALSE; place_bomb();
    if (started) pl[0].active = TRUE;
    for (int i = 0; i < MAXP; i++) { pl[i].frags = 0; pl[i].alive = FALSE; }
    for (int i = 0; i < MAXP; i++) if (pl[i].active) spawn_player(i);
    EACH_BOT spawn_enemy();
    if (started && !client) feed_add("Karte: %s – %s", MAPS[cur_map].name, MAPS[cur_map].text);
}
static const char *who_name(int i) {
    static char b[MAXBOT][32];
    if (i == NOONE) return "Die Bombe";                             // ihr Leger hat das Spiel verlassen
    if (!is_ki(i)) return i >= 0 && i < MAXP && pname[i][0] ? pname[i] : "?";
    if (nbots < 2) return "KI";
    int n = 1; for (int k = 0; k < i - KI; k++) n += foes[k] == foes[i - KI];      // gleiche Figur mehrfach: durchzählen
    g_snprintf(b[i - KI], sizeof b[0], n > 1 ? "KI %s %d" : "KI %s", ROB[foes[i - KI]].name, n); return b[i - KI];
}
static void feed_add(const char *fmt, ...) {
    memmove(feed[1], feed[0], sizeof feed - sizeof feed[0]);
    va_list ap; va_start(ap, fmt); g_vsnprintf(feed[0], sizeof feed[0], fmt, ap); va_end(ap);
    feed_t = 6;
}
static int bullet_mark(V3 o, V3 *h, int w);
static void shatter(const Item *q);
static void update_bits(float dt);
/* Sicht- und hörbare Folgen eines Ereignisses – läuft auf Server und allen Clients gleich */
static void apply_event(const Ev *e) {
    int a = e->a, b = e->b;
    static const char *CN[] = {"Sturmgewehr", "Pistole", "MP", "Schrotflinte", "Scharfschütze", "Granate", "Bombe"};
    switch (e->k) {
    case EV_SHOT: {
        int hit = e->c & 3, w = e->c >> 4; gboolean more = e->c >> 2 & 1;     // more = weitere Schrotkugel
        V3 f = v3(e->x, e->y, e->z), h = v3(e->X, e->Y, e->Z);
        if (is_ki(a)) { Enemy *q = &bots[a - KI]; q->flash = .06f; q->revealed = 2; play_at(S_ESHOT, q->x, q->y, .9f); }
        else if (a == me) { float c = cosf(P.yaw), s = sinf(P.yaw); f = v3(P.x + c * .35f - s * .09f, P.y + s * .35f + c * .09f, P.z + EYE - .07f + .35f * tanf(P.pitch)); }
        else { pl[a].flash = .06f; pl[a].revealed = 2; if (!more) play_at(WP[w].snd, pl[a].x, pl[a].y, .9f); }
        int auf = 1; if (!hit) { Ent q = ent(a); V3 o = is_ki(a) ? v3(q.x, q.y, .52f) : v3(q.x, q.y, q.z + EYE); auf = bullet_mark(o, &h, w < NW ? w : 0); }
        tracer(f, h, is_ki(a));
        if (!auf) break;                                            // in den Himmel geschossen
        if (auf == 2) { spark(h, 14, .7f, .75f, .88f, 1, .016f, .5f); break; }      // Wasser spritzt
        if (!hit) { if (is_ki(a)) spark(h, 7, 1, 1, .45f, .25f, .012f, .35f); else spark(h, 9, 1.1f, 1, .8f, .4f, .012f, .4f); break; }
        if (b != me) spark(h, 12, 1.4f, .4f, .8f, 1, .014f, .45f);
        if (is_ki(b)) bots[b - KI].hurt = 1; else if (b < MAXP) pl[b].hurt = 1;
        if (b == me) {
            Ent q = ent(a); P.hurt_dir = atan2f(q.y - P.y, q.x - P.x); shake = .5f; play(S_HURT, .8f, .8f);
        }
        if (a == me) { P.hitmark = .18f; P.headmark = hit == 2; if (!more || hit == 2) play(S_HIT, .7f, .7f); }
        break; }
    case EV_BREAK: if (client) items[b].t = 1; shatter(&items[b]); play_at(S_BREAK, items[b].x, items[b].y, 1); break;
    case EV_BERRY: berry_t[b] = BERRY_BACK; boost_t[bix(a)] = BOOST_TIME; if (a == me) play(S_PICK, .8f, .8f); else { Ent q = ent(a); play_at(S_PICK, q.x, q.y, .7f); } break;
    case EV_DIE:
        boost_t[bix(a)] = 0;
        if (is_ki(a)) bots[a - KI].alive = FALSE; else { pl[a].alive = FALSE; pl[a].dead_t = 2.5f; }
        if (a == me) { trigger = zoom = click = FALSE; play(S_BOOM, .6f, .6f); }
        else {
            for (int i = 0; i < 6; i++) spark(v3(e->x, e->y, .15f + i * .12f), 26, 2, i & 1 ? 1 : .5f, i & 1 ? .5f : .55f, i & 1 ? .15f : .6f, .026f, 1.1f);
            play_at(S_BOOM, e->x, e->y, 1.2f); shake = .4f;
        }
        if (a == b) feed_add("%s hat sich selbst gesprengt", who_name(a)); else feed_add("%s  »  %s   [%s]", who_name(b), who_name(a), CN[MIN(e->c, C_C4)]);
        break;
    case EV_PICK:
        if (a == me) { 
            int k = items[b].kind; play(S_PICK, .7f, .7f);
            if (k == 1) for (int w = 0; w < NW; w++) if (P.own >> w & 1) P.res[w] = MIN(WP[w].max, P.res[w] + WP[w].mag * 2);
            if (k == 2) P.nades = MIN(3, P.nades + 2);
            if (k >= 10) {
                int w = k - 10; gboolean neu = !(P.own >> w & 1); P.own |= 1 << w; P.res[w] = MIN(WP[w].max, P.res[w] + WP[w].start);
                if (neu) { P.mags[w] = WP[w].mag; select_weapon(w); }
                feed_add("%s gefunden  (Taste %d)", WP[w].name, w + 1);
            }
        }
        else play_at(S_PICK, items[b].x, items[b].y, .7f);
        break;
    case EV_SPAWN:
        boost_t[a] = 0;
        pl[a] = (Player){.x = e->x, .y = e->y, .yaw = e->X, .tx = e->x, .ty = e->y, .hp = 100, .mags = {WP[0].mag, WP[1].mag}, .res = {WP[0].start}, .own = 3, .lastw = 1, .nades = 1, .alive = TRUE, .active = TRUE, .frags = pl[a].frags, .epoch = b};
        break;
    case EV_NADE:
        nades[b] = (Nade){TRUE, a, e->x, e->y, e->z, e->X, e->Y, e->Z, 2.2f, 0};
        if (a == me) P.nades--;
        play_at(S_CLICK, e->x, e->y, 1); break;
    case EV_BOOM: {
        gboolean big = e->c == C_C4; float d = hypotf(P.x - e->x, P.y - e->y), R = big ? 6 : 2.4f;
        if (!big) for (int i = 0; i < NNADE; i++) if (nades[i].on && nades[i].fuse < .15f && hypotf(nades[i].x - e->x, nades[i].y - e->y) < .8f) nades[i].on = FALSE;
        V3 c = v3(e->x, e->y, fmaxf(.12f, e->z));
        spark(c, big ? 90 : 26, big ? 2 : .8f, .16f, .15f, .15f, big ? .34f : .18f, big ? 2.6f : 1.5f);
        spark(c, big ? 260 : 90, big ? 5 : 3, 1, .8f, .3f, .018f, big ? 1.4f : .8f);
        spark(c, big ? 90 : 26, big ? 2.6f : 1.1f, 1, .5f, .12f, big ? .28f : .15f, big ? .9f : .45f);
        blast_x = e->x; blast_y = e->y; blast_t = 1; blast_p = big ? 12 : 5;
        shake = fmaxf(shake, clampf((big ? 3 : 1.4f) - d * .22f, 0, 2)); play_at(big ? S_BIGBOOM : S_BOOM, e->x, e->y, big ? 3.5f : 1.8f);
        if (P.alive && !friends(a, me) && d < R * 1.1f && clear_line(e->x, e->y, P.x, P.y)) { P.hurt = 1; P.hurt_dir = atan2f(e->y - P.y, e->x - P.x); }
        break; }
    case EV_BOMB:
        if (b == 1) { feed_add(a == me ? "Du hast die Bombe – bring sie zu A oder B" : "%s hat die Bombe", who_name(a)); if (a == me) play(S_PICK, .7f, .7f); }
        else if (b == 2) { feed_add("%s hat die Bombe bei %c gelegt!", who_name(a), 'A' + (e->c & 1)); play(S_ALERT, 1, 1); bomb.beep = 0; }
        else if (b == 3) { feed_add("%s hat die Bombe entschärft  (+2)", who_name(a)); play(S_PICK, 1, 1); }
        else feed_add("Die Bombe wurde fallen gelassen");
        break;
    case EV_ALERT: if (!friends(a, me)) { Ent q = ent(a); play_at(S_ALERT, q.x, q.y, .8f); } break;
    case EV_JOIN: feed_add("%s ist beigetreten", who_name(a)); play(S_PICK, .5f, .5f); break;
    case EV_LEAVE: feed_add("%s ist gegangen", who_name(a)); break;
    }
}
static void emit(Ev e) { apply_event(&e); net_broadcast_event(&e); }

static void start_reload(void) {
    const Weapon *w = &WP[P.weapon];
    if (P.alive && P.reload <= 0 && P.mags[P.weapon] < w->mag && (P.res[P.weapon] > 0 || !w->max)) { P.reload = w->reload; zoom = FALSE; play(S_RELOAD, .6f, .7f); }
}
static void select_weapon(int w) {
    if (!P.alive || w == P.weapon || w < 0 || w >= NW || !(P.own >> w & 1)) return;
    P.lastw = P.weapon; P.weapon = w; P.reload = 0; P.swap = .3f; zoom = click = FALSE; P.fire_cd = fmaxf(P.fire_cd, .3f); play(S_CLICK, .6f, .6f);
}
static void cycle_weapon(int d) { int w = P.weapon; do w = (w + d + NW) % NW; while (!(P.own >> w & 1)); select_weapon(w); }
static void server_throw(int i, float yaw, float pitch) {
    if (!pl[i].alive || pl[i].nades <= 0 || over) return;
    if (i != me) pl[i].nades--;                                     // beim eigenen Spieler zählt apply_event
    throw_nade(i, pl[i].x + cosf(yaw) * .12f, pl[i].y + sinf(yaw) * .12f, pl[i].z + .58f, yaw, 5.6f * cosf(pitch), 5.6f * sinf(pitch) + 1.2f);
}
static void throw_request(void) {
    if (!P.alive || P.nades <= 0 || P.fire_cd > .4f || P.reload > 0 || over) return;
    P.fire_cd = .6f; P.swap = .3f; zoom = FALSE;
    if (client) net_send_throw(); else server_throw(me, P.yaw, P.pitch);
}
/* Nur Server: Schuss von Spieler i auswerten */
static void fire(int i, float x, float y, float z, float a0, float dz0, int w) {
    if (!pl[i].alive || over) return;
    const Weapon *q = &WP[w];
    hear(i, w == W_PISTOL ? 9 : 14);
    for (int n = 0; n < q->pellets && !over; n++) {
        float a = a0 + gauss() * q->pspread, dz = dz0 + gauss() * q->pspread, ca = cosf(a), sa = sinf(a), z0 = z + EYE;
        float t = bullet(x, y, z0, ca, sa, dz);
        gboolean head = FALSE; int v = ray_players(x, y, z0, ca, sa, dz, &t, i, &head); break_items(i, x, y, z0, ca, sa, dz, t);
        float dmg = head ? q->head : q->dmg;
        if (q->pellets > 1) dmg *= clampf(1.25f - t * .11f, .35f, 1);      // Schrot verliert auf Entfernung
        if (v >= 0) t = fmaxf(.05f, t - .1f);
        float gx = cosf(a0) * .4f - sinf(a0) * .07f, gy = sinf(a0) * .4f + cosf(a0) * .07f;
        emit((Ev){EV_SHOT, i, v < 0 ? NOONE : v, (v < 0 ? 0 : head ? 2 : 1) | (n > 0) << 2 | w << 4, x + gx, y + gy, z + .52f, x + ca * t * .995f, y + sa * t * .995f, z0 + dz * t});
        if (v < 0) continue;
        if (is_ki(v) && rnd() < .4f / q->pellets) { Enemy *b = &bots[v - KI]; b->strafe = -b->strafe; b->strafe_t = rr(.4f, .9f); }   // ausweichen
        hurt(v, dmg, i, w);
    }
}
static void player_shoot(void) {
    const Weapon *w = &WP[P.weapon]; int *mag = &P.mags[P.weapon];
    click = FALSE;
    if (*mag <= 0) { play(S_CLICK, .8f, .8f); P.fire_cd = .25f; start_reload(); return; }
    --*mag; P.fire_cd = w->delay; P.flash = .05f;
    float s = (P.weapon == W_SNIPER && zoom ? .0006f : w->spread) + hypotf(P.vx, P.vy) * .004f + P.recoil * .012f;
    float a = P.yaw + gauss() * s, dz = tanf(P.pitch) + gauss() * s;
    P.recoil = fminf(1, P.recoil + (w->automatic ? .3f : .8f)); P.pitch = fminf(.75f, P.pitch + w->kick); P.yaw += rr(-.5f, .5f) * w->kick;
    play(w->snd, .7f, .75f);
    if (client) net_send_shot(a, dz); else fire(me, P.x, P.y, P.z, a, dz, P.weapon);
}
/* Wind draußen: Böen ziehen in Windrichtung über die Karte. Liefert die Auslenkung an einem Ort (etwa -0,3 bis 1,2 mal Stärke).
 * Dieselbe Formel steht in shaders.glsl (scene_vs). */
static const float WIND[4][3] = {{1, 0, 0}, {.94f, .34f, .7f}, {.8f, -.6f, 1}, {-.6f, .8f, 1.15f}};      // je Karte: Richtung, Stärke
static float wind_t(void) { return fmodf(now_t, 3600); }
static void wind_at(float x, float y, float *wx, float *wy) {
    const float *w = WIND[cur_map]; float t = wind_t(), ph = x * 1.7f + y * 2.3f, a = .45f + .4f * sinf(t * 1.1f - (x * w[0] + y * w[1]) * .35f) + .35f * sinf(t * 2.1f + ph), b = .3f * sinf(t * 1.5f + ph * 1.7f);
    *wx = (w[0] * a - w[1] * b) * w[2]; *wy = (w[1] * a + w[0] * b) * w[2];
}
static void update_fx(float dt) {
    now_t += dt; feed_t -= dt;
    EACH_ID(i) if (boosted(i)) {
        boost_t[bix(i)] -= dt; Ent q = ent(i);                      // rotes Funkeln zeigt den anderen, wer gestärkt ist
        if (i != me && q.alive && rnd() < dt * 16) spark(v3(q.x + rr(-.2f, .2f), q.y + rr(-.2f, .2f), q.z + rr(.2f, .75f)), 1, .3f, 1, .25f, .3f, .018f, .5f);
    }
    for (int i = 0; i < pn; i++) {
        Part *q = &parts[i];
        q->life -= dt; q->vz -= 4 * dt;
        if (OUTSIDE && q->x > 0 && q->y > 0 && q->x < MW && q->y < MH && !roofed[(int)q->y][(int)q->x]) {      // Rauch treibt stark ab, Funken wenig
            float wx, wy, k = q->size > .08f ? 2.2f * dt : .5f * dt; wind_at(q->x, q->y, &wx, &wy); q->vx += (wx * 1.6f - q->vx) * k; q->vy += (wy * 1.6f - q->vy) * k;
        }
        q->x += q->vx * dt; q->y += q->vy * dt; q->z += q->vz * dt;
        if (q->z < .01f) { q->z = .01f; q->vz *= -.4f; q->vx *= .6f; q->vy *= .6f; }
        if (q->life <= 0 || (OUTSIDE ? blocked_at(q->x, q->y, q->z, 0) : solid(q->x, q->y))) { *q = parts[--pn]; i--; }
    }
    for (int i = 0; i < trn; i++) if ((tracers[i].t -= dt) <= 0) tracers[i--] = tracers[--trn];
    update_bits(dt); shake = fmaxf(0, shake - dt * 2.5f); blast_t = fmaxf(0, blast_t - dt * 2.2f);
    for (int i = 0; i < NNADE; i++) if (nades[i].on) { sim_nade(&nades[i], dt); if (nades[i].fuse < -1) nades[i].on = FALSE; }
    if (bomb.state == B_PLANTED && (bomb.beep -= dt) <= 0) { bomb.beep = .1f + .9f * clampf(bomb.t / BOMB_TIME, 0, 1); play_at(S_BEEP, bomb.x, bomb.y, 1.3f); }
    for (int i = 0; i < MAXP; i++) {
        Player *q = &pl[i];
        if (!q->active) continue;
        q->hurt = fmaxf(0, q->hurt - dt * (i == me ? 1.6f : 4)); q->hitmark -= dt; q->flash -= dt; q->revealed -= dt;
        q->recoil = fmaxf(0, q->recoil - dt * 3.2f); q->fire_cd -= dt; q->budget = fminf(1.5f, q->budget + dt); q->swap = fmaxf(0, q->swap - dt);
        if (!q->alive) q->dead_t -= dt;
        if (i == me || !q->alive) continue;
        /* andere Spieler: weich zur zuletzt gemeldeten Position ziehen */
        q->tx += q->vx * dt; q->ty += q->vy * dt;
        float k = fminf(1, dt * 18), ex = q->tx - q->x, ey = q->ty - q->y;
        if (hypotf(ex, ey) > 1.5f) k = 1;
        q->x += ex * k; q->y += ey * k;
        float ow = q->walk; if (q->z < .01f) q->walk += hypotf(q->vx, q->vy) * dt * 5.5f;
        if ((int)(ow / PI) != (int)(q->walk / PI)) { play_at(S_STEP, q->x, q->y, .8f); if (hypotf(q->vx, q->vy) > 3) hear(i, 5); }
    }
}
static void jump(void) { if (P.alive && P.z == 0) P.vz = boosted(me) ? 2.475f : 1.75f; }      // mit Erdbeere doppelt so hoch: .47 statt .24, das Netz erlaubt bis .5
static void update_local(float dt) {
    if (!P.active || !P.alive) return;
    float f = keys[K_W] - keys[K_S], s = keys[K_D] - keys[K_A], l = hypotf(f, s);
    float sp = keys[K_SHIFT] && f > 0 && !zoom ? 3.7f : zoom ? 1.3f : 2.6f, c = cosf(P.yaw), n = sinf(P.yaw), wx = 0, wy = 0;
    P.use = keys[K_USE];
    if (P.use && can_bomb(me)) l = 0;                               // beim Legen und Entschärfen stehen bleiben
    if (l > 0) { wx = (c * f - n * s) / l * sp; wy = (n * f + c * s) / l * sp; }
    float k = fminf(1, dt * 12);
    P.vx += (wx - P.vx) * k; P.vy += (wy - P.vy) * k;
    P.yaw = wrap(P.yaw + (keys[K_RIGHT] - keys[K_LEFT]) * 2.4f * dt);
    P.pitch = clampf(P.pitch + (keys[K_UP] - keys[K_DOWN]) * 1.4f * dt, -.75f, .75f);
    float mx = P.vx * dt, my = P.vy * dt;
    EACH_ID(i) {                                                    // nicht durch andere hindurchlaufen
        Ent q = ent(i); if (i == me || !q.alive) continue;
        float ox = q.x, oy = q.y;
        float d0 = hypotf(P.x - ox, P.y - oy), d1 = hypotf(P.x + mx - ox, P.y + my - oy);
        if (d1 < .5f && d1 < d0) mx = my = 0;
    }
    move(&P.x, &P.y, mx, my, .24f);
    P.vz -= 6.5f * dt; P.z += P.vz * dt;
    if (P.z > .24f && roofed[(int)P.y][(int)P.x]) { P.z = fmaxf(.24f, P.z - 4 * dt); P.vz = fminf(P.vz, 0); }      // unter dem Dach stößt der Kopf an
    if (P.z <= 0) { P.z = 0; P.vz = 0; }
    float v = hypotf(P.vx, P.vy), ow = P.walk;
    if (P.z == 0) P.walk += v * dt * 4;
    if ((int)(ow / PI) != (int)(P.walk / PI)) { play(S_STEP, .5f, .5f); if (v > 3) hear(me, 5); }
    if (P.reload > 0 && (P.reload -= dt) <= 0) {
        const Weapon *w = &WP[P.weapon]; int n2 = w->mag - P.mags[P.weapon];
        if (w->max) { n2 = MIN(n2, P.res[P.weapon]); P.res[P.weapon] -= n2; }
        P.mags[P.weapon] += n2;
    }
    P.need = P.nades < 3 ? 2 : 0;
    for (int i = 0; i < NW; i++) if (P.own >> i & 1 && P.res[i] < WP[i].max) P.need |= 1 | 4 << i;
    gboolean aut = WP[P.weapon].automatic;
    if (click && !aut && P.fire_cd > .25f) click = FALSE;            // zu frühe Klicks verwerfen
    if ((click || (trigger && aut)) && P.fire_cd <= 0 && P.reload <= 0 && !(P.use && can_bomb(me))) player_shoot();
}
/* Nur Server: Gegenstände, Wiedereinstieg, KI, Rundenende */
static void update_world(float dt) {
    for (int i = 0; i < NI; i++) {
        Item *it = &items[i];
        if (it->t > 0) { it->t -= dt; continue; }
        for (int j = 0; j < MAXP && it->t <= 0; j++) {
            Player *q = &pl[j];
            if (!q->active || !q->alive || hypotf(q->x - it->x, q->y - it->y) >= .45f || q->alive == FALSE) continue;
            int k = it->kind, w = k - 10;
            if (k == 0 ? q->hp >= 100 : k == 1 ? !(q->need & 1) : k == 2 ? !(q->need & 2) : (q->own >> w & 1) && !(q->need & 4 << w)) continue;
            if (!k) q->hp = fminf(100, q->hp + 50);
            if (j != me) { if (k == 2) q->nades = MIN(3, q->nades + 2); if (k >= 10) q->own |= 1 << w; }
            it->t = k >= 10 ? 25 : 15; emit((Ev){.k = EV_PICK, .a = j, .b = i});
        }
        EACH_BOT if (it->t <= 0 && E.alive && !it->kind && E.hp < 70 && hypotf(E.x - it->x, E.y - it->y) < .45f) {
            E.hp = fminf(100, E.hp + 50); it->t = 15; emit((Ev){.k = EV_PICK, .a = EID, .b = i});
        }
    }
    for (int i = 0; i < nberry; i++) {
        if (berry_t[i] > 0) { berry_t[i] -= dt; continue; }
        EACH_ID(j) if (berry_t[i] <= 0) { Ent q = ent(j); if (q.alive && q.z < .2f && hypotf(q.x - berry[i].x, q.y - berry[i].y) < .3f) emit((Ev){.k = EV_BERRY, .a = j, .b = i}); }
    }
    for (int i = 0; i < MAXP; i++) if (pl[i].active && !pl[i].alive && pl[i].dead_t <= 0) spawn_player(i);
    for (int i = 0; i < NNADE; i++) if (nades[i].on && nades[i].fuse <= 0) {
        Nade n = nades[i]; explode(n.x, n.y, n.z, 2.4f, 115, n.by, C_NADE); nades[i].on = FALSE;
    }
    sync_bots(TRUE);
    EACH_BOT if (!over) update_enemy(dt);
    update_bomb(dt);
}
static void update(float dt) {
    update_fx(dt);
    if (over) {
        over_t -= dt;
        if (!client && lan() && over_t <= 0) new_game();     // im LAN geht es automatisch weiter
        return;
    }
    update_local(dt);
    if (!client) { update_world(dt); return; }
    EACH_BOT {
        E.flash -= dt; E.hurt -= dt * 4; E.revealed -= dt; if (!E.alive) continue;
        float k = fminf(1, dt * 18), ow = E.walk; E.gx += E.vx * dt; E.gy += E.vy * dt;     // Client: gx/gy = gemeldete Position
        if (hypotf(E.gx - E.x, E.gy - E.y) > 1.5f) k = 1;
        E.x += (E.gx - E.x) * k; E.y += (E.gy - E.y) * k; E.walk += hypotf(E.vx, E.vy) * dt * 5.5f;
        if ((int)(ow / PI) != (int)(E.walk / PI)) play_at(S_STEP, E.x, E.y, .8f);
    }
}

/* ---------------------------------------------------------------- LAN
 * Jede Instanz lauscht ab Programmstart als Server (TCP) und beantwortet Suchanfragen (UDP).
 * Der Server entscheidet über Treffer, Leben, Gegenstände, KI und Punkte; Clients bewegen sich selbst.
 * Rahmen: u16 Länge (Typ + Nutzdaten), u8 Typ, Nutzdaten fester Größe. Alles Empfangene wird geprüft. */
#define PORT_BASE 45454
#define PORT_MIN 1024                                               // darunter nur mit Root-Rechten
#define PORT_MAX 65535
#define PROTO 11
#define MAGIC 0x4E484F4Au
enum { C_HELLO = 1, C_STATE, C_SHOT, C_THROW, S_WELCOME = 16, S_REJECT, S_NAMES, S_SNAP, S_EVENT };
typedef struct { guint32 magic; guint16 ver; char name[NAMELEN]; guint8 rob; } PACKED MHello;
typedef struct { guint8 epoch, weapon, need, flags; float x, y, z, vx, vy, yaw, pitch; } PACKED MState;
typedef struct { guint8 epoch, weapon; float yaw, dz; } PACKED MShot;
typedef struct { guint8 id; } PACKED MId;
typedef struct { char n[MAXP][NAMELEN]; guint8 rob[MAXP], bot[MAXBOT], team[MAXP + MAXBOT], teams, map, size, nberry; guint16 berry[MAXBERRY][2]; } PACKED MNames;      // berry: Orte der Erdbeeren in Tausendsteln, damit alle dieselben haben
typedef struct { guint8 active, alive, frags, reload; float x, y, z, vx, vy, yaw, pitch, hp; } PACKED SPl;
typedef struct { guint8 alive, frags, state, reload; float x, y, vx, vy, yaw; } PACKED SBot;
typedef struct { guint8 over, winner, diff, bstate, bwho, bactor, nbots, score[2]; guint32 items; float over_t, bx, by, bt, bprog; SPl p[MAXP]; SBot b[MAXBOT]; guint8 berry[(MAXBERRY + 7) / 8]; } PACKED MSnap;
typedef struct { guint32 magic; guint16 ver; guint8 reply, players, max, bots, teams; guint32 inst; guint16 port; char name[NAMELEN]; } PACKED Disc;
typedef struct { int fd, id; gboolean dead, connecting; guint8 in[8192]; int inl; GByteArray *out; gint64 since, last; } Conn;
#define NCONN (MAXP + 4)
static Conn conns[NCONN], up;                                       // up = Verbindung zum fremden Server
static int lfd = -1, dfd = -1, port_base = PORT_BASE, my_port;      // port_base: eingestellter Port, my_port: derselbe, solange er offen ist, sonst 0
static guint32 bind_ip;                                             // 0 = alle Adressen; Tests geben jeder Instanz eine eigene (127.0.0.x)
static guint32 inst; static char my_addr[64], net_msg[128];
static guint32 bcast[12]; static int nbcast;
typedef struct { guint32 inst, ip; int port, players, max, bots; gboolean teams; char name[NAMELEN]; gint64 seen; } Found;
static Found found[4];

static int humans(void) { int n = 0; for (int i = 0; i < MAXP; i++) n += pl[i].active; return n; }
static int nclients(void) { int n = 0; for (int i = 0; i < NCONN; i++) n += conns[i].fd >= 0 && conns[i].id > 0; return n; }
static gboolean lan(void) { return client || hosting || nclients() > 0; }
static int seats(void) { return slot_count(live, SL_LAN); }         // Plätze für Menschen, Gastgeber eingeschlossen
static gboolean fin(const float *f, int n) {                        // isfinite() ist unter -ffast-math wirkungslos
    for (int i = 0; i < n; i++) { guint32 u; memcpy(&u, f + i, 4); if ((u & 0x7f800000) == 0x7f800000) return FALSE; }
    return TRUE;
}
static gboolean fin_at(const void *p, size_t off, int n) { float f[8]; memcpy(f, (const char *)p + off, n * 4); return fin(f, n); }
static void clean_name(char *o, const char *in) {                   // gültiges, druckbares UTF-8 erzwingen
    char raw[NAMELEN]; memcpy(raw, in, NAMELEN); raw[NAMELEN - 1] = 0;
    const char *end; g_utf8_validate(raw, -1, &end); raw[end - raw] = 0;
    char out[NAMELEN] = ""; int n = 0;
    for (char *c = raw; *c; c = g_utf8_next_char(c)) {
        int l = g_utf8_next_char(c) - c;
        if (g_unichar_isprint(g_utf8_get_char(c)) && n + l < NAMELEN) { memcpy(out + n, c, l); n += l; out[n] = 0; }
    }
    g_strstrip(out); g_strlcpy(o, out[0] ? out : "Spieler", NAMELEN);
}
static void conn_init(Conn *c, int fd) {
    if (c->out) g_byte_array_unref(c->out);
    memset(c, 0, sizeof *c); c->fd = fd; c->out = g_byte_array_new(); c->since = c->last = g_get_monotonic_time();
    int one = 1; if (fd >= 0) setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
}
static void conn_close(Conn *c) { if (c->fd >= 0) close(c->fd); c->fd = -1; c->id = 0; }
static void conn_flush(Conn *c) {
    while (c->fd >= 0 && !c->dead && !c->connecting && c->out->len) {
        ssize_t n = send(c->fd, c->out->data, c->out->len, MSG_NOSIGNAL | MSG_DONTWAIT);
        if (n > 0) g_byte_array_remove_range(c->out, 0, n);
        else { if (n < 0 && errno != EAGAIN && errno != EINTR) c->dead = TRUE; break; }
    }
    if (c->out->len > 256 * 1024) c->dead = TRUE;                   // Gegenseite liest nicht mehr
}
static void conn_send(Conn *c, guint8 type, const void *p, int len) {
    if (c->fd < 0 || c->dead) return;
    guint16 l = len + 1; g_byte_array_append(c->out, (guint8 *)&l, 2); g_byte_array_append(c->out, &type, 1); g_byte_array_append(c->out, p, len);
    conn_flush(c);
}
static void to_all(guint8 type, const void *p, int len) { for (int i = 0; i < NCONN; i++) if (conns[i].fd >= 0 && conns[i].id > 0) conn_send(&conns[i], type, p, len); }
static void net_broadcast_event(const Ev *e) { if (!client) to_all(S_EVENT, e, sizeof *e); }
static void send_names(void) { MNames m = {0}; memcpy(m.n, pname, sizeof m.n); memcpy(m.rob, prob, sizeof m.rob); for (int i = 0; i < MAXBOT; i++) m.bot[i] = foes[i]; memcpy(m.team, team, sizeof team); m.teams = teams; m.map = cur_map; m.size = cur_size; m.nberry = nberry; for (int i = 0; i < nberry; i++) { m.berry[i][0] = berry[i].x * 1000 + .5f; m.berry[i][1] = berry[i].y * 1000 + .5f; } to_all(S_NAMES, &m, sizeof m); }
static void net_send_shot(float a, float dz) { MShot m = {P.epoch, P.weapon, a, dz}; conn_send(&up, C_SHOT, &m, sizeof m); }
static void net_send_throw(void) { MShot m = {P.epoch, 0, P.yaw, P.pitch}; conn_send(&up, C_THROW, &m, sizeof m); }

static void drop_client(Conn *c) {
    int id = c->id; conn_close(c);
    if (id > 0) {
        if (bomb.state == B_CARRY && bomb.who == id) { bomb.state = B_LYING; bomb.who = NOONE; bomb.prog = 0; }
        if (bomb.who == id) bomb.who = NOONE;
        pl[id].active = pl[id].alive = FALSE; emit((Ev){.k = EV_LEAVE, .a = id}); team[id] = 0; EACH_BOT if (E.target == id) { E.sees = FALSE; E.aware = 0; } }
}
/* Tabelle aus dem Menü für die neue Runde übernehmen; wessen Platz es nicht mehr gibt, der muss gehen */
static void take_slots(void) {
    memcpy(live, slot, sizeof live);
    for (int i = 0; i < NCONN; i++) if (conns[i].fd >= 0 && conns[i].id > 0 && live[conns[i].id].kind != SL_LAN) { MId r = {4}; conn_send(&conns[i], S_REJECT, &r, sizeof r); drop_client(&conns[i]); }
}
/* --- Nachrichten beim Server */
static gboolean on_server_msg(Conn *c, guint8 type, const guint8 *d, int len) {
    if (c->id == 0) {
        MHello m; if (type != C_HELLO || len != sizeof m) return FALSE;
        memcpy(&m, d, sizeof m);
        MId r = {0};
        if (m.magic != MAGIC) return FALSE;
        if (m.ver != PROTO) r.id = 1; else if (client || up.fd >= 0) r.id = 2;
        gboolean fresh = over || (!started && nclients() == 0); if (fresh && !r.id) take_slots();
        int id = 0; for (int i = 1; i < MAXP && !id; i++) if (live[i].kind == SL_LAN && !pl[i].active) id = i;
        if (!r.id && !id) r.id = 3;
        if (r.id) { conn_send(c, S_REJECT, &r, sizeof r); return FALSE; }
        c->id = id; clean_name(pname[id], m.name); prob[id] = (m.rob & 15) < NROB ? m.rob & 15 : 0; team[id] = live[id].team;
        for (int i = 0; i < MAXP; i++) if (i != id && (i == 0 || pl[i].active) && !strcmp(pname[i], pname[id])) {
            char b[NAMELEN + 8]; g_snprintf(b, sizeof b, "%.18s %d", pname[id], id + 1); clean_name(pname[id], b); break;
        }
        pl[id] = (Player){.active = TRUE};
        r.id = id; conn_send(c, S_WELCOME, &r, sizeof r); send_names();
        if (fresh) new_game(); else spawn_player(id);
        emit((Ev){.k = EV_JOIN, .a = id});
        return TRUE;
    }
    Player *q = &pl[c->id];
    if (type == C_STATE && len == sizeof(MState)) {
        MState m; memcpy(&m, d, sizeof m);
        if (!fin_at(&m, offsetof(MState, x), 7)) return FALSE;
        if (m.epoch != q->epoch || !q->alive || blocked(clampf(m.x, 0, MW), clampf(m.y, 0, MH), .2f)) return TRUE;
        q->tx = m.x; q->ty = m.y; q->z = clampf(m.z, 0, .5f); q->vx = clampf(m.vx, -4, 4); q->vy = clampf(m.vy, -4, 4);
        q->yaw = remainderf(m.yaw, 2 * PI); q->pitch = clampf(m.pitch, -.75f, .75f);
        if (m.weapon < NW && q->own >> m.weapon & 1) q->weapon = m.weapon;
        q->need = m.need; q->reload = m.flags & 1 ? .5f : 0; q->use = m.flags >> 1 & 1;
        return TRUE;
    }
    if (type == C_THROW && len == sizeof(MShot)) {
        MShot m; memcpy(&m, d, sizeof m);
        if (!fin_at(&m, offsetof(MShot, yaw), 2)) return FALSE;
        if (m.epoch == q->epoch) server_throw(c->id, remainderf(m.yaw, 2 * PI), clampf(m.dz, -.75f, .75f));
        return TRUE;
    }
    if (type == C_SHOT && len == sizeof(MShot)) {
        MShot m; memcpy(&m, d, sizeof m);
        if (!fin_at(&m, offsetof(MShot, yaw), 2)) return FALSE;
        if (m.weapon >= NW) return FALSE;
        float cost = WP[m.weapon].delay * .85f;                     // Feuerrate und Besitz prüft der Server
        if (m.epoch == q->epoch && q->own >> m.weapon & 1 && q->budget >= cost) { q->budget -= cost; q->weapon = m.weapon; fire(c->id, q->tx, q->ty, q->z, remainderf(m.yaw, 2 * PI), clampf(m.dz, -1.5f, 1.5f), m.weapon); }
        return TRUE;
    }
    return FALSE;
}
/* --- Nachrichten beim Client */
static void leave_server(const char *why) {
    conn_close(&up); up.connecting = FALSE;
    if (why) g_strlcpy(net_msg, why, sizeof net_msg);
    if (!client) return;
    client = FALSE; me = 0; started = FALSE; memset(pl, 0, sizeof pl); diff = home_diff;
    clean_name(pname[0], cfg_name); prob[0] = cfg_rob; new_game(); P.x = bomb_at[2][0]; P.y = bomb_at[2][1]; P.hp = 100;
    set_capture(FALSE); page = 2;
}
static gboolean on_client_msg(guint8 type, const guint8 *d, int len) {
    if (type == S_REJECT && len == 1) {
        static const char *W[] = {"Abgelehnt", "Der Server hat eine andere Spielversion", "Der Rechner spielt gerade selbst auf einem anderen Server", "Dort ist kein Netzwerk-Platz frei", "Der Gastgeber hat deinen Platz geschlossen"};
        leave_server(W[d[0] < 5 ? d[0] : 0]); return TRUE;
    }
    if (type == S_WELCOME && len == 1 && !client) {
        if (d[0] == 0 || d[0] >= MAXP) return FALSE;
        client = TRUE; me = d[0]; started = TRUE; over = FALSE; home_diff = diff; pn = trn = 0; clear_marks(); memset(pl, 0, sizeof pl); memset(nades, 0, sizeof nades); memset(bots, 0, sizeof bots); eb = nbots = 0; memset(boost_t, 0, sizeof boost_t);
        P.active = TRUE; P.x = bomb_at[2][0]; P.y = bomb_at[2][1]; net_msg[0] = 0; cfg_save(); set_capture(TRUE); return TRUE;
    }
    if (!client) return FALSE;
    if (type == S_NAMES && len == sizeof(MNames)) { for (int i = 0; i < MAXP; i++) { char t[NAMELEN]; memcpy(t, d + i * NAMELEN, NAMELEN); clean_name(pname[i], t); prob[i] = MIN(d[offsetof(MNames, rob) + i], NROB - 1); } for (int i = 0; i < MAXBOT; i++) foes[i] = MIN(d[offsetof(MNames, bot) + i], NROB - 1); for (int i = 0; i < MAXP + MAXBOT; i++) team[i] = MIN(d[offsetof(MNames, team) + i], 2); teams = !!d[offsetof(MNames, teams)]; map_size = MIN(d[offsetof(MNames, size)], NSIZE - 1); set_map(MIN(d[offsetof(MNames, map)], NMAP - 1));
        nberry = MIN(d[offsetof(MNames, nberry)], MAXBERRY);
        for (int i = 0; i < nberry; i++) { guint16 v[2]; memcpy(v, d + offsetof(MNames, berry) + i * sizeof v, sizeof v); if (berry[i].sc < .5f) { berry[i].sc = 1.2f; berry[i].seed = i * 13 + 1; } berry[i].x = clampf(v[0] / 1000.f, 1, MW - 1); berry[i].y = clampf(v[1] / 1000.f, 1, MH - 1); }
        return TRUE; }
    if (type == S_EVENT && len == sizeof(Ev)) {
        Ev e; memcpy(&e, d, sizeof e);
        if (!fin_at(&e, offsetof(Ev, x), 6) || (!valid_id(e.a) && !(e.k == EV_BOOM && e.a == NOONE))) return FALSE;      // NOONE: der Bombenleger hat das Spiel verlassen
        if (e.k == EV_BERRY && e.b >= nberry) return e.b < MAXBERRY;
        if (e.k == EV_PICK || e.k == EV_BREAK ? e.b >= NI : e.k == EV_SPAWN || e.k == EV_JOIN || e.k == EV_LEAVE ? e.a >= MAXP : e.k == EV_NADE ? e.b >= NNADE : e.k == EV_SHOT || e.k == EV_DIE ? (e.k == EV_SHOT && e.c >> 4 >= NW) || (!valid_id(e.b) && e.b != NOONE) : 0) return FALSE;
        e.x = clampf(e.x, 1, MW - 1); e.y = clampf(e.y, 1, MH - 1); e.X = clampf(e.X, -80, 140); e.Y = clampf(e.Y, -80, 140); e.z = clampf(e.z, 0, 8); e.Z = clampf(e.Z, -50, 50);
        apply_event(&e); return TRUE;
    }
    if (type == S_SNAP && len == sizeof(MSnap)) {
        MSnap m; memcpy(&m, d, sizeof m);
        if (!fin_at(&m, offsetof(MSnap, over_t), 1) || m.nbots > MAXBOT) return FALSE;
        if (over && !m.over) clear_marks();                         // neue Runde
        over = !!m.over; winner = m.winner; over_t = m.over_t; diff = MIN(m.diff, 2);
        for (int i = 0; i < NI; i++) items[i].t = m.items >> i & 1 ? 0 : 1;
        for (int i = 0; i < nberry; i++) berry_t[i] = m.berry[i / 8] >> i % 8 & 1 ? 0 : 1;
        if (!fin_at(&m, offsetof(MSnap, bx), 4) || m.bstate > B_PLANTED || (!valid_id(m.bwho) && m.bwho != NOONE) || (!valid_id(m.bactor) && m.bactor != NOONE)) return FALSE;
        bomb.state = m.bstate; bomb.who = m.bwho; bomb.actor = m.bactor; bomb.x = clampf(m.bx, 1, MW - 1); bomb.y = clampf(m.by, 1, MH - 1); bomb.t = clampf(m.bt, 0, 60); bomb.prog = clampf(m.bprog, 0, 1);
        nbots = m.nbots; tscore[1] = m.score[0]; tscore[2] = m.score[1];
        for (int i = 0; i < nbots; i++) {
            const SBot *s = &m.b[i]; Enemy *q = &bots[i]; if (!fin_at(s, offsetof(SBot, x), 5)) return FALSE;
            gboolean was = q->alive; q->alive = !!s->alive; q->frags = s->frags; q->state = MIN(s->state, ST_BOMB); q->reload = s->reload ? 1 : 0;      // gx/gy = gemeldete Position
            q->gx = clampf(s->x, 1, MW - 1); q->gy = clampf(s->y, 1, MH - 1); q->vx = clampf(s->vx, -5, 5); q->vy = clampf(s->vy, -5, 5); q->yaw = remainderf(s->yaw, 2 * PI);
            if (!was) { q->x = q->gx; q->y = q->gy; q->hurt = q->flash = q->revealed = 0; }
        }
        for (int i = 0; i < MAXP; i++) {
            const SPl *s = &m.p[i]; Player *q = &pl[i];
            if (!fin_at(s, offsetof(SPl, x), 8)) return FALSE;
            q->frags = s->frags;
            if (i == me) { q->hp = clampf(s->hp, 0, 100); continue; }
            gboolean neu = !q->active || !q->alive;
            q->active = !!s->active; q->alive = !!s->alive; q->hp = s->hp; q->reload = s->reload & 1 ? .5f : 0; q->weapon = MIN(s->reload >> 1, NW - 1);
            q->tx = clampf(s->x, 1, MW - 1); q->ty = clampf(s->y, 1, MH - 1); q->z = clampf(s->z, 0, .5f);
            q->vx = clampf(s->vx, -5, 5); q->vy = clampf(s->vy, -5, 5); q->yaw = remainderf(s->yaw, 2 * PI); q->pitch = clampf(s->pitch, -1, 1);
            if (neu) { q->x = q->tx; q->y = q->ty; }
        }
        return TRUE;
    }
    return FALSE;
}
static void conn_read(Conn *c) {
    for (int r = 0; r < 16 && c->fd >= 0 && !c->dead; r++) {
        ssize_t n = recv(c->fd, c->in + c->inl, sizeof c->in - c->inl, MSG_DONTWAIT);
        if (n == 0) { c->dead = TRUE; return; }
        if (n < 0) { if (errno != EAGAIN && errno != EINTR) c->dead = TRUE; return; }
        c->inl += n; c->last = g_get_monotonic_time();
        int o = 0;
        while (c->inl - o >= 3) {
            guint16 l; memcpy(&l, c->in + o, 2);
            if (l < 1 || l > 2048) { c->dead = TRUE; return; }
            if (c->inl - o < 2 + l) break;
            gboolean ok = c == &up ? on_client_msg(c->in[o + 2], c->in + o + 3, l - 1) : on_server_msg(c, c->in[o + 2], c->in + o + 3, l - 1);
            if (c->fd < 0) return;
            if (!ok) { c->dead = TRUE; return; }
            o += 2 + l;
        }
        memmove(c->in, c->in + o, c->inl - o); c->inl -= o;
    }
}
static void net_interfaces(void) {
    struct ifaddrs *l, *i; nbcast = 0; my_addr[0] = 0;
    if (bind_ip) { inet_ntop(AF_INET, &bind_ip, my_addr, sizeof my_addr); for (int k = 2; k < 5; k++) bcast[nbcast++] = htonl(0x7F000000 + k); return; }
    if (getifaddrs(&l)) return;
    for (i = l; i; i = i->ifa_next) {
        if (!i->ifa_addr || i->ifa_addr->sa_family != AF_INET || !(i->ifa_flags & IFF_RUNNING) || i->ifa_flags & IFF_LOOPBACK) continue;
        if (g_str_has_prefix(i->ifa_name, "docker") || g_str_has_prefix(i->ifa_name, "br-") || g_str_has_prefix(i->ifa_name, "veth") || g_str_has_prefix(i->ifa_name, "virbr")) continue;
        if (!my_addr[0]) inet_ntop(AF_INET, &((struct sockaddr_in *)i->ifa_addr)->sin_addr, my_addr, sizeof my_addr);
        if (i->ifa_flags & IFF_BROADCAST && i->ifa_broadaddr && nbcast < 12) bcast[nbcast++] = ((struct sockaddr_in *)i->ifa_broadaddr)->sin_addr.s_addr;
    }
    freeifaddrs(l);
}
static void net_listen(void) {                                     // genau der eingestellte Port: TCP für das Spiel, UDP für die Suche
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(port_base), .sin_addr.s_addr = bind_ip}; int one = 1;
    lfd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0); dfd = socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one); setsockopt(dfd, SOL_SOCKET, SO_BROADCAST, &one, sizeof one);
    if (!bind(lfd, (void *)&a, sizeof a) && !listen(lfd, 8) && !bind(dfd, (void *)&a, sizeof a)) { my_port = port_base; return; }
    close(lfd); close(dfd); lfd = dfd = -1; my_port = 0; g_printerr("LAN-Spiel nicht möglich: Port %d ist belegt.\n", port_base);
}
static char port_txt[NAMELEN] = G_STRINGIFY(PORT_BASE);             // Eingabefeld in den Einstellungen
static void set_port(int p) {                                       // gilt sofort, bestehende Verbindungen laufen weiter
    g_snprintf(port_txt, sizeof port_txt, "%d", p); if (p == port_base && my_port) return;
    port_base = p; memset(found, 0, sizeof found); if (!inst) return;      // vor net_init() nur merken
    if (lfd >= 0) { close(lfd); close(dfd); lfd = dfd = -1; }
    net_listen();
}
static void net_init(void) {
    for (int i = 0; i < NCONN; i++) conns[i].fd = -1;
    up.fd = -1; inst = g_random_int() | 1; clean_name(pname[0], cfg_name); prob[0] = cfg_rob; net_interfaces();
    net_listen();
}
static void net_connect(guint32 ip, int port) {
    if (client || up.fd >= 0) leave_server(NULL);
    hosting = FALSE;
    if (port == my_port && (ip == htonl(INADDR_LOOPBACK) || ip == inet_addr(my_addr))) { g_strlcpy(net_msg, "Das ist dein eigener Server", sizeof net_msg); return; }
    for (int i = 0; i < NCONN; i++) if (conns[i].fd >= 0) drop_client(&conns[i]);
    int fd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (fd < 0) return;
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = ip};
    conn_init(&up, fd); up.connecting = TRUE;
    if (connect(fd, (void *)&a, sizeof a) && errno != EINPROGRESS) { leave_server("Verbindung nicht möglich"); return; }
    char b[32]; inet_ntop(AF_INET, &ip, b, sizeof b); g_snprintf(net_msg, sizeof net_msg, "Verbinde mit %s:%d …", b, port);
}
static void net_connect_text(void) {                                // "IP" oder "IP:Port"
    char b[NAMELEN + 8]; g_strlcpy(b, cfg_ip, sizeof b); g_strstrip(b);
    int port = port_base; char *c = strchr(b, ':'); struct in_addr a;
    if (c) { *c = 0; port = atoi(c + 1); }
    if (inet_pton(AF_INET, b, &a) != 1 || port < 1 || port > 65535) { g_strlcpy(net_msg, "Bitte eine IP-Adresse eingeben, z. B. 192.168.1.20", sizeof net_msg); return; }
    if (port != port_base) { g_snprintf(net_msg, sizeof net_msg, "Eingestellt ist Port %d, nicht %d (Einstellungen → Netzwerk)", port_base, port); return; }
    net_connect(a.s_addr, port);
}
static void net_search(void) {
    static gint64 next; gint64 t = g_get_monotonic_time();
    if (t < next || dfd < 0) return;
    next = t + G_USEC_PER_SEC; net_interfaces();
    Disc q = {.magic = MAGIC, .ver = PROTO, .inst = inst};
    for (int i = 0; i < nbcast; i++) {
        struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(port_base), .sin_addr.s_addr = bcast[i]};
        sendto(dfd, &q, sizeof q, 0, (void *)&a, sizeof a);
    }
}
static void net_discovery(void) {                                  // Anfragen beantworten und Antworten sammeln, beides auf demselben Port
    Disc q; struct sockaddr_in a; socklen_t al = sizeof a; gint64 t = g_get_monotonic_time();
    for (int i = 0; dfd >= 0 && i < 64; i++, al = sizeof a) {
        ssize_t n = recvfrom(dfd, &q, sizeof q, MSG_DONTWAIT, (void *)&a, &al);
        if (n < 0) break;
        if (n != sizeof q || q.magic != MAGIC || q.inst == inst) continue;
        if (!q.reply) {
            if (client || up.fd >= 0 || seats() < 2) continue;      // ohne Netzwerk-Platz nicht in der Suche auftauchen
            q = (Disc){.magic = MAGIC, .ver = PROTO, .reply = 1, .players = 1 + nclients(), .max = seats(), .bots = slot_count(live, SL_KI), .teams = slot_teams(live), .inst = inst, .port = my_port}; memcpy(q.name, pname[0], NAMELEN);
            sendto(dfd, &q, sizeof q, MSG_DONTWAIT, (void *)&a, al); continue;
        }
        if (q.ver != PROTO || q.port != port_base) continue;
        Found *f = NULL;
        for (int k = 0; k < 4 && !f; k++) if (found[k].seen && found[k].inst == q.inst) f = &found[k];
        for (int k = 0; k < 4 && !f; k++) if (!found[k].seen) f = &found[k];
        if (!f) continue;
        *f = (Found){.inst = q.inst, .ip = a.sin_addr.s_addr, .port = q.port, .players = MIN(q.players, MAXP), .max = MIN(q.max, MAXP), .bots = MIN(q.bots, MAXBOT), .teams = !!q.teams, .seen = t}; clean_name(f->name, q.name);
    }
    for (int k = 0; k < 4; k++) if (found[k].seen && t - found[k].seen > 4 * G_USEC_PER_SEC) found[k].seen = 0;
}
static void net_poll(void) {
    gint64 t = g_get_monotonic_time();
    net_discovery();
    for (int fd; lfd >= 0 && (fd = accept4(lfd, NULL, NULL, SOCK_NONBLOCK | SOCK_CLOEXEC)) >= 0;) {
        Conn *c = NULL; for (int i = 0; i < NCONN && !c; i++) if (conns[i].fd < 0) c = &conns[i];
        if (c) conn_init(c, fd); else close(fd);
    }
    for (int i = 0; i < NCONN; i++) {
        Conn *c = &conns[i]; if (c->fd < 0) continue;
        conn_read(c); conn_flush(c);
        if (c->dead || t - c->last > 8 * G_USEC_PER_SEC || (!c->id && t - c->since > 3 * G_USEC_PER_SEC)) drop_client(c);
    }
    if (up.fd < 0) return;
    if (up.connecting) {
        struct pollfd p = {.fd = up.fd, .events = POLLOUT};
        if (poll(&p, 1, 0) > 0) {
            int e = 0; socklen_t l = sizeof e; getsockopt(up.fd, SOL_SOCKET, SO_ERROR, &e, &l);
            if (e) { leave_server(e == ECONNREFUSED ? "Dort läuft kein Spiel" : "Server nicht erreichbar"); return; }
            up.connecting = FALSE; MHello m = {.magic = MAGIC, .ver = PROTO, .rob = cfg_rob}; g_strlcpy(m.name, cfg_name, NAMELEN); conn_send(&up, C_HELLO, &m, sizeof m);
        } else if (t - up.since > 5 * G_USEC_PER_SEC) { leave_server("Keine Antwort – IP und Firewall des Servers prüfen"); return; }
    } else {
        conn_read(&up); if (up.fd < 0) return;
        conn_flush(&up);
        if (up.dead || t - up.last > 8 * G_USEC_PER_SEC) leave_server("Verbindung zum Server verloren");
    }
}
static void net_send(void) {
    static gint64 last; gint64 t = g_get_monotonic_time();
    if (t - last < 15000) return;
    last = t;
    if (client) {
        MState m = {P.epoch, P.weapon, P.need, (P.reload > 0) | (P.use ? 2 : 0), P.x, P.y, P.z, P.vx, P.vy, P.yaw, P.pitch};
        if (up.out->len == 0) conn_send(&up, C_STATE, &m, sizeof m);
    } else if (nclients()) {
        MSnap m = {.over = over, .winner = winner, .diff = diff, .nbots = nbots, .score = {tscore[1], tscore[2]},
            .bstate = bomb.state, .bwho = bomb.who, .bactor = bomb.actor, .bx = bomb.x, .by = bomb.y, .bt = bomb.t, .bprog = bomb.prog, .over_t = over_t};
        for (int i = 0; i < nbots; i++) { const Enemy *q = &bots[i]; m.b[i] = (SBot){q->alive, q->frags, q->state, q->reload > 0, q->x, q->y, q->vx, q->vy, q->yaw}; }
        for (int i = 0; i < NI; i++) if (items[i].t <= 0) m.items |= 1u << i;
        for (int i = 0; i < nberry; i++) if (berry_t[i] <= 0) m.berry[i / 8] |= 1 << i % 8;
        for (int i = 0; i < MAXP; i++) { Player *q = &pl[i]; m.p[i] = (SPl){q->active, q->alive, q->frags, (q->reload > 0) | q->weapon << 1, q->x, q->y, q->z, q->vx, q->vy, q->yaw, q->pitch, q->hp}; }
        for (int i = 0; i < NCONN; i++) if (conns[i].fd >= 0 && conns[i].id > 0 && conns[i].out->len == 0) conn_send(&conns[i], S_SNAP, &m, sizeof m);
    }
}
/* Ein Schritt für Netz und Spiel; läuft auch bei minimiertem Fenster weiter */
static void step(void) {
    static gint64 last; gint64 t = g_get_monotonic_time(); float dt = last ? (t - last) / 1e6f : 0; last = t;
    dt = clampf(dt, 0, .05f);
    sound_test(); net_poll();
    if (captured || lan() || over) update(dt);
    if (!started) { if (!lan()) now_t += dt; P.yaw = wrap(P.yaw + dt * .12f); }           // Kamerafahrt im Menü
    net_send();
}

/* ------------------------------------------------------------ Texturen */
typedef struct { guint8 r, g, b, e; } Tex;                          // e = Eigenleuchten
static Tex *mip[NT][MIPS];
static float lm[MXH * LM][MXW * LM][3];
typedef struct { int x, y; float r, g, b; } Light;
#define NLAMP 48                                                    // wie in shaders.glsl
static const Light BL[] = {
    {2, 1, 1, .62f, .3f},   {5, 5, 1, .62f, .3f},   {21, 1, .3f, .65f, 1},  {18, 5, .3f, .65f, 1},
    {2, 17, .3f, .65f, 1},  {5, 13, .3f, .65f, 1},  {21, 17, 1, .62f, .3f}, {18, 13, 1, .62f, .3f},
    {11, 2, .9f, .85f, .75f}, {12, 16, .9f, .85f, .75f}, {11, 9, 1, .3f, .25f}, {5, 9, .8f, .85f, .9f}, {18, 9, .8f, .85f, .9f},
};
static Light lights[NLAMP]; static int NL;                             // Lampen der Halle in der geltenden Größe
static int lamp[MXH][MXW];

static float hash2(int x, int y, int s) {
    guint32 h = x * 374761393u + y * 668265263u + s * 2147483647u;
    h = (h ^ (h >> 13)) * 1274126177u; return ((h ^ (h >> 16)) & 0xffff) / 65535.f;
}
static float noise(float x, float y, int per, int s) {
    int xi = floorf(x), yi = floorf(y); float fx = x - xi, fy = y - yi;
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    #define H(a, b) hash2(((a) % per + per) % per, ((b) % per + per) % per, s)
    float a = H(xi, yi), b = H(xi + 1, yi), c = H(xi, yi + 1), d = H(xi + 1, yi + 1);
    #undef H
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}
/* Höhenfeld + Farbe je Material; das Relief wird anschließend als Licht eingerechnet */
static float sst(float a, float b, float x) { x = clampf((x - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); }
static float fbm(float u, float v, int f, int oct, int s) {          // u, v in 0..1, nahtlos kachelbar
    float r = 0, a = .5f, n = 0;
    for (int i = 0; i < oct; i++, f *= 2, a *= .5f) { r += a * noise(u * f, v * f, f, s + i * 17); n += a; }
    return r / n;
}
static float stretch(float u, float v, int fu, int fv, int s) {      // gestrecktes Rauschen: gebürstet, Schlieren
    float x = u * fu, y = v * fv; int xi = x, yi = y; float fx = x - xi, fy = y - yi; fy = fy * fy * (3 - 2 * fy);
    float a = hash2(xi % fu, yi % fv, s), b = hash2((xi + 1) % fu, yi % fv, s), c = hash2(xi % fu, (yi + 1) % fv, s), d = hash2((xi + 1) % fu, (yi + 1) % fv, s);
    return (a + (b - a) * fx) * (1 - fy) + (c + (d - c) * fx) * fy;
}
static float edge(float x, float p) { x = fmodf(x, p); return fminf(x, p - x); }   // Abstand zur nächsten Fuge
static float scratches(float u, float v, int s) {
    float k = 0;
    for (int i = 0; i < 48; i++) {
        float x = hash2(i, 1, s), y = hash2(i, 2, s), a = hash2(i, 3, s) * PI, l = .03f + .12f * hash2(i, 4, s);
        float dx = u - x, dy = v - y; dx -= roundf(dx); dy -= roundf(dy);
        float al = dx * cosf(a) + dy * sinf(a), pe = fabsf(-dx * sinf(a) + dy * cosf(a));
        if (fabsf(al) < l) k = fmaxf(k, (1 - sst(.0002f, .0011f, pe)) * (1 - fabsf(al) / l) * (.4f + .6f * hash2(i, 5, s)));
    }
    return k;
}
typedef struct { float h, r, g, b, e; } Mat;
static Mat material(int t, float fu, float fv) {
    float u = fu * 128, v = fv * 128, n = fbm(fu, fv, 4, 8, t * 31), fine = fbm(fu, fv, 128, 3, t * 31 + 7);
    float h = 0, r, g, b, e = 0, c;
    switch (t) {
    case 0: {                                                       // Sichtbeton: Poren, Risse, Ankerlöcher
        float s = fminf(edge(u, 64), edge(v, 64)), pore = sst(.72f, .8f, fbm(fu, fv, 48, 2, 5));
        float cr = 1 - sst(.0f, .012f, fabsf(fbm(fu, fv, 3, 6, 91) - .5f)); cr *= sst(.5f, .62f, fbm(fu, fv, 4, 2, 33));
        float hx = fmodf(u, 64) , hy = fmodf(v, 64), hd = hypotf(fminf(hx, 64 - hx) - 9, fminf(hy, 64 - hy) - 9), hole = 1 - sst(1.5f, 2.1f, hd);
        float drip = stretch(fu, fv, 48, 3, 12) * .6f + stretch(fu, fv, 128, 5, 13) * .4f;
        h = sst(.3f, 1.3f, s) * 1.2f + n * 1.2f + fine * .35f - pore * .5f - cr * .7f - hole * 1.6f;
        c = (.4f + n * .34f + (fine - .5f) * .16f) * (.86f + .22f * drip) * (1 - .35f * pore) * (1 - .5f * cr) * (1 - .6f * hole) * (.55f + .45f * sst(.2f, 1.2f, s));
        r = c * 1.02f; g = c; b = c * .95f; break; }
    case 1: {                                                       // Ziegel: unregelmäßige Kanten, Einschlüsse
        float w = 128 / 6.f, wob = (fbm(fu, fv, 24, 3, 40) - .5f) * 1.3f;
        int ry = (int)(v / 8) % 16; float bx = u + (ry & 1) * w * .5f; int ix = (int)(bx / w) % 6;
        float s = fminf(edge(bx, w), edge(v, 8)) + wob, in = sst(.45f, .95f, s), id = hash2(ix, ry, 77), id2 = hash2(ix, ry, 78);
        float pit = sst(.66f, .78f, fbm(fu, fv, 56, 2, 50));
        h = in * (1.6f + id * .5f) + fine * .5f + n * .5f - pit * in * .5f;
        c = (.5f + .32f * id + (n - .5f) * .5f + (fine - .5f) * .25f) * (1 - .3f * pit);
        float burnt = id2 > .85f ? .6f : 1, m = .36f + n * .22f + (fine - .5f) * .22f;
        r = m + (c * .86f * burnt - m) * in; g = m * .95f + (c * (.38f + .1f * id2) * burnt - m * .95f) * in; b = m * .88f + (c * .28f * burnt - m * .88f) * in;
        float soot = sst(.55f, .75f, fbm(fu, fv, 3, 4, 61)) * .3f; r += (.62f - r) * soot * .35f; g += (.6f - g) * soot * .35f; b += (.57f - b) * soot * .35f;
        break; }
    case 2: {                                                       // Stahlplatten: gebürstet, Nieten, Rost, Warnstreifen
        float s = fminf(edge(u, 64), edge(v, 128)), br = stretch(fu, fv, 256, 6, 3) * .6f + stretch(fu, fv, 512, 12, 4) * .4f, sc = scratches(fu, fv, 21);
        float rx = edge(u, 64) - 5, ry = fmodf(v + 8, 16) - 8, rd = hypotf(rx, ry), riv = rd < 1.7f ? sqrtf(1 - rd * rd / 2.89f) : 0, ring = sst(1.6f, 2.6f, rd);
        float run = (1 - sst(.3f, 1.6f, fabsf(rx))) * stretch(fu, fv, 128, 8, 71);
        float rust = clampf(sst(.56f, .7f, fbm(fu, fv, 5, 6, 60)) * .75f + run * .35f + (1 - sst(.6f, 2.5f, s)) * .3f, 0, 1) * (.5f + fine);
        rust = clampf(rust, 0, 1);
        h = sst(.35f, 1.1f, s) * 1.8f + riv * 1.6f + n * .3f + br * .12f + rust * fine * .7f - sc * .5f;
        c = (.36f + (n - .5f) * .16f + (br - .5f) * .13f + sc * .22f) * (.5f + .5f * sst(.2f, 1.1f, s)) * (.72f + .28f * ring + riv * .25f);
        r = c * .92f; g = c; b = c * 1.1f;
        if (v > 98 && v < 110) {
            float q = fmodf(u + v, 16), st = sst(0, .3f, q) * (1 - sst(8, 8.3f, q)), chip = 1 - sst(.52f, .56f, fbm(fu, fv, 14, 5, 81) + .12f * (1 - sst(0, 2, fminf(v - 98, 110 - v))));
            chip *= 1 - sc; float p = .75f + n * .4f;
            r += ((.09f + .72f * st) * p - r) * chip; g += ((.09f + .46f * st) * p - g) * chip; b += (.07f * p - b) * chip; h += chip * .35f;
        }
        r += (.34f * (.6f + fine * .7f) - r) * rust * .75f; g += (.17f * (.6f + fine * .7f) - g) * rust * .75f; b += (.08f * (.6f + fine * .7f) - b) * rust * .75f;
        break; }
    case 3: {                                                       // Technikwand: Paneele, Lamellen, Anzeigen, Lichtleisten
        float s = fminf(edge(u, 32), edge(v, 32)), br = stretch(fu, fv, 512, 10, 6), sc = scratches(fu, fv, 44);
        float px = fmodf(u, 32), sx = edge(u, 32) - 3, sy = edge(v, 32) - 3, sd = hypotf(sx, sy), scr = 1 - sst(.9f, 1.1f, sd), slot = scr * (1 - sst(.15f, .3f, fabsf(sx + sy)));
        h = sst(.3f, 1, s) * 1.6f + n * .2f + br * .1f + scr * .7f - slot * .9f - sc * .4f;
        c = (.23f + (n - .5f) * .12f + (br - .5f) * .06f + sc * .16f + scr * .08f) * (.5f + .5f * sst(.2f, 1, s)) * (1 - slot * .6f);
        gboolean vent = (v < 28 && v > 5) || v > 100;
        if (vent && px > 7 && px < 25 && v < 123) { float l = fmodf(v, 3.2f) / 3.2f, sl = sst(.0f, .15f, l) * (1 - sst(.5f, .65f, l)); h -= sl * 1.4f; c *= 1 - .75f * sl; }
        r = c * .84f; g = c * .97f; b = c * 1.15f;
        float d = fminf(fabsf(v - 42.5f), fabsf(v - 86)), core = 1 - sst(.9f, 1.3f, d), halo = expf(-d * .55f) * .38f;
        if (d < 2.4f && d > 1.2f) { h += .5f; }
        e = clampf(core + halo, 0, 1); r = r * (1 - e) + .16f * core + .02f * halo; g = g * (1 - e) + .92f * core + .55f * halo; b = b * (1 - e) + 1.f * core + .7f * halo;
        if (v > 50 && v < 79 && px > 5 && px < 27) {
            float gx = fmodf(px - 5, 2.2f), gy = fmodf(v - 50, 2.9f); int cx = (px - 5) / 2.2f, cy = (v - 50) / 2.9f, pan = u / 32;
            float on = hash2(cx / (1 + cy % 3) + pan * 31, cy, 3), led = sst(.25f, .5f, gx) * (1 - sst(1.75f, 2, gx)) * sst(.5f, .8f, gy) * (1 - sst(2, 2.3f, gy));
            float fr = .05f; r = fr; g = fr * 1.2f; b = fr * 1.4f; h -= 1; e = 0;
            if (cx < 10 && cy < 10) {
                float a = led * (on > .5f ? .95f : .1f); gboolean am = hash2(cy + pan * 7, 5, 9) > .82f;
                e = a; r = r * (1 - a) + (am ? 1 : .12f) * a; g = g * (1 - a) + (am ? .6f : .9f) * a; b = b * (1 - a) + (am ? .1f : .5f) * a;
            }
        }
        break; }
    case 4: {                                                       // Boden: Platten, teils Riffelblech, Abrieb
        float s = fminf(edge(u, 32), edge(v, 32)), id = hash2(u / 32, v / 32, 8), sc = scratches(fu, fv, 63), tr = 0;
        if (((int)(u / 32) + (int)(v / 32)) & 1) {
            float a = fmodf(u, 4) - 2, q = fmodf(v, 4) - 2; if (((int)(u / 4) + (int)(v / 4)) & 1) { float w = a; a = q; q = w; }
            float x = (a + q) * .707f, y = (a - q) * .707f; tr = (1 - sst(.75f, 1.05f, hypotf(x * .5f, y * 1.7f))) * sst(1.8f, 2.4f, s);
        }
        float dirt = sst(.45f, .7f, fbm(fu, fv, 3, 6, 70)), scr = 1 - sst(.7f, .95f, hypotf(edge(u, 32) - 3, edge(v, 32) - 3));
        h = sst(.25f, .9f, s) * 1.5f + tr * .9f + n * .5f + fine * .25f - sc * .4f - scr * .5f;
        c = (.37f + id * .06f + (n - .5f) * .26f + (fine - .5f) * .14f + tr * .09f + sc * .12f) * (.45f + .55f * sst(.15f, .9f, s)) * (1 - .32f * dirt) * (1 - .4f * scr);
        r = c * .98f; g = c * .98f; b = c * (1.02f - .08f * dirt); break; }
    case 5: {                                                       // Decke: Akustikplatten mit Lochraster
        float s = fminf(edge(u, 64), edge(v, 64)), hd = hypotf(fmodf(u, 4) - 2, fmodf(v, 4) - 2), ho = (1 - sst(.5f, .85f, hd)) * sst(5, 5.5f, s), st = sst(.55f, .72f, fbm(fu, fv, 3, 5, 88));
        h = sst(.4f, 1.6f, s) * 1.8f + n * .4f + fine * .3f - ho;
        c = (.34f + (n - .5f) * .14f + (fine - .5f) * .1f) * (.4f + .6f * sst(.3f, 1.4f, s)) * (1 - .6f * ho);
        r = c * (1 - .1f * st); g = c * (1 - .2f * st); b = c * (1.05f - .38f * st); break; }
    case TX_SAND: {                                                 // Sand: Windrippel, Körner
        float w = fbm(fu, fv, 3, 4, 900) * 5, r = sinf((fv * 26 + w) * 2 * PI), r2 = sinf((fv * 52 + fu * 3 + w * 2) * 2 * PI), gr = hash2(fu * TS, fv * TS, 5), p = sst(.68f, .8f, fbm(fu, fv, 90, 2, 903));
        h = r * .5f + r2 * .12f + fine * .7f + gr * .25f + p * .4f; c = .72f + (n - .5f) * .2f + r * .025f + (fine - .5f) * .16f + (gr - .5f) * .12f - p * .12f; r = c * 1.04f; g = c * .98f; b = c * .88f;
        for (int l = 0; l < 2; l++) { int N = l ? 23 : 71; float X = fu * N, Y = fv * N; int xi = X, yi = Y;      // vereinzelte Kiesel
            for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) { int cx = (xi + i + N) % N, cy = (yi + j + N) % N; float q = hash2(cx, cy, 906 + l); if (q > (l ? .16f : .2f)) continue; float dx = X - xi - i - hash2(cx, cy, 908 + l), dy = (Y - yi - j - hash2(cx, cy, 926 + l)) * 1.3f, d = hypotf(dx, dy) / (.12f + q * (l ? .9f : .6f)); if (d > 1.3f) continue;
                float in = 1 - sst(.85f, 1, d), t = .42f + .4f * hash2(cx, cy, 928 + l) + (fine - .5f) * .15f, sh = 1 - .28f * (1 - sst(1, 1.3f, d)); r *= sh; g *= sh; b *= sh; r += (t - r) * in; g += (t * .92f - g) * in; b += (t * .82f - b) * in; h += in * sqrtf(fmaxf(0, 1 - d * d)) * 2.4f; } }
        return (Mat){h * .55f, r, g, b, 0}; }
    case TX_GRASS: {                                                // Waldboden: Moos, Nadeln, Halme
        float gx = .3f + n * .4f, best = 0, tone = 0; r = .20f + n * .14f; g = .22f + n * .13f; b = .10f + n * .05f; h = n + fine * .4f;
        for (int l = 0; l < 3; l++) { int N = 70 + l * 23; float X = fu * N, Y = fv * N; int xi = X, yi = Y;
            for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) { int cx = (xi + i + N) % N, cy = (yi + j + N) % N; float a = hash2(cx, cy, 910 + l) * 2 * PI, dx = X - xi - i - hash2(cx, cy, 913 + l), dy = Y - yi - j - hash2(cx, cy, 916 + l), al = dx * cosf(a) + dy * sinf(a), pe = fabsf(-dx * sinf(a) + dy * cosf(a)); if (al < 0 || al > .95f) continue; float k = 1 - sst(.02f, .085f * (1.05f - al), pe); k *= .55f + .45f * al; if (k > best) { best = k; tone = hash2(cx, cy, 919 + l); gx = al; } } }
        gboolean dry = tone > .8f - .2f * n; float q = .3f + .5f * gx + tone * .12f; r += ((dry ? .50f : .30f) * (q + .35f) - r) * best; g += ((dry ? .40f : .46f) * (q + .35f) - g) * best; b += ((dry ? .22f : .15f) * (q + .35f) - b) * best; h += best * 1.4f; return (Mat){h * .5f, r, g, b, 0}; }
    case TX_GRAVEL: {                                               // Kies: Steine in zwei Größen
        r = g = b = .34f + n * .2f + (fine - .5f) * .2f; h = fine * .5f; r *= 1.04f; g *= .90f; b *= .72f;      // Erde in den Fugen
        for (int l = 0; l < 2; l++) { int N = l ? 26 : 64; float X = fu * N, Y = fv * N, d1 = 9, id = 0; int xi = X, yi = Y;
            for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) { int cx = (xi + i + N) % N, cy = (yi + j + N) % N; float ra = hash2(cx, cy, 933 + l); if (l && ra < .55f) continue; float dx = X - xi - i - .2f - .6f * hash2(cx, cy, 930 + l), dy = Y - yi - j - .2f - .6f * hash2(cx, cy, 936 + l), a = ra * 9, x = dx * cosf(a) + dy * sinf(a), y = (dy * cosf(a) - dx * sinf(a)) * 1.35f, d = hypotf(x, y) / (.25f + .3f * hash2(cx, cy, 940 + l)); if (d < d1) { d1 = d; id = hash2(cx, cy, 943 + l); } }
            float in = 1 - sst(.82f, 1, d1), dome = sqrtf(fmaxf(0, 1 - d1 * d1)); c = .40f + id * .34f + (fine - .5f) * .2f; const float hu = fmodf(id * 17.3f, 1), wm = hu > .7f ? .16f : hu < .25f ? -.05f : .03f; r += (c * (1.02f + wm) - r) * in; g += (c - g) * in; b += (c * (.97f - wm) - b) * in; h += in * dome * (l ? 3.2f : 1.6f); if (d1 > 1) { float s = 1 - .35f * (1 - sst(1, 1.35f, d1)); r *= s; g *= s; b *= s; } }
        return (Mat){h * .6f, r, g, b, 0}; }
    case TX_ROCK: {                                                 // Fels: Schichtung, Risse
        float w = fbm(fu, fv, 4, 6, 950), cr = 1 - sst(0, .02f, fabsf(fbm(fu, fv, 3, 7, 955) - .5f)), c2 = 1 - sst(0, .012f, fabsf(fbm(fu, fv, 7, 5, 960) - .5f)); cr = fmaxf(cr, c2 * .6f); float ly = fbm(fu, fv, 8, 3, 963); h = w * 4.5f + ly * 1.5f + fine * .9f - cr * 1.8f; r = g = b = (.52f + (w - .5f) * .5f + (fine - .5f) * .22f + (ly - .5f) * .2f) * (1 - .5f * cr); break; }
    case TX_BARK: {                                                 // Rinde: längs aufgerissene Platten
        float w = (fbm(fu, fv, 8, 4, 970) - .5f) * .16f, x = fu + w, f = stretch(x - floorf(x), fv, 14, 5, 971) * .6f + stretch(x - floorf(x), fv, 34, 9, 972) * .4f, cr = 1 - sst(.36f, .5f, f); h = f * 5 + fine * 1.2f - cr * 1.5f; r = g = b = (.5f + (f - .5f) * .6f + (fine - .5f) * .3f) * (1 - .55f * cr); break; }
    case TX_CLAY: {                                                 // Lehmputz: Kellenstriche, Strohhalme, Haarrisse
        float w = fbm(fu, fv, 5, 5, 980), cr = 1 - sst(0, .009f, fabsf(fbm(fu, fv, 4, 6, 985) - .5f)); cr *= sst(.5f, .6f, fbm(fu, fv, 3, 2, 988)); float sc = scratches(fu, fv, 41), chip = sst(.66f, .7f, fbm(fu, fv, 6, 5, 990)); h = w * 2 + fine * .7f - cr * 1.3f + sc * .4f - chip * 1.2f; r = g = b = (.52f + (w - .5f) * .3f + (fine - .5f) * .16f + sc * .1f) * (1 - .4f * cr) * (1 - .2f * chip); break; }
    case TX_WOOD: {                                                 // Holz: Maserung längs v, Fugen
        float w = (fbm(fu, fv, 3, 3, 1000) - .5f) * .1f, x = fu + w; x -= floorf(x); float f = stretch(x, fv, 90, 3, 1001) * .5f + stretch(x, fv, 220, 5, 1002) * .3f + stretch(x, fv, 480, 9, 1003) * .2f, cr = sst(.74f, .8f, stretch(x, fv, 60, 7, 1004)); h = f * 1.5f - cr * 1.2f; r = g = b = (.5f + (f - .5f) * .5f + (n - .5f) * .3f) * (1 - .5f * cr); break; }
    case TX_STRAW: {                                                // Stroh: lange Halme in Lagen
        float ly = fmodf(fv * 7 + fbm(fu, fv, 24, 2, 1010) * .5f, 1), f = stretch(fu, fv, 150, 6, 1011) * .5f + stretch(fu, fv, 330, 11, 1012) * .5f; h = f * 3 + ly * 1.5f; r = g = b = (.3f + f * .45f) * (.55f + .6f * ly); break; }
    case TX_SOIL: {                                                 // Erde unter Bäumen: Humus, Nadeln, Zweige, Blattreste
        float cl = fbm(fu, fv, 22, 4, 1040), wet = fbm(fu, fv, 3, 3, 1044); c = .15f + cl * .17f + (fine - .5f) * .16f; c *= .8f + wet * .4f; r = c * 1.22f; g = c * .92f; b = c * .64f; h = cl * 4 + fine;
        for (int l = 0; l < 5; l++) { static const int NN[5] = {13, 21, 64, 83, 107}; const int N = NN[l]; float X = fu * N, Y = fv * N; int xi = X, yi = Y;      // l = 0: Zweige, 1: Blätter, sonst Nadeln
            for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
                int cx = (xi + i + N) % N, cy = (yi + j + N) % N; float q = hash2(cx, cy, 1050 + l); if (q > (l == 0 ? .38f : l == 1 ? .3f : .8f)) continue;
                float a = hash2(cx, cy, 1056 + l) * 2 * PI, dx = X - xi - i - hash2(cx, cy, 1062 + l), dy = Y - yi - j - hash2(cx, cy, 1068 + l), al = dx * cosf(a) + dy * sinf(a), pe = -dx * sinf(a) + dy * cosf(a), t = hash2(cx, cy, 1074 + l), k;
                if (l == 1) { float w = .21f * sinf(clampf(al / .62f, 0, 1) * PI); if (al < 0 || al > .62f) continue; k = 1 - sst(w * .85f, w + .01f, fabsf(pe)); float v = 1 - .3f * (1 - sst(0, .02f, fabsf(pe))); c = (.24f + .2f * t) * v; r += (c * 1.5f - r) * k; g += (c * (.8f + .35f * t) - g) * k; b += (c * .45f - b) * k; h += k * 1.6f; continue; }
                pe += l ? 0 : .05f * sinf(al * 9 + q * 40); if (al < 0 || al > .95f) continue; k = 1 - sst(l ? .025f : .03f, l ? .06f : .055f, fabsf(pe));
                float rd = 1 - pe * pe * (l ? 200 : 260); c = l ? .22f + .26f * t : (.24f + .12f * t) * clampf(rd, .4f, 1); r += (c * 1.3f - r) * k; g += (c * (l ? .92f : 1) - g) * k; b += (c * (l ? .6f : .8f) - b) * k; h += k * (l ? 1.1f : 3);
            } }
        return (Mat){h * .5f, r, g, b, 0}; }
    case TX_WATER: h = fbm(fu, fv, 5, 5, 1020) * 14 + (1 - fabsf(fbm(fu, fv, 7, 4, 1025) * 2 - 1)) * 6; r = g = b = clampf(h / 20, 0, 1); break;
    case 7: {                                                       // Nahdetail Stein: Sandkörner, Poren
        float g1 = fbm(fu, fv, 64, 4, 7), p = sst(.6f, .75f, fbm(fu, fv, 40, 3, 8)), q = sst(.62f, .7f, fbm(fu, fv, 90, 2, 9));
        h = g1 * .9f - p * .7f + q * .4f; r = g = b = .5f + (g1 - .5f) * .55f - p * .12f + q * .08f + (hash2(fu * TS, fv * TS, 5) - .5f) * .05f; break; }
    case 8: {                                                       // Nahdetail Metall: Schliff, Haarkratzer
        float br = stretch(fu, fv, 512, 14, 2) * .6f + stretch(fu, fv, 1024, 30, 3) * .4f, sc = scratches(fu, fv, 17) * .6f + scratches(fv, fu, 18) * .4f, g1 = fbm(fu, fv, 64, 4, 4);
        h = br * .25f + g1 * .3f - sc * .4f; r = g = b = .5f + (br - .5f) * .22f + (g1 - .5f) * .18f + sc * .28f; break; }
    default: {                                                      // Feinstruktur für Figuren, Waffe, Kisten
        float br = stretch(fu, fv, 256, 20, 2), sc = scratches(fu, fv, 99), wear = sst(.58f, .66f, fbm(fu, fv, 5, 6, 97)), s = fminf(edge(u, 64), edge(v + 20, 64));
        h = sst(.2f, .7f, s) * .8f + n * .3f + fine * .3f - sc * .5f - wear * .3f;
        r = g = b = (.5f + (n - .5f) * .2f + (br - .5f) * .1f + (fine - .5f) * .12f + sc * .2f - wear * .1f) * (.6f + .4f * sst(.1f, .7f, s)); }
    }
    return (Mat){h, r, g, b, e};
}
static gboolean no_tex;
static void load_models(void), load_labels(void);
static void make_texture(int t) {
    Mat *m = g_new(Mat, TS * TS);
    {
        #pragma omp parallel for schedule(dynamic, 8)
        for (int y = 0; y < TS; y++) for (int x = 0; x < TS; x++) m[y * TS + x] = material(t, (x + .5f) / TS, (y + .5f) / TS);
        Tex *o = mip[t][0] = g_new(Tex, TS * TS);
        #define HH(a, b) m[((b) & (TS - 1)) * TS + ((a) & (TS - 1))].h
        #pragma omp parallel for schedule(static)
        for (int y = 0; y < TS; y++) for (int x = 0; x < TS; x++) {
            Mat *q = &m[y * TS + x];
            float l = 1 + .5f * (HH(x, y + 1) - HH(x, y - 1)) + .3f * (HH(x + 1, y) - HH(x - 1, y));
            l = 1 + (l - 1) * (TS / 640.f); l = clampf(l, .4f, 1.7f); l += (1 - l) * q->e;
            o[y * TS + x] = (Tex){clampf(q->r * l, 0, 1) * 255, clampf(q->g * l, 0, 1) * 255, clampf(q->b * l, 0, 1) * 255, q->e * 255};
        }
        if (t == TX_WATER)                                          // Wasser: Neigung in x und y statt Farbe
            for (int y = 0; y < TS; y++) for (int x = 0; x < TS; x++) o[y * TS + x] = (Tex){clampf(128 + (HH(x - 1, y) - HH(x + 1, y)) * 700, 0, 255), clampf(128 + (HH(x, y - 1) - HH(x, y + 1)) * 700, 0, 255), m[y * TS + x].g * 255, 0};
        #undef HH
        if (t == 7 || t == 8 || (t >= TX_ROCK && t <= TX_STRAW)) {                                               // Detail auf Mittelwert 128 bringen, damit es nur strukturiert
            double sum = 0; for (int i = 0; i < TS * TS; i++) sum += o[i].g;
            float k = 128 / (sum / (TS * TS));
            for (int i = 0; i < TS * TS; i++) { int v = MIN(255, o[i].g * k); o[i].r = o[i].g = o[i].b = v; }
        }
        for (int k = 1; k < MIPS; k++) {
            int n = TS >> k; Tex *s = mip[t][k - 1], *d = mip[t][k] = g_new(Tex, n * n);
            for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
                Tex *a = &s[y * 2 * n * 2 + x * 2], *b = a + n * 2;
                #define AV(c) (a[0].c + a[1].c + b[0].c + b[1].c + 2) / 4
                d[y * n + x] = (Tex){AV(r), AV(g), AV(b), AV(e)};
                #undef AV
            }
        }
    }
    g_free(m);
}
static float lodbias = .7f;
static inline int lod(float texels) {                               // passende Mip-Stufe zur Pixelgröße
    int k = 0; texels *= lodbias;
    while (texels > 1.41f && k < MIPS - 1) { texels *= .5f; k++; }
    return k;
}
static inline Tex sample(int t, int k, float u, float v) {          // bilinear
    int n = TS >> k, a = (int)(u * n * 256) - 128, b = (int)(v * n * 256) - 128, m = n - 1;
    guint32 fx = a & 255, fy = b & 255; int x0 = (a >> 8) & m, y0 = ((b >> 8) & m) * n, x1 = (x0 + 1) & m, y1 = (((b >> 8) + 1) & m) * n;
    const guint32 *p = (const guint32 *)mip[t][k];
    guint32 A = p[y0 + x0], B = p[y0 + x1], C = p[y1 + x0], D = p[y1 + x1], M = 0xff00ff;
    #define MIX(P, Q, f) (((P) * (256 - (f)) + (Q) * (f)) >> 8 & M)
    guint32 lo = MIX(MIX(A & M, B & M, fx), MIX(C & M, D & M, fx), fy), hi = MIX(MIX(A >> 8 & M, B >> 8 & M, fx), MIX(C >> 8 & M, D >> 8 & M, fx), fy);
    #undef MIX
    return (Tex){lo & 255, hi & 255, lo >> 16, hi >> 16};
}
/* Bombenplätze A und B, mit cairo als Schablone vorgezeichnet */
#define DS 512
static guint8 decal[2][DS][DS], sitec[MXH][MXW];
static void make_decals(void) {
    for (int k = 0; k < 2; k++) {
        cairo_surface_t *q = cairo_image_surface_create(CAIRO_FORMAT_A8, DS, DS); cairo_t *c = cairo_create(q); const char *t = k ? "B" : "A"; cairo_text_extents_t e;
        cairo_scale(c, DS / 2., DS / 2.); cairo_set_line_width(c, .07); cairo_arc(c, 1, 1, .88, 0, 2 * PI); cairo_stroke(c); cairo_set_line_width(c, .02); cairo_arc(c, 1, 1, .78, 0, 2 * PI); cairo_stroke(c);
        cairo_select_font_face(c, "sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD); cairo_set_font_size(c, 1.2); cairo_text_extents(c, t, &e);
        cairo_move_to(c, 1 - e.width / 2 - e.x_bearing, 1 - e.height / 2 - e.y_bearing); cairo_show_text(c, t); cairo_surface_flush(q);
        guint8 *d = cairo_image_surface_get_data(q); int st = cairo_image_surface_get_stride(q);
        for (int y = 0; y < DS; y++) for (int x = 0; x < DS; x++) decal[k][y][x] = d[y * st + x] * sst(.3f, .44f, fbm((float)x / DS, (float)y / DS, 12, 6, 5) + .02f);   // abgenutzt
        cairo_destroy(c); cairo_surface_destroy(q);
    }
}
static void make_sites(void) { memset(sitec, 0, sizeof sitec); for (int k = 0; k < 2; k++) for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) sitec[(int)SITES[k][1] + j][(int)SITES[k][0] + i] = k + 1; }
static inline Tex paint_site(Tex c, float x, float y) {
    int k = sitec[(int)y][(int)x] - 1; float u = (x - SITES[k][0] + 1) * DS / 2, v = (y - SITES[k][1] + 1) * DS / 2;
    if (u < 0 || v < 0 || u >= DS || v >= DS) return c;
    int a = decal[k][(int)v][(int)u] * 240 >> 8;
    return (Tex){c.r + ((c.r / 3 + 160 - c.r) * a >> 8), c.g + ((c.g / 3 + 70 - c.g) * a >> 8), c.b + ((c.b / 3 + 10 - c.b) * a >> 8), c.e};
}
static void make_light(void) {                                       // Lichtkarte der Halle, einmal je Größe
    static gboolean ok[MXH * LM][MXW * LM];
    static int done = -1; if (done == cur_size) return;
    done = cur_size; memset(ok, 0, sizeof ok); memset(lm, 0, sizeof lm); memset(lamp, 0, sizeof lamp); NL = G_N_ELEMENTS(BL); const int gx = (MW - BW) / 2, gy = (MH - BH) / 2;
    for (int i = 0; i < NL; i++) { lights[i] = BL[i]; lights[i].x += gx; lights[i].y += gy; }
    for (int r = 0; r < MIN(cur_size, 2); r++) for (int k = 0; k < 14; k++) {      // Umgang: je vier Lampen oben und unten, drei links und rechts; breite Umgänge haben zwei Ringe
        const int ex = cur_size == 1 ? gx / 2 : gx * (r ? 7 : 2) / 10, ey = cur_size == 1 ? gy / 2 : gy * (r ? 7 : 2) / 10;
        int a = k < 8 ? ex + (k % 4) * (MW - 2 * ex - 1) / 3 : k & 1 ? MW - 1 - ex : ex, b = k < 8 ? (k < 4 ? ey : MH - 1 - ey) : ey + ((k - 8) / 2 + 1) * (MH - 2 * ey - 1) / 4, X = 0, Y = 0, bd = 999;
        for (int j = 1; j < MH - 1; j++) for (int i = 1; i < MW - 1; i++) { int e = (i - a) * (i - a) + (j - b) * (j - b); if (!solid(i, j) && e < bd) { bd = e; X = i; Y = j; } }
        if (NL < NLAMP) lights[NL++] = k % 3 == 1 ? (Light){X, Y, .3f, .65f, 1} : k % 3 ? (Light){X, Y, .9f, .85f, .75f} : (Light){X, Y, 1, .62f, .3f};
    }
    for (int i = 0; i < NL; i++) lamp[lights[i].y][lights[i].x] = i + 1;
    for (int y = 0; y < MH * LM; y++) for (int x = 0; x < MW * LM; x++) {
        if (solid(x / LM, y / LM)) continue;
        ok[y][x] = TRUE;
        float c[3] = {.10f, .115f, .15f}, fx = (x + .5f) / LM, fy = (y + .5f) / LM;
        for (int i = 0; i < NL; i++) {
            float lx = lights[i].x + .5f, ly = lights[i].y + .5f, d2 = (lx - fx) * (lx - fx) + (ly - fy) * (ly - fy), vis = 0;
            if (d2 > 90) continue;
            for (int k = 0; k < 4; k++) vis += clear_line(lx + (k & 1 ? .2f : -.2f), ly + (k & 2 ? .2f : -.2f), fx, fy) * .25f;
            float in = 1.5f * vis / (1 + .32f * d2);
            c[0] += lights[i].r * in; c[1] += lights[i].g * in; c[2] += lights[i].b * in;
        }
        memcpy(lm[y][x], c, sizeof c);
    }
    for (int pass = 0; pass < 3; pass++) {                          // Licht in Wandtexel ausdehnen
        static gboolean o2[MXH * LM][MXW * LM]; memcpy(o2, ok, sizeof ok);
        for (int y = 0; y < MH * LM; y++) for (int x = 0; x < MW * LM; x++) if (!ok[y][x]) {
            float c[3] = {0}; int n = 0;
            for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
                int a = x + i, b = y + j;
                if (a < 0 || b < 0 || a >= MW * LM || b >= MH * LM || !ok[b][a]) continue;
                for (int k = 0; k < 3; k++) c[k] += lm[b][a][k];
                n++;
            }
            if (n) { for (int k = 0; k < 3; k++) lm[y][x][k] = c[k] / n; o2[y][x] = TRUE; }
        }
        memcpy(ok, o2, sizeof ok);
    }
}
static void make_world(void) {
    int first = cur_map; make_decals(); load_models(); load_labels(); set_grid(MAP_HALL); make_light();
    set_map(first);
}
static void light_out(float x, float y, float *o);
static inline void light_at(float x, float y, float *o) {
    float X = x, Y = y;
    if (OUTSIDE) light_out(x, y, o); else {
    x = clampf(x * LM - .5f, 0, MW * LM - 1.01f); y = clampf(y * LM - .5f, 0, MH * LM - 1.01f);
    int xi = x, yi = y; float fx = x - xi, fy = y - yi;
    float a = (1 - fx) * (1 - fy), b = fx * (1 - fy), c = (1 - fx) * fy, d = fx * fy;
    for (int k = 0; k < 3; k++) o[k] = lm[yi][xi][k] * a + lm[yi][xi + 1][k] * b + lm[yi + 1][xi][k] * c + lm[yi + 1][xi + 1][k] * d; }
    if (blast_t > 0) { float d2 = (X - blast_x) * (X - blast_x) + (Y - blast_y) * (Y - blast_y), in = blast_t * blast_p / (1 + d2); o[0] += in; o[1] += in * .65f; o[2] += in * .3f; }
}

/* Zweite, viel feinere Texturschicht für die Nähe (rund 10 000 Bildpunkte je Wandbreite) */
static inline Tex detail(Tex c, int t, float texels, float u, float v) {
    if (texels > 9 || c.e > 60) return c;
    const float S = 5; int k = lod(texels * S); if (k > 5) return c;
    int d = sample(t == 2 || t == 3 ? 8 : 7, k, u * S, v * S).g, r = c.r * d >> 7, g = c.g * d >> 7, b = c.b * d >> 7;
    return (Tex){r > 255 ? 255 : r, g > 255 ? 255 : g, b > 255 ? 255 : b, c.e};
}
/* ------------------------------------------------------------ Renderer */
static int W, H, OW, OH, ss = 1; static guint32 *fb;                // W×H wird gerechnet, OW×OH ausgegeben (ss = 2: doppelt so fein gerechnet)
static guint32 *out; static int ostride; static guint16 *lum;        /* lum: Helligkeit für die Kantensuche */ static float *zb;
static cairo_surface_t *surf; static int stride;
static float SC, HOR, cfx, cfy, crx, cry, cx0, cy0, cz0, flashl;
typedef struct { float t, u; int tex, side, k; float px, top, bot, l[3]; } Col;
static Col *cols;

static void resize(int w, int h) {
    float s = fminf(1, fminf((float)RES[cfg_res][0] / w, (float)RES[cfg_res][1] / h));
    int nw = MAX(160, (int)(w * s)), nh = MAX(100, (int)(h * s));
    int k = cfg_aa == 2 ? 2 : 1;
    if (nw == OW && nh == OH && k == ss) return;
    OW = nw; OH = nh; ss = k; W = OW * ss; H = OH * ss;
    if (surf) cairo_surface_destroy(surf);
    g_free(zb); g_free(cols); g_free(fb); g_free(lum);
    surf = cairo_image_surface_create(CAIRO_FORMAT_RGB24, OW, OH);
    out = (guint32 *)cairo_image_surface_get_data(surf); ostride = cairo_image_surface_get_stride(surf) / 4; fb = g_new(guint32, W * H); stride = W; lum = g_new(guint16, W * H);
    zb = g_new(float, W * H); cols = g_new(Col, W);
}
static inline guint32 pack(float r, float g, float b) {
    int R = r > 255 ? 255 : r, G = g > 255 ? 255 : g, B = b > 255 ? 255 : b;
    return R << 16 | G << 8 | B;
}
static inline guint32 shade(Tex t, const float *l, float d, float vg) {
    float f = 1 / (1 + d * d * .008f), fl = flashl / (1 + d * d * .6f), e = t.e / 255.f, k = (1 - e) * f;
    float fg = (1 - f) * 16;
    return pack((t.r * (e + k * (l[0] + fl)) + fg * .7f) * vg, (t.g * (e + k * (l[1] + fl * .8f)) + fg * .85f) * vg, (t.b * (e + k * (l[2] + fl * .5f)) + fg * 1.3f) * vg);
}
static void render_outside(void);
static void gl_world(void);
static void render_world(void) {
    if (gpu) { gl_world(); return; }
    if (OUTSIDE) { render_outside(); return; }
    const gboolean ultra = cfg_tex == 0;
    lodbias = (const float[]){.7f, 1, 4, 14}[cfg_tex];
    #pragma omp parallel for schedule(static) num_threads(nth)
    for (int x = 0; x < W; x++) {
        float c = (x + .5f - W * .5f) / SC, dx = cfx + crx * c, dy = cfy + cry * c;
        int side = 0, mx = 0, my = 0; Col *q = &cols[x];
        q->t = fmaxf(.02f, cast(cx0, cy0, dx, dy, 60, &side, &mx, &my));
        float hx = cx0 + dx * q->t, hy = cy0 + dy * q->t;
        q->u = side ? hx - floorf(hx) : hy - floorf(hy); q->side = side;
        char m = cmap->row[clampf(my, 0, MH - 1) == my ? my : 0][clampf(mx, 0, MW - 1) == mx ? mx : 0];
        q->tex = m == '#' ? 0 : m == 'B' ? 1 : m == 'M' ? 2 : 3;
        q->k = lod(q->px = q->t / SC * TS / sqrtf(fmaxf(.05f, fabsf(side ? dy : dx) / hypotf(dx, dy))));
        q->top = HOR - (CEIL - cz0) / q->t * SC; q->bot = HOR + cz0 / q->t * SC;
        light_at(hx - (side ? 0 : copysignf(.1f, dx)), hy - (side ? copysignf(.1f, dy) : 0), q->l);
        if (side) for (int k = 0; k < 3; k++) q->l[k] *= .82f;
    }
    #pragma omp parallel for schedule(static) num_threads(nth)
    for (int y = 0; y < H; y++) {
        float yc = y + .5f, vy = (yc / H - .5f); vy *= vy;
        gboolean fl = yc > HOR;
        float d = fabsf(yc - HOR) < .01f ? 60 : (fl ? cz0 : CEIL - cz0) * SC / fabsf(yc - HOR);
        float fpx = d / SC * TS * sqrtf(fmaxf(1, d / (fl ? cz0 : CEIL - cz0))); int fk = lod(fpx);
        guint32 *o = fb + y * stride; float *z = zb + y * W;
        for (int x = 0; x < W; x++) {
            Col *q = &cols[x]; float vx = (float)x / W - .5f, vg = 1 - .75f * (vx * vx + vy);
            if (yc >= q->top && yc < q->bot) {
                float v = (yc - q->top) / (q->bot - q->top);
                float ao = .55f + .45f * fminf(1, fminf(v, 1 - v) * 7);
                float l[3] = {q->l[0] * ao, q->l[1] * ao, q->l[2] * ao};
                o[x] = shade(ultra ? detail(sample(q->tex, q->k, q->u, v), q->tex, q->px, q->u, v) : sample(q->tex, q->k, q->u, v), l, q->t, vg); z[x] = q->t;
            } else {
                float c = (x + .5f - W * .5f) / SC, wx = cx0 + (cfx + crx * c) * d, wy = cy0 + (cfy + cry * c) * d, l[3];
                z[x] = d; light_at(wx, wy, l);
                int ix = clampf(wx, 0, MW - 1), iy = clampf(wy, 0, MH - 1), li;
                float ux = wx - ix, uy = wy - iy;
                if (!fl && (li = lamp[iy][ix]) && ux > .28f && ux < .72f && uy > .28f && uy < .72f) {
                    float w = ux > .33f && ux < .67f && uy > .33f && uy < .67f ? 1 : .2f;
                    o[x] = pack((lights[li - 1].r * 150 + 105) * w, (lights[li - 1].g * 150 + 105) * w, (lights[li - 1].b * 150 + 105) * w);
                } else { Tex c = sample(fl ? 4 : 5, fk, ux, uy); if (ultra) c = detail(c, 4, fpx, ux, uy); if (fl && sitec[iy][ix]) c = paint_site(c, wx, wy); o[x] = shade(c, l, d, vg); }
            }
        }
    }
}

/* Körper aus Boxen, Kapseln und Kugeln, pro Pixel exakt geschnitten */
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"       // Prim.c wird nur bei TRI gesetzt, sonst 0
enum { BOX, CAP, SPH, TRI };
typedef struct { int k; V3 a, b; float r; float cr, cg, cb, e; V3 c; } Prim;       // c: dritte Ecke bei TRI
typedef struct { V3 ro; float fx, fy, rx, ry, hor; float l[3]; float hurt, ts; } Frame;

static gboolean studio;                                             // Auswahlbildschirm: festes Licht statt Hallenlicht
static Frame world_frame(float x, float y, float z, float yaw) {
    float c = cosf(yaw), s = sinf(yaw), dx = cx0 - x, dy = cy0 - y; Frame f = {.ts = 1.6f};
    f.ro = v3(dx * c + dy * s, -dx * s + dy * c, cz0 - z);
    f.fx = cfx * c + cfy * s; f.fy = -cfx * s + cfy * c; f.rx = crx * c + cry * s; f.ry = -crx * s + cry * c; f.hor = HOR;
    if (studio) { f.l[0] = f.l[1] = 1.02f; f.l[2] = 1.08f; return f; }
    light_at(x, y, f.l);
    float fl = flashl / (1 + (dx * dx + dy * dy) * .5f);
    f.l[0] += fl + .12f; f.l[1] += fl * .8f + .12f; f.l[2] += fl * .5f + .12f;
    return f;
}
static inline V3 vmul(V3 a, float k) { return v3(a.x * k, a.y * k, a.z * k); }
static inline V3 cross(V3 a, V3 b) { return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static inline V3 norm(V3 a) { return vmul(a, 1 / sqrtf(dot(a, a) + 1e-12f)); }
static inline float hit_prim(const Prim *p, V3 ro, V3 rd, V3 *n) {
    if (p->k == BOX) {
        float t0 = -1e9f, t1 = 1e9f; int ax = 0; float sg = 1;
        const float *o = &ro.x, *d = &rd.x, *a = &p->a.x, *b = &p->b.x;
        for (int i = 0; i < 3; i++) {
            float iv = 1 / (fabsf(d[i]) < 1e-7f ? 1e-7f : d[i]), u = (a[i] - o[i]) * iv, v = (b[i] - o[i]) * iv, s = -1;
            if (u > v) { float w = u; u = v; v = w; s = 1; }
            if (u > t0) { t0 = u; ax = i; sg = s; }
            if (v < t1) t1 = v;
        }
        if (t0 > t1 || t0 < 0) return -1;
        *n = v3(ax == 0 ? sg : 0, ax == 1 ? sg : 0, ax == 2 ? sg : 0);
        return t0;
    }
    if (p->k == TRI) {                                              // dünne Fläche, von beiden Seiten sichtbar
        V3 e1 = sub(p->b, p->a), e2 = sub(p->c, p->a), h = cross(rd, e2), s = sub(ro, p->a); float det = dot(e1, h); if (fabsf(det) < 1e-12f) return -1;
        float iv = 1 / det, u = dot(s, h) * iv; if (u < 0 || u > 1) return -1;
        V3 q = cross(s, e1); float v = dot(rd, q) * iv; if (v < 0 || u + v > 1) return -1;
        V3 nn = norm(cross(e1, e2)); *n = dot(nn, rd) > 0 ? vmul(nn, -1) : nn; return dot(e2, q) * iv;
    }
    float rr2 = dot(rd, rd); V3 oa = sub(ro, p->a), c = p->a; float t;
    if (p->k == CAP) {
        V3 ba = sub(p->b, p->a);
        float bb = dot(ba, ba), bd = dot(ba, rd), bo = dot(ba, oa), ro2 = dot(rd, oa), oo = dot(oa, oa);
        float A = bb * rr2 - bd * bd, B = bb * ro2 - bo * bd, C = bb * oo - bo * bo - p->r * p->r * bb, h = B * B - A * C;
        if (h < 0) return -1;
        float y;
        if (A > 1e-9f) {
            t = (-B - sqrtf(h)) / A; y = bo + t * bd;
            if (y > 0 && y < bb) {
                float s = y / bb, ir = 1 / p->r;
                *n = v3((oa.x + t * rd.x - ba.x * s) * ir, (oa.y + t * rd.y - ba.y * s) * ir, (oa.z + t * rd.z - ba.z * s) * ir);
                return t;
            }
        } else y = bd < 0 ? bb : 0;
        if (y > 0) { c = p->b; oa = sub(ro, c); }
    }
    float B = dot(rd, oa), C = dot(oa, oa) - p->r * p->r, h = B * B - rr2 * C;
    if (h < 0) return -1;
    t = (-B - sqrtf(h)) / rr2;
    float ir = 1 / p->r;
    *n = v3((oa.x + t * rd.x) * ir, (oa.y + t * rd.y) * ir, (oa.z + t * rd.z) * ir);
    return t;
}
static void gl_prims(const Prim *ps, int n, const Frame *f);
static void draw_prims(const Prim *ps, int n, const Frame *f) {
    if (gpu) { gl_prims(ps, n, f); return; }
    for (int i = 0; i < n; i++) {
        const Prim *p = &ps[i];
        float r = p->k == BOX ? 0 : p->r; V3 b = p->k == SPH ? p->a : p->b;
        float lo[3] = {fminf(p->a.x, b.x) - r, fminf(p->a.y, b.y) - r, fminf(p->a.z, b.z) - r};
        float hi[3] = {fmaxf(p->a.x, b.x) + r, fmaxf(p->a.y, b.y) + r, fmaxf(p->a.z, b.z) + r};
        if (p->k == TRI) { const float *w = &p->c.x; for (int c = 0; c < 3; c++) { lo[c] = fminf(lo[c], w[c]); hi[c] = fmaxf(hi[c], w[c]); } }
        float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f, cd[8], cs[8], cz[8]; int behind = 0; const float NR = .004f;
        #define EXT(d, s, z) do { float d_ = (d), sx = W * .5f + (s) / d_ * SC, sy = f->hor - (z) / d_ * SC; x0 = fminf(x0, sx); x1 = fmaxf(x1, sx); y0 = fminf(y0, sy); y1 = fmaxf(y1, sy); } while (0)
        for (int c = 0; c < 8; c++) {
            float x = (c & 1 ? hi[0] : lo[0]) - f->ro.x, y = (c & 2 ? hi[1] : lo[1]) - f->ro.y; cz[c] = (c & 4 ? hi[2] : lo[2]) - f->ro.z; cd[c] = x * f->fx + y * f->fy; cs[c] = x * f->rx + y * f->ry;
            if (cd[c] < NR) behind++; else EXT(cd[c], cs[c], cz[c]);
        }
        if (behind == 8) continue;
        if (behind) for (int c = 0; c < 8; c++) for (int b = 1; b < 8; b *= 2) if (!(c & b) && (cd[c] < NR) != (cd[c | b] < NR)) {      // Kanten an der Kameraebene abschneiden, statt das ganze Bild abzusuchen
            float k = (NR - cd[c]) / (cd[c | b] - cd[c]); EXT(NR, cs[c] + (cs[c | b] - cs[c]) * k, cz[c] + (cz[c | b] - cz[c]) * k);
        }
        #undef EXT
        int ax = clampf(x0, 0, W), bx = clampf(x1 + 1, 0, W), ay = clampf(y0, 0, H), by = clampf(y1 + 1, 0, H);
        if (ax >= bx || ay >= by) continue;
        #pragma omp parallel for schedule(static) num_threads(nth) if ((bx - ax) * (by - ay) > 6000)
        for (int y = ay; y < by; y++) {
            float dz = (f->hor - y - .5f) / SC;
            for (int x = ax; x < bx; x++) {
                float c = (x + .5f - W * .5f) / SC; V3 rd = v3(f->fx + f->rx * c, f->fy + f->ry * c, dz), nn;
                float t = hit_prim(p, f->ro, rd, &nn), *z = &zb[y * W + x];
                if (t <= .004f || t >= *z) continue;
                *z = t;
                float il = 1 / sqrtf(dot(rd, rd)), nv = fmaxf(0, -dot(nn, rd) * il);
                float df = .3f + .4f * nv + .35f * fmaxf(0, nn.z), hz = fmaxf(0, (nn.z - rd.z * il) * .6f + nv * .3f), sp = hz * hz; sp *= sp; sp *= sp; sp *= .35f;
                if (p->k == TRI) sp *= .12f;                        // Blätter und Flügel sind matt
                if (p->e < .5f) {
                    float ax2 = fabsf(nn.x), ay2 = fabsf(nn.y), az2 = fabsf(nn.z), hx = f->ro.x + rd.x * t, hy = f->ro.y + rd.y * t, hz2 = f->ro.z + rd.z * t;
                    float a = ax2 > ay2 && ax2 > az2 ? hy : hx, b = az2 >= ax2 && az2 >= ay2 ? hy : hz2;
                    float dt = sample(6, lod(t / SC * TS * f->ts), a * f->ts + 4.3f, b * f->ts + 4.3f).g / 128.f;
                    df *= dt; sp *= dt * dt;
                }
                float k = (1 - p->e) * df, hu = f->hurt * 130;
                fb[y * stride + x] = pack(255 * (p->cr * (p->e + k * f->l[0]) + sp * f->l[0] * (1 - p->e)) + hu,
                                          255 * (p->cg * (p->e + k * f->l[1]) + sp * f->l[1] * (1 - p->e)) + hu * .8f,
                                          255 * (p->cb * (p->e + k * f->l[2]) + sp * f->l[2] * (1 - p->e)) + hu * .8f);
            }
        }
    }
}
#define C_DARK .16f, .17f, .2f, 0
#define CULL 1
/* ---------------------------------------------------------- 3D-Modelle
 * In Blender gebaut (models/build_models.py) und hier fest eingebettet. */
__asm__(".section .rodata\n.balign 16\nmodels_bin:\n.incbin \"models/models.bin\"\nmodels_end:\n.byte 0\n.previous\n");
__asm__(".section .rodata\nlabels_png:\n.incbin \"models/labels.png\"\nlabels_end:\n.byte 0\n.previous\n");
extern const guint8 labels_png[] __asm__("labels_png"), labels_end[] __asm__("labels_end");
extern const guint8 models_bin[] __asm__("models_bin"), models_end[] __asm__("models_end");
enum { M_RIFLE, M_RIFLE_MAG, M_PISTOL_, M_PISTOL_MAG, M_PISTOL_MOVE, M_SMG_, M_SMG_MAG, M_SHOTGUN_, M_SHOTGUN_MOVE, M_SNIPER_, M_SNIPER_MAG, M_SNIPER_MOVE,
       M_NADE, M_C4, M_HAND_R, M_HAND_L, NBASE, NNAT = NBASE + NROB * 9,
       N_ROCK_A = NNAT, N_ROCK_B, N_ROCK_C, N_SROCK_A, N_SROCK_B, N_SROCK_C, N_CLIFF_A, N_CLIFF_B, N_SCLIFF_A, N_SCLIFF_B, N_FIR_A, N_FIR_B, N_FIR_FAR, N_PALM_A, N_PALM_B, N_CACTUS_A, N_CACTUS_B,
       N_STONES, N_GRASS, N_GRASS_B, N_BUSH, N_CABIN, N_ADOBE, N_HUT, N_CRATE, N_CRATE_S, N_BARREL, N_WOODPILE, N_FALLEN, N_STUMP, N_RUIN, N_JAR, N_BOAT, NMESH };
static const char *NATN[NMESH - NNAT] = {"rock_a", "rock_b", "rock_c", "sandrock_a", "sandrock_b", "sandrock_c", "cliff_a", "cliff_b", "sandcliff_a", "sandcliff_b", "fir_a", "fir_b", "fir_far", "palm_a", "palm_b", "cactus_a", "cactus_b",
       "stones", "grass", "grass_b", "bush", "cabin", "adobe", "hut", "crate", "crate_s", "barrel", "woodpile", "fallen", "stump", "ruin", "jar", "boat"};
enum { L_PELVIS, L_TORSO, L_HEAD, L_UPARM, L_FOREARM, L_HAND, L_THIGH, L_SHIN, L_FOOT };
static const char *MESHN[NBASE] = {"rifle", "rifle_mag", "pistol", "pistol_mag", "pistol_move", "smg", "smg_mag", "shotgun", "shotgun_move", "sniper", "sniper_mag", "sniper_move",
       "nade", "c4", "hand_r", "hand_l"}, *LIMBN[9] = {"pelvis", "torso", "head", "uparm", "forearm", "hand", "thigh", "shin", "foot"};
#define LIMB(rob, l) (NBASE + (rob) * 9 + (l))
static const struct { int body, mag, move; } GUN[NW] = {{M_RIFLE, M_RIFLE_MAG, -1}, {M_PISTOL_, M_PISTOL_MAG, M_PISTOL_MOVE}, {M_SMG_, M_SMG_MAG, -1}, {M_SHOTGUN_, -1, M_SHOTGUN_MOVE}, {M_SNIPER_, M_SNIPER_MAG, M_SNIPER_MOVE}};
typedef struct { float p[3]; gint8 n[3]; guint8 mat, c[3], ao; } MVert;
extern const guint8 nature_bin[] __asm__("nature_bin"), nature_end[] __asm__("nature_end");
typedef struct { const MVert *v; const guint32 *i; int nv, ni; } Mesh;
static Mesh mesh[NMESH];
typedef struct { V3 x, y, z, t; } Xf;                               // Spalten der Matrix und Verschiebung
typedef struct { float x, y, iz, n[3], p[3], c[3], ao; } RVert;
typedef struct { int v[3], call; short y0, y1; guint8 mat, lod; } RTri;
typedef struct { V3 u, v, n; float u0, v0, tex; int id; } Decal;       // u, v: Modellpunkt -> Bildkoordinate 0..1, n: Blickrichtung im Zeichenrahmen
typedef struct { Frame f; float sc, ts; int nd; Decal d[3]; V3 sun; float tint, ox, fogk, fogc[3]; guint8 house, moss; } RCall;
static V3 card_sun; static float card_tint;                         // Licht für Blattkarten, wird je Eckpunkt berechnet
static RVert *rv; static RTri *rt; static RCall rc_[2048]; static int nrv, nrt, nrc, caprv, caprt;

static void mesh_name(int i, char *b, int n) { if (i < NBASE) g_strlcpy(b, MESHN[i], n); else if (i >= NNAT) g_strlcpy(b, NATN[i - NNAT], n); else g_snprintf(b, n, "%s_%s", ROB[(i - NBASE) / 9].file, LIMBN[(i - NBASE) % 9]); }
static void load_models(void) {
    char mn[NMESH][20]; for (int i = 0; i < NMESH; i++) mesh_name(i, mn[i], 20);
    for (int part = 0; part < 2; part++) {
    const guint8 *d = part ? nature_bin : models_bin, *end = part ? nature_end : models_end; guint32 n; memcpy(&n, d + 4, 4); d += 8;
    for (guint32 k = 0; k < n && d < end; k++) {
        char name[17] = ""; guint32 nv, ni; memcpy(name, d, 16); memcpy(&nv, d + 16, 4); memcpy(&ni, d + 20, 4); d += 24;
        for (int i = 0; i < NMESH; i++) if (!strcmp(name, mn[i])) mesh[i] = (Mesh){(const MVert *)d, (const guint32 *)(d + nv * sizeof(MVert)), nv, ni};
        d += nv * sizeof(MVert) + ni * 4;
    }
    }
    for (int i = 0; i < NMESH; i++) if (!mesh[i].nv) g_error("Modell %s fehlt in models.bin oder nature.bin", mn[i]);
}
/* Aufgedruckte Schrift (models/build_labels.py), wird beim Zeichnen auf das Modell projiziert */
enum { A_FREDFLIX, A_KNUDDELS, NLAB, LW = 1024, LH = 320, LMIPS = 7 };          // jedes Bild LW × LH, in labels.png untereinander
enum { F_FRONT, F_BACK, F_RIGHT, F_LEFT };
static guint32 *lab[NLAB][LMIPS];
static const struct { int rob, limb, id, face; float x, y, z, hw, rot; } LAB[] = {        // Mitte, halbe Breite, Drehung in Grad
    {RO_FRED, L_TORSO, A_FREDFLIX, F_BACK, 0, 0, .364f, .068f, 0}, {RO_FRED, L_THIGH, A_KNUDDELS, F_RIGHT, .002f, 0, -.0905f, .073f, 90}, {RO_FRED, L_THIGH, A_KNUDDELS, F_FRONT, 0, 0, -.0945f, .073f, 90}};
static cairo_status_t png_mem(void *c, unsigned char *d, unsigned n) { const guint8 **p = c; if (n > (gsize)(labels_end - *p)) return CAIRO_STATUS_READ_ERROR; memcpy(d, *p, n); *p += n; return CAIRO_STATUS_SUCCESS; }
static void load_labels(void) {
    const guint8 *p = labels_png; cairo_surface_t *q = cairo_image_surface_create_from_png_stream(png_mem, &p);
    if (cairo_surface_status(q) || cairo_image_surface_get_width(q) != LW || cairo_image_surface_get_height(q) != NLAB * LH || cairo_image_surface_get_format(q) != CAIRO_FORMAT_ARGB32) g_error("labels.png ist unbrauchbar");
    int st = cairo_image_surface_get_stride(q) / 4; const guint32 *d = (const guint32 *)cairo_image_surface_get_data(q);
    for (int i = 0; i < NLAB; i++) for (int m = 0; m < LMIPS; m++) {
        int w = LW >> m, h = LH >> m; guint32 *o = lab[i][m] = g_new(guint32, w * h), *a = m ? lab[i][m - 1] : NULL;
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            if (!m) { o[y * w + x] = d[(i * LH + y) * st + x]; continue; }
            guint32 v = 0; for (int c = 0; c < 32; c += 8) { int t = 2; for (int k = 0; k < 4; k++) t += a[(y * 2 + (k >> 1)) * w * 2 + x * 2 + (k & 1)] >> c & 255; v |= (guint32)(t / 4) << c; }
            o[y * w + x] = v;
        }
    }
    cairo_surface_destroy(q);
}
/* ---------------------------------------------------------- Außenwelt
 * Himmel und ferne Landschaft als Rundbild, Boden aus gemischten Schichten, Schatten der Kulisse vorausberechnet */
typedef struct { V3 sun; float sc[3], am[3], fog[3], zen[3], fd; } Env;     // Sonne: Richtung und Farbe, Umgebungslicht, Dunst, Zenit, Dunstdichte
static const Env ENVS[NMAP] = {{.fd = 0},
    {{-.50f, -.52f, .69f}, {1.02f, .90f, .68f}, {.45f, .48f, .56f}, {.86f, .80f, .70f}, {.22f, .45f, .80f}, .010f},
    {{.52f, -.50f, .69f}, {.98f, .90f, .74f}, {.43f, .48f, .56f}, {.70f, .79f, .88f}, {.20f, .42f, .76f}, .013f},
    {{-.42f, .56f, .71f}, {1.02f, .95f, .80f}, {.46f, .52f, .59f}, {.72f, .86f, .94f}, {.12f, .42f, .82f}, .008f}};
static const Env *env = &ENVS[0];
enum { SKW = 8192, SKH = 1024, SHMAX = 1792, GWN = 1280 };
static int SHN = 1024;                                              // Schattenkarte: 32, 48 oder 56 Felder im Quadrat um die Mitte, je nach Kartengröße
#define SHX (SHN / (2.f * SHR) - MW / 2.f)
#define SHY (SHN / (2.f * SHR) - MH / 2.f)
#define GX0 (40 - MW / 2.f)                                         // Bodenkarte: 80 × 80 Felder um die Mitte
#define GY0 (40 - MH / 2.f)
#define SHR 32
static guint32 *sky; static guint8 *shsun, *shamb, *soil, (*gmix)[4];      // gmix: Gras, Kies, Wasser, Feinrauschen
static guint32 *leaf[4][7];
extern const guint8 nature_bin[] __asm__("nature_bin"), nature_end[] __asm__("nature_end"), leaves_png[] __asm__("leaves_png"), leaves_end[] __asm__("leaves_end");
__asm__(".section .rodata\n.balign 16\nnature_bin:\n.incbin \"models/nature.bin\"\nnature_end:\n.byte 0\nleaves_png:\n.incbin \"models/leaves.png\"\nleaves_end:\n.byte 0\n.previous\n");
typedef struct { int mesh; float x, y, z, yaw, sc, R, tint; guint8 house, moss; } Inst;
static Inst scn[12000]; static int ninst;
/* Wie weit sich ein Modell im Wind biegt: quadratisch und linear mit der Höhe. Häuser, Felsen und Kisten stehen fest. */
static void wind_bend(int id, float *q, float *l) {
    *q = id == N_FIR_A || id == N_FIR_B || id == N_FIR_FAR ? .024f : id == N_PALM_A || id == N_PALM_B ? .045f : 0;
    *l = id == N_GRASS || id == N_GRASS_B ? .2f : id == N_BUSH ? .1f : 0;
}
static float sway[7];                                               // für das nächste Modell: Auslenkung x, y (Modellachsen), quadratisch, linear, Flattern, Zeit, Phase

static float nfbm(float x, float y, int oct, int s) { float r = 0, a = .5f, n = 0; for (int i = 0; i < oct; i++, x = x * 2.03f + 7.1f, y = y * 2.03f + 3.7f, a *= .5f) { r += a * noise(x, y, 1 << 20, s + i); n += a; } return r / n; }
static float ridged(float x, float y, int oct, int s) { float r = 0, a = .5f, n = 0, w = 1; for (int i = 0; i < oct; i++, x = x * 2.07f + 5.3f, y = y * 2.07f + 9.1f, a *= .5f) { float v = 1 - fabsf(2 * noise(x, y, 1 << 20, s + i) - 1); v *= v * w; w = clampf(v * 1.8f, 0, 1); r += a * v; n += a; } return r / n; }
static float land(int m, float x, float y, float d) {               // Höhe der fernen Landschaft
    if (m == MAP_HILLS) return (ridged(x * .009f + 3, y * .009f + 8, 8, 200) * 78 + nfbm(x * .03f, y * .03f, 5, 230) * 9 - 7) * sst(24, 150, d);
    if (m == MAP_DESERT) {
        float w = nfbm(x * .012f, y * .012f, 3, 300) * 4, dune = powf(1 - fabsf(2 * noise(x * .021f + w, y * .012f + 4, 1 << 20, 310) - 1), 1.4f) * 7 * sst(26, 70, d), q = nfbm(x * .0085f + 9, y * .0085f, 5, 320), f = nfbm(x * .06f, y * .06f, 5, 330);
        float mesa = (sst(.55f, .575f, q + f * .03f) * 17 + sst(.6f, .62f, q + f * .03f) * 12 + f * 5 * sst(.5f, .57f, q)) * sst(90, 170, d); return dune + mesa;
    }
    float q = nfbm(x * .008f + 4, y * .008f + 1, 6, 420) - .57f; return q > 0 ? (q * 150 + ridged(x * .03f, y * .03f, 6, 430) * q * 120) * sst(80, 160, d) : -1;
}
static void land_color(int m, float h, V3 n, float x, float y, float *c) {
    float v = nfbm(x * .16f, y * .16f, 5, 500), st = 1 - n.z;
    if (m == MAP_HILLS) {
        float rock = clampf(st * 3.2f - .55f + (v - .5f), 0, 1), snow = sst(26, 34, h + v * 16 - st * 14), wood = v * .5f + .35f; const float g[3] = {.17f * wood + .05f, .28f * wood + .07f, .13f * wood + .04f}, r[3] = {.42f + v * .12f, .41f + v * .11f, .41f + v * .1f}, al = sst(15, 24, h + v * 8);
        for (int k = 0; k < 3; k++) { float a = g[k] + ((const float[]){.38f, .42f, .22f}[k] - g[k]) * al; a += (r[k] - a) * rock; c[k] = a + ((const float[]){.93f, .95f, 1}[k] - a) * snow; }
    } else if (m == MAP_DESERT) {
        float rk = sst(.12f, .4f, st) * sst(6, 10, h), ly = noise(h * 1.1f + v * 1.5f, 3, 1 << 20, 510); const float s[3] = {.90f, .70f, .46f}, r[3] = {.66f + ly * .2f, .38f + ly * .16f, .25f + ly * .1f};
        for (int k = 0; k < 3; k++) c[k] = (s[k] + (r[k] - s[k]) * rk) * (.88f + v * .24f);
    } else {
        float rk = sst(.35f, .6f, st + v * .2f), be = 1 - sst(.8f, 1.8f, h + v); const float g[3] = {.16f + v * .16f, .34f + v * .2f, .12f + v * .08f}, r[3] = {.46f, .43f, .38f}, b[3] = {.92f, .86f, .66f};
        for (int k = 0; k < 3; k++) { float a = g[k] + (r[k] - g[k]) * rk; c[k] = a + (b[k] - a) * be; }
    }
}
#define ELEV(v) ((v) * .9f / (1.0001f - (v)))                         // Zeile 0..1 -> Steigung über dem Horizont
static void make_sky(int m) {
    const Env *e = &ENVS[m]; if (!sky) sky = g_new(guint32, SKW * SKH);
    #pragma omp parallel for schedule(dynamic, 32)
    for (int i = 0; i < SKW; i++) {
        float a = (i + .5f) * 2 * PI / SKW, ca = cosf(a), sa = sinf(a); guint8 top[SKH][3]; int fill = 0;
        for (float d = 26; d < 620; d *= 1.0052f) {                 // Gelände von vorn nach hinten, wie bei Voxel-Landschaften
            float x = ca * d, y = sa * d, h = land(m, x, y, d), el = (h - .6f) / d; if (el <= 0) continue;
            int to = MIN(SKH - 1, (int)(el / (el + .9f) * SKH)); if (to <= fill) continue;
            float ep = fmaxf(.25f, d * .0035f); V3 n = v3(h - land(m, x + ep, y, d), h - land(m, x, y + ep, d), ep); float il = 1 / sqrtf(dot(n, n)), c[3], di; n = v3(n.x * il, n.y * il, n.z * il);
            land_color(m, h, n, x, y, c); di = fmaxf(0, dot(n, e->sun)); float f = 1 - expf(-d * (m == MAP_HILLS ? .0030f : .0038f));
            for (int k = 0; k < 3; k++) { float q = c[k] * (e->am[k] * (.6f + .4f * n.z) + e->sc[k] * di); c[k] = clampf(q + (e->fog[k] * .96f - q) * f, 0, 1); }
            for (; fill < to; fill++) for (int k = 0; k < 3; k++) top[fill][k] = c[k] * 255;
        }
        for (int j = 0; j < SKH; j++) {
            float c[3], t = ELEV((j + .5f) / SKH), il = 1 / sqrtf(1 + t * t); V3 r = v3(ca * il, sa * il, t * il); float g = powf(clampf(1 - r.z, 0, 1), 3.2f), sd = dot(r, e->sun), px = ca / (t + .16f), py = sa / (t + .16f);
            float cl = nfbm(px * .55f + 20, py * .55f + 20, 7, 600 + m * 20), th = m == MAP_DESERT ? .57f : .5f, dn = sst(th, th + .2f, cl) * sst(.0f, .16f, t) * (m == MAP_DESERT ? .55f : .92f);
            float lit = clampf(.5f + (cl - nfbm(px * .55f + 20 + e->sun.x * .09f, py * .55f + 20 + e->sun.y * .09f, 5, 600 + m * 20)) * 4, 0, 1), sun = sst(.99955f, .99975f, sd) * 1.5f + powf(fmaxf(0, sd), 350) * .5f + powf(fmaxf(0, sd), 14) * .2f;
            for (int k = 0; k < 3; k++) { c[k] = e->zen[k] + (e->fog[k] - e->zen[k]) * g; float w = (const float[]){.68f, .73f, .82f}[k] * (1 - lit) + (const float[]){1.02f, 1, .97f}[k] * lit; c[k] += (w - c[k]) * dn; c[k] += sun * e->sc[k] * (1 - dn * .75f); }
            int R, G, B; if (j < fill) { R = top[j][0]; G = top[j][1]; B = top[j][2]; if (j == fill - 1) { R = (R + (int)(clampf(c[0], 0, 1) * 255)) / 2; G = (G + (int)(clampf(c[1], 0, 1) * 255)) / 2; B = (B + (int)(clampf(c[2], 0, 1) * 255)) / 2; } }
            else { float ns = (hash2(i, j, 9) - .5f) / 255; R = clampf(c[0] + ns, 0, 1) * 255; G = clampf(c[1] + ns, 0, 1) * 255; B = clampf(c[2] + ns, 0, 1) * 255; }
            sky[j * SKW + i] = R << 16 | G << 8 | B;
        }
    }
}
static inline guint32 lerp4(guint32 A, guint32 B, guint32 C, guint32 D, int fx, int fy) {
    const guint32 M = 0xff00ff;
    #define MIX(P, Q, f) (((P) * (256 - (f)) + (Q) * (f)) >> 8 & M)
    guint32 lo = MIX(MIX(A & M, B & M, fx), MIX(C & M, D & M, fx), fy), hi = MIX(MIX(A >> 8 & M, B >> 8 & M, fx), MIX(C >> 8 & M, D >> 8 & M, fx), fy);
    #undef MIX
    return lo | hi << 8;
}
static inline guint32 sky_at(float u, float el) {                   // u: Azimut in Bildpunkten, el: Steigung
    float v = el / (el + .9f) * SKH - .5f; int a = (int)(u * 256) & (SKW * 256 - 1), b = clampf(v, 0, SKH - 1.01f) * 256, x = a >> 8, y = b >> 8, x1 = (x + 1) & (SKW - 1); const guint32 *p = sky + y * SKW, *q = p + SKW;
    return lerp4(p[x], p[x1], q[x], q[x1], a & 255, b & 255);
}
static void load_nature(void) {
    const guint8 *p = leaves_png; cairo_surface_t *q = cairo_image_surface_create_from_png_stream(png_mem, &p); int st = cairo_image_surface_get_stride(q) / 4;
    if (cairo_surface_status(q) || cairo_image_surface_get_width(q) != 2048 || cairo_image_surface_get_height(q) != 512 || cairo_image_surface_get_format(q) != CAIRO_FORMAT_ARGB32) g_error("leaves.png ist unbrauchbar");
    const guint32 *d = (const guint32 *)cairo_image_surface_get_data(q);
    for (int i = 0; i < 4; i++) for (int m = 0; m < 7; m++) {
        int n = 512 >> m; guint32 *o = leaf[i][m] = g_new(guint32, n * n), *a = m ? leaf[i][m - 1] : NULL;
        for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
            if (!m) { o[y * n + x] = d[y * st + i * 512 + x]; continue; }
            guint32 v = 0; for (int c = 0; c < 32; c += 8) { int t = 2; for (int k = 0; k < 4; k++) t += a[(y * 2 + (k >> 1)) * n * 2 + x * 2 + (k & 1)] >> c & 255; v |= (guint32)(t / 4) << c; }
            o[y * n + x] = v;
        }
    }
    cairo_surface_destroy(q);
}
/* Schatten eines Kulissenteils auf den Boden projizieren */
static void cast_shadow(const Inst *q) {
    const Mesh *m = &mesh[q->mesh]; float c = cosf(q->yaw) * q->sc, s = sinf(q->yaw) * q->sc, kx = -env->sun.x / env->sun.z, ky = -env->sun.y / env->sun.z;
    for (int i = 0; i < m->ni; i += 3) {
        float X[3], Y[3], U[3], V[3], hz = 0; int mat = m->v[m->i[i]].mat;
        for (int k = 0; k < 3; k++) { const MVert *v = &m->v[m->i[i + k]]; float z = fmaxf(0, v->p[2] * q->sc + q->z); hz = fmaxf(hz, z); X[k] = (q->x + v->p[0] * c - v->p[1] * s + kx * z + SHX) * SHR; Y[k] = (q->y + v->p[0] * s + v->p[1] * c + ky * z + SHY) * SHR; U[k] = v->c[0] * 2; V[k] = v->c[1] * 2; }
        float ar = (X[1] - X[0]) * (Y[2] - Y[0]) - (Y[1] - Y[0]) * (X[2] - X[0]); if (fabsf(ar) < 1e-4f || hz < .02f) continue;
        int x0 = clampf(fminf(X[0], fminf(X[1], X[2])), 0, SHN - 1), x1 = clampf(fmaxf(X[0], fmaxf(X[1], X[2])) + 1, 0, SHN - 1), y0 = clampf(fminf(Y[0], fminf(Y[1], Y[2])), 0, SHN - 1), y1 = clampf(fmaxf(Y[0], fmaxf(Y[1], Y[2])) + 1, 0, SHN - 1); float ia = 1 / ar;
        for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
            float px = x + .5f - X[0], py = y + .5f - Y[0], b = (px * (Y[2] - Y[0]) - py * (X[2] - X[0])) * ia, g = (py * (X[1] - X[0]) - px * (Y[1] - Y[0])) * ia; if (b < -.01f || g < -.01f || b + g > 1.01f) continue;
            if (mat >= 8 && mat <= 11) { int u = clampf((U[0] + (U[1] - U[0]) * b + (U[2] - U[0]) * g) / 4, 0, 127), v = clampf((V[0] + (V[1] - V[0]) * b + (V[2] - V[0]) * g) / 4, 0, 127); if (leaf[mat - 8][2][v * 128 + u] >> 24 < 110) continue; }
            shsun[y * SHN + x] = 0;
        }
    }
}
static void blur8(guint8 *d, int n, int r) {                        // zweimal Kasten: weiche Kanten
    guint8 *t = g_malloc(n * n);
    for (int pass = 0; pass < 2; pass++) {
        #pragma omp parallel for
        for (int y = 0; y < n; y++) { int s = 0; for (int x = -r; x <= r; x++) s += d[y * n + CLAMP(x, 0, n - 1)]; for (int x = 0; x < n; x++) { t[y * n + x] = s / (2 * r + 1); s += d[y * n + MIN(n - 1, x + r + 1)] - d[y * n + MAX(0, x - r)]; } }
        #pragma omp parallel for
        for (int x = 0; x < n; x++) { int s = 0; for (int y = -r; y <= r; y++) s += t[CLAMP(y, 0, n - 1) * n + x]; for (int y = 0; y < n; y++) { d[y * n + x] = s / (2 * r + 1); s += t[MIN(n - 1, y + r + 1) * n + x] - t[MAX(0, y - r) * n + x]; } }
    }
    g_free(t);
}
static float hsh(int *k) { return hash2(++*k, 17, 4711); }
static void put(int id, float x, float y, float yaw, float sc, float tint, float R) { if (ninst < (int)G_N_ELEMENTS(scn)) scn[ninst++] = (Inst){.mesh = id, .x = x, .y = y, .yaw = yaw, .sc = sc, .tint = tint, .R = R * sc, .moss = cur_map == MAP_HILLS}; }
static void make_outside(void) {
    const float area = MW * MH / (float)(BW * BH); int m = cur_map, h = m * 1000; env = &ENVS[m]; ninst = 0;
    gboolean sand = m != MAP_HILLS; const int RA = sand ? N_SROCK_A : N_ROCK_A, CL = sand ? N_SCLIFF_A : N_CLIFF_A;
    for (int k = 0; k < 3; k++) if (cmap->house[k].x) { put(N_CABIN + cmap->house[k].type, cmap->house[k].x + 1.5f, cmap->house[k].y + 1.5f, cmap->house[k].rot * PI / 2, 1, 1, 2.9f); scn[ninst - 1].house = 1; scn[ninst - 1].moss = 0; }
    for (int j = 0; j < MH; j++) for (int i = 0; i < MW; i++) {
        float x = i + .5f, y = j + .5f, a = hsh(&h) * 2 * PI, q = hsh(&h), t = .9f + .2f * hsh(&h);
        switch (cmap->row[j][i]) {
        case 'O': { float ox = i == 0 ? -.3f : i == MW - 1 ? .3f : 0, oy = j == 0 ? -.3f : j == MH - 1 ? .3f : 0; put(CL + (q > .5f), x + ox, y + oy, a, .85f + .35f * hsh(&h), t, 2.7f); break; }
        case 'R': put(RA + (int)(q * 2.99f), x, y, a, .95f + .1f * hsh(&h), t, 1.4f); break;
        case 'T': put(q > .45f ? N_FIR_A : N_FIR_B, x, y, a, .9f + .3f * hsh(&h), t, 4.8f); break;
        case 'P': put(q > .4f ? N_PALM_A : N_PALM_B, x, y, a, .92f + .2f * hsh(&h), t, 3.6f); break;
        case 'c': put(q > .45f ? N_CACTUS_A : N_CACTUS_B, x, y, a, 1, t, 2); break;
        case '#': put(N_RUIN, x, y, (int)(q * 4) * PI / 2, 1, t, 1.6f); break;
        case 'K': put(N_CRATE, x, y, 0, 1, t, 1); break;
        case 'k': put(N_CRATE_S, x, y, 0, 1, t, .6f); break;
        case 'b': put(N_BARREL, x, y, a, 1, t, .5f); break;
        case 'w': put(N_WOODPILE, x, y, 0, 1, t, 1.1f); break;
        case 'l': put(N_FALLEN, x, y, 0, 1, t, .7f); break;
        case 't': put(N_STUMP, x, y, a, 1, t, .5f); break;
        case 'j': put(N_JAR, x, y, a, 1, t, .5f); break;
        case 'B': put(N_BOAT, x, y, 0, 1, t, .8f); break;
        }
    }
    for (int k = 0; k < (m == MAP_HILLS ? 170 : m == MAP_DESERT ? 46 : 16) * (MW + MH) / (BW + BH); k++) {     // Umgebung jenseits des Randes
        float a = hsh(&h) * 2 * PI, r = 1.4f + 15 * powf(hsh(&h), 1.3f), x = MW / 2.f + cosf(a) * 40, y = MH / 2.f + sinf(a) * 40, f = fminf((MW / 2.f + r) / fabsf(x - MW / 2.f + 1e-5f), (MH / 2.f + r) / fabsf(y - MH / 2.f + 1e-5f)), q = hsh(&h), sc = .8f + .5f * hsh(&h); x = MW / 2.f + (x - MW / 2.f) * f; y = MH / 2.f + (y - MH / 2.f) * f;
        if (m == MAP_HILLS) put(q > .12f ? N_FIR_FAR : N_CLIFF_A, x, y, a * 7, sc, .85f + .3f * q, 4.8f); else if (m == MAP_DESERT) put(q > .5f ? N_SCLIFF_A + (q > .75f) : N_CACTUS_A, x, y, a * 7, q > .5f ? sc * 1.3f : sc, 1, 3); else if (r > 3) { put(RA + (int)(q * 2.99f), x, y, a * 7, sc * 1.6f, .85f, 1.4f); scn[ninst - 1].z = -.4f * sc; }      // Felsen stehen im Meer
    }
    int solidn = ninst;
    for (int k = 0; k < (m == MAP_DESERT ? 260 : 1500) * area && ninst < (int)G_N_ELEMENTS(scn) - 1; k++) {                        // Bewuchs ohne Kollision
        float x = -3 + (MW + 6) * hsh(&h), y = -3 + (MH + 6) * hsh(&h), q = hsh(&h), sc = .7f + .6f * hsh(&h); int i = floorf(x), j = floorf(y); gboolean in = i >= 0 && j >= 0 && i < MW && j < MH;
        if (in && (roofed[j][i] || water[j][i] || blocked(x, y, .12f) || site_at(x, y) >= 0)) continue;
        int u = clampf((x + GX0) * 16, 0, GWN - 1), v = clampf((y + GY0) * 16, 0, GWN - 1); const guint8 *g = gmix[v * GWN + u]; if (g[2] > 60) continue;
        if (m == MAP_DESERT) { if (q > .55f) { put(N_STONES, x, y, q * 90, sc * .8f, 1, .3f); scn[ninst - 1].tint = 1.25f; } else if (g[0] > 60 || q < .12f) put(N_GRASS, x, y, q * 90, sc, 1.2f, .5f); continue; }
        if (g[0] < 90) { if (q > .93f) put(N_STONES, x, y, q * 90, sc, 1, .3f); continue; }
        put(q > .94f ? N_BUSH : q > .6f ? N_GRASS_B : N_GRASS, x, y, q * 90, sc, .85f + .3f * hsh(&h), .6f);
    }
    memset(shsun, 255, SHN * SHN); memset(shamb, 255, SHN * SHN);
    for (int i = 0; i < ninst; i++) if (i < solidn || scn[i].mesh == N_BUSH) cast_shadow(&scn[i]);
    blur8(shsun, SHN, 1);
    for (int y = 0; y < SHN; y++) for (int x = 0; x < SHN; x++) {
        float wx = (x + .5f) / SHR - SHX, wy = (y + .5f) / SHR - SHY; int i = floorf(wx), j = floorf(wy); if (i < 0 || j < 0 || i >= MW || j >= MH) continue;
        if (blocked_at(wx, wy, .05f, .02f)) shamb[y * SHN + x] = 60; else if (roofed[j][i]) shamb[y * SHN + x] = 130;
    }
    blur8(shamb, SHN, 4);
    int *rel = g_new(int, ninst), nrel = 0; for (int i = 0; i < ninst; i++) if ((scn[i].mesh >= N_ROCK_A && scn[i].mesh <= N_SROCK_C) || (scn[i].mesh >= N_FIR_A && scn[i].mesh <= N_CACTUS_B) || scn[i].mesh == N_BUSH || scn[i].mesh == N_STUMP || scn[i].mesh == N_FALLEN) rel[nrel++] = i;
    #pragma omp parallel for schedule(dynamic, 16)
    for (int y = 0; y < SHN; y++) for (int x = 0; x < SHN; x++) {   // Erde und Streu: um Bäume, Büsche und Felsen, im Bergwald auch in Flecken dazwischen
        float wx = (x + .5f) / SHR - SHX, wy = (y + .5f) / SHR - SHY, f = nfbm(wx * 2.3f, wy * 2.3f, 4, 780 + m), v = m == MAP_HILLS ? sst(.52f, .66f, nfbm(wx * .5f, wy * .5f, 4, 790)) * .7f : 0;
        for (int e = 0; e < nrel; e++) {
            const Inst *s = &scn[rel[e]]; const int id = s->mesh; float R = id >= N_FIR_A && id <= N_FIR_FAR ? 1.5f : id == N_PALM_A || id == N_PALM_B ? 1.1f : id == N_BUSH || id == N_STUMP || id == N_FALLEN ? .75f : id == N_CACTUS_A || id == N_CACTUS_B ? .55f : id >= N_ROCK_A && id <= N_SROCK_C ? 1.05f : 0;
            if (!R) continue;
            R *= s->sc; float dx = wx - s->x, dy = wy - s->y, d = dx * dx + dy * dy; if (d > R * R * 1.7f) continue;
            v = fmaxf(v, (1 - sst(.35f, 1, sqrtf(d) / R + (f - .5f) * .9f)) * (id >= N_ROCK_A && id <= N_SROCK_C ? .7f : 1));
        }
        int i = floorf(wx), j = floorf(wy); if (i >= 0 && j >= 0 && i < MW && j < MH && (roofed[j][i] || water[j][i])) v = 0;
        soil[y * SHN + x] = clampf(v, 0, 1) * 255;
    }
    g_free(rel); blur8(soil, SHN, 1);
}
/* Bodenschichten: Gras, Kies/Weg und Wasser mit weichen, unregelmäßigen Rändern */
static void make_ground(void) {
    int m = cur_map; guint8 *w = g_malloc(GWN * GWN);
    for (int y = 0; y < GWN; y++) for (int x = 0; x < GWN; x++) { int i = floorf((x + .5f) / 16 - GX0), j = floorf((y + .5f) / 16 - GY0); w[y * GWN + x] = i < 0 || j < 0 || i >= MW || j >= MH ? (m == MAP_ISLAND ? 255 : 0) : water[j][i] ? 255 : 0; }
    guint8 *deep = g_memdup2(w, GWN * GWN); blur8(w, GWN, 5); blur8(deep, GWN, 24);
    #pragma omp parallel for
    for (int y = 0; y < GWN; y++) for (int x = 0; x < GWN; x++) {
        float wx = (x + .5f) / 16 - GX0, wy = (y + .5f) / 16 - GY0, n = nfbm(wx * .45f, wy * .45f, 5, 700 + m), f = nfbm(wx * 1.7f, wy * 1.7f, 4, 720 + m), wa = w[y * GWN + x] / 255.f + (f - .5f) * .22f, g = 0, k = 0;
        float near = 1; if (wx > 0 && wy > 0 && wx < MW && wy < MH) for (int j = MAX(0, (int)wy - 1); j <= MIN(MH - 1, (int)wy + 1); j++) for (int i = MAX(0, (int)wx - 1); i <= MIN(MW - 1, (int)wx + 1); i++) if (strchr("OR#", cmap->row[j][i])) near = fminf(near, fmaxf(0, hypotf(wx - i - .5f, wy - j - .5f) - .3f));
        if (m == MAP_DESERT) { k = sst(.56f, .66f, n) * .8f + (1 - sst(.3f, .8f, near)) * .7f; g = sst(.12f, .3f, wa) * sst(.35f, .55f, f + .1f); }
        else if (m == MAP_HILLS) { float path = fabsf(nfbm(wx * .13f + 3, wy * .13f, 2, 750) - .5f) * 7 + (f - .5f) * .7f; k = (1 - sst(.22f, .5f, path)) + (1 - sst(.2f, .7f, near)) * .6f; g = 1; }
        else { g = sst(.5f, .56f, n * .5f + (1 - deep[y * GWN + x] / 255.f) * .55f + (f - .5f) * .15f - .18f); k = (1 - sst(.2f, .6f, near)) * .4f; }
        float dp = wa < .5f ? sst(.40f, .5f, wa) * .25f : .25f + .75f * clampf(deep[y * GWN + x] / 255.f * 1.7f - .7f, 0, 1) * sst(.5f, .85f, wa);
        guint8 *o = gmix[y * GWN + x]; o[0] = clampf(g, 0, 1) * 255; o[1] = clampf(k, 0, 1) * 255; o[2] = dp * 255; o[3] = n * 255;
    }
    g_free(w); g_free(deep);
}
static inline float soil_at(float x, float y) {
    float u = (x + SHX) * SHR - .5f, v = (y + SHY) * SHR - .5f; if (u < 0 || v < 0 || u >= SHN - 1 || v >= SHN - 1) return 0;
    int i = u, j = v; float a = u - i, b = v - j; const guint8 *p = soil + j * SHN + i; return ((p[0] * (1 - a) + p[1] * a) * (1 - b) + (p[SHN] * (1 - a) + p[SHN + 1] * a) * b) / 255;
}
/* Erdbeeren in Grüppchen auf grünem Boden, Schmetterlinge an freien Stellen; eigene Zufallsfolge, damit der übrige Bewuchs gleich bleibt */
static gboolean green_at(float x, float y) {
    int i = floorf(x), j = floorf(y); if (i < 0 || j < 0 || i >= MW || j >= MH || roofed[j][i] || water[j][i] || blocked(x, y, .16f) || site_at(x, y) >= 0) return FALSE;
    for (int k = 0; k < NI; k++) if (hypotf(x - items[k].x, y - items[k].y) < .5f) return FALSE;      // Waffensockel und Vorräte bleiben frei
    const guint8 *g = gmix[(int)((y + GY0) * 16) * GWN + (int)((x + GX0) * 16)]; if (cur_map == MAP_DESERT && soil_at(x, y) > .35f && g[2] < 25) return TRUE;      // Wüste: auch auf der Erde unter den Palmen
    return g[0] > (cur_map == MAP_DESERT ? 40 : 110) && g[1] < 110 && g[2] < 25;
}
static void make_deco(void) {
    int h = cur_map * 9000 + 77; const float area = MW * MH / (float)(BW * BH); const int nb = (cur_map == MAP_DESERT ? 6 : cur_map == MAP_HILLS ? 23 : 19) * area + .5f, nf = (cur_map == MAP_DESERT ? 8 : cur_map == MAP_HILLS ? 24 : 20) * area; nberry = nfly = 0;
    for (int k = 0; k < 6000 && nberry < MIN(nb, MAXBERRY); k++) {
        float x = MW * hsh(&h), y = MH * hsh(&h); int n = 1 + 3 * hsh(&h); if (!green_at(x, y)) continue;
        for (int q = 0; q < n && nberry < MIN(nb, MAXBERRY); q++) {
            float a = q * 2.4f, r = q ? .22f + .1f * q : 0, u = x + cosf(a) * r, v = y + sinf(a) * r; gboolean ok = green_at(u, v); for (int i = 0; i < nberry && ok; i++) ok = hypotf(u - berry[i].x, v - berry[i].y) > .2f;
            float sc = 1.0f + .45f * hsh(&h); if (ok) { berry[nberry] = (Deco){u, v, sc, 0, k * 13 + q * 101 + 1, 0}; nberry++; }
        }
    }
    for (int k = 0; k < 4000 && nfly < MIN(nf, (int)G_N_ELEMENTS(fly)); k++) {
        gboolean sit = nberry && hsh(&h) < .7f; const Deco *b = sit ? &berry[(int)(hsh(&h) * nberry) % nberry] : NULL; float x = b ? b->x : 1 + (MW - 2) * hsh(&h), y = b ? b->y : 1 + (MH - 2) * hsh(&h), R = b ? (const float[]){1.3f, .8f, .5f, .35f}[k & 3] : k % 2 ? 1.3f : .8f; gboolean ok = TRUE;      // an engen Plätzen kleinere Kreise
        for (int i = 0; i < nfly && ok; i++) ok = hypotf(x - fly[i].x, y - fly[i].y) > (b ? .15f : .7f);
        for (int a = 0; a < 288 && ok; a++) { float r = R * (a / 32 + 1) / 9, u = x + cosf(a * PI / 16) * r, v = y + sinf(a * PI / 16) * r; int i = floorf(u), j = floorf(v); ok = i >= 0 && j >= 0 && i < MW && j < MH && !roofed[j][i] && !blocked(u, v, .08f); }
        if (ok) { fly[nfly] = (Deco){x, y, b ? b->sc : 1.3f, R, k * 7 + 3, sit}; nfly++; }
    }
}
static void set_map(int m) {
    static guint8 tried[NT]; static int shown = -1; if (m + NMAP * map_size == shown) return;
    shown = m + NMAP * map_size; map_gen++; clear_marks(); SHN = (const int[NSIZE]){1024, 1024, 1536, SHMAX}[map_size];
    set_grid(m); make_sites(); nberry = nfly = 0;
    if (no_tex) return;
    for (int t = 0; t < NT; t++) if (!tried[t] && ((t >= 6 && t <= 8) || (t < 6) == (m == MAP_HALL))) { make_texture(t); tried[t] = 1; }
    if (m == MAP_HALL) { make_light(); return; }
    if (!gmix) { gmix = g_malloc(GWN * GWN * 4); shsun = g_malloc(SHMAX * SHMAX); shamb = g_malloc(SHMAX * SHMAX); soil = g_malloc(SHMAX * SHMAX); load_nature(); }
    make_ground(); make_outside(); make_deco(); make_sky(m);
}
static inline void sun_at(float x, float y, float *sn, float *am) {
    float X = (x + SHX) * SHR - .5f, Y = (y + SHY) * SHR - .5f; if (X < 0 || Y < 0 || X >= SHN - 1.01f || Y >= SHN - 1.01f) { *sn = *am = 1; return; }
    int xi = X, yi = Y, o = yi * SHN + xi; float fx = X - xi, fy = Y - yi, a = (1 - fx) * (1 - fy), b = fx * (1 - fy), c = (1 - fx) * fy, d = fx * fy;
    *sn = (shsun[o] * a + shsun[o + 1] * b + shsun[o + SHN] * c + shsun[o + SHN + 1] * d) / 255; *am = (shamb[o] * a + shamb[o + 1] * b + shamb[o + SHN] * c + shamb[o + SHN + 1] * d) / 255;
}
static inline float lamp_at(float x, float y) {                     // Laterne in der Hütte
    int i = floorf(x), j = floorf(y); if (i < 0 || j < 0 || i >= MW || j >= MH || !roofed[j][i]) return 0;
    int k = roofed[j][i] - 1; float dx = x - cmap->house[k].x - 1.5f, dy = y - cmap->house[k].y - 1.5f; return .55f / (1 + .7f * (dx * dx + dy * dy));
}
static void light_out(float x, float y, float *o) {
    float sn, am, la = lamp_at(x, y); sun_at(x, y, &sn, &am);
    for (int k = 0; k < 3; k++) o[k] = env->am[k] * (.35f + .65f * am) * .95f + env->sc[k] * sn * .62f + la * (const float[]){1, .76f, .46f}[k];
}
static inline V3 vadd(V3 a, V3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline V3 xf_dir(const Xf *m, V3 p) { return vadd(vadd(vmul(m->x, p.x), vmul(m->y, p.y)), vmul(m->z, p.z)); }
static inline V3 xf_pt(const Xf *m, V3 p) { return vadd(xf_dir(m, p), m->t); }
/* Schrift eines Körperteils vorbereiten; gespiegelte linke Glieder bekommen lesbare statt spiegelverkehrte Schrift */
static void set_decals(RCall *k, int id, const Xf *m, float scale, float sgn) {
    k->nd = 0; if (id < NBASE || id >= NNAT) return;
    static const V3 N[4] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}}, R[4] = {{0, -1, 0}, {0, 1, 0}, {1, 0, 0}, {-1, 0, 0}};
    float sz = sqrtf(dot(m->z, m->z)) / scale;                      // gestreckte Glieder sollen die Schrift nicht verzerren
    for (guint i = 0; i < G_N_ELEMENTS(LAB) && k->nd < 3; i++) if (id == LIMB(LAB[i].rob, LAB[i].limb)) {
        Decal *d = &k->d[k->nd++]; float a = LAB[i].rot * PI / 180, c = cosf(a), n = sinf(a), w = .5f / LAB[i].hw, h = w * LW / LH; V3 r = vmul(R[LAB[i].face], sgn), o = v3(LAB[i].x, LAB[i].y, LAB[i].z);
        d->u = vmul(v3(r.x * c, r.y * c, n * sz), w); d->v = vmul(v3(r.x * n, r.y * n, -c * sz), h); d->u0 = .5f - dot(d->u, o); d->v0 = .5f - dot(d->v, o);
        d->n = norm(xf_dir(m, N[LAB[i].face])); d->tex = LW * w / scale; d->id = LAB[i].id;
    }
}
static Xf xf_at(V3 t, float k) { return (Xf){v3(k, 0, 0), v3(0, k, 0), v3(0, 0, k), t}; }
static Xf xf_shift(Xf m, V3 o) { m.t = xf_pt(&m, o); return m; }
static Xf xf_mul(const Xf *a, const Xf *b) { return (Xf){xf_dir(a, b->x), xf_dir(a, b->y), xf_dir(a, b->z), xf_pt(a, b->t)}; }
static Xf xf_yaw(V3 t, float a) { float c = cosf(a), s = sinf(a); return (Xf){v3(c, s, 0), v3(-s, c, 0), v3(0, 0, 1), t}; }
/* Glied von A nach B: Modell hängt mit Länge L nach -z; side = -1 spiegelt für links */
static Xf xf_limb(V3 a, V3 b, float L, V3 fwd, float side) {
    V3 d = sub(a, b); float l = sqrtf(dot(d, d)); V3 z = vmul(d, 1 / (l + 1e-6f)), x = norm(sub(fwd, vmul(z, dot(fwd, z))));
    return (Xf){x, vmul(cross(z, x), side), vmul(z, l / L), a};
}
/* Zwei-Knochen-IK: liefert Gelenk, kürzt das Ziel auf Reichweite */
static V3 ik(V3 a, V3 *t, float l1, float l2, V3 pole) {
    V3 d = sub(*t, a); float l = sqrtf(dot(d, d)), m = (l1 + l2) * .998f; V3 n = vmul(d, 1 / (l + 1e-6f));
    if (l > m) { l = m; *t = vadd(a, vmul(n, l)); }
    float q = clampf((l1 * l1 - l2 * l2 + l * l) / (2 * l), -l1, l1), h = sqrtf(fmaxf(0, l1 * l1 - q * q));
    return vadd(vadd(a, vmul(n, q)), vmul(norm(sub(pole, vmul(n, dot(pole, n)))), h));
}
/* Modell einreihen: transformieren, an der Nahebene schneiden, Rückseiten verwerfen */
static void gl_mesh(int id, const Xf *m, const Frame *f, const float *team, const float *eye);
static void draw_mesh(int id, const Xf *m, const Frame *f, const float *team, const float *eye) {
    if (gpu) { gl_mesh(id, m, f, team, eye); return; }
    const Mesh *q = &mesh[id];
    if (nrc >= (int)G_N_ELEMENTS(rc_)) return;
    if (nrv + q->nv * 2 + 64 > caprv) rv = g_renew(RVert, rv, caprv = (nrv + q->nv * 2) * 2 + 4096);
    if (nrt + q->ni + 64 > caprt) rt = g_renew(RTri, rt, caprt = (nrt + q->ni) * 2 + 4096);
    float scale = sqrtf(dot(m->x, m->x)), sgn = dot(cross(m->x, m->y), m->z) > 0 ? 1 : -1; V3 nz = vmul(m->z, 1 / dot(m->z, m->z)), nx = vmul(m->x, 1 / (scale * scale)), ny = vmul(m->y, 1 / dot(m->y, m->y));
    static float *dep; static int capd; if (q->nv > capd) dep = g_renew(float, dep, capd = q->nv);
    int base = nrv, call = nrc; RCall *rc = &rc_[nrc++]; rc->f = *f; rc->sc = SC; rc->ts = 3 / scale; set_decals(rc, id, m, scale, sgn);
    const float near = .006f;
    #define PROJ(o, D, Sd, Z) do { (o)->iz = 1 / (D); (o)->x = W * .5f + (Sd) * (o)->iz * SC; (o)->y = f->hor - (Z) * (o)->iz * SC; } while (0)
    for (int i = 0; i < q->nv; i++) {
        const MVert *s = &q->v[i]; RVert *o = &rv[base + i];
        V3 p = sub(xf_pt(m, v3(s->p[0], s->p[1], s->p[2])), f->ro), n = vadd(vadd(vmul(nx, s->n[0]), vmul(ny, s->n[1])), vmul(nz, s->n[2]));
        if (sway[2] + sway[3] > 0) {
            float h = fmaxf(0, s->p[2]), b = (sway[2] * h + sway[3]) * h * scale;
            if (s->mat >= 8 && s->mat <= 11) { float fl = sway[4] * (s->ao / 255.f - .3f) * sinf(sway[5] * 6.3f + s->p[0] * 9 + s->p[1] * 7 + h * 5 + sway[6]); b += fl; p.z += fl * .6f; }
            p.x += sway[0] * b; p.y += sway[1] * b;
        }
        float D = p.x * f->fx + p.y * f->fy, Sd = p.x * f->rx + p.y * f->ry; dep[i] = D;
        if (D > near) PROJ(o, D, Sd, p.z); else { o->x = Sd; o->y = p.z; }
        n = norm(n); o->n[0] = n.x; o->n[1] = n.y; o->n[2] = n.z; memcpy(o->p, s->p, 12);
        const float *c = s->mat == 3 ? team : s->mat == 4 ? eye : NULL;
        for (int k = 0; k < 3; k++) o->c[k] = s->c[k] * (c ? c[k] : 1); 
        o->ao = s->ao / 255.f;
        if (s->mat >= 8 && s->mat <= 11) { o->n[0] = (.42f + .58f * fabsf(dot(n, card_sun))) * (.35f + .65f * o->ao); o->c[2] *= card_tint; }
    }
    nrv += q->nv;
    for (int i = 0; i < q->ni; i += 3) {
        int v[4], n = 0, in = 0; for (int k = 0; k < 3; k++) in += dep[q->i[i + k]] > near;
        if (!in) continue;
        if (in == 3) for (; n < 3; n++) v[n] = base + q->i[i + n];
        else for (int k = 0; k < 3; k++) {
            int a = q->i[i + k], b = q->i[i + (k + 1) % 3]; gboolean ia = dep[a] > near, ib = dep[b] > near;
            if (ia) v[n++] = base + a;
            if (ia != ib) {
                int g = ia ? a : b, h = ia ? b : a; const RVert *G_ = &rv[base + g], *B_ = &rv[base + h]; RVert *o = &rv[nrv]; float t = (dep[g] - near) / (dep[g] - dep[h]);
                float gs = (G_->x - W * .5f) / SC * dep[g], gz = (f->hor - G_->y) / SC * dep[g]; *o = *G_;
                for (int j = 0; j < 3; j++) { o->n[j] += (B_->n[j] - G_->n[j]) * t; o->p[j] += (B_->p[j] - G_->p[j]) * t; }
                PROJ(o, near, gs + (B_->x - gs) * t, gz + (B_->y - gz) * t); v[n++] = nrv++;
            }
        }
        for (int k = 2; k < n; k++) {
            const RVert *a = &rv[v[0]], *b = &rv[v[k - 1]], *c = &rv[v[k]]; float ar = (b->x - a->x) * (c->y - a->y) - (b->y - a->y) * (c->x - a->x);
            int mt = q->v[q->i[i]].mat, lv = 0; gboolean card = mt >= 8 && mt <= 11; if (!card && ar * sgn * CULL <= 0) continue;
            if (fmaxf(a->x, fmaxf(b->x, c->x)) < 0 || fminf(a->x, fminf(b->x, c->x)) > W || fmaxf(a->y, fmaxf(b->y, c->y)) < 0 || fminf(a->y, fminf(b->y, c->y)) > H) continue;
            if (card) { float uv = fabsf((b->c[0] - a->c[0]) * (c->c[1] - a->c[1]) - (b->c[1] - a->c[1]) * (c->c[0] - a->c[0])) * 4 / (fabsf(ar) + 1e-3f); while (lv < 6 && uv > 2.6f) { uv *= .25f; lv++; } }      // Blattbild passend zur Größe
            rt[nrt++] = (RTri){{v[0], v[k - 1], v[k]}, call, clampf(fminf(a->y, fminf(b->y, c->y)), -9, 30000), clampf(fmaxf(a->y, fmaxf(b->y, c->y)) + 1, -9, 30000), mt, lv};
        }
    }
    #undef PROJ
}
static inline guint32 shade_mesh(const RCall *k, int mat, const float *a, int x, int y, float t) {
    /* Material: Streulicht, Glanzpunkt, Spiegelung, Nahdetail-Textur, Metall */
    static const struct { float d, s, e; int tex; gboolean metal; } M[8] = {{1, .4f, .1f, 8, 0}, {.6f, .9f, .75f, 8, 1}, {1, .1f, .015f, 7, 0}, {1, .5f, .14f, 8, 0}, {0, 0, 0, -1, 0}, {0, 0, 0, -1, 0}, {1, .3f, .07f, 8, 0}, {.4f, 1.3f, .8f, -1, 0}};
    const Frame *f = &k->f; float hu = f->hurt * 90, ao = a[9], rough = mat == 6 ? 1.6f : mat == 3 || mat >= 20 ? .18f : .75f;      // Figuren sind glatter als Waffen
    if (mat >= 20) mat = mat == 20 ? 2 : 0;                         // 20 = Haut und Stoff, 21 = glatter Lack
    if (mat == 4 || mat == 5) return pack(a[6] + hu, a[7] + hu, a[8] + hu);
    float c = (x + .5f - W * .5f) / k->sc; V3 rd = v3(f->fx + f->rx * c, f->fy + f->ry * c, (f->hor - y - .5f) / k->sc), n = norm(v3(a[0], a[1], a[2]));
    float il = 1 / sqrtf(dot(rd, rd)), nv = -dot(n, rd) * il; if (nv < 0) nv = 0;
    float rx = 2 * nv * n.x + rd.x * il, ry = 2 * nv * n.y + rd.y * il, rz = 2 * nv * n.z + rd.z * il, dt = 1;
    if (M[mat].tex >= 0) {
        float ax = fabsf(n.x), ay = fabsf(n.y), az = fabsf(n.z), s = 1 / .75f, u, v;
        if (mat == 6) { u = (a[5] + a[4] * .7f) * 2.2f; v = a[3] * .35f; }                                    // Holzmaserung längs
        else { u = ax > ay && ax > az ? a[4] * s * 2 : a[3] * s * 2; v = az >= ax && az >= ay ? a[4] * s * 2 : a[5] * s * 2; }
        dt = sample(M[mat].tex, lod(t / k->sc * TS * k->ts * .9f), u + 8, v + 8).g / 128.f; dt = 1 + (dt - 1) * rough;
    }
    float cr = a[6], cg = a[7], cb = a[8], gr = 0, gg = 0, gb = 0;             // g: Eigenleuchten der Farbe
    for (int i = 0; i < k->nd; i++) {                               // aufgedruckte Schrift
        const Decal *d = &k->d[i]; float fc = dot(n, d->n); if (fc < .2f) continue;
        V3 p = v3(a[3], a[4], a[5]); float u = dot(d->u, p) + d->u0, v = dot(d->v, p) + d->v0; if (u <= 0 || v <= 0 || u >= 1 || v >= 1) continue;
        float px = t / k->sc * d->tex; int l = 0; while (l < LMIPS - 1 && px > 1.4f) { px *= .5f; l++; }
        int w = LW >> l, h = LH >> l; float X = clampf(u * w - .5f, 0, w - 1.001f), Y = clampf(v * h - .5f, 0, h - 1.001f); int xi = X, yi = Y; float fx = X - xi, fy = Y - yi, q[4];
        const guint32 *e = lab[d->id][l] + yi * w + xi;
        for (int c_ = 0; c_ < 4; c_++) { int sh = c_ * 8; q[c_] = ((e[0] >> sh & 255) * (1 - fx) + (e[1] >> sh & 255) * fx) * (1 - fy) + ((e[w] >> sh & 255) * (1 - fx) + (e[w + 1] >> sh & 255) * fx) * fy; }
        float al = fminf(1, (fc - .2f) * 5), ia = 1 - q[3] / 255 * al; cr = cr * ia + q[2] * al * 1.12f; cg = cg * ia + q[1] * al * 1.12f; cb = cb * ia + q[0] * al * 1.12f; gr = gr * ia + q[2] * al; gg = gg * ia + q[1] * al; gb = gb * ia + q[0] * al;
    }
    float df = (.3f + .38f * nv + .4f * fmaxf(0, n.z) + .12f * fmaxf(0, -n.y)) * M[mat].d * ao * dt, fr = 1 - nv; fr *= fr; fr *= fr;
    float up = clampf((rz + .15f) * 1.4f, 0, 1), env = (.1f + .9f * up * up) * (M[mat].e + fr * (M[mat].e + .05f)) * ao * dt, hl = fmaxf(0, rx * .22f - ry * .3f + rz * .93f); hl *= hl; hl *= hl; hl *= hl; hl *= hl; hl *= hl;
    float sp = (hl * M[mat].s * dt * ao + (M[mat].metal ? 0 : env)) * 200, me = M[mat].metal ? env * 1.5f : 0;
    gr *= .34f; gg *= .34f; gb *= .34f;
    return pack((cr * (df + me) + sp) * f->l[0] + hu + gr, (cg * (df + me) + sp) * f->l[1] + hu * .8f + gg, gb + (cb * (df + me) + sp) * f->l[2] + hu * .8f);
}
static inline gboolean shade_nature(const RCall *k, int mat, const float *a, float t, int lv, guint32 *o);
static inline guint32 foggy(float r, float g, float b, float t);
static void flush_meshes(void) {
    enum { BAND = 12 };
    if (nrt) {
        #pragma omp parallel for schedule(dynamic, 1) num_threads(nth)
        for (int b0 = 0; b0 < H; b0 += BAND) {
            int b1 = MIN(H, b0 + BAND);
            for (int i = 0; i < nrt; i++) {
                const RTri *q = &rt[i]; if (q->y1 < b0 || q->y0 > b1) continue;
                const RVert *A = &rv[q->v[0]], *B = &rv[q->v[1]], *C = &rv[q->v[2]];
                float lo = fminf(A->y, fminf(B->y, C->y)), hi = fmaxf(A->y, fmaxf(B->y, C->y));
                if (hi < b0 || lo > b1) continue;
                float ar = (B->x - A->x) * (C->y - A->y) - (B->y - A->y) * (C->x - A->x), ia = 1 / ar;
                if (fabsf(ar) < 1e-7f) continue;
                float xl = fminf(A->x, fminf(B->x, C->x)), xh = fmaxf(A->x, fmaxf(B->x, C->x));
                /* baryzentrische Koordinaten: w = w0 + dx * x + dy * y */
                float bx = (C->y - A->y) * ia, by = -(C->x - A->x) * ia, cx = -(B->y - A->y) * ia, cy = (B->x - A->x) * ia;
                for (int y = MAX(b0, (int)floorf(clampf(lo - .5f, 0, H))); y < b1 && y + .5f <= hi + .001f; y++) {
                    float py = y + .5f - A->y, l = xl - .5f, r = xh - .5f, w0b = by * py - bx * (A->x - .5f), w0c = cy * py - cx * (A->x - .5f);
                    /* Spanne aus den drei Halbebenen b >= 0, c >= 0, b + c <= 1 */
                    #define HALF(k, d) do { float K = (k), D = (d); if (fabsf(K) < 1e-9f) { if (D < 0) r = l - 2; } else { float X = -D / K; if (K > 0) l = fmaxf(l, X); else r = fminf(r, X); } } while (0)
                    HALF(bx, w0b); HALF(cx, w0c); HALF(-bx - cx, 1 - w0b - w0c);
                    #undef HALF
                    if (r < 0 || l > W || r < l) continue;
                    int x0 = (int)ceilf(clampf(l, 0, W)), x1 = (int)floorf(clampf(r, -1, W - 1)); float *z = zb + y * W; guint32 *o = fb + y * stride;
                    for (int x = x0; x <= x1; x++) {
                        float wb = w0b + bx * x, wc = w0c + cx * x, wa = 1 - wb - wc, iz = wa * A->iz + wb * B->iz + wc * C->iz, t = 1 / iz;
                        if (t >= z[x] || iz <= 0) continue;
                        wa *= A->iz * t; wb *= B->iz * t; wc *= C->iz * t;
                        if (q->mat >= 8 && q->mat <= 11) {
                            float v[10]; v[0] = wa * A->n[0] + wb * B->n[0] + wc * C->n[0]; v[9] = wa * A->ao + wb * B->ao + wc * C->ao; for (int k = 0; k < 3; k++) v[6 + k] = wa * A->c[k] + wb * B->c[k] + wc * C->c[k];
                            if (shade_nature(&rc_[q->call], q->mat, v, t, q->lod, &o[x])) z[x] = t;
                            continue;
                        }
                        float v[10]; const float *a = A->n, *b = B->n, *c = C->n;
                        for (int k = 0; k < 10; k++) v[k] = wa * a[k] + wb * b[k] + wc * c[k];
                        if (q->mat >= 8 && q->mat < 20) { if (shade_nature(&rc_[q->call], q->mat, v, t, q->lod, &o[x])) z[x] = t; continue; }
                        z[x] = t; guint32 px = shade_mesh(&rc_[q->call], q->mat, v, x, y, t); o[x] = t > 3 && OUTSIDE && !studio ? foggy(px >> 16 & 255, px >> 8 & 255, px & 255, t) : px;
                    }
                }
            }
        }
    }
    nrv = nrt = nrc = 0;
}
/* Mündungsfeuer: weicher, gezackter Lichtfleck, wird nach allem anderen addiert */
typedef struct { float x, y, d, r; } Glow;
static Glow glows[16]; static int nglow;
#include "gpu.c"
static void add_glow(const Frame *f, V3 p, float r) {
    V3 q = sub(p, f->ro); float D = q.x * f->fx + q.y * f->fy; if (D < .02f || nglow == 16) return;
    glows[nglow++] = (Glow){W * .5f + (q.x * f->rx + q.y * f->ry) / D * SC, f->hor - q.z / D * SC, D - r * .3f, r / D * SC};
}
static void draw_glows(void) {
    if (gpu) { gl_glows(); return; }
    for (int i = 0; i < nglow; i++) {
        Glow *g = &glows[i]; float ph = now_t * 37;
        for (int y = MAX(0, (int)(g->y - g->r)); y < MIN(H, g->y + g->r); y++) for (int x = MAX(0, (int)(g->x - g->r)); x < MIN(W, g->x + g->r); x++) {
            float dx = (x - g->x) / g->r, dy = (y - g->y) / g->r, r = sqrtf(dx * dx + dy * dy);
            if (r >= 1 || g->d > zb[y * W + x]) continue;
            float st = .45f + .55f * powf(fabsf(cosf(atan2f(dy, dx) * 2.5f + ph)), 3), k = clampf((st - r) / st, 0, 1), c = expf(-r * r * 22); k = k * k * .9f + c * 1.3f + (1 - r) * (1 - r) * .12f;
            guint32 *o = &fb[y * stride + x]; *o = pack((*o >> 16 & 255) + 255 * k, (*o >> 8 & 255) + 190 * k, (*o & 255) + 90 * k * k);
        }
    }
    nglow = 0;
}
static const float WHITE3[3] = {1, 1, 1};
/* Kulisse: Blattkarten mit Durchsicht, Fels, Rinde, Lehm, Holz, Stroh. FALSE = Bildpunkt bleibt frei */
static inline float fog_of(float t) { float q = t * env->fd; return 1 - expf(-q * sqrtf(q) * 1.6f - q * .35f); }
static inline float ipow2(float x, int n) { while (n-- > 0) x *= x; return x; }       // x hoch 2^n
static inline float fatan2(float y, float x) {                      // Näherung, Fehler unter 0,01 Grad reicht für Spiegelungen
    float a = fabsf(x), b = fabsf(y), t = fminf(a, b) / (fmaxf(a, b) + 1e-20f), s = t * t, r = ((-.0464964749f * s + .15931422f) * s - .327622764f) * s * t + t; if (b > a) r = PI / 2 - r; if (x < 0) r = PI - r; return y < 0 ? -r : r;
}
static inline guint32 foggy(float r, float g, float b, float t) { float f = fog_of(t); return pack(r + (env->fog[0] * 255 - r) * f, g + (env->fog[1] * 255 - g) * f, b + (env->fog[2] * 255 - b) * f); }
static inline float grey(int t, float px, float u, float v) { return sample(t, lod(px), u - floorf(u), v - floorf(v)).g / 128.f; }
static inline gboolean shade_nature(const RCall *k, int mat, const float *a, float t, int lv, guint32 *o) {
    if (mat <= 11) {
        int w = 512 >> lv; float X = clampf(a[6] / 255 * w - .5f, 0, w - 1.001f), Y = clampf(a[7] / 255 * w - .5f, 0, w - 1.001f); int xi = X, yi = Y; const guint32 *e = leaf[mat - 8][lv] + yi * w + xi;
        guint32 q = lerp4(e[0], e[1], e[w], e[w + 1], (X - xi) * 256, (Y - yi) * 256); int al = q >> 24; if (al < (lv > 2 ? 80 : 120)) return FALSE;
        float i = 255.f / al * a[8] * (1 / 127.5f), ao = a[9], sn = a[0], fl = flashl * .45f / (1 + t * t * .6f); const float *f = k->fogc, g = k->fogk;       // Licht kommt fertig aus den Eckpunkten
        *o = pack((q >> 16 & 255) * i * (env->am[0] * ao + env->sc[0] * sn + fl) * g + f[0], (q >> 8 & 255) * i * .93f * (env->am[1] * ao + env->sc[1] * sn + fl * .8f) * g + f[1], (q & 255) * i * 1.05f * (env->am[2] * ao + env->sc[2] * sn + fl * .5f) * g + f[2]); return TRUE;
    }
    V3 n = norm(v3(a[0], a[1], a[2])); float ao = a[9], cr = a[6], cg = a[7], cb = a[8], nl = dot(n, k->sun), sn, am = ao, lamp = 0;
    {
        float ax = fabsf(n.x), ay = fabsf(n.y), az = fabsf(n.z), x = a[3], y = a[4], z = a[5], px = t / SC * TS, d = 1;
        switch (mat) {
        case 12: {                                                  // Fels: zwei Richtungen überblenden, damit keine Naht entsteht
            float s = .62f, wx = ax * ax * ax * ax, wy = ay * ay * ay * ay, wz = az * az * az * az, w = wx + wy + wz, r = 0; x += k->ox; y += k->ox * .7f;
            if (wx > .15f * w) r += wx * grey(TX_ROCK, px * s, y * s, z * s); else w -= wx;
            if (wy > .15f * w) r += wy * grey(TX_ROCK, px * s, x * s, z * s); else w -= wy;
            if (wz > .15f * w) r += wz * grey(TX_ROCK, px * s, x * s, y * s); else w -= wz;
            d = r / w; if (px < 2.5f) d *= grey(7, px * 2.2f, (az > .7f || ax <= ay ? x : y) * 2.2f, (az > .7f ? y : z) * 2.2f);
            if (k->moss) { float g = sst(.35f, .8f, n.z + (d - 1) * .5f) * .75f; cr += (78 - cr) * g; cg += (98 - cg) * g; cb += (42 - cb) * g; }
            break; }
        case 13: { float an = atan2f(y, x) * .32f; d = az > .8f ? grey(TX_WOOD, px, x, y) : grey(TX_BARK, px * 1.3f, an * 2, z * .8f); break; }       // Rinde rund um den Stamm
        case 18: { gboolean lx = ax <= ay || (az > .9f && ax < .05f); d = grey(TX_WOOD, px * 1.4f, ((lx ? y : x) + z) * 1.7f, (lx ? x : y) * .55f + (int)(z * 6.67f) * .37f + (lx ? 0 : .5f)); break; }
        case 19: { float q = z * 9 + (ax > ay ? y : x) * 1.5f; d = (.72f + .45f * (q - floorf(q))) * grey(TX_BARK, px * .8f, (ax > ay ? y : x) * .8f + .5f, z * .8f); break; }     // Palme: Ringe
        case 14: d = grey(TX_CLAY, px * .8f, (ax > ay ? y : x) * .8f + .5f, (az > .75f ? (ax > ay ? x : y) : z) * .8f + .5f); break;
        case 15: d = az > .45f ? grey(TX_WOOD, px * 1.5f, x * 1.5f + .3f, y * .6f) : grey(TX_WOOD, px * 1.5f, (ax > ay ? y : x) * 1.5f + .3f, z * .6f); break;
        case 16: d = grey(TX_STRAW, px * .9f, (ax > ay ? y : x) * .9f, z * .8f); break;
        case 17: d = 1 + (grey(7, px * 1.5f, (ax > ay ? y : x) * 1.5f, z * 1.5f) - 1) * .6f; break;
        }
        cr *= d * k->tint; cg *= d * k->tint; cb *= d * k->tint; sn = fmaxf(0, nl) * (.45f + .55f * ao);
        if (k->house) {
            x = a[3]; y = a[4]; z = a[5];
            if ((z < 1.24f && fabsf(x) < 1.47f && fabsf(y) < 1.47f) || (z < 2 && n.x * x + n.y * y < 0 && fabsf(x) < 1.5f && fabsf(y) < 1.5f)) { sn = 0; am *= .72f; float h = 1.05f - z, dd = x * x + y * y + h * h; lamp = 1.05f / (1 + .6f * dd) * ao; }
        }
        am *= .72f + .28f * n.z;
    }
    float fl = flashl / (1 + t * t * .6f);
    *o = foggy(cr * (env->am[0] * am * 1.05f + env->sc[0] * sn + lamp + fl), cg * (env->am[1] * am * 1.05f + env->sc[1] * sn + lamp * .74f + fl * .8f), cb * (env->am[2] * am * 1.05f + env->sc[2] * sn + lamp * .42f + fl * .5f), t); return TRUE;
}
static void draw_scenery(void) {
    static int ord[G_N_ELEMENTS(scn)]; static float key[G_N_ELEMENTS(scn)]; int n = 0; float tw = W * .5f / SC, q = sqrtf(1 + tw * tw);
    for (int i = 0; i < ninst; i++) {
        const Inst *s = &scn[i]; float dx = s->x - cx0, dy = s->y - cy0, d = dx * cfx + dy * cfy, l = fabsf(dx * crx + dy * cry); gboolean small = s->mesh >= N_STONES && s->mesh <= N_BUSH;
        if (d < -s->R || l - s->R * q > d * tw || (small && d > (zoom ? 22 : 13) * (.6f + s->sc * .4f)) || n >= (int)G_N_ELEMENTS(rc_) - 40) continue;
        int k = n++; while (k > 0 && key[k - 1] > d) { key[k] = key[k - 1]; ord[k] = ord[k - 1]; k--; }     // vorn zuerst: verdeckte Punkte entfallen
        key[k] = d; ord[k] = i;
    }
    for (int i = 0; i < n; i++) {
        const Inst *s = &scn[ord[i]]; float c = cosf(s->yaw), v = sinf(s->yaw), dx = cx0 - s->x, dy = cy0 - s->y; Frame f = {.ts = 1, .hor = HOR};
        f.ro = v3(dx * c + dy * v, -dx * v + dy * c, cz0 - s->z); f.fx = cfx * c + cfy * v; f.fy = -cfx * v + cfy * c; f.rx = crx * c + cry * v; f.ry = -crx * v + cry * c;
        Xf m = xf_at(v3(0, 0, 0), s->sc); int id = s->mesh; if (key[i] > 10 && (id == N_FIR_A || id == N_FIR_B)) id = N_FIR_FAR;
        for (int k = 0; k < 3; k++) f.l[k] = env->am[k] + env->sc[k] * .5f;
        card_sun = v3(env->sun.x * c + env->sun.y * v, -env->sun.x * v + env->sun.y * c, env->sun.z); card_tint = s->tint; int call = nrc;
        float wx, wy; wind_at(s->x, s->y, &wx, &wy); sway[0] = wx * c + wy * v; sway[1] = -wx * v + wy * c; wind_bend(id, &sway[2], &sway[3]); sway[4] = sway[3] > 0 ? .02f : .05f; sway[5] = wind_t(); sway[6] = s->x * 1.7f + s->y * 2.3f;
        draw_mesh(id, &m, &f, WHITE3, WHITE3); sway[2] = sway[3] = 0; if (nrc == call) break;
        RCall *r = &rc_[call]; r->sun = card_sun; float fk = fog_of(fmaxf(0, key[i])); r->fogk = 1 - fk; for (int k = 0; k < 3; k++) r->fogc[k] = env->fog[k] * 255 * fk; r->tint = s->tint; r->house = s->house; r->moss = s->moss; r->ox = fmodf(s->x * 3.7f + s->y * 1.3f, 5) + 5;
    }
    flush_meshes();
}
static inline void sampf(int t, float px, float x, float y, float s, float *c) { x *= s; y *= s; Tex q = sample(t, lod(px * s), x - floorf(x), y - floorf(y)); c[0] = q.r; c[1] = q.g; c[2] = q.b; }
static guint32 ground_px(float x, float y, float d, float fpx, float dx, float dy) {      // dx, dy: Blickstrahl je Tiefeneinheit
    static const float SAND[NMAP][3] = {{0}, {1.02f, .84f, .60f}, {.8f, .74f, .62f}, {1.12f, 1.04f, .84f}}, GRS[NMAP][3] = {{0}, {1.0f, 1.0f, .8f}, {.92f, 1, .82f}, {1.05f, 1.12f, .8f}}, GRV[NMAP][3] = {{0}, {1.18f, .92f, .68f}, {.92f, .86f, .76f}, {1.1f, 1.04f, .9f}};
    float U = clampf((x + GX0) * 16 - .5f, 0, GWN - 1.01f), V = clampf((y + GY0) * 16 - .5f, 0, GWN - 1.01f), g[4], c[3], q[3], sn, am; int ui = U, vi = V; float fu = U - ui, fv = V - vi; const guint8 *p = gmix[vi * GWN + ui], *r = p + GWN * 4;
    for (int k = 0; k < 4; k++) g[k] = ((p[k] * (1 - fu) + p[k + 4] * fu) * (1 - fv) + (r[k] * (1 - fu) + r[k + 4] * fu) * fv) / 255;
    const int m = cur_map; float wet = g[2]; const float s = .42f;
    if (wet > .92f) { c[0] = c[1] = c[2] = 90; goto light; }        // tiefes Wasser: Grund ist unsichtbar
    if (g[0] < .99f) { sampf(TX_SAND, fpx, x, y, s, c); for (int k = 0; k < 3; k++) c[k] *= SAND[m][k]; } else c[0] = c[1] = c[2] = 128;
    if (g[0] > .01f) { sampf(TX_GRASS, fpx, x, y, s * 1.2f, q); float w = clampf((g[0] - .5f) * 1.6f + .5f + (q[1] - 100) * .006f * (1 - fabsf(2 * g[0] - 1)), 0, 1); for (int k = 0; k < 3; k++) c[k] += (q[k] * GRS[m][k] - c[k]) * w; }
    if (g[1] > .02f) { sampf(TX_GRAVEL, fpx, x, y, s * 1.1f, q); float w = clampf(g[1] * 1.5f - .25f + (q[1] - 120) * .008f * (1 - fabsf(2 * g[1] - 1)), 0, 1); for (int k = 0; k < 3; k++) c[k] += (q[k] * GRV[m][k] - c[k]) * w; }
    static const float SOI[NMAP][3] = {{0}, {1.08f, 1.08f, 1.12f}, {1, 1, 1}, {1.08f, 1.08f, 1.1f}}; float so = soil_at(x, y);
    if (so > .01f) { sampf(TX_SOIL, fpx, x, y, s * 1.15f, q); float w = clampf((so - .5f) * 1.7f + .5f + (q[0] - 75) * .006f * (1 - fabsf(2 * so - 1)), 0, 1) * clampf(so * 8, 0, 1), dk = 1 - .22f * so * so; for (int k = 0; k < 3; k++) c[k] = (c[k] + (q[k] * SOI[m][k] - c[k]) * w) * dk; }
    { float n = grey(TX_ROCK, fpx * .057f, x * .057f, y * .057f) * .3f + .55f + g[3] * .3f, rx = x * .8f - y * .6f, ry = x * .6f + y * .8f, n2 = grey(TX_ROCK, fpx * .19f, rx * .19f, ry * .19f) - 1, dr = (g[3] - .5f) * .5f; n *= 1 + n2 * .22f; c[0] *= n * (1 + dr * .22f); c[1] *= n; c[2] *= n * (1 - dr * .3f); }      // großflächige Unterschiede verbergen die Kachelung: hell und trocken, dunkel und feucht
    int ix = floorf(x), iy = floorf(y); if (ix >= 0 && iy >= 0 && ix < MW && iy < MH && sitec[iy][ix]) { Tex e = paint_site((Tex){fminf(c[0], 255), fminf(c[1], 255), fminf(c[2], 255), 0}, x, y); c[0] = e.r; c[1] = e.g; c[2] = e.b; }
light:
    sun_at(x, y, &sn, &am); const float la = lamp_at(x, y), fl = flashl / (1 + d * d * .6f); float li[3]; for (int k = 0; k < 3; k++) li[k] = env->am[k] * am + env->sc[k] * sn * .8f + (la + fl) * (const float[]){1, .76f, .46f}[k];
    if (blast_t > 0) { float d2 = (x - blast_x) * (x - blast_x) + (y - blast_y) * (y - blast_y), in = blast_t * blast_p * .6f / (1 + d2); li[0] += in; li[1] += in * .65f; li[2] += in * .3f; }
    if (wet > .01f) {                                               // Wasser: Wellen, Spiegelung des Himmels, Tiefe, Schaum am Ufer
        static const float DEEP[3] = {6, 62, 104}, SHAL[3] = {58, 176, 176}, OAS[3] = {26, 84, 78}; float w1[3], w2[3], T = now_t; const gboolean isl = m == MAP_ISLAND;
        sampf(TX_WATER, fpx, x + T * .06f, y + T * .035f, .55f, w1); sampf(TX_WATER, fpx, x - T * .045f + 3, y + T * .05f, .21f, w2);
        float nx = (w1[0] - 128) * .0022f + (w2[0] - 128) * .0032f, ny = (w1[1] - 128) * .0022f + (w2[1] - 128) * .0032f, dz = -cz0 / d, il = 1 / sqrtf(dx * dx + dy * dy + dz * dz); V3 v = v3(dx * il, dy * il, dz * il), N = norm(v3(nx, ny, 1)); float vn = -dot(v, N); V3 R = v3(v.x + 2 * vn * N.x, v.y + 2 * vn * N.y, fabsf(v.z + 2 * vn * N.z));
        float fr = 1 - clampf(vn, 0, 1); fr = .03f + .8f * fr * fr * fr * fr * fr; float hz = hypotf(R.x, R.y) + 1e-5f; guint32 sk = sky_at(SKW + fatan2(R.y, R.x) * (SKW / (2 * PI)), fminf(R.z / hz, 20)); float gl = fmaxf(0, dot(R, env->sun)); { float g5 = ipow2(gl, 5); gl = ipow2(g5, 3) * 260 * sn + g5 * 22 * sn; }
        float surf_ = sst(.10f, .27f, wet), dp = clampf((wet - .25f) / .75f, 0, 1), cl = clampf(.42f + dp * 1.1f, 0, 1), wave = sinf(T * .9f + g[3] * 9 + (w2[2] - 128) * .02f) * .035f, foam = isl ? (1 - sst(0, .045f, fabsf(wet - .17f - wave))) * .75f + (1 - sst(0, .03f, fabsf(wet - .245f - wave * .5f))) * .4f : (1 - sst(0, .03f, fabsf(wet - .2f))) * .1f; foam *= sst(95, 150, w1[2] + (w2[2] - 128) * .5f);
        for (int k = 0; k < 3; k++) {
            float wc = isl ? SHAL[k] + (DEEP[k] - SHAL[k]) * sst(0, .9f, dp) : OAS[k], under = c[k] * (1 - .35f * sst(0, .12f, wet)), b = under + (wc - under) * cl; b *= li[k]; b += ((sk >> (16 - k * 8) & 255) - b) * fr + gl * env->sc[k];
            float dry = c[k] * (1 - .35f * sst(0, .12f, wet)) * li[k]; c[k] = dry + (b - dry) * surf_; c[k] += (245 * li[k] * .8f - c[k]) * clampf(foam, 0, 1);
        }
    } else for (int k = 0; k < 3; k++) c[k] *= li[k];
    return foggy(c[0], c[1], c[2], d);
}
static void render_outside(void) {
    lodbias = (const float[]){.7f, 1, 3, 8}[cfg_tex];
    #pragma omp parallel for schedule(static) num_threads(nth)
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) zb[y * W + x] = 1e9f;
    draw_scenery();
    for (int x = 0; x < W; x++) { float c = (x + .5f - W * .5f) / SC, dx = cfx + crx * c, dy = cfy + cry * c; float a = atan2f(dy, dx); if (a < 0) a += 2 * PI; cols[x].u = a * (SKW / (2 * PI)) - .5f + SKW; cols[x].t = 1 / hypotf(dx, dy); }
    #pragma omp parallel for schedule(dynamic, 8) num_threads(nth)
    for (int y = 0; y < H; y++) {
        float k = (y + .5f - HOR) / SC, d = k > 1e-5f ? cz0 / k : 1e8f, fpx = d / SC * TS * sqrtf(fmaxf(1, d / cz0)); guint32 *o = fb + y * stride; float *z = zb + y * W;
        for (int x = 0; x < W; x++) {
            if (d < 1500) { if (d >= z[x]) continue; float c = (x + .5f - W * .5f) / SC, dx = cfx + crx * c, dy = cfy + cry * c; z[x] = d; o[x] = ground_px(cx0 + dx * d, cy0 + dy * d, d, fpx, dx, dy); }
            else if (z[x] > 1e8f) o[x] = sky_at(cols[x].u, fmaxf(0, -k * cols[x].t));
        }
    }
}
/* Schatten einer Figur: weicher, länglicher Fleck in Richtung weg von der Sonne */
static void figure_shadow(float x, float y, float z) {
    float sn, am; sun_at(x, y, &sn, &am); if (sn < .1f) return;
    float kx = -env->sun.x / env->sun.z, ky = -env->sun.y / env->sun.z, ax = x + kx * z, ay = y + ky * z, bx = kx * .82f, by = ky * .82f, bb = bx * bx + by * by, x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    for (int i = 0; i < 8; i++) { float px = ax + (i & 1 ? bx : 0) + (i & 2 ? .3f : -.3f) - cx0, py = ay + (i & 1 ? by : 0) + (i & 4 ? .3f : -.3f) - cy0, d = px * cfx + py * cfy; if (d < .15f) { if (d < -.5f && hypotf(px, py) > 1.5f) return; x0 = 0; x1 = W; y1 = H; d = .15f; } float sx = W * .5f + (px * crx + py * cry) / d * SC, sy = HOR + cz0 / d * SC; x0 = fminf(x0, sx); x1 = fmaxf(x1, sx); y0 = fminf(y0, sy); y1 = fmaxf(y1, sy); }
    int X0 = clampf(x0, 0, W), X1 = clampf(x1 + 1, 0, W), Y0 = clampf(fmaxf(y0, HOR + 1), 0, H), Y1 = clampf(y1 + 1, 0, H);
    #pragma omp parallel for schedule(static) num_threads(nth) if ((X1 - X0) * (Y1 - Y0) > 6000)
    for (int j = Y0; j < Y1; j++) {
        float d = cz0 * SC / (j + .5f - HOR);
        for (int i = X0; i < X1; i++) {
            if (fabsf(zb[j * W + i] - d) > 1e-3f * d) continue;
            float c = (i + .5f - W * .5f) / SC, px = cx0 + (cfx + crx * c) * d - ax, py = cy0 + (cfy + cry * c) * d - ay, t = clampf((px * bx + py * by) / bb, 0, 1), r = hypotf(px - bx * t, py - by * t), w = t > .72f ? .09f : .17f + .05f * sinf(t * 4), k = (1 - sst(w * .55f, w * 1.25f, r)) * .52f * sn; if (k <= 0) continue;
            guint32 q = fb[j * stride + i]; int f = 256 * (1 - k); fb[j * stride + i] = ((q & 0xff00ff) * f >> 8 & 0xff00ff) | ((q & 0xff00) * f >> 8 & 0xff00);
        }
    }
}
static void draw_gun(int w, const Xf *m, const Frame *f) {          // komplette Waffe ohne Animation
    draw_mesh(GUN[w].body, m, f, WHITE3, WHITE3);
    if (GUN[w].mag >= 0) draw_mesh(GUN[w].mag, m, f, WHITE3, WHITE3);
    if (GUN[w].move >= 0) draw_mesh(GUN[w].move, m, f, WHITE3, WHITE3);
}
static void draw_bomb_model(float x, float y, float z, float yaw, gboolean blink) {
    Frame f = world_frame(x, y, z, yaw); Xf m = xf_at(v3(0, 0, 0), 1); draw_mesh(M_C4, &m, &f, WHITE3, WHITE3);
    Prim p = {SPH, v3(.055f, .075f, .047f), v3(0, 0, 0), .009f, blink ? 1 : .25f, .05f, .03f, blink ? 1 : .2f}; draw_prims(&p, 1, &f);
}
static gboolean visible(float x, float y, float R);
static void draw_bombs(void) {
    gboolean bv = visible(bomb.x, bomb.y, .2f);
    if (bomb.state == B_LYING && bv) draw_bomb_model(bomb.x, bomb.y, .12f + sinf(now_t * 2) * .03f, now_t, fmodf(now_t, 1) < .5f);
    if (bomb.state == B_PLANTED && bv) draw_bomb_model(bomb.x, bomb.y, 0, 1, bomb.beep > .06f + .8f * bomb.t / BOMB_TIME * .7f);
    for (int i = 0; i < NNADE; i++) if (nades[i].on && visible(nades[i].x, nades[i].y, .1f)) {
        Nade *n = &nades[i]; Frame f = world_frame(n->x, n->y, n->z, n->x * 9 + n->y * 7);
        float a = (n->x + n->y) * 6, c = cosf(a), q = sinf(a); Xf m = {v3(c, 0, q), v3(0, 1, 0), v3(-q, 0, c), v3(0, 0, 0)}; draw_mesh(M_NADE, &m, &f, WHITE3, WHITE3);
        Prim p[] = {{SPH, v3(-q * .068f, 0, c * .068f), v3(0, 0, 0), .01f, 1, .3f, .1f, fmodf(n->fuse, .3f) < .15f ? 1 : .1f}};
        draw_prims(p, 1, &f);
    }
}
typedef struct { int gun; float x, y, z, yaw, v, walk, flash, hurt; gboolean reload; const float *eye, *body; int rob; } Bot;
static const float PCOL[MAXP][3] = {{.15f, .45f, 1}, {.15f, .8f, .25f}, {.95f, .8f, .1f}, {.75f, .2f, .9f}, {.1f, .85f, .85f}, {1, .35f, .6f}, {.9f, .9f, .9f}, {.55f, .35f, .15f}};
static void draw_bot(const Bot *q) {
    Frame f = world_frame(q->x, q->y, q->z, q->yaw); f.hurt = fmaxf(0, q->hurt); f.ts = 1;
    for (int k = 0; k < 3; k++) f.l[k] = f.l[k] * 1.1f + .06f;
    const float sp = fminf(1, q->v / 2), ln = q->rob == RO_FRED ? .26f + .05f * sp : 0, sw = sinf(q->walk) * (ln ? .09f : .12f) * sp, z = fabsf(cosf(q->walk)) * .018f * sp - .008f * sp - (ln ? .016f : 0), idle = sinf(now_t * 1.8f + q->x) * .003f;
    const float tw = .3f, rl = q->reload ? -.06f : 0, rc = q->flash > 0 ? -.025f : 0; const V3 X = v3(1, 0, 0);
    #define MESH(id, m) do { Xf m_ = (m); draw_mesh(id, &m_, &f, q->body, q->eye); } while (0)
    Xf torso = xf_yaw(v3(.004f, 0, .413f + z + idle), tw); torso.z = v3(.06f * sp, 0, 1);         // beim Laufen leicht vorgebeugt
    V3 neck = v3(.012f + .015f * sp, 0, .663f + z + idle * 1.5f);
    if (ln) {                                                       // Fred geht unter dem Serverschrank gebückt: Rumpf nach vorn, Kopf vorgestreckt
        const float c = cosf(ln), s = sinf(ln); Xf a = {v3(c, 0, -s), v3(0, 1, 0), v3(s, 0, c), torso.t}, b = xf_yaw(v3(0, 0, 0), .16f);
        torso = xf_mul(&a, &b); neck = xf_pt(&a, v3(.05f, 0, .243f)); neck.z += idle * .5f;
    }
    MESH(LIMB(q->rob, L_PELVIS), xf_yaw(v3(0, 0, .37f + z), -sw * .8f)); MESH(LIMB(q->rob, L_TORSO), torso); MESH(LIMB(q->rob, L_HEAD), xf_yaw(neck, sinf(now_t * .9f + q->y) * .06f));
    for (int s = -1; s <= 1; s += 2) {                              // Beine
        float ph = s * -sw, lift = fmaxf(0, -s * cosf(q->walk)) * .06f * sp; V3 hip = v3(0, s * ROB[q->rob].hip, .365f + z), an = v3(ph - .005f, s * (ROB[q->rob].hip + .002f), .05f + lift), kn = ik(hip, &an, .175f, .155f, X);
        MESH(LIMB(q->rob, L_THIGH), xf_limb(hip, kn, .175f, X, s)); MESH(LIMB(q->rob, L_SHIN), xf_limb(kn, an, .155f, X, s));
        float a = -lift * 6, c = cosf(a), n = sinf(a); MESH(LIMB(q->rob, L_FOOT), ((Xf){v3(c, 0, n), v3(0, s, 0), v3(-n, 0, c), an}));
    }
    V3 g = v3(.1f + rc + (ln ? .04f : 0), .072f, .505f + z + rl + idle); Xf gun = xf_at(g, .5f); if (q->reload) { gun.x = v3(.46f, 0, .19f); gun.z = v3(-.19f, 0, .46f); }
    V3 grip = xf_pt(&gun, v3(0, .01f, -.08f)), fore = xf_pt(&gun, v3(q->reload ? .17f : fminf(WP[q->gun].hand, .27f), -.01f, q->reload ? -.16f : -.05f));
    for (int s = -1; s <= 1; s += 2) {                              // Arme greifen die Waffe (IK)
        V3 sh = xf_pt(&torso, v3(0, s * ROB[q->rob].sh, .172f)), t = s > 0 ? grip : fore, el = ik(sh, &t, .15f, .17f, v3(-.25f, s * .8f, -1));
        MESH(LIMB(q->rob, L_UPARM), xf_limb(sh, el, .15f, X, s)); Xf fa = xf_limb(el, t, .17f, v3(.3f, 0, 1), s); MESH(LIMB(q->rob, L_FOREARM), fa); MESH(LIMB(q->rob, L_HAND), fa);
    }
    #undef MESH
    draw_gun(q->gun, &gun, &f);
    if (q->flash > 0) add_glow(&f, xf_pt(&gun, v3(WP[q->gun].muz + .05f, 0, .02f)), .16f);
}
/* Farbe eines Teilnehmers: Team, sonst Spielerfarbe oder Kleidung des Bots */
static const float *pcol(int i) {
    static const float TC[3][3] = {{0}, {.9f, .13f, .1f}, {.12f, .38f, 1}};
    return grp(i) ? TC[grp(i)] : is_ki(i) ? ROB[foes[i - KI]].col : PCOL[i];
}
static void draw_enemy(void) {
    static const float col[7][3] = {{.2f, .8f, 1}, {1, .12f, .08f}, {1, .6f, .1f}, {1, .85f, .2f}, {.8f, .3f, 1}, {.2f, 1, .4f}, {1, 1, 1}};
    draw_bot(&(Bot){W_RIFLE, E.x, E.y, 0, E.yaw, hypotf(E.vx, E.vy), E.walk, E.flash, E.hurt, E.reload > 0, teams ? pcol(EID) : col[E.state], pcol(EID), foe});
}
static void draw_players(void) {
    for (int i = 0; i < MAXP; i++) if (i != me && pl[i].active && pl[i].alive && visible(pl[i].x, pl[i].y, .6f)) {
        Player *q = &pl[i];
        draw_bot(&(Bot){q->weapon, q->x, q->y, q->z, q->yaw, hypotf(q->vx, q->vy), q->walk, q->flash, q->hurt, q->reload > 0, pcol(i), pcol(i), prob[i]});
    }
}
/* Nur zeichnen, was im Bild liegt und nicht komplett hinter Wänden steckt */
static gboolean visible(float x, float y, float R) {
    float dx = x - cx0, dy = y - cy0, d = dx * cfx + dy * cfy, q = fabsf(dx * crx + dy * cry), l = hypotf(dx, dy), t = W * .5f / SC;
    if (l < R + .1f) return TRUE;
    if (d < -R || q - R * sqrtf(1 + t * t) > d * t) return FALSE;
    float ox = -dy / l * R, oy = dx / l * R;
    for (int i = -2; i <= 2; i++) { float a = x + ox * i / 2, b = y + oy * i / 2; if (solid(a, b) || clear_line(cx0, cy0, a, b)) return TRUE; }
    return FALSE;
}
/* Würmer und Maden an Tannen, Palmen und Baumstümpfen. Reine Zierde: Ort und Bewegung folgen allein aus Baum und Zeit. */
static Prim bug[512]; static int nbug;
static void bug_cap(V3 a, V3 b, float r, float cr, float cg, float cb) { if (nbug < (int)G_N_ELEMENTS(bug)) bug[nbug++] = (Prim){CAP, a, b, r, cr, cg, cb, .06f}; }
static float tri(float v) { v = fmodf(v, 2); return v < 1 ? v : 2 - v; }
/* Punkt auf der Rinde in Höhe z (Welt, relativ zum Baumfuß), out = Abstand von der Rinde */
static V3 bark_pt(const Inst *s, float z, float a, float out) {
    float zl = z / s->sc, r, cx = 0, cy = 0, bq, bl, wx, wy; int id = s->mesh;
    if (id == N_PALM_A || id == N_PALM_B) { float le = id == N_PALM_A ? .5f : -.28f, h = id == N_PALM_A ? 2.7f : 2.1f, t = clampf((zl + .04f) / h, 0, 1); cx = le * powf(t, 2.2f); cy = .12f * sinf(t * 2.5f) * le; r = .13f - .06f * t + .05f * fmaxf(0, 1 - t * 8); }
    else if (id == N_STUMP) r = .165f;
    else { float h = id == N_FIR_A ? 4.6f : 3.6f; r = zl < .12f ? .17f - (zl + .05f) / .17f * .055f : .115f - .04f * (zl - .12f) / (h * .5f - .12f); }
    float c = cosf(s->yaw), v = sinf(s->yaw); r = r * s->sc + out; wind_bend(id, &bq, &bl); wind_at(s->x, s->y, &wx, &wy); bq *= zl * zl * s->sc;
    return v3((cx * c - cy * v) * s->sc + wx * bq + cosf(a) * r, (cx * v + cy * c) * s->sc + wy * bq + sinf(a) * r, z);
}
static void draw_worm(const Inst *s, int k, float h0, float h1) {
    enum { SEG = 9 }; V3 p[SEG + 1]; const float t = now_t, sp = .010f + .006f * h0, ph = h1 * 40, R = .0075f + .003f * h0; gboolean up = k == 0 && s->mesh != N_STUMP;
    for (int i = 0; i <= SEG; i++) {
        float st = i * .021f + .0035f * sinf(t * 2.6f - i * .9f + ph), w = .011f * sinf(i * 1.05f - t * 2.1f + ph);      // zieht sich zusammen und streckt sich
        if (up) { float q = t * sp * 1.6f + ph, dir = fmodf(q, 2) < 1 ? 1 : -1; p[i] = bark_pt(s, .16f + .5f * tri(q) - dir * st * .8f, h1 * 6.28f + w * 7 + st * 1.4f, R * .75f); }
        else { float rr_ = .27f + .22f * h0 + (k & 1 ? .1f : 0), a = h1 * 6.28f + (k & 1 ? 1 : -1) * (t * sp / rr_ - st / rr_); rr_ += w + .05f * sinf(a * 3 + ph); p[i] = v3(cosf(a) * rr_ * s->sc, sinf(a) * rr_ * s->sc, R * .8f + fmaxf(0, .006f * sinf(i * .9f - t * 2.6f + ph))); }
    }
    for (int i = 0; i < SEG; i++) { float e = i == 0 || i == SEG - 1 ? .68f : 1, b = i & 1 ? .93f : 1; gboolean belt = i == 2 || i == 3; bug_cap(p[i], p[i + 1], R * e * (belt ? 1.14f : 1), (belt ? .80f : .62f) * b, (belt ? .48f : .32f) * b, (belt ? .40f : .27f) * b); }
}
static void draw_maggot(V3 c, V3 dir, V3 nrm, float h) {            // Made: hell, dick, mit dunklem Kopf
    float t = now_t * (3 + 2 * h) + h * 50, l = .0085f * (1 + .35f * sinf(t)), r = .0068f + .002f * h; V3 sd = cross(nrm, dir), d = norm(vadd(dir, vmul(sd, .6f * sinf(t * .5f)))), a = vadd(c, vmul(d, -l)), b = vadd(vadd(c, vmul(d, l)), vmul(nrm, .003f * fmaxf(0, sinf(t))));
    bug_cap(a, c, r, 1.0f, .90f, .62f); bug_cap(c, b, r * .86f, 1.05f, .96f, .70f); V3 e = vadd(b, vmul(d, r * .7f)); bug_cap(e, vadd(e, vmul(d, .001f)), r * .42f, .28f, .15f, .08f);
}
static void draw_bug(float x, float y, float z) { Frame f = world_frame(x, y, z, 0); f.l[0] = f.l[0] * 1.25f + .10f; f.l[1] = f.l[1] * 1.15f + .08f; f.l[2] = f.l[2] * .95f + .05f; draw_prims(bug, nbug, &f); }
static void draw_bugs(void) {
    if (!OUTSIDE) return;
    for (int i = 0; i < ninst; i++) {
        const Inst *s = &scn[i]; const int id = s->mesh; float d = hypotf(s->x - cx0, s->y - cy0), far = zoom ? 14 : 5.5f;
        if (!(id == N_FIR_A || id == N_FIR_B || id == N_PALM_A || id == N_PALM_B || id == N_STUMP) || d > far || !visible(s->x, s->y, .75f)) continue;
        int h = i * 37 + 5000; nbug = 0;
        const float has = hsh(&h); const int nest = hsh(&h) < .35f;      // nur wenige Bäume sind befallen
        if (has < .5f) { float h0 = hsh(&h), h1 = hsh(&h); draw_worm(s, has < .2f ? 0 : 1, h0, h1); }
        for (int n = 0; n < nest; n++) {                            // ein Nest: faule Stelle in der Rinde, Maden wimmeln darauf und darunter
            float w = hsh(&h) * 1.2f + n * PI + s->yaw, z = id == N_STUMP ? .12f : .26f + .3f * hsh(&h); 
            for (int k = -1; k <= 1; k++) { V3 q = bark_pt(s, z + k * .028f, w + k * .06f, -.041f); if (nbug < (int)G_N_ELEMENTS(bug)) bug[nbug++] = (Prim){SPH, q, q, .049f - .003f * abs(k), .22f, .14f, .08f, 0}; }
            for (int k = 3; k < 8; k++) {
                float q = hsh(&h), v = hsh(&h), y = hsh(&h), t = now_t * (.25f + .3f * q) + y * 30;
                if (k < 7) { float az = w + (v - .5f) * .42f + .05f * sinf(t), zz = z + (y - .5f) * .1f + .012f * cosf(t * 1.3f); V3 c = bark_pt(s, zz, az, .009f), nr = v3(cosf(az), sinf(az), 0), tg = v3(-nr.y, nr.x, 0); float r = q * 6.28f + .8f * sinf(t * .7f); draw_maggot(c, vadd(vmul(tg, cosf(r)), v3(0, 0, sinf(r))), nr, q); }
                else { float az = w + (v - .5f) * .9f, rr_ = .22f + .14f * y; V3 c = bark_pt(s, .0f, az, rr_ - .12f); c.z = .0065f; float r = q * 6.28f + sinf(t); draw_maggot(c, v3(cosf(r), sinf(r), 0), v3(0, 0, 1), q); }
            }
        }
        if (nbug) draw_bug(s->x, s->y, s->z);
    }
}
static void bug_tri(V3 a, V3 b, V3 c, const float *q, float m, float e) { if (nbug < (int)G_N_ELEMENTS(bug)) bug[nbug++] = (Prim){TRI, a, b, 0, q[0] * m, q[1] * m, q[2] * m, e, c}; }
static void bug_sph(V3 a, float r, float cr, float cg, float cb) { if (nbug < (int)G_N_ELEMENTS(bug)) bug[nbug++] = (Prim){SPH, a, a, r, cr, cg, cb, .04f}; }
/* Erdbeerpflanze: dreiteilige Blätter, hängende Früchte mit Nüsschen, weiße Blüten */
static void draw_strawberry(const Deco *b, int lod, gboolean fruit) {         // lod 0: ganz nah mit Nüsschen, 1: nah, 2: fern, vereinfacht
    int h = b->seed; const float S = b->sc; float wx, wy; static const float GREEN[3] = {.13f, .27f, .06f}, KELCH[3] = {.20f, .36f, .09f}, WHITE[3] = {.80f, .78f, .72f}; wind_at(b->x, b->y, &wx, &wy); wx *= .05f; wy *= .05f;
    #define AT(u, w, z_) v3((cosf(a) * (u) - sinf(a) * (w)) * S + wx * (z_), (sinf(a) * (u) + cosf(a) * (w)) * S + wy * (z_), (z_) * S)
    for (int k = 0; k < 7; k++) {
        float a = k * .9f + hsh(&h) * .6f, r = .035f + .05f * hsh(&h), z = .062f + .05f * hsh(&h), m = .8f + .4f * hsh(&h); if (lod < 2) bug_cap(v3(0, 0, 0), AT(r, 0, z), .0022f * S, .42f, .50f, .20f);
        for (int j = -1; j <= 1; j++) {                             // drei Blättchen, zur Mittelrippe hin gefaltet
            float w = j * 1.25f, c = cosf(w), s = sinf(w), L = j ? .043f : .050f;
            #define LF(u, v, dz) AT(r + ((u) * c - (v) * s) * L, ((u) * s + (v) * c) * L, z + (dz) * L)
            V3 o = AT(r, 0, z), t = LF(1, 0, -.28f), md = LF(.55f, 0, .0f);
            if (lod == 2) { bug_tri(o, LF(.55f, .36f, .1f), t, GREEN, m * 1.1f, 0); bug_tri(o, LF(.55f, -.36f, .1f), t, GREEN, m * .92f, 0); continue; }
            for (int q = -1; q <= 1; q += 2) { V3 p1 = LF(.32f, q * .34f, .16f), p2 = LF(.75f, q * .36f, .06f); float mm = m * (q > 0 ? 1.1f : .92f); bug_tri(o, p1, md, GREEN, mm, 0); bug_tri(p1, p2, md, GREEN, mm, 0); bug_tri(p2, t, md, GREEN, mm, 0); }
            #undef LF
        }
    }
    for (int k = 0; k < 5; k++) {
        float a = k * 1.257f + .4f + hsh(&h) * .5f, r = .085f + .035f * hsh(&h), ripe = hsh(&h), z = .044f, cr = 1, cg = ripe > .2f ? .07f : .62f, cb = ripe > .2f ? .06f : .34f; if (!fruit) continue;
        if (lod == 2) { bug_sph(AT(r, 0, z - .005f), .0165f * S, cr, cg, cb); continue; }
        V3 top = AT(r * .6f, 0, .082f); bug_cap(v3(0, 0, 0), top, .0018f * S, .45f, .52f, .22f); bug_cap(top, AT(r, 0, z + .012f), .0016f * S, .45f, .52f, .22f);
        bug_sph(AT(r, 0, z), .0165f * S, cr, cg, cb); bug_sph(AT(r, 0, z - .009f), .0138f * S, cr, cg, cb); bug_sph(AT(r, 0, z - .0175f), .0095f * S, cr, cg, cb);
        for (int q = 0; q < 5; q++) { float w = q * 1.257f; bug_tri(AT(r + cosf(w - .5f) * .006f, sinf(w - .5f) * .006f, z + .0165f), AT(r + cosf(w + .5f) * .006f, sinf(w + .5f) * .006f, z + .0165f), AT(r + cosf(w) * .021f, sinf(w) * .021f, z + .0125f), KELCH, 1, 0); }
        if (!lod) for (int q = 0; q < 14; q++) { float w = q * 2.4f, l = q / 14.f, R = .0163f - .0065f * l * l; bug_sph(AT(r + cosf(w) * R, sinf(w) * R, z + .003f - .021f * l), .0013f * S, 1, .85f, .35f); }
    }
    for (int k = 0; k < 2 && lod < 2; k++) {
        float a = k * 3 + hsh(&h) * 2, r = .04f + .03f * hsh(&h), z = .118f; V3 c = AT(r, 0, z); bug_cap(v3(0, 0, 0), c, .0016f * S, .45f, .52f, .22f); bug_sph(vadd(c, v3(0, 0, .002f * S)), .0052f * S, 1, .78f, .12f);
        for (int q = 0; q < 5; q++) { float w = q * 1.257f; V3 p1 = AT(r + cosf(w - .48f) * .017f, sinf(w - .48f) * .017f, z + .003f), p2 = AT(r + cosf(w + .48f) * .017f, sinf(w + .48f) * .017f, z + .003f); bug_tri(c, p1, p2, WHITE, 1, .1f); }
    }
    #undef AT
}
/* Flugbahn: Schleifen um den Lieblingsplatz, zwischendurch Rast auf einer Erdbeerpflanze. rest: 0 fliegt, 1 sitzt */
static V3 fly_at(const Deco *b, float t, float *rest) {
    const float p = b->seed % 97, R = b->R; float c = fmodf(t / (15 + b->seed % 7) + p * .137f, 1), s = b->sit ? sst(.68f, .78f, c) * (1 - sst(.95f, 1, c)) : 0; if (rest) *rest = s;
    float x = (.72f * sinf(.61f * t + p) + .28f * sinf(1.63f * t + p * 2)) * R * .7f, y = (.72f * cosf(.53f * t + p * 3) + .28f * sinf(1.37f * t + p)) * R * .7f, z = .72f + .3f * sinf(.47f * t + p) + .07f * sinf(3.1f * t + p);
    return v3(b->x + x * (1 - s), b->y + y * (1 - s), z + (.135f * b->sc - z) * s);
}
static void draw_butterfly(const Deco *b) {
    static const float COL[6][3] = {{.85f, .32f, .03f}, {.88f, .68f, .08f}, {.12f, .34f, .85f}, {.80f, .78f, .72f}, {.70f, .11f, .06f}, {.46f, .20f, .72f}}, DARK[3] = {.07f, .05f, .05f};
    static const float WG[2][4][2] = {{{.012f, .003f}, {.047f, .052f}, {.030f, .068f}, {-.004f, .046f}}, {{-.002f, .003f}, {-.006f, .050f}, {-.034f, .044f}, {-.040f, .012f}}};
    const float t = now_t, S = b->sc * .75f, *col = COL[b->seed % 6]; float s; V3 o = fly_at(b, t, &s); Deco free = *b; free.sit = 0; V3 q0 = fly_at(&free, t, NULL), q1 = fly_at(&free, t + .05f, NULL); if (s > .5f) { q0 = v3(0, 0, 0); q1 = v3(cosf(b->seed), sinf(b->seed), 0); }
    float hd = atan2f(q1.y - q0.y, q1.x - q0.x), c = cosf(hd), v = sinf(hd), fl = .3f + .85f * sinf(t * 23 + b->seed), an = fl + (1.05f + .38f * sinf(t * 1.7f + b->seed) - fl) * s, up = -.004f * sinf(t * 23 + b->seed) * (1 - s), ti = .25f * (1 - s);
    #define BP(x_, y_, z_) v3((c * (x_) - v * (y_)) * S, (v * (x_) + c * (y_)) * S, ((z_) + (x_) * ti) * S + up)
    nbug = 0;
    for (int sd = -1; sd <= 1; sd += 2) for (int w = 0; w < 2; w++) {
        V3 P_[4], I_[4]; const float (*g_)[2] = WG[w], ca = cosf(an - w * .12f) * sd, sa = sinf(an - w * .12f);
        for (int k = 0; k < 4; k++) { float x = g_[k][0], y = g_[k][1], X = g_[0][0] + (x - g_[0][0]) * .84f, Y = g_[0][1] + (y - g_[0][1]) * .84f; P_[k] = BP(x, y * ca, y * sa - w * .0008f); I_[k] = BP(X, Y * ca, Y * sa - w * .0008f); }
        bug_tri(I_[0], I_[1], I_[2], col, 1, .16f); bug_tri(I_[0], I_[2], I_[3], col, w ? .8f : .92f, .16f);
        for (int k = 0; k < 4; k++) { int n = (k + 1) & 3; bug_tri(P_[k], P_[n], I_[n], DARK, 1, 0); bug_tri(P_[k], I_[n], I_[k], DARK, 1, 0); }
    }
    bug_cap(BP(.016f, 0, 0), BP(-.024f, 0, -.001f), .0034f * S, .12f, .09f, .07f); bug_sph(BP(.021f, 0, .001f), .0038f * S, .12f, .09f, .07f);
    for (int sd = -1; sd <= 1; sd += 2) bug_cap(BP(.022f, 0, .003f), BP(.042f, sd * .012f, .014f), .0008f * S, .1f, .08f, .06f);
    #undef BP
    draw_bug(o.x, o.y, o.z);
}
static void draw_deco(void) {
    if (!OUTSIDE) return;
    for (int i = 0; i < nberry; i++) { const Deco *b = &berry[i]; float d = hypotf(b->x - cx0, b->y - cy0) * (zoom ? .4f : 1); if (d > 9 || !visible(b->x, b->y, .25f)) continue; nbug = 0; draw_strawberry(b, d < 1.6f ? 0 : d < 3.2f ? 1 : 2, berry_t[i] <= 0); draw_bug(b->x, b->y, 0); }
    for (int i = 0; i < nfly; i++) { V3 p = fly_at(&fly[i], now_t, NULL); if (hypotf(p.x - cx0, p.y - cy0) * (zoom ? .4f : 1) < 13 && visible(p.x, p.y, .15f)) draw_butterfly(&fly[i]); }
}
static void draw_items(void) {
    for (int i = 0; i < NI; i++) if (items[i].t <= 0 && visible(items[i].x, items[i].y, .42f)) {
        float z = .2f + sinf(now_t * 2 + i) * .03f; Frame f = world_frame(items[i].x, items[i].y, z, now_t * 1.2f + i);
        if (items[i].kind == 0) {
            Prim p[] = {{BOX, v3(-.05f, -.12f, -.08f), v3(.05f, .12f, .08f), 0, .92f, .92f, .92f, .15f},
                        {BOX, v3(-.054f, -.07f, -.018f), v3(.054f, .07f, .018f), 0, 1, .1f, .1f, .7f},
                        {BOX, v3(-.054f, -.018f, -.06f), v3(.054f, .018f, .06f), 0, 1, .1f, .1f, .7f},
                        {CAP, v3(0, -.04f, .1f), v3(0, .04f, .1f), .012f, C_DARK}};
            draw_prims(p, 4, &f);
        } else if (items[i].kind >= 10) {                          // Waffe schwebt über leuchtendem Sockel
            int w = items[i].kind - 10; f.ro.z -= .12f; for (int k = 0; k < 3; k++) f.l[k] += .3f;
            Xf m = xf_at(v3(-(WP[w].muz - (w == W_PISTOL ? 0 : .25f)) * .36f, 0, 0), .72f); draw_gun(w, &m, &f);
            Frame b = world_frame(items[i].x, items[i].y, 0, 0);
            Prim q[] = {{BOX, v3(-.2f, -.2f, 0), v3(.2f, .2f, .012f), 0, C_DARK}, {BOX, v3(-.16f, -.16f, 0), v3(.16f, .16f, .016f), 0, .15f, .75f, 1, .8f}, {BOX, v3(-.14f, -.14f, 0), v3(.14f, .14f, .02f), 0, C_DARK}};
            draw_prims(q, 3, &b);
        } else if (items[i].kind == 2) {
            Prim p[] = {{BOX, v3(-.08f, -.12f, -.09f), v3(.08f, .12f, -.03f), 0, .25f, .28f, .2f, 0}, {BOX, v3(-.084f, -.124f, -.07f), v3(.084f, .124f, -.055f), 0, 1, .3f, .1f, .7f}};
            draw_prims(p, 2, &f); for (int k = -1; k <= 1; k += 2) { Xf m = xf_at(v3(0, k * .052f, .012f), 1); draw_mesh(M_NADE, &m, &f, WHITE3, WHITE3); }
        } else {
            Prim p[] = {{BOX, v3(-.07f, -.11f, -.07f), v3(.07f, .11f, .04f), 0, .3f, .38f, .2f, .1f},
                        {BOX, v3(-.074f, -.114f, .0f), v3(.074f, .114f, .015f), 0, 1, .75f, .1f, .7f},
                        {CAP, v3(0, -.06f, .04f), v3(0, -.06f, .09f), .018f, .9f, .65f, .2f, .3f},
                        {CAP, v3(0, 0, .04f), v3(0, 0, .09f), .018f, .9f, .65f, .2f, .3f},
                        {CAP, v3(0, .06f, .04f), v3(0, .06f, .09f), .018f, .9f, .65f, .2f, .3f}};
            draw_prims(p, 5, &f);
        }
    }
}
/* ------------------------------------------------ Einschusslöcher und Trümmer
 * Die Löcher sitzen auf der sichtbaren Oberfläche: Der Schuss wird gegen die Dreiecke der Modelle gerechnet, nicht gegen die einfacheren
 * Kollisionskörper. Jeder Rechner macht das für sich, der Server meldet nur den Schuss. */
enum { MK_STONE, MK_WOOD, MK_METAL, MK_SOIL };
typedef struct { V3 p, n; float r, seed, bq, bl, bx, by, h; int kind; } Mark;      // bq, bl, bx, by, h: Stämme wiegen sich im Wind, das Loch wiegt mit
static Mark marks[400]; static int nmark, markpos;                  // Ringpuffer: das älteste Loch verschwindet zuerst
typedef struct { V3 p, v; float yaw, spin, life, s[3], c[3], e; } Bit;
static Bit bits[120]; static int nbit;
static void clear_marks(void) { nmark = markpos = nbit = 0; }
static gboolean ray_inst(const Inst *q, V3 o, V3 d, float *t, V3 *n, int *mat) {
    const Mesh *m = &mesh[q->mesh]; const float c = cosf(q->yaw), s = sinf(q->yaw), k = 1 / q->sc, ox = o.x - q->x, oy = o.y - q->y; gboolean hit = FALSE;
    const V3 O = v3((ox * c + oy * s) * k, (oy * c - ox * s) * k, (o.z - q->z) * k), D = v3((d.x * c + d.y * s) * k, (d.y * c - d.x * s) * k, d.z * k);
    for (int i = 0; i < m->ni; i += 3) {
        const MVert *A = &m->v[m->i[i]], *B = &m->v[m->i[i + 1]], *C = &m->v[m->i[i + 2]]; if (A->mat >= 8 && A->mat <= 11) continue;      // durch Blätter geht der Schuss hindurch
        V3 a = v3(A->p[0], A->p[1], A->p[2]), e1 = sub(v3(B->p[0], B->p[1], B->p[2]), a), e2 = sub(v3(C->p[0], C->p[1], C->p[2]), a), h = cross(D, e2), r = sub(O, a); float det = dot(e1, h); if (fabsf(det) < 1e-9f) continue;
        float iv = 1 / det, u = dot(r, h) * iv; if (u < 0 || u > 1) continue;
        V3 x = cross(r, e1); float v = dot(D, x) * iv, w = dot(e2, x) * iv; if (v < 0 || u + v > 1 || w <= .01f || w >= *t) continue;
        V3 f = norm(cross(e1, e2)); if (dot(f, D) > 0) f = vmul(f, -1);
        *t = w; *n = v3(f.x * c - f.y * s, f.x * s + f.y * c, f.z); *mat = A->mat; hit = TRUE;
    }
    return hit;
}
/* Erste sichtbare Fläche entlang des Schusses; d hat waagerecht die Länge 1. inst: getroffenes Modell, sonst -1 */
static gboolean ray_seen(V3 o, V3 d, float *t, V3 *n, int *kind, int *inst) {
    *t = 60; *inst = -1; gboolean hit = FALSE;
    if (!OUTSIDE) {
        int side = 0, cx = 0, cy = 0; *t = cast(o.x, o.y, d.x, d.y, 60, &side, &cx, &cy); if (*t >= 60) return FALSE;
        *n = side ? v3(0, d.y > 0 ? -1 : 1, 0) : v3(d.x > 0 ? -1 : 1, 0, 0); *kind = strchr("#B", cmap->row[cy][cx]) ? MK_STONE : MK_METAL;
        float q = d.z < 0 ? -o.z / d.z : d.z > 0 ? (CEIL - o.z) / d.z : 99; if (q < *t) { *t = q; *n = v3(0, 0, d.z < 0 ? 1 : -1); *kind = d.z < 0 ? MK_METAL : MK_STONE; }
        return TRUE;
    }
    if (d.z < -1e-5f && -o.z / d.z < *t) { *t = -o.z / d.z; *n = v3(0, 0, 1); *kind = MK_SOIL; hit = TRUE; }
    for (int i = 0; i < ninst; i++) {
        const Inst *q = &scn[i]; if (q->mesh == N_GRASS || q->mesh == N_GRASS_B || q->mesh == N_BUSH) continue;
        float x = q->x - o.x, y = q->y - o.y, al = x * d.x + y * d.y, pe = fabsf(x * d.y - y * d.x); int mat; if (pe > q->R || al < -q->R || al - q->R > *t || !ray_inst(q, o, d, t, n, &mat)) continue;
        *kind = mat == 12 || mat == 14 ? MK_STONE : mat >= 13 ? MK_WOOD : MK_METAL; *inst = i; hit = TRUE;
    }
    return hit;
}
static void mark_axes(V3 n, V3 *a, V3 *b) { *a = fabsf(n.z) > .95f ? v3(1, 0, 0) : norm(cross(v3(0, 0, 1), n)); *b = cross(n, *a); *a = cross(*b, n); }
/* Liegt der Punkt noch auf derselben Fläche? Sonst ragt das Loch über eine Kante hinaus */
static gboolean on_face(V3 p, V3 n, int inst) {
    V3 o = vadd(p, vmul(n, .05f)), i = vadd(p, vmul(n, -.05f));
    if (inst >= 0) { float t = .075f; V3 q; int m; return ray_inst(&scn[inst], o, vmul(n, -1), &t, &q, &m) && t > .025f && dot(q, n) > .6f; }
    if (OUTSIDE) return TRUE;
    return p.z > -.01f && p.z < CEIL + .01f && !solid(floorf(o.x), floorf(o.y)) && (fabsf(n.z) > .5f || solid(floorf(i.x), floorf(i.y)));
}
/* Loch zu einem Schuss anlegen; h: Einschlag. Liefert 0 = nichts getroffen, 1 = Loch, 2 = Wasser */
static int bullet_mark(V3 o, V3 *h, int w) {
    if (no_tex || (OUTSIDE && !gmix)) return 1;
    static const float R[NW] = {.045f, .04f, .037f, .028f, .06f}; V3 d = sub(*h, o), n, a, b; float l = hypotf(d.x, d.y), t; int kind, inst; if (l < .01f) return 1;
    d = vmul(d, 1 / l); if (!ray_seen(o, d, &t, &n, &kind, &inst)) return 0;
    *h = vadd(o, vmul(d, t)); V3 p = *h;
    if (OUTSIDE && inst < 0) {
        int u = (p.x + GX0) * 16, v = (p.y + GY0) * 16; if (u < 0 || v < 0 || u >= GWN || v >= GWN) return cur_map == MAP_ISLAND ? 2 : 1;
        if (gmix[v * GWN + u][2] > 90) return 2;
    }
    Mark *m = &marks[markpos]; *m = (Mark){.p = p, .n = n, .r = R[w] * rr(.85f, 1.15f), .seed = rr(0, 50), .kind = kind}; mark_axes(n, &a, &b);
    for (int k = 0; k < 4; k++) { gboolean ok = TRUE; for (int q = 0; q < 4 && ok; q++) ok = on_face(vadd(p, vmul(q & 2 ? a : b, q & 1 ? m->r : -m->r)), n, inst); if (ok) break; if (k == 3) return 1; m->r *= .65f; }
    if (inst >= 0) { const Inst *s = &scn[inst]; wind_bend(s->mesh, &m->bq, &m->bl); m->bx = s->x; m->by = s->y; m->h = fmaxf(0, p.z - s->z) / s->sc; m->bq *= s->sc; m->bl *= s->sc; }
    markpos = (markpos + 1) % (int)G_N_ELEMENTS(marks); nmark = MIN(nmark + 1, (int)G_N_ELEMENTS(marks)); return 1;
}
/* Helligkeit des Untergrunds im Loch, q = Ort im Loch (-1 bis 1). Dieselbe Formel steht in shaders.glsl (mark_fs) */
static float mark_at(float x, float y, float seed, int kind) {
    static const float C[4] = {.30f, .28f, .32f, .34f}, O[4] = {.85f, .66f, .52f, .92f}, V[4] = {1.5f, 1.45f, 1.75f, .6f};
    float l = hypotf(x, y); if (l >= 1) return 1;
    float an = atan2f(y, x), w = 1 + .16f * sinf(an * 3 + seed) + .12f * sinf(an * 5 + seed * 2.3f) + .08f * sinf(an * 11 + seed * 4.1f), r = (kind == MK_WOOD ? hypotf(x * 1.35f, y * .8f) : l) / (kind == MK_METAL || kind == MK_SOIL ? 1 + (w - 1) * .4f : w), c = C[kind], o = O[kind];
    float rim = sst(c, c + .08f, r) * (1 - sst(o * .7f, o, r)), f = (1 - .3f * (1 - sst(.3f, 1, r))) * (1 + (V[kind] * (1 - .4f * y) - 1) * rim); f += ((kind == MK_SOIL ? .22f : .05f) - f) * (1 - sst(c - (kind == MK_SOIL ? .25f : .07f), c + .05f, r));
    return 1 + (f - 1) * (1 - sst(.8f, 1, l));
}
static void gl_marks(const float *d, int n);
static void draw_marks(void) {
    static float d[G_N_ELEMENTS(marks) * 48]; int n = 0;
    for (int i = 0; i < nmark; i++) {
        const Mark *m = &marks[i]; V3 p = m->p, a, b; if (m->bq > 0) { float wx, wy, k = (m->bq * m->h + m->bl) * m->h; wind_at(m->bx, m->by, &wx, &wy); p.x += wx * k; p.y += wy * k; }
        V3 v = sub(p, v3(cx0, cy0, cz0)); float D = v.x * cfx + v.y * cfy, S = v.x * crx + v.y * cry, px = m->r * SC / D; if (D < .06f || dot(v, m->n) >= 0 || px < .4f || fabsf(S) * SC > (W * .5f + px) * D + SC * m->r) continue;
        const float k = fminf(1, px / 1.5f) * (OUTSIDE ? 1 - fog_of(D) : 1); mark_axes(m->n, &a, &b);
        V3 q[4]; for (int c = 0; c < 4; c++) q[c] = vadd(p, vadd(vmul(a, c & 1 ? m->r : -m->r), vmul(b, c & 2 ? m->r : -m->r)));
        if (gpu) { static const int I[6] = {0, 1, 2, 2, 1, 3}; for (int c = 0; c < 6; c++) { const int j = I[c]; const float e[8] = {q[j].x, q[j].y, q[j].z, j & 1 ? 1 : -1, j & 2 ? 1 : -1, m->seed, m->kind, k}; memcpy(d + n, e, sizeof e); n += 8; } continue; }
        float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f, nv = dot(v, m->n); gboolean near = FALSE;
        for (int c = 0; c < 4; c++) { V3 e = sub(q[c], v3(cx0, cy0, cz0)); float f = e.x * cfx + e.y * cfy; if (f < .02f) { near = TRUE; break; } float sx = W * .5f + (e.x * crx + e.y * cry) / f * SC, sy = HOR - e.z / f * SC; x0 = fminf(x0, sx); x1 = fmaxf(x1, sx); y0 = fminf(y0, sy); y1 = fmaxf(y1, sy); }
        if (near) continue;
        for (int y = clampf(y0, 0, H); y < (int)clampf(y1 + 1, 0, H); y++) for (int x = clampf(x0, 0, W); x < (int)clampf(x1 + 1, 0, W); x++) {
            float c = (x + .5f - W * .5f) / SC; V3 rd = v3(cfx + crx * c, cfy + cry * c, (HOR - y - .5f) / SC); float de = dot(rd, m->n); if (de > -1e-5f) continue;
            float t = nv / de; if (t <= 0 || t - .008f - t * .002f > zb[y * W + x]) continue;
            V3 e = sub(vmul(rd, t), v); float f = 1 + (mark_at(dot(e, a) / m->r, dot(e, b) / m->r, m->seed, m->kind) - 1) * k; guint32 *o = &fb[y * stride + x]; if (f != 1) *o = pack((*o >> 16 & 255) * f, (*o >> 8 & 255) * f, (*o & 255) * f);
        }
    }
    if (gpu) gl_marks(d, n / 8);
}
/* Zerschossener Gegenstand: Stücke in seinen Farben fliegen davon und bleiben kurz liegen */
static void shatter(const Item *q) {
    static const struct { float s[3], c[3], e; int n; } T[4][3] = {
        {{{.035f, .05f, .008f}, {.92f, .92f, .92f}, .1f, 9}, {{.03f, .018f, .008f}, {1, .1f, .1f}, .5f, 4}, {{.02f, .006f, .006f}, {.16f, .17f, .2f}, 0, 2}},
        {{{.035f, .05f, .007f}, {.3f, .38f, .2f}, .05f, 7}, {{.04f, .01f, .006f}, {1, .75f, .1f}, .4f, 2}, {{.022f, .007f, .007f}, {.9f, .65f, .2f}, .25f, 8}},
        {{{.045f, .035f, .007f}, {.25f, .28f, .2f}, 0, 8}, {{.04f, .01f, .006f}, {1, .3f, .1f}, .5f, 3}, {{.02f, .02f, .018f}, {.2f, .26f, .16f}, 0, 2}},
        {{{.06f, .014f, .012f}, {.16f, .17f, .2f}, 0, 6}, {{.03f, .02f, .01f}, {.3f, .32f, .36f}, 0, 5}, {{.014f, .014f, .008f}, {.15f, .75f, 1}, .6f, 4}}};
    const int k = q->kind >= 10 ? 3 : q->kind; const V3 c = v3(q->x, q->y, k == 3 ? .32f : .2f);
    for (int g = 0; g < 3; g++) for (int i = 0; i < T[k][g].n; i++) {
        if (nbit == (int)G_N_ELEMENTS(bits)) memmove(bits, bits + 1, sizeof(Bit) * --nbit);
        Bit *b = &bits[nbit++]; float a = rr(0, 2 * PI), v = rr(.3f, 1.5f); *b = (Bit){.p = vadd(c, v3(rr(-.07f, .07f), rr(-.07f, .07f), rr(-.06f, .06f))), .v = v3(cosf(a) * v, sinf(a) * v, rr(.5f, 2.1f)), .yaw = a, .spin = rr(-14, 14), .life = rr(4, 7), .e = T[k][g].e};
        for (int j = 0; j < 3; j++) { b->s[j] = T[k][g].s[j] * rr(.7f, 1.2f); b->c[j] = T[k][g].c[j]; }
    }
    spark(c, 24, 1.3f, .8f, .8f, .75f, .012f, .5f); spark(c, 8, .5f, .5f, .48f, .44f, .11f, .7f);
}
static void update_bits(float dt) {
    for (int i = 0; i < nbit; i++) {
        Bit *b = &bits[i]; if ((b->life -= dt) <= 0) { *b = bits[--nbit]; i--; continue; }
        b->v.z -= 6.5f * dt; float x = b->p.x + b->v.x * dt, y = b->p.y + b->v.y * dt; b->yaw += b->spin * dt;
        if (OUTSIDE ? blocked_at(x, b->p.y, b->p.z, .02f) : solid(floorf(x), floorf(b->p.y))) b->v.x *= -.4f; else b->p.x = x;
        if (OUTSIDE ? blocked_at(b->p.x, y, b->p.z, .02f) : solid(floorf(b->p.x), floorf(y))) b->v.y *= -.4f; else b->p.y = y;
        b->p.z += b->v.z * dt; if (b->p.z < b->s[2]) { b->p.z = b->s[2]; b->v.z = b->v.z < -.5f ? b->v.z * -.35f : 0; const float f = b->v.z > 0 ? .6f : expf(-dt * 9); b->v.x *= f; b->v.y *= f; b->spin *= f; }
    }
}
static void draw_bits(void) {
    for (int i = 0; i < nbit; i++) {
        const Bit *b = &bits[i]; float dx = b->p.x - cx0, dy = b->p.y - cy0, k = fminf(1, b->life * 2); if (dx * cfx + dy * cfy < -.1f || hypotf(dx, dy) > (zoom ? 40 : 14)) continue;
        Frame f = world_frame(b->p.x, b->p.y, b->p.z, b->yaw); Prim p = {BOX, v3(-b->s[0] * k, -b->s[1] * k, -b->s[2] * k), v3(b->s[0] * k, b->s[1] * k, b->s[2] * k), 0, b->c[0], b->c[1], b->c[2], b->e}; draw_prims(&p, 1, &f);
    }
}
static void draw_fx(void) {
    for (int i = 0; i < trn; i++) {
        Tracer *t = &tracers[i]; Frame f = world_frame(0, 0, 0, 0);
        Prim p = {CAP, t->a, t->b, t->ki ? .007f : .004f, 1, t->ki ? .35f : .85f, t->ki ? .2f : .5f, 1};
        draw_prims(&p, 1, &f);
    }
    if (gpu) { gl_parts(); return; }
    for (int i = 0; i < pn; i++) {
        Part *q = &parts[i]; float x = q->x - cx0, y = q->y - cy0, d = x * cfx + y * cfy;
        if (d < .1f || (d < .5f && q->size > .08f)) continue;
        float sx = W * .5f + (x * crx + y * cry) / d * SC, sy = HOR - (q->z - cz0) / d * SC, s = fmaxf(.6f, q->size / d * SC), k0 = fminf(1, q->life / q->max * 1.6f);
        if (q->size > .08f && q->r < .3f) k0 *= .75f * clampf((q->max - q->life) * 2.2f, 0, 1);   // Rauch quillt erst nach dem Feuer auf
        for (int b = MAX(0, (int)(sy - s)); b <= MIN(H - 1, (int)(sy + s)); b++)
            for (int a = MAX(0, (int)(sx - s)); a <= MIN(W - 1, (int)(sx + s)); a++)
                if (d < zb[b * W + a]) {
                    guint32 o = fb[b * stride + a]; float k = k0;
                    if (s > 3) { float r2 = ((a - sx) * (a - sx) + (b - sy) * (b - sy)) / (s * s); if (r2 >= 1) continue; k *= (1 - r2) * .7f; }   // weiche Feuer- und Rauchwolken
                    fb[b * stride + a] = pack((o >> 16 & 255) * (1 - k) + 255 * q->r * k, (o >> 8 & 255) * (1 - k) + 255 * q->g * k, (o & 255) * (1 - k) + 255 * q->b * k);
                }
    }
}
/* Waffe im Kameraraum; winzig skaliert, damit sie nie in Wänden steckt */
static void draw_weapon(void) {
    const Weapon *w = &WP[P.weapon]; const int g = P.weapon; const float k = .22f;
    static const V3 HR[NW] = {{0, 0, 0}, {.043f, 0, -.004f}, {0, 0, 0}, {-.03f, 0, .024f}, {-.02f, 0, -.01f}}, HL[NW] = {{.44f, 0, .008f}, {.05f, -.004f, -.1f}, {.25f, 0, -.005f}, {.47f, 0, -.006f}, {.4f, 0, -.002f}};
    float bx = sinf(P.walk) * .012f, bz = -fabsf(cosf(P.walk)) * .01f, v = fminf(1, hypotf(P.vx, P.vy) / 2);
    float r = P.reload > 0 ? 1 - P.reload / w->reload : 0, dip = P.reload > 0 ? sinf(clampf(r, 0, 1) * PI) : 0, dt = w->delay - P.fire_cd;    // dt = Zeit seit dem Schuss
    if (dip > .5f) dip = .5f + (dip - .5f) * .5f;
    float ox = (g == W_PISTOL ? .46f : g == W_SHOTGUN ? .36f : .32f) - P.recoil * .07f, oy = .19f + bx * v, oz = -.185f + bz * v + dip * (g == W_SHOTGUN ? .04f : .15f) - P.swap * .9f + P.recoil * (w->automatic ? 0 : .03f);
    /* Waffe kippt beim Nachladen und beim Rückstoß */
    float ro = dip * .55f, pi = dip * .3f + P.recoil * (w->automatic ? .02f : .12f), cr = cosf(ro), sr = sinf(ro), cp = cosf(pi), spn = sinf(pi);
    Xf m = {v3(cp * k, 0, spn * k), v3(spn * sr * k, cr * k, -cp * sr * k), v3(-spn * cr * k, sr * k, cp * cr * k), v3(ox * k, oy * k, oz * k)};
    Frame f = {.fx = 1, .ry = 1, .hor = H * .5f, .ts = 5};
    light_at(P.x, P.y, f.l);
    for (int i = 0; i < 3; i++) f.l[i] = OUTSIDE ? f.l[i] * .85f + .12f + flashl * .3f : f.l[i] * .95f + .28f + flashl * .5f;
    float sc = SC; SC = H * .5f / tanf(58 * PI / 360);              // Waffe unabhängig vom Sichtfeld
    V3 mag = v3(0, 0, 0), mv = v3(0, 0, 0), hl = HL[g];
    if (P.reload > 0 && GUN[g].mag >= 0) {                          // Magazin raus, neues rein
        float q = r < .4f ? clampf((r - .12f) / .22f, 0, 1) : 1 - clampf((r - .5f) / .22f, 0, 1); mag = v3(-.1f * q * q, -.02f * q, -.42f * q * q);
        V3 to = vadd(v3(g == W_PISTOL ? .05f : .16f, 0, g == W_PISTOL ? -.12f : -.14f), mag); float h = clampf(r * 9, 0, 1) * clampf((.92f - r) * 7, 0, 1); hl = vadd(vmul(hl, 1 - h), vmul(to, h));
    } else if (P.reload > 0) { float q = fabsf(sinf(r * PI * 4)); hl = vadd(vmul(hl, 1 - .8f * dip), vmul(v3(.12f, 0, -.05f - .1f * q), .8f * dip)); }           // Patronen einzeln nachschieben
    if (g == W_PISTOL) mv.x = P.mags[g] == 0 && P.reload <= 0 ? -.045f : dt >= 0 && dt < .09f ? -.05f * sinf(dt / .09f * PI) : 0;
    if (g == W_SHOTGUN && dt > .22f && dt < .68f) { mv.x = -.1f * sinf((dt - .22f) / .46f * PI); hl.x += mv.x; }
    if (g == W_SNIPER && dt > .3f && dt < 1) mv.x = -.09f * sinf((dt - .3f) / .7f * PI);
    Xf mm = xf_shift(m, mag), mo = xf_shift(m, mv), mr = xf_shift(m, HR[g]), ml = xf_shift(m, hl);
    draw_mesh(GUN[g].body, &m, &f, WHITE3, WHITE3);
    if (GUN[g].mag >= 0) draw_mesh(GUN[g].mag, &mm, &f, WHITE3, WHITE3);
    if (GUN[g].move >= 0) draw_mesh(GUN[g].move, &mo, &f, WHITE3, WHITE3);
    if (g == W_SNIPER && mv.x < 0) { mr = xf_shift(mr, v3(.04f + mv.x, .035f, .05f)); }                // rechte Hand am Verschluss
    const float *tc = lan() || teams ? pcol(me) : ROB[cfg_rob].col;
    static const V3 EL[2] = {{-.36f, .13f, -.26f}, {-.42f, -.18f, -.19f}}, WR[2] = {{-.078f, .028f, -.108f}, {-.078f, -.025f, -.062f}};
    for (int i = 0; i < 2; i++) {                                   // Hände und Unterarme der eigenen Figur
        const Xf *hx = i ? &ml : &mr; Xf a = xf_limb(EL[i], WR[i], .132f, v3(.3f, 0, -1), i ? -1 : 1); a.x = vmul(a.x, 1.1f); a.y = vmul(a.y, 1.1f); a = xf_mul(hx, &a);
        draw_mesh(i ? M_HAND_L : M_HAND_R, hx, &f, WHITE3, WHITE3); draw_mesh(LIMB(cfg_rob, L_FOREARM), &a, &f, tc, tc);
    }
    if (P.flash > 0) add_glow(&f, xf_pt(&m, v3(w->muz + .04f, 0, .025f)), (g == W_SHOTGUN || g == W_SNIPER ? .32f : g == W_SMG ? .15f : .22f) * k);
    SC = sc;
}
/* Spiel einrichten: rechts ein Drehteller mit der Figur des gewählten Platzes. Lage wie in shaders.glsl (select_fs) */
#define SEL_X 290                                                   // Mitte und Standhöhe im 720er-Raster
#define SEL_Y 430
static double select_t;                                             // Drehung beginnt bei jeder neuen Figur von vorn
static int focus;                                                   // gewählte Zeile der Tabelle
static int focus_fig(void) {                                        // -1 = niemand zu zeigen
    const Slot *q = &slot[focus]; if (!focus) return cfg_rob;
    if (q->kind == SL_KI) return q->fig < NROB ? q->fig : (int)(g_get_monotonic_time() / 1200000 % NROB);      // Zufall: alle im Wechsel
    return q->kind == SL_LAN && live[focus].kind == SL_LAN && pl[focus].active ? prob[focus] : -1;
}
static void render_select(void) {
    static int shown = -1; static double last; double now = g_get_monotonic_time() / 1e6; const int r = focus_fig(), key = focus * 64 + (focus && slot[focus].kind == SL_KI ? slot[focus].fig : r + 1); if (now - last > .3 || shown != key) select_t = now; last = now; shown = key;
    float u = fminf(H / 720.f, W / 900.f), top = (H - 720 * u) / 2, foot = top + SEL_Y * u, px = 320 * u;
    if (gpu) gl_select(); else
    #pragma omp parallel for schedule(static) num_threads(nth)
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        float v = (float)y / H, k = 10 + 16 * v;
        float dx = (x - W * .5f - SEL_X * u) / (150 * u), dy = (y - foot) / (30 * u), d = sqrtf(dx * dx + dy * dy), hy = (y - foot + 170 * u) / (300 * u), h = dx * dx * .55f + hy * hy;
        float gl = expf(-h * 2.2f) * 34 + (d < 1 ? 16 : 0), rim = expf(-(d - 1) * (d - 1) * 380) * 150;
        float n = ((x * 73856093u ^ y * 19349663u) * 2654435761u >> 24) / 256.f;                                       // Rauschen gegen Farbstufen
        fb[y * stride + x] = pack(k * .7f + gl * .55f + rim * .2f + n, k + gl * .8f + rim * .8f + n, k * 1.35f + gl + rim + n); zb[y * W + x] = 1e9f;
    }
    if (r < 0) return;
    studio = TRUE; flashl = 0; cfx = 1; cfy = 0; crx = 0; cry = 1; cx0 = cy0 = 0; cz0 = .5f; SC = px * 3; HOR = foot - .5f * px;
    static const float ec[2][3] = {{.2f, .85f, 1}, {1, .14f, .08f}}; const gboolean ki = focus && slot[focus].kind == SL_KI;
    draw_bot(&(Bot){.gun = W_RIFLE, .x = 3, .y = SEL_X * u / px, .yaw = PI + .45f - fmod((now - select_t) * .7, 2 * PI), .eye = ec[ki], .body = ROB[r].col, .rob = r});
    flush_meshes(); studio = FALSE;
}

/* Kantenglättung nach dem FXAA-Verfahren. Zusätzlich hilft die Tiefe: Auf einer ebenen Fläche ist 1/z linear, eine
 * Krümmung verrät also echte Kanten. Nur dort wird schon bei wenig Kontrast geglättet, die Texturen bleiben scharf. */
static inline int luma(guint32 c) { return (c >> 16 & 255) * 5 + (c >> 8 & 255) * 9 + (c & 255) * 2; }
static inline guint32 smooth_px(int x, int y) {
    const guint16 *p = lum + y * W + x; const guint32 *px = fb + y * W + x; guint32 c = *px;
    int m = p[0], n = p[-W], s = p[W], e = p[1], w = p[-1], hi = MAX(m, MAX(MAX(n, s), MAX(e, w))), rg = hi - MIN(m, MIN(MIN(n, s), MIN(e, w)));
    const float *z = zb + y * W + x; float q = 1 / z[0], lz = .3f / H * q; gboolean geo = fabsf(1 / z[1] + 1 / z[-1] - 2 * q) > lz || fabsf(1 / z[W] + 1 / z[-W] - 2 * q) > lz;
    if (!geo && (rg < 700 || rg * 3 < hi)) return c;
    int nw = p[-W - 1], ne = p[1 - W], sw = p[W - 1], se = p[W + 1];
    gboolean hz = abs(n + s - 2 * m) * 2 + abs(ne + se - 2 * e) + abs(nw + sw - 2 * w) >= abs(e + w - 2 * m) * 2 + abs(ne + nw - 2 * n) + abs(se + sw - 2 * s);
    int a = hz ? n : w, b = hz ? s : e, ga = abs(a - m), gb = abs(b - m), side = (ga >= gb ? -1 : 1) * (hz ? W : 1), t = hz ? 1 : W;
    int sum = m + (ga >= gb ? a : b), lim = MAX(ga, gb) / 2, d[2], ed[2];                                             // sum: doppelter Mittelwert quer zur Kante
    for (int k = 0; k < 2; k++) {                                   // Kante in beide Richtungen bis zu ihrem Ende verfolgen
        int st = k ? 1 : -1, room = hz ? (k ? W - 1 - x : x) : (k ? H - 1 - y : y), i = 0, v = 0; room = MIN(room, 20);
        for (const guint16 *o = p; i < room;) { i++; o += st * t; v = o[0] + o[side] - sum; if (abs(v) >= lim) break; }
        d[k] = i; ed[k] = v;
    }
    int nr = d[0] < d[1] ? 0 : 1; float off = (ed[nr] < 0) != (2 * m - sum < 0) ? .5f - (float)d[nr] / (d[0] + d[1]) : 0;
    if (geo) { float u = fminf(1, fabsf((2 * (n + s + e + w) + nw + ne + sw + se) / 12.f - m) / rg); u = u * u * (3 - 2 * u); off = fmaxf(off, u * u * .6f); }          // einzelne Punkte und dünne Linien
    guint32 o = px[side]; int f = off * 256, g = 256 - f;
    return (((c & 0xff00ff) * g + (o & 0xff00ff) * f) >> 8 & 0xff00ff) | (((c & 0xff00) * g + (o & 0xff00) * f) >> 8 & 0xff00);
}
/* Fertiges Bild ausgeben: Kanten glätten, bei doppelter Auflösung verkleinern, Helligkeit anpassen */
static void present(void) {
    guint32 lut[256];
    for (int i = 0; i < 256; i++) lut[i] = powf(i / 255.f, 100.f / cfg_bri) * 255 + .5f;
    #pragma omp parallel num_threads(nth)
    {
        if (cfg_aa) {
            #pragma omp for schedule(static)
            for (int y = 0; y < H; y++) { const guint32 *a = fb + y * W; guint16 *o = lum + y * W; for (int x = 0; x < W; x++) o[x] = luma(a[x]); }
        }
        guint8 *mk = g_malloc0(W); guint32 *row = g_new(guint32, W * ss);
        #pragma omp for schedule(dynamic, 8)
        for (int y = 0; y < OH; y++) {
            for (int k = 0; k < ss; k++) {
                int Y = y * ss + k; guint32 *o = row + k * W; memcpy(o, fb + Y * W, W * 4);
                if (!cfg_aa || Y < 1 || Y >= H - 1) continue;
                const guint16 *p = lum + Y * W, *up = p - W, *dn = p + W;
                for (int x = 1; x < W - 1; x++) {                   // Vorauswahl: nur Punkte mit Kontrast kommen in Frage
                    guint16 hi = MAX(MAX(p[x], MAX(up[x], dn[x])), MAX(p[x - 1], p[x + 1])), lo = MIN(MIN(p[x], MIN(up[x], dn[x])), MIN(p[x - 1], p[x + 1])), rg = hi - lo; mk[x] = (rg >= 40) & ((guint16)(rg * 12) >= hi);
                }
                for (int x = 1; x < W - 1; x++) if (mk[x]) o[x] = smooth_px(x, Y);
            }
            guint32 *o = out + y * ostride;
            if (ss == 2) for (int x = 0; x < OW; x++) {
                guint32 a = row[2 * x], b = row[2 * x + 1], c = row[W + 2 * x], d = row[W + 2 * x + 1];
                o[x] = (((a & 0xff00ff) + (b & 0xff00ff) + (c & 0xff00ff) + (d & 0xff00ff) + 0x20002) >> 2 & 0xff00ff) | (((a & 0xff00) + (b & 0xff00) + (c & 0xff00) + (d & 0xff00) + 0x200) >> 2 & 0xff00);
            } else memcpy(o, row, OW * 4);
            if (cfg_bri != 100) for (int x = 0; x < OW; x++) o[x] = lut[o[x] >> 16 & 255] << 16 | lut[o[x] >> 8 & 255] << 8 | lut[o[x] & 255];
        }
        g_free(mk); g_free(row);
    }
}
static void render_game(void);
static void render(void) {
    if (gpu) { gl_begin(); if (!captured && page == 3) render_select(); else render_game(); gl_end(); return; }
    cairo_surface_flush(surf);
    if (!captured && page == 3) render_select(); else render_game();
    present(); cairo_surface_mark_dirty(surf);
}
static void render_game(void) {
    float yaw = P.yaw + sinf(now_t * 71) * shake * .012f, pt = P.pitch + sinf(now_t * 83) * shake * .012f;
    SC = H * .5f / (tanf(cfg_fov * PI / 360) * .5625f) * (zoom ? 3.6f : 1); HOR = H * .5f + tanf(pt) * SC;
    cfx = cosf(yaw); cfy = sinf(yaw); crx = -cfy; cry = cfx;
    cx0 = P.x; cy0 = P.y; cz0 = P.alive ? P.z + EYE - fabsf(sinf(P.walk)) * .014f * fminf(1, hypotf(P.vx, P.vy)) : .62f - .45f * clampf((2.5f - P.dead_t) * 2.5f, 0, 1);
    flashl = P.flash > 0 ? 1.1f : 0;
    render_world();
    if (OUTSIDE && !gpu) { EACH_BOT if (E.alive) figure_shadow(E.x, E.y, 0); for (int i = 0; i < MAXP; i++) if (pl[i].active && pl[i].alive && started) figure_shadow(pl[i].x, pl[i].y, pl[i].z); }
    draw_marks(); draw_bugs(); draw_deco(); draw_items(); draw_bits();
    EACH_BOT if (E.alive && visible(E.x, E.y, .42f)) draw_enemy();
    draw_players(); draw_bombs();
    if (P.alive && started && !zoom) draw_weapon();
    flush_meshes(); draw_fx(); draw_glows();
}

/* ----------------------------------------------------------------- HUD */
static void text(cairo_t *c, float x, float y, float s, float al, const char *t, double r, double g, double b, double a) {
    cairo_text_extents_t e;
    cairo_set_font_size(c, s); cairo_text_extents(c, t, &e);
    x -= e.x_advance * al;
    cairo_set_source_rgba(c, 0, 0, 0, a * .6); cairo_move_to(c, x + s * .06, y + s * .06); cairo_show_text(c, t);
    cairo_set_source_rgba(c, r, g, b, a); cairo_move_to(c, x, y); cairo_show_text(c, t);
}
/* ---------------------------------------------------- Menü & Einstellungen */
#define NTAB 5                                                      // Reiter: Audio, Grafik, Tasten-Steuerung, Maus, Netzwerk
#ifndef VERSION
#define VERSION "ohne make gebaut"                                  // die Nummer vergibt das Makefile, siehe version.txt
#endif
enum { M_NONE, M_PLAY, M_DIFF, M_SET, M_QUIT, R_MUTE, R_VOL, R_RES, R_TEX, R_FOV, R_BRI, R_FULL, R_FPS, M_RESET, M_BACK, M_LAN, M_CONN, M_SRV, R_NAME = M_SRV + 4, R_IP, M_START, M_ROBOT, R_ROB, R_AA, R_MAP, R_GPU, M_HOSTP, M_HEND,
    R_TYP, R_FIG = R_TYP + MAXP, R_TEAM = R_FIG + MAXP, M_TAB = R_TEAM + MAXP, M_KEY = M_TAB + NTAB, R_SND = M_KEY + 32, R_MOUSE = R_SND + NVOL, R_SMODE, M_STEST, R_PORT, M_INFO };
typedef struct { float x, y, w, h, vx, vw; int id; } Hit;
static Hit hits[48]; static int nhits, sel = M_PLAY, drag, edit;
static int tab, grab;                                               // tab: Reiter der Einstellungen, grab: Aktion + 1, die auf ihre neue Taste wartet
static gint64 menu_lock;
static char *cfg_path;
static void menu_action(int id);
static void apply_fullscreen(void);

/* Tastenbelegung. Gespeichert wird der Tastenwert ohne Umschalt, damit eine Taste beim Rennen dieselbe bleibt. */
enum { A_FWD, A_BACK, A_LEFT, A_RIGHT, A_RUN, A_JUMP, A_SHOOT, A_USE, A_NADE, A_RELOAD, A_LAST, A_MUTE, A_FULL, NACT };
static const struct { const char *name, *file; guint key; } ACT[NACT] = {
    {"Vorwärts", "vorwaerts", GDK_KEY_w}, {"Rückwärts", "rueckwaerts", GDK_KEY_s}, {"Nach links", "links", GDK_KEY_a}, {"Nach rechts", "rechts", GDK_KEY_d},
    {"Rennen", "rennen", GDK_KEY_Shift_L}, {"Springen", "springen", GDK_KEY_space}, {"Schießen", "schiessen", GDK_KEY_Control_L}, {"Bombe legen", "bombe", GDK_KEY_e},
    {"Granate", "granate", GDK_KEY_g}, {"Nachladen", "nachladen", GDK_KEY_r}, {"Letzte Waffe", "letzte_waffe", GDK_KEY_q}, {"Ton an/aus", "ton", GDK_KEY_m}, {"Vollbild", "vollbild", GDK_KEY_F11}};
static guint keymap[NACT] = {GDK_KEY_w, GDK_KEY_s, GDK_KEY_a, GDK_KEY_d, GDK_KEY_Shift_L, GDK_KEY_space, GDK_KEY_Control_L, GDK_KEY_e, GDK_KEY_g, GDK_KEY_r, GDK_KEY_q, GDK_KEY_m, GDK_KEY_F11};
static char key_msg[96];
static guint key_norm(guint k) {                                    // linke und rechte Sondertaste gelten gleich
    k = gdk_keyval_to_lower(k);
    return k == GDK_KEY_Shift_R ? GDK_KEY_Shift_L : k == GDK_KEY_Control_R ? GDK_KEY_Control_L : k == GDK_KEY_ISO_Left_Tab ? GDK_KEY_Tab : k;
}
static gboolean key_fixed(guint k) { return !k || k == GDK_KEY_VoidSymbol || k == GDK_KEY_Escape || (k >= GDK_KEY_1 && k <= GDK_KEY_5) || (k >= GDK_KEY_Left && k <= GDK_KEY_Down); }
static int action_of(guint k) { for (int i = 0; i < NACT; i++) if (keymap[i] == k) return i; return -1; }
static const char *key_label(guint k) {
    static char b[4][24]; static int n; char *o = b[n = (n + 1) % 4];
    static const struct { guint k; const char *n; } N[] = {{GDK_KEY_space, "Leertaste"}, {GDK_KEY_Shift_L, "Umschalt"}, {GDK_KEY_Control_L, "Strg"}, {GDK_KEY_Alt_L, "Alt"}, {GDK_KEY_ISO_Level3_Shift, "AltGr"}, {GDK_KEY_Tab, "Tab"},
        {GDK_KEY_Return, "Eingabe"}, {GDK_KEY_BackSpace, "Rücktaste"}, {GDK_KEY_Delete, "Entf"}, {GDK_KEY_Insert, "Einfg"}, {GDK_KEY_Home, "Pos1"}, {GDK_KEY_End, "Ende"}, {GDK_KEY_Page_Up, "Bild auf"}, {GDK_KEY_Page_Down, "Bild ab"}, {GDK_KEY_Caps_Lock, "Feststell"}};
    for (int i = 0; i < (int)G_N_ELEMENTS(N); i++) if (N[i].k == k) return N[i].n;
    gunichar c = gdk_keyval_to_unicode(k); const char *t = gdk_keyval_name(k);
    if (c && g_unichar_isgraph(c) && !(k >= GDK_KEY_KP_Space && k <= GDK_KEY_KP_9)) o[g_unichar_to_utf8(c == 0xdf ? c : g_unichar_toupper(c), o)] = 0; else g_strlcpy(o, t ? t : "?", sizeof b[0]);
    return o;
}
static void keys_reset(void) { for (int i = 0; i < NACT; i++) keymap[i] = ACT[i].key; key_msg[0] = 0; }
static void cfg_save(void);
static void grab_key(guint k) {                                     // neue Taste für die wartende Aktion; ist sie vergeben, tauschen beide
    int a = grab - 1, o = action_of(k); grab = 0; key_msg[0] = 0;
    if (k == GDK_KEY_Escape) return;
    if (key_fixed(k)) { g_snprintf(key_msg, sizeof key_msg, "Diese Taste ist fest belegt, nimm bitte eine andere."); return; }
    if (o >= 0 && o != a) { keymap[o] = keymap[a]; g_snprintf(key_msg, sizeof key_msg, "%s liegt jetzt auf %s.", ACT[o].name, key_label(keymap[o])); }
    keymap[a] = k; cfg_save();
}
static int *slider(int id, int *mn, int *mx, int *step) {
    *step = 5;
    if (id >= R_SND && id < R_SND + NVOL) { *step = 10; *mn = 0; *mx = 200; return &cfg_snd[id - R_SND]; }
    switch (id) {
    case R_VOL: *mn = 0; *mx = 100; return &cfg_vol;
    case R_FOV: *mn = 70; *mx = 110; return &cfg_fov;
    case R_BRI: *mn = 50; *mx = 150; return &cfg_bri;
    case R_MOUSE: *mn = 10; *mx = 300; return &cfg_mouse;
    default: return NULL;
    }
}
static const char *SNDK[NVOL] = {"laufen", "schuesse", "uebrige"};
static void cfg_save(void) {
    if (!cfg_path) return;
    GKeyFile *k = g_key_file_new(); GError *e = NULL;
    g_key_file_set_boolean(k, "Sound", "an", !muted); g_key_file_set_integer(k, "Sound", "lautstaerke", cfg_vol);
    g_key_file_set_integer(k, "Sound", "modus", cfg_smode);
    for (int i = 0; i < NVOL; i++) g_key_file_set_integer(k, "Sound", SNDK[i], cfg_snd[i]);
    g_key_file_set_integer(k, "Grafik", "aufloesung", cfg_res); g_key_file_set_integer(k, "Grafik", "texturqualitaet", cfg_tex);
    g_key_file_set_integer(k, "Grafik", "sichtfeld", cfg_fov); g_key_file_set_integer(k, "Grafik", "helligkeit", cfg_bri); g_key_file_set_integer(k, "Grafik", "kantenglaettung", cfg_aa);
    g_key_file_set_boolean(k, "Grafik", "vollbild", fullscreen); g_key_file_set_boolean(k, "Grafik", "bildrate", cfg_fps); g_key_file_set_boolean(k, "Grafik", "gpu", cfg_gpu);
    g_key_file_set_integer(k, "Spiel", "schwierigkeit", client ? home_diff : diff);
    g_key_file_set_integer(k, "Spiel", "roboter", cfg_rob); g_key_file_set_integer(k, "Spiel", "karte", cfg_map);
    g_key_file_set_string(k, "LAN", "name", cfg_name); g_key_file_set_string(k, "LAN", "ip", cfg_ip); g_key_file_set_integer(k, "LAN", "port", port_base);
    { int v[3][MAXP]; for (int i = 0; i < MAXP; i++) { v[0][i] = slot[i].kind; v[1][i] = slot[i].fig; v[2][i] = slot[i].team; }
      g_key_file_set_integer_list(k, "Plaetze", "typ", v[0], MAXP); g_key_file_set_integer_list(k, "Plaetze", "figur", v[1], MAXP); g_key_file_set_integer_list(k, "Plaetze", "team", v[2], MAXP); }
    g_key_file_set_integer(k, "Maus", "geschwindigkeit", cfg_mouse);
    for (int i = 0; i < NACT; i++) g_key_file_set_string(k, "Tasten", ACT[i].file, gdk_keyval_name(keymap[i]));
    char *d = g_path_get_dirname(cfg_path); g_mkdir_with_parents(d, 0755); g_free(d);
    if (!g_key_file_save_to_file(k, cfg_path, &e)) { g_printerr("Einstellungen nicht gespeichert: %s\n", e->message); g_error_free(e); }
    g_key_file_free(k);
}
static int cfg_int(GKeyFile *k, const char *g, const char *n, int def, int mn, int mx) {
    GError *e = NULL; int v = g_key_file_get_integer(k, g, n, &e);
    if (e) { g_error_free(e); return def; }
    return CLAMP(v, mn, mx);
}
static gboolean cfg_bool(GKeyFile *k, const char *g, const char *n, gboolean def) {
    GError *e = NULL; gboolean v = g_key_file_get_boolean(k, g, n, &e);
    if (e) { g_error_free(e); return def; }
    return v;
}
static void cfg_list(GKeyFile *k, const char *n, int *v, int mx) {    // acht Zahlen; fehlt oder stimmt etwas nicht, bleibt v unverändert
    gsize l = 0; int *q = g_key_file_get_integer_list(k, "Plaetze", n, &l, NULL);
    if (q && l == MAXP) for (int i = 0; i < MAXP; i++) v[i] = CLAMP(q[i], 0, mx);
    g_free(q);
}
static void cfg_load(void) {
    GKeyFile *k = g_key_file_new();
    if (g_key_file_load_from_file(k, cfg_path, G_KEY_FILE_NONE, NULL)) {
        muted = !cfg_bool(k, "Sound", "an", TRUE); cfg_vol = cfg_int(k, "Sound", "lautstaerke", cfg_vol, 0, 100); cfg_smode = cfg_int(k, "Sound", "modus", cfg_smode, 0, NSM - 1); for (int i = 0; i < NVOL; i++) cfg_snd[i] = cfg_int(k, "Sound", SNDK[i], cfg_snd[i], 0, 200);
        cfg_mouse = cfg_int(k, "Maus", "geschwindigkeit", cfg_mouse, 10, 300);
        cfg_res = cfg_int(k, "Grafik", "aufloesung", cfg_res, 0, NRES - 1); cfg_tex = cfg_int(k, "Grafik", "texturqualitaet", cfg_tex, 0, 3);
        cfg_fov = cfg_int(k, "Grafik", "sichtfeld", cfg_fov, 70, 110); cfg_bri = cfg_int(k, "Grafik", "helligkeit", cfg_bri, 50, 150); cfg_aa = cfg_int(k, "Grafik", "kantenglaettung", cfg_aa, 0, 2);
        fullscreen = cfg_bool(k, "Grafik", "vollbild", FALSE); cfg_fps = cfg_bool(k, "Grafik", "bildrate", FALSE); cfg_gpu = cfg_bool(k, "Grafik", "gpu", TRUE);
        slot[1].fig = cfg_int(k, "Spiel", "gegner", slot[1].fig, 0, NROB);      // „gegner“ stammt aus älteren Versionen
        { int v[3][MAXP]; for (int i = 0; i < MAXP; i++) { v[0][i] = slot[i].kind; v[1][i] = slot[i].fig; v[2][i] = slot[i].team; }
          cfg_list(k, "typ", v[0], SL_LAN); cfg_list(k, "figur", v[1], NROB); cfg_list(k, "team", v[2], 2); v[0][0] = SL_LAN;
          for (int i = 0; i < MAXP; i++) slot[i] = (Slot){v[0][i], v[1][i], v[2][i]};
          if (!started && !client && !nclients()) memcpy(live, slot, sizeof live); }
        { gboolean ok = TRUE;
          for (int i = 0; i < NACT; i++) { char *t = g_key_file_get_string(k, "Tasten", ACT[i].file, NULL); keymap[i] = t ? key_norm(gdk_keyval_from_name(t)) : ACT[i].key; g_free(t); }
          for (int i = 0; i < NACT; i++) ok &= !key_fixed(keymap[i]) && action_of(keymap[i]) == i;      // jede Taste nur einmal
          if (!ok) keys_reset(); }
        char *t = g_key_file_get_string(k, "LAN", "name", NULL), z[NAMELEN] = "";
        if (t) { g_strlcpy(z, t, NAMELEN); clean_name(cfg_name, z); g_free(t); }
        if ((t = g_key_file_get_string(k, "LAN", "ip", NULL))) { g_strlcpy(cfg_ip, t, NAMELEN); g_free(t); }
        set_port(cfg_int(k, "LAN", "port", port_base, PORT_MIN, PORT_MAX));
        diff = cfg_int(k, "Spiel", "schwierigkeit", diff, 0, 2);
        cfg_rob = cfg_int(k, "Spiel", "roboter", cfg_rob, 0, NROB - 1); cfg_map = cfg_int(k, "Spiel", "karte", cfg_map, 0, NMAP); if (cfg_map < NMAP && !client) cur_map = cfg_map; prob[0] = cfg_rob;
    }
    g_key_file_free(k);
}
static void set_mute(gboolean m) { g_mutex_lock(&amx); muted = m; g_mutex_unlock(&amx); }
static void set_slider(int id, int val) {
    int mn = 0, mx = 0, st = 5, *v = slider(id, &mn, &mx, &st);
    if (!v) return;
    val = CLAMP((val + st / 2) / st * st, mn, mx);
    if (*v == val) return;
    g_mutex_lock(&amx); *v = val; g_mutex_unlock(&amx);
    if (id == R_VOL || id == R_SND + V_REST) play(S_PICK, .7f, .7f);      // Hörprobe
    else if (id == R_SND + V_STEP) play(S_STEP, .8f, .8f); else if (id == R_SND + V_SHOT) play(S_SHOT, .7f, .7f);
}
static void set_robot(int k) { cfg_rob = (k + NROB) % NROB; if (!client) { prob[0] = cfg_rob; send_names(); } play(S_CLICK, .6f, .6f); }
static gboolean in_table(int id) { return id >= R_TYP && id < R_TEAM + MAXP; }
static void change_slot(int id, int dir) {                          // Zelle der Spielertabelle
    int i = (id - R_TYP) % MAXP; Slot *q = &slot[i];
    if (id < R_FIG) { if (i) q->kind = (q->kind + dir + 3) % 3; }
    else if (id < R_TEAM) { if (!i) { set_robot(cfg_rob + dir); return; } if (q->kind == SL_KI) q->fig = (q->fig + dir + NROB + 1) % (NROB + 1); }
    else if (q->kind) q->team = (q->team + dir + 3) % 3;
    if (!started && !nclients()) memcpy(live, slot, sizeof live);   // noch läuft nichts: gilt sofort, auch für Gäste
    play(S_CLICK, .6f, .6f);
}
static void change(int id, int dir) {
    if (in_table(id)) { change_slot(id, dir); return; }
    if (id >= M_TAB && id < M_TAB + NTAB) { tab = (tab + dir + NTAB) % NTAB; sel = M_TAB + tab; grab = 0; return; }
    if (id >= M_KEY && id < M_KEY + NACT) { int q = id - M_KEY + dir * 7; if (q >= 0 && q < NACT) sel = M_KEY + q; return; }
    int mn, mx, st, *v = slider(id, &mn, &mx, &st);
    if (v) { set_slider(id, *v + dir * st); return; }
    switch (id) {
    case M_DIFF: if (!client) diff = (diff + dir + 3) % 3; break;
    case R_ROB: case M_START: set_robot(cfg_rob + dir); break;      // auf „Los geht's“ blättern die Pfeile durch die eigenen Figuren
    case R_SMODE: g_mutex_lock(&amx); cfg_smode = (cfg_smode + dir + NSM) % NSM; g_mutex_unlock(&amx); play(S_CLICK, .6f, .6f); break;
    case R_MUTE: set_mute(!muted); play(S_PICK, .7f, .7f); break;
    case R_RES: cfg_res = CLAMP(cfg_res + dir, 0, NRES - 1); break;
    case R_AA: cfg_aa = CLAMP(cfg_aa + dir, 0, 2); break;
    case R_MAP: cfg_map = (cfg_map + dir + NMAP + 1) % (NMAP + 1); play(S_CLICK, .6f, .6f); break;
    case R_TEX: cfg_tex = CLAMP(cfg_tex - dir, 0, 3); break;
    case R_FULL: fullscreen = !fullscreen; apply_fullscreen(); break;
    case R_FPS: cfg_fps = !cfg_fps; break;
    case R_GPU: cfg_gpu = !cfg_gpu; break;
    }
}
static gboolean port_bad;                                           // letzte Eingabe war kein erlaubter Port
static void cfg_reset(void) {                                       // nur der offene Reiter
    if (tab == 0) { set_mute(FALSE); g_mutex_lock(&amx); cfg_vol = 80; cfg_smode = SM_AUTO; for (int i = 0; i < NVOL; i++) cfg_snd[i] = 100; g_mutex_unlock(&amx); return; }
    if (tab == 2) { keys_reset(); return; }
    if (tab == 3) { cfg_mouse = 100; return; }
    if (tab == 4) { set_port(PORT_BASE); port_bad = FALSE; return; }
    cfg_res = 3; cfg_tex = 0; cfg_fov = 90; cfg_bri = 100; cfg_aa = 1; cfg_fps = FALSE; cfg_gpu = TRUE;
    if (fullscreen) { fullscreen = FALSE; apply_fullscreen(); }
}
static void row_value(int id, char *b, int n) {
    static const char *TN[] = {"Ultra", "Fein", "Mittel", "Grob"};
    if (id >= R_SND && id < R_SND + NVOL) { g_snprintf(b, n, "%d %%", cfg_snd[id - R_SND]); return; }
    switch (id) {
    case M_DIFF: g_strlcpy(b, DN[diff], n); break;
    case R_ROB: g_strlcpy(b, ROB[cfg_rob].name, n); break;
    case R_SMODE: g_strlcpy(b, SMN[cfg_smode], n); break;
    case R_MUTE: g_strlcpy(b, muted ? "Aus" : "An", n); break;
    case R_VOL: g_snprintf(b, n, "%d %%", cfg_vol); break;
    case R_RES: g_snprintf(b, n, "%d × %d", RES[cfg_res][0], RES[cfg_res][1]); break;
    case R_MAP: { const Grid *G = grid_of(0, round_size()); g_snprintf(b, n, "%s (%d × %d)", cfg_map == NMAP ? "Zufall" : MAPS[cfg_map].name, G->w, G->h); break; }
    case R_AA: g_strlcpy(b, (const char *[]){"Aus", "Schnell", "Maximal"}[cfg_aa], n); break;
    case R_TEX: g_strlcpy(b, TN[cfg_tex], n); break;
    case R_FOV: g_snprintf(b, n, "%d°", cfg_fov); break;
    case R_BRI: g_snprintf(b, n, "%d %%", cfg_bri); break;
    case R_MOUSE: g_snprintf(b, n, "%d %%", cfg_mouse); break;
    case R_FULL: g_strlcpy(b, fullscreen ? "An" : "Aus", n); break;
    case R_GPU: g_strlcpy(b, !cfg_gpu ? "Prozessor (CPU)" : gpu_bad ? "CPU (GPU geht nicht)" : "Grafikkarte (GPU)", n); break;
    case R_FPS: g_strlcpy(b, cfg_fps ? "An" : "Aus", n); break;
    }
}
static gboolean is_btn(int id) { return id == M_PLAY || id == M_SET || id == M_QUIT || id == M_RESET || id == M_BACK || id == M_START || id == M_ROBOT || id == M_HOSTP || id == M_HEND || id == M_STEST || id == M_INFO || (id >= M_LAN && id < M_SRV + 4) || (id >= M_TAB && id < M_KEY + NACT); }
static char *field_of(int id) { return id == R_NAME ? cfg_name : id == R_IP ? cfg_ip : id == R_PORT ? port_txt : NULL; }
static void menu_row(cairo_t *c, int id, const char *label, float cx, float y, float w, float h, float u) {
    gboolean s = sel == id, btn = is_btn(id);
    float x = cx - w / 2, ty = y + h * .5f + 6.5f * u, fs = 18 * u, vw = w * .5f, vx = x + w - vw;
    cairo_rectangle(c, x, y, w, h); cairo_set_source_rgba(c, .1, s ? .45 : .16, s ? .55 : .22, s ? .75 : .6); cairo_fill(c);
    if (s) { cairo_rectangle(c, x, y, 4 * u, h); cairo_set_source_rgb(c, .3, .95, 1); cairo_fill(c); }
    if (btn) text(c, cx, ty, fs, .5, label, 1, s ? 1 : .85, s ? 1 : .4, 1);
    else if (field_of(id)) {
        char b[48]; gboolean on = edit == id;
        text(c, x + 18 * u, ty, fs, 0, label, .9, .93, .96, 1);
        cairo_rectangle(c, vx, y + 6 * u, vw - 8 * u, h - 12 * u); cairo_set_source_rgba(c, 0, 0, 0, .55); cairo_fill_preserve(c);
        cairo_set_source_rgba(c, .3, .95, 1, on ? 1 : .25); cairo_set_line_width(c, 1.5f * u); cairo_stroke(c);
        g_snprintf(b, sizeof b, "%s%s", field_of(id), on && g_get_monotonic_time() / 500000 % 2 ? "|" : "");
        if (!b[0] && !on && id == R_IP) text(c, vx + 10 * u, ty, 15 * u, 0, "z. B. 192.168.1.20", .5, .55, .6, 1); else text(c, vx + 10 * u, ty, fs, 0, b, 1, .85, .4, 1);
    }
    else {
        char b[48]; int mn, mx, st, *v = slider(id, &mn, &mx, &st);
        row_value(id, b, sizeof b); text(c, x + 18 * u, ty, fs, 0, label, .9, .93, .96, 1);
        if (v) {
            float bx = vx, bw = vw - 80 * u, k = (*v - mn) / (float)(mx - mn), my = y + h / 2;
            cairo_rectangle(c, bx, my - 3 * u, bw, 6 * u); cairo_set_source_rgba(c, 0, 0, 0, .6); cairo_fill(c);
            cairo_rectangle(c, bx, my - 3 * u, bw * k, 6 * u); cairo_set_source_rgb(c, .3, .85, .95); cairo_fill(c);
            cairo_arc(c, bx + bw * k, my, 8 * u, 0, 2 * PI); cairo_set_source_rgb(c, 1, 1, 1); cairo_fill(c);
            text(c, x + w - 14 * u, ty, 16 * u, 1, b, 1, .85, .4, 1);
            vw = bw;
        } else {
            text(c, vx + 8 * u, ty, 24 * u, 0, "‹", .4, .95, 1, 1); text(c, x + w - 14 * u, ty, 24 * u, 1, "›", .4, .95, 1, 1);
            text(c, vx + vw / 2, ty, fs, .5, b, 1, .85, .4, 1);
        }
    }
    if (nhits < (int)G_N_ELEMENTS(hits)) hits[nhits++] = (Hit){x, y, w, h, vx, vw, id};
}
static gboolean new_map(void) { return cfg_map < NMAP && cfg_map != cur_map; }      // andere Karte gewählt: gilt ab einer neuen Runde
/* Grundriss einer Karte für Minikarte und Auswahl */
static void draw_plan(cairo_t *c, int m, int size, float ox, float oy, float s, float a) {
    const Grid *G = grid_of(m, size); const int MW = G->w, MH = G->h;
    if (m == MAP_HALL) { cairo_set_source_rgba(c, .5, .65, .8, .6 * a); for (int j = 0; j < MH; j++) for (int i = 0; i < MW; i++) if (G->row[j][i] != '.') cairo_rectangle(c, ox + i * s, oy + j * s, s, s); cairo_fill(c); return; }
    static const float bg[NMAP][3] = {{0}, {.80f, .62f, .38f}, {.25f, .36f, .18f}, {.88f, .80f, .56f}}; cairo_set_source_rgba(c, bg[m][0], bg[m][1], bg[m][2], .62 * a); cairo_rectangle(c, ox, oy, MW * s, MH * s); cairo_fill(c);
    for (int j = 0; j < MH; j++) for (int i = 0; i < MW; i++) {
        char k = G->row[j][i]; float x = ox + (i + .5f) * s, y = oy + (j + .5f) * s, r = s * .5f; const float *q = NULL; static const float WA[3] = {.12f, .5f, .75f}, RO[3] = {.42f, .4f, .38f}, SR[3] = {.55f, .34f, .2f}, TR[3] = {.08f, .22f, .08f}, PA[3] = {.2f, .55f, .15f}, BX[3] = {.4f, .25f, .12f};
        if (k == '~') q = WA; else if (strchr("OR#", k)) q = m == MAP_HILLS ? RO : SR; else if (k == 'T') q = TR; else if (strchr("Pc", k)) { q = PA; r *= .8f; } else if (strchr("KkbwltjB", k)) { q = BX; r *= .7f; }
        if (!q) continue;
        cairo_set_source_rgba(c, q[0], q[1], q[2], .95 * a); if (strchr("~O#KkwB", k)) cairo_rectangle(c, x - r, y - r, 2 * r, 2 * r); else cairo_arc(c, x, y, r, 0, 2 * PI);
        cairo_fill(c);
    }
    for (int k = 0; k < 3; k++) if (G->house[k].x) {           // Häuser mit offenen Türen
        float x = ox + G->house[k].x * s, y = oy + G->house[k].y * s, L = 3 * s, A = 1.1f * s, B = 1.9f * s; gboolean q = G->house[k].rot; cairo_set_source_rgba(c, .25, .13, .06, .45 * a); cairo_rectangle(c, x, y, L, L); cairo_fill(c);
        for (int e = 0; e < 2; e++) { float v = e * L; if (q) { cairo_move_to(c, x, y + v); cairo_line_to(c, x + A, y + v); cairo_move_to(c, x + B, y + v); cairo_line_to(c, x + L, y + v); cairo_move_to(c, x + v, y); cairo_line_to(c, x + v, y + L); } else { cairo_move_to(c, x + v, y); cairo_line_to(c, x + v, y + A); cairo_move_to(c, x + v, y + B); cairo_line_to(c, x + v, y + L); cairo_move_to(c, x, y + v); cairo_line_to(c, x + L, y + v); } }
        cairo_set_source_rgba(c, .16, .08, .03, a); cairo_set_line_width(c, s * .28); cairo_stroke(c);
    }
}
/* Zelle der Spielertabelle: mit Pfeilen, wenn man etwas wählen kann, sonst nur Text */
static void cell(cairo_t *c, int id, const char *t, float x, float y, float w, float h, float u, const float *k, gboolean on) {
    gboolean s = on && sel == id; float ty = y + h * .5f + 5.5f * u;
    cairo_rectangle(c, x, y, w, h); if (s) cairo_set_source_rgba(c, .1, .45, .55, .8); else cairo_set_source_rgba(c, .1, .16, .22, on ? .7 : .35); cairo_fill(c);
    if (s) { cairo_rectangle(c, x, y + h - 3 * u, w, 3 * u); cairo_set_source_rgb(c, .3, .95, 1); cairo_fill(c); }
    text(c, x + w / 2, ty, 15.5f * u, .5, t, k[0], k[1], k[2], 1);
    if (!on) return;
    text(c, x + 8 * u, ty + u, 21 * u, 0, "‹", .4, .95, 1, 1); text(c, x + w - 8 * u, ty + u, 21 * u, 1, "›", .4, .95, 1, 1);
    if (nhits < (int)G_N_ELEMENTS(hits)) hits[nhits++] = (Hit){x, y, w, h, x, w, id};
}
static void draw_setup(cairo_t *c, float cx, float u) {             // Seite „Spielen“: Plätze, Karte, Start
    static const float GREY[3] = {.5f, .56f, .62f}, WHITE[3] = {.95f, .97f, 1}, GOLD[3] = {1, .85f, .4f}, KIC[3] = {1, .6f, .35f}, NET[3] = {.4f, .9f, 1}, TC_[3][3] = {{.8f, .84f, .88f}, {1, .42f, .36f}, {.45f, .65f, 1}};
    static const char *KN[] = {"Geschlossen", "KI-Gegner", "Netzwerk"}; const float x0 = cx - 440 * u, X[3] = {x0 + 34 * u, x0 + 198 * u, x0 + 424 * u}, CW[3] = {160 * u, 222 * u, 146 * u}, rh = 36 * u; char b[160];
    if (in_table(sel)) focus = (sel - R_TYP) % MAXP;
    text(c, cx, 50 * u, 36 * u, .5, "SPIEL EINRICHTEN", .4, .95, 1, 1);
    static const char *HD[] = {"SPIELER", "FIGUR", "TEAM"}; for (int i = 0; i < 3; i++) text(c, X[i] + CW[i] / 2, 82 * u, 13 * u, .5, HD[i], .55, .7, .8, 1);
    for (int i = 0; i < MAXP; i++) {
        const Slot *q = &slot[i]; const float y = (90 + i * 39) * u; const gboolean da = i && q->kind == SL_LAN && live[i].kind == SL_LAN && pl[i].active;
        if (i == focus) { cairo_rectangle(c, x0, y, 30 * u, rh); cairo_set_source_rgba(c, .3, .95, 1, .3); cairo_fill(c); }
        g_snprintf(b, sizeof b, "%d", i + 1); text(c, x0 + 15 * u, y + rh * .5f + 5.5f * u, 15 * u, .5, b, .7, .8, .9, 1);
        cell(c, R_TYP + i, i ? KN[q->kind] : "Du", X[0], y, CW[0], rh, u, !i ? WHITE : q->kind == SL_KI ? KIC : q->kind ? NET : GREY, i > 0);
        if (!i || q->kind == SL_KI) cell(c, R_FIG + i, !i ? ROB[cfg_rob].name : q->fig == NROB ? "Zufall" : ROB[q->fig].name, X[1], y, CW[1], rh, u, GOLD, TRUE);
        else cell(c, 0, !q->kind ? "–" : da ? pname[i] : "frei für Mitspieler", X[1], y, CW[1], rh, u, da ? WHITE : GREY, FALSE);
        if (q->kind) cell(c, R_TEAM + i, TN2[q->team], X[2], y, CW[2], rh, u, TC_[q->team], TRUE); else cell(c, 0, "–", X[2], y, CW[2], rh, u, GREY, FALSE);
    }
    const float mid = x0 + 285 * u;
    menu_row(c, R_MAP, "Karte", mid, 412 * u, 570 * u, rh, u); menu_row(c, M_DIFF, "Stärke der KI", mid, 451 * u, 570 * u, rh, u);
    const gboolean ok = slots_ok(), on = started && !over, neu = on && (slots_differ() || new_map());
    text(c, mid, 510 * u, 13 * u, .5, slot_teams(slot) ? "Wer im selben Team ist, kann sich nicht verletzen und sammelt gemeinsam Punkte." : "Ohne Team kämpft jeder gegen jeden.", .65, .74, .82, 1);
    if (!ok) g_strlcpy(b, slot_count(slot, SL_OFF) == MAXP - 1 ? "Es fehlt ein Gegner: Stell einen Platz auf KI-Gegner oder Netzwerk." : "Alle sind in deinem Team. Gib jemandem ein anderes Team.", sizeof b);
    else if (neu) g_strlcpy(b, "Die Änderungen gelten ab der neuen Runde.", sizeof b);
    else if (slot_count(slot, SL_LAN) > 1) { if (my_port) g_snprintf(b, sizeof b, "Mitspieler finden dich unter „LAN-Spiel“ oder mit %s:%d", my_addr[0] ? my_addr : "127.0.0.1", my_port); else g_strlcpy(b, "Dein Server konnte nicht starten (Port belegt).", sizeof b); }
    else b[0] = 0;
    const gboolean gut = ok && (neu || my_port || slot_count(slot, SL_LAN) < 2);
    text(c, mid, 532 * u, 13.5f * u, .5, b, gut ? .5 : 1, gut ? 1 : .5, gut ? .6 : .35, 1);
    menu_row(c, M_START, !on ? "Spiel starten" : neu ? "Neue Runde mit diesen Einstellungen" : "Weiterspielen", mid, 552 * u, 570 * u, 44 * u, u);
    if (lan() && started) menu_row(c, M_HEND, "LAN-Spiel beenden", mid, 602 * u, 570 * u, rh, u);
    menu_row(c, M_BACK, "Zurück", mid, 644 * u, 570 * u, 40 * u, u);
    /* rechts: Figur des gewählten Platzes und Grundriss der Karte */
    const float fx = cx + SEL_X * u; const Slot *q = &slot[focus]; const int f = focus_fig(); const gboolean zu = focus && q->kind == SL_KI && q->fig == NROB;
    if (f < 0) text(c, fx, 300 * u, 17 * u, .5, q->kind ? "Wartet auf einen Mitspieler" : "Platz geschlossen", .6, .68, .75, 1);
    else { text(c, fx, 484 * u, 19 * u, .5, zu ? "Zufall" : ROB[f].name, 1, .85, .4, 1); text(c, fx, 504 * u, 13.5f * u, .5, zu ? "Bei jedem Einstieg jemand anderes" : ROB[f].text, .75, .85, .95, 1); }
    const Grid *G = grid_of(0, round_size()); const float ms = 6 * u * BW / G->w, mx = fx - G->w * ms / 2, my = 528 * u; const int cm = cfg_map < NMAP ? cfg_map : (int)(g_get_monotonic_time() / 1200000 % NMAP);
    cairo_set_source_rgba(c, 0, .04, .08, .7); cairo_rectangle(c, mx - 4 * u, my - 4 * u, G->w * ms + 8 * u, G->h * ms + 8 * u); cairo_fill(c); draw_plan(c, cm, round_size(), mx, my, ms, 1);
    row_value(R_MAP, b, sizeof b); text(c, fx, my + G->h * ms + 24 * u, 14 * u, .5, b, 1, .85, .4, 1);
}
static void draw_settings(cairo_t *c, float cx, float u) {          // Rand bleibt hell, damit man die Wirkung sofort sieht
    static const char *TN[] = {"Audio", "Grafik", "Tasten-Steuerung", "Maus", "Netzwerk"}; static const float TX[NTAB + 1] = {0, 96, 196, 376, 464, 582}; float y = 176 * u; char b[96];
    cairo_set_source_rgba(c, 0, .02, .05, .82); cairo_rectangle(c, cx - 320 * u, 30 * u, 640 * u, 640 * u); cairo_fill(c);
    text(c, cx, 82 * u, 38 * u, .5, "EINSTELLUNGEN", .4, .95, 1, 1);
    for (int i = 0; i < NTAB; i++) {
        const float x = cx + (TX[i] - 290) * u, tw = (TX[i + 1] - TX[i] - 2) * u, ty = 106 * u, th = 42 * u; const gboolean a = tab == i, s = sel == M_TAB + i;
        cairo_rectangle(c, x, ty, tw, th); cairo_set_source_rgba(c, .1, a ? .42 : s ? .3 : .16, a ? .52 : s ? .38 : .22, a ? .9 : .6); cairo_fill(c);
        if (a || s) { cairo_rectangle(c, x, ty + th - 4 * u, tw, 4 * u); cairo_set_source_rgba(c, .3, .95, 1, a ? 1 : .4); cairo_fill(c); }
        text(c, x + tw / 2, ty + 27 * u, 17 * u, .5, TN[i], 1, a ? 1 : .85, a ? 1 : .6, 1); hits[nhits++] = (Hit){x, ty, tw, th, x, tw, M_TAB + i};
    }
    static const struct { int id; const char *n; } ro[] = {{R_MUTE, "Ton"}, {R_SMODE, "Tonmodus"}, {R_VOL, "Gesamtlautstärke"}, {R_SND + V_STEP, "Laufgeräusche"}, {R_SND + V_SHOT, "Schussgeräusche"}, {R_SND + V_REST, "Übrige Geräusche"}, {R_GPU, "Berechnung"}, {R_RES, "Auflösung"}, {R_AA, "Kantenglättung"}, {R_TEX, "Texturen"}, {R_FOV, "Sichtfeld"},
        {R_BRI, "Helligkeit"}, {R_FULL, "Vollbild"}, {R_FPS, "Bildrate anzeigen"}};
    if (tab < 2) for (int i = tab ? 6 : 0; i < (tab ? 14 : 6); i++) { menu_row(c, ro[i].id, ro[i].n, cx, y, 580 * u, 40 * u, u); y += 46 * u; }
    if (!tab) {
        if (stest > 0) g_snprintf(b, sizeof b, "Hörprobe: %s", TESTN[stest - 1]); else g_strlcpy(b, "Hörprobe rundherum abspielen", sizeof b);
        menu_row(c, M_STEST, b, cx, y, 580 * u, 40 * u, u); y += 46 * u;
        char z[2][128]; g_mutex_lock(&amx); memcpy(z, snd_info, sizeof z); g_mutex_unlock(&amx);
        for (int i = 0; i < 2; i++) text(c, cx, y + (18 + i * 20) * u, 13 * u, .5, z[i], .5, 1, .6, 1);
        text(c, cx, y + 64 * u, 12.5f * u, .5, "„Übrige“ sind Explosionen, Treffer, Nachladen und Hinweistöne.", .55, .65, .72, 1);
    }
    if (tab == 1) text(c, cx, y + 16 * u, 12.5f * u, .5, cfg_gpu && gpu_bad ? gpu_why : cfg_aa == 2 && !gpu ? "Maximale Kantenglättung rechnet das Bild vierfach. Ruckelt es, nimm „Schnell“." : "Höhere Auflösung wirkt nur, wenn das Fenster groß genug ist. Weniger = schneller.", .55, .65, .72, 1);
    if (tab == 3) { menu_row(c, R_MOUSE, "Mausgeschwindigkeit", cx, y, 580 * u, 40 * u, u); text(c, cx, y + 62 * u, 12.5f * u, .5, "100 % ist normal. Höher = schneller umsehen. Gilt auch im Zielfernrohr.", .55, .65, .72, 1); }
    if (tab == 4) {
        menu_row(c, R_PORT, "Port", cx, y, 580 * u, 40 * u, u);
        if (port_bad) g_snprintf(b, sizeof b, "Bitte eine Zahl von %d bis %d eingeben.", PORT_MIN, PORT_MAX); else if (!my_port) g_snprintf(b, sizeof b, "Port %d ist belegt, bitte einen anderen wählen.", port_base);
        else g_snprintf(b, sizeof b, "Dein Spiel nutzt nur Port %d (TCP und UDP).", my_port);
        const gboolean gut = !port_bad && my_port; text(c, cx, y + 64 * u, 14 * u, .5, b, gut ? .5 : 1, gut ? 1 : .6, gut ? .6 : .35, 1);
        static const char *PX[] = {"Enter übernimmt den Port, ein Neustart ist nicht nötig.", "Stellt bei allen Mitspielern denselben Port ein, sonst findet ihr euch nicht.", "Gib diesen Port in der Firewall frei, für TCP und UDP."};
        for (int i = 0; i < 3; i++) text(c, cx, y + (94 + i * 20) * u, 12.5f * u, .5, PX[i], .55, .65, .72, 1);
    }
    if (tab == 2) {
        for (int i = 0; i < NACT; i++) {
            const float x = cx + (i < 7 ? -290 : 3) * u, yy = y + i % 7 * 42 * u, kw = 287 * u, kh = 37 * u; const gboolean s = sel == M_KEY + i, g = grab == i + 1;
            cairo_rectangle(c, x, yy, kw, kh); cairo_set_source_rgba(c, .1, s ? .45 : .16, s ? .55 : .22, s ? .75 : .6); cairo_fill(c);
            text(c, x + 14 * u, yy + 24 * u, 16 * u, 0, ACT[i].name, .9, .93, .96, 1);
            cairo_rectangle(c, x + 148 * u, yy + 5 * u, kw - 154 * u, kh - 10 * u); cairo_set_source_rgba(c, 0, 0, 0, .55); cairo_fill_preserve(c); cairo_set_source_rgba(c, .3, .95, 1, g ? 1 : .25); cairo_set_line_width(c, 1.5f * u); cairo_stroke(c);
            text(c, x + 148 * u + (kw - 154 * u) / 2, yy + 24 * u, (g ? 13 : 16) * u, .5, g ? "Taste drücken …" : key_label(keymap[i]), g ? .4 : 1, g ? .95 : .85, g ? 1 : .4, 1);
            hits[nhits++] = (Hit){x, yy, kw, kh, x, kw, M_KEY + i};
        }
        y += 7 * 42 * u;
        g_strlcpy(b, grab ? "Neue Taste drücken, Esc bricht ab." : key_msg[0] ? key_msg : "Anklicken und die neue Taste drücken.", sizeof b); text(c, cx, y + 16 * u, 14 * u, .5, b, .5, 1, .6, 1);
        static const char *FX[] = {"Immer fest: Maus oder Pfeiltasten = umsehen  ·  Linksklick = schießen", "Rechtsklick = Zielfernrohr  ·  Mittelklick = Granate  ·  Mausrad oder 1–5 = Waffe  ·  Esc = Menü"};
        for (int i = 0; i < 2; i++) text(c, cx, y + (46 + i * 20) * u, 12.5f * u, .5, FX[i], .6, .68, .75, 1);
    }
    menu_row(c, M_RESET, "Standardwerte", cx - 148 * u, 610 * u, 284 * u, 42 * u, u);
    menu_row(c, M_BACK, "Zurück", cx + 148 * u, 610 * u, 284 * u, 42 * u, u);
}
static void draw_menu(cairo_t *c, int w, int h) {
    float u = fminf(h / 720.f, w / 900.f), cx = w / 2.f, y; char b[64];
    nhits = 0;
    cairo_save(c); cairo_translate(c, 0, (h - 720 * u) / 2);
    if (page == 1) draw_settings(c, cx, u);
    else if (page == 3) draw_setup(c, cx, u);
    else if (page == 4) {
        cairo_set_source_rgba(c, 0, .02, .05, .86); cairo_rectangle(c, cx - 320 * u, 150 * u, 640 * u, 380 * u); cairo_fill(c);
        text(c, cx, 212 * u, 38 * u, .5, "INFORMATIONEN", .4, .95, 1, 1);
        text(c, cx, 268 * u, 26 * u, .5, "Johnnys Shooter", 1, 1, 1, 1); text(c, cx, 304 * u, 19 * u, .5, "Version " VERSION, 1, .85, .4, 1);
        text(c, cx, 360 * u, 15 * u, .5, "Hergestellt von", .6, .68, .75, 1); text(c, cx, 390 * u, 24 * u, .5, "Johannes Krämer", 1, 1, 1, 1);
        text(c, cx, 430 * u, 14 * u, .5, "© 2026 Johannes Krämer  ·  MIT-Lizenz", .6, .68, .75, 1);
        menu_row(c, M_BACK, "Zurück", cx, 464 * u, 580 * u, 42 * u, u);
    }
    else if (page == 2) {
        net_search();
        cairo_set_source_rgba(c, 0, .02, .05, .86); cairo_rectangle(c, cx - 320 * u, 30 * u, 640 * u, 660 * u); cairo_fill(c);
        text(c, cx, 82 * u, 38 * u, .5, "LAN-SPIEL", .4, .95, 1, 1);
        char l[160];
        if (client) g_snprintf(l, sizeof l, "Verbunden mit dem Server von %s", who_name(0));
        else if (!my_port) g_snprintf(l, sizeof l, "Port %d ist belegt, wähle unter „Einstellungen → Netzwerk“ einen anderen", port_base);
        else if (seats() < 2) g_strlcpy(l, "Zum Einladen brauchst du unter „Spielen“ einen Netzwerk-Platz", sizeof l);
        else g_snprintf(l, sizeof l, "Dein Server läuft:  %s:%d  ·  %d Mitspieler", my_addr[0] ? my_addr : "kein Netzwerk", my_port, nclients());
        text(c, cx, 116 * u, 16 * u, .5, l, .5, 1, .6, 1);
        y = 136 * u;
        #define ROW(id, t) do { menu_row(c, id, t, cx, y, 580 * u, 38 * u, u); y += 42 * u; } while (0)
        ROW(R_NAME, "Dein Name");
        if (!client) ROW(R_ROB, "Deine Figur");
        if (!client) ROW(M_HOSTP, "Selbst einladen: Plätze und Teams festlegen …");
        else { g_snprintf(l, sizeof l, grp(me) ? "Der Gastgeber hat dich Team %s zugeteilt." : teams ? "Du spielst ohne Team." : "Hier spielt jeder gegen jeden.", TN2[grp(me)]); text(c, cx, y + 14 * u, 14 * u, .5, l, .6, .68, .75, 1); }
        if (client) y += 24 * u;
        y += 8 * u; text(c, cx - 290 * u, y + 16 * u, 15 * u, 0, "BEI ANDEREN MITSPIELEN", .55, .7, .8, 1); y += 26 * u;
        if (!client) ROW(R_IP, "IP-Adresse");
        ROW(M_CONN, client ? "Trennen" : up.fd >= 0 ? "Abbrechen" : "Verbinden");
        text(c, cx, y + 14 * u, 14 * u, .5, net_msg, 1, .6, .35, 1); y += 24 * u;
        if (!client) {
            int n = 0;
            text(c, cx - 290 * u, y + 16 * u, 15 * u, 0, "GEFUNDENE SPIELE", .55, .7, .8, 1); y += 26 * u;
            for (int i = 0; i < 4; i++) if (found[i].seen) {
                char ip[32]; inet_ntop(AF_INET, &found[i].ip, ip, sizeof ip); const Found *f = &found[i];
                char pl_[24]; if (f->players < f->max) g_snprintf(pl_, sizeof pl_, "%d/%d Plätze", f->players, f->max); else g_strlcpy(pl_, "voll", sizeof pl_);
                g_snprintf(l, sizeof l, "%s · %s · %s · %d Bot%s%s", f->name, ip, pl_, f->bots, f->bots == 1 ? "" : "s", f->teams ? " · Teams" : "");
                menu_row(c, M_SRV + i, l, cx, y, 580 * u, 36 * u, u); y += 40 * u; n++;
            }
            if (!n) text(c, cx, y + 22 * u, 15 * u, .5, "Suche im Netzwerk …", .6, .68, .75, 1);
        }
        menu_row(c, M_BACK, "Zurück", cx, 640 * u, 580 * u, 40 * u, u);
        #undef ROW
    } else {
        cairo_set_source_rgba(c, 0, .02, .05, .62); cairo_paint(c);
        gboolean lose = over && !won(me);
        text(c, cx, 150 * u, 72 * u, .5, !started ? "JOHNNYS SHOOTER" : over ? (lose ? "NIEDERLAGE" : "SIEG!") : lan() ? "MENÜ" : "PAUSE", lose ? 1 : .4, lose ? .3 : .95, lose ? .25 : 1, 1);
        if (over && many()) text(c, cx, 200 * u, 24 * u, .5, winner > WTEAM && winner < KI ? winner == WTEAM + 1 ? "Team Rot gewinnt" : "Team Blau gewinnt" : who_name(winner), 1, 1, 1, 1);
        else if (over) { g_snprintf(b, sizeof b, "%d : %d", P.frags, E.frags); text(c, cx, 200 * u, 34 * u, .5, b, 1, 1, 1, 1); }
        else text(c, cx, 195 * u, 19 * u, .5, lan() ? "Das LAN-Spiel läuft weiter!" : "Gegen die KI oder mit Freunden im Netzwerk", .75, .85, .95, 1);
        y = 228 * u;
        menu_row(c, M_PLAY, over ? "Neue Runde" : started ? "Weiterspielen" : "Spielen", cx, y, 420 * u, 46 * u, u);
        gboolean rb = started && !over && !client; float st = (rb ? 45 : 54) * u, rh = (rb ? 40 : 46) * u; y += rb ? 50 * u : st;
        if (rb) { menu_row(c, M_ROBOT, "Spieler und Karte", cx, y, 420 * u, rh, u); y += st; }
        menu_row(c, M_LAN, "LAN-Spiel", cx, y, 420 * u, rh, u);
        menu_row(c, M_SET, "Einstellungen", cx, y + st, 420 * u, rh, u);
        menu_row(c, M_INFO, "Informationen", cx, y + 2 * st, 420 * u, rh, u);
        menu_row(c, M_QUIT, "Beenden", cx, y + 3 * st, 420 * u, rh, u);
        char k1[64], k2[64], k3[64], k4[64]; g_snprintf(k1, sizeof k1, "%s %s %s %s", key_label(keymap[A_FWD]), key_label(keymap[A_LEFT]), key_label(keymap[A_BACK]), key_label(keymap[A_RIGHT]));
        g_snprintf(k2, sizeof k2, "Linksklick / %s", key_label(keymap[A_SHOOT])); g_snprintf(k3, sizeof k3, "1–5 / Mausrad / %s", key_label(keymap[A_LAST])); g_snprintf(k4, sizeof k4, "%s halten", key_label(keymap[A_USE]));
        char k5[64], ks[4][24]; g_snprintf(k5, sizeof k5, "%s · %s", key_label(keymap[A_FULL]), key_label(keymap[A_MUTE])); for (int i = 0; i < 4; i++) g_strlcpy(ks[i], key_label(keymap[(int[]){A_RELOAD, A_NADE, A_RUN, A_JUMP}[i]]), sizeof ks[i]);
        const char *hl[][2] = {{k1, "Bewegen"}, {"Maus / Pfeile", "Umsehen"}, {k2, "Schießen"}, {"Rechtsklick", "Zielfernrohr"}, {ks[0], "Nachladen"}, {k3, "Waffe wechseln"},
            {ks[1], "Granate werfen"}, {k4, "Bombe legen, entschärfen"}, {ks[2], "Rennen (hörbar)"}, {ks[3], "Springen"}, {k5, "Vollbild · Ton"}, {"Esc", "Menü"}};
        for (int i = 0; i < 12; i++) {
            float x = cx + (i < 6 ? -190 : 170) * u, yy = (532 + i % 6 * 26) * u;
            text(c, x - 10 * u, yy, 15 * u, 1, hl[i][0], .4, .95, 1, 1); text(c, x + 10 * u, yy, 15 * u, 0, hl[i][1], .9, .9, .9, 1);
        }
    }
    cairo_restore(c);
    for (int i = 0; i < nhits; i++) hits[i].y += (h - 720 * u) / 2;
}
static Hit *hit_at(float x, float y) {
    for (int i = 0; i < nhits; i++) if (x >= hits[i].x && x < hits[i].x + hits[i].w && y >= hits[i].y && y < hits[i].y + hits[i].h) return &hits[i];
    return NULL;
}
static void drag_to(int id, float x) {
    int mn, mx, st; if (!slider(id, &mn, &mx, &st)) return;
    for (int i = 0; i < nhits; i++) if (hits[i].id == id) set_slider(id, mn + clampf((x - hits[i].vx) / hits[i].vw, 0, 1) * (mx - mn) + .5f);
}
static void edit_done(void);
static void menu_click(float x, float y) {
    Hit *q = hit_at(x, y); int mn, mx, st;
    if (!q || g_get_monotonic_time() < menu_lock) return;
    if (edit && edit != q->id) edit_done();
    sel = q->id; edit = field_of(sel) ? sel : 0; grab = 0;
    if (edit) return;
    if (slider(sel, &mn, &mx, &st)) { if (x > q->vx - 12) { drag = sel; drag_to(sel, x); } }
    else if (is_btn(sel)) menu_action(sel);
    else { change(sel, x >= q->vx && x < q->vx + q->vw / 2 ? -1 : 1); cfg_save(); }
}
static gboolean menu_key(guint k) {
    int n = nhits, i = 0;
    if (!n) return FALSE;
    while (i < n - 1 && hits[i].id != sel) i++;
    const gboolean up = k == GDK_KEY_Up || k == GDK_KEY_w, down = k == GDK_KEY_Down || k == GDK_KEY_s;
    if (in_table(sel) && (up || down)) {                            // in der Tabelle in derselben Spalte bleiben
        const int c0 = (sel - R_TYP) / MAXP * MAXP + R_TYP; int q = sel + (down ? 1 : -1);
        for (; q >= c0 && q < c0 + MAXP; q += down ? 1 : -1) for (int j = 0; j < n; j++) if (hits[j].id == q) { sel = q; return TRUE; }
        sel = down ? R_MAP : M_BACK; return TRUE;
    }
    if (sel >= M_TAB && sel < M_TAB + NTAB && (up || down)) { sel = down ? hits[NTAB].id : hits[n - 1].id; return TRUE; }      // die Reiter zählen als eine Zeile
    switch (k) {
    case GDK_KEY_Up: case GDK_KEY_w: sel = hits[(i + n - 1) % n].id; if (sel >= M_TAB && sel < M_TAB + NTAB) sel = M_TAB + tab; edit = field_of(sel) ? sel : 0; return TRUE;
    case GDK_KEY_Down: case GDK_KEY_Tab: case GDK_KEY_s: sel = hits[(i + 1) % n].id; if (sel >= M_TAB && sel < M_TAB + NTAB && k != GDK_KEY_Tab) sel = M_TAB + tab; edit = field_of(sel) ? sel : 0; return TRUE;
    case GDK_KEY_Left: case GDK_KEY_a: change(sel, -1); cfg_save(); return TRUE;
    case GDK_KEY_Right: case GDK_KEY_d: change(sel, 1); cfg_save(); return TRUE;
    case GDK_KEY_Escape: if (page) menu_action(M_BACK); return TRUE;
    case GDK_KEY_Return: case GDK_KEY_KP_Enter: case GDK_KEY_space: {
        int mn, mx, st;
        if (g_get_monotonic_time() < menu_lock || slider(sel, &mn, &mx, &st)) return TRUE;
        if (field_of(sel)) edit = sel; else if (is_btn(sel)) menu_action(sel); else { change(sel, 1); cfg_save(); }
        return TRUE; }
    }
    return FALSE;
}
static void edit_done(void) {
    if (edit == R_NAME) { clean_name(cfg_name, cfg_name); if (!client) { g_strlcpy(pname[0], cfg_name, NAMELEN); send_names(); } }
    if (edit == R_PORT) { const int p = atoi(port_txt); port_bad = p < PORT_MIN || p > PORT_MAX; set_port(port_bad ? port_base : p); }
    edit = 0; cfg_save();
}
static void edit_insert(const char *t) {
    char *f = field_of(edit); int n = strlen(f);
    for (; *t; t = g_utf8_next_char(t)) {
        gunichar ch = g_utf8_get_char(t); int l = g_utf8_next_char(t) - t;
        if (!g_unichar_isprint(ch) || n + l >= NAMELEN || (edit == R_IP && !strchr("0123456789.:", *t)) || (edit == R_PORT && (!g_ascii_isdigit(*t) || n >= 5))) continue;
        memcpy(f + n, t, l); n += l; f[n] = 0;
    }
}
static gboolean edit_key(GdkEventKey *e) {                          // Texteingabe im Menü; TRUE = verbraucht
    char *f = field_of(edit), u[8];
    switch (e->keyval) {
    case GDK_KEY_Up: case GDK_KEY_Down: case GDK_KEY_Tab: edit_done(); return FALSE;
    case GDK_KEY_Escape: edit_done(); return TRUE;
    case GDK_KEY_Return: case GDK_KEY_KP_Enter: { gboolean ip = edit == R_IP; edit_done(); if (ip) menu_action(M_CONN); return TRUE; }
    case GDK_KEY_BackSpace: if (*f) *g_utf8_find_prev_char(f, f + strlen(f)) = 0; return TRUE;
    case GDK_KEY_F11: return FALSE;
    }
    if (e->state & GDK_CONTROL_MASK) {
        if (gdk_keyval_to_lower(e->keyval) == GDK_KEY_v) { char *t = gtk_clipboard_wait_for_text(gtk_clipboard_get(GDK_SELECTION_CLIPBOARD)); if (t && edit) edit_insert(t); g_free(t); }
        return TRUE;
    }
    gunichar ch = gdk_keyval_to_unicode(e->keyval);
    if (ch) { u[g_unichar_to_utf8(ch, u)] = 0; edit_insert(u); }
    return TRUE;
}
static void name_tag(cairo_t *c, int i, int w, int h, float u) {
    Ent q_ = ent(i), *q = &q_; const float *k = pcol(i); float x = q->x - cx0, y = q->y - cy0, d = x * cfx + y * cfy;
    if (d < .3f || !clear_line(cx0, cy0, q->x, q->y)) return;
    float sx = (W * .5f + (x * crx + y * cry) / d * SC) * w / W, sy = (HOR - (q->z + .98f - cz0) / d * SC) * h / H;
    text(c, sx, sy, clampf(34 / d, 11, 22) * u, .5, who_name(i), .5 + k[0] / 2, .5 + k[1] / 2, .5 + k[2] / 2, .95);
}
static void draw_hud(cairo_t *c, int w, int h) {
    float u = h / 720.f; char b[96];
    cairo_select_font_face(c, "sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    if (started && (captured || page != 3)) {
        EACH_ID(i) if (i != me && ent(i).alive && (many() || !is_ki(i))) name_tag(c, i, w, h, u);
        if (P.hurt > 0) {
            cairo_pattern_t *g = cairo_pattern_create_radial(w / 2., h / 2., h * .35, w / 2., h / 2., w * .62);
            cairo_pattern_add_color_stop_rgba(g, 0, .8, 0, 0, 0); cairo_pattern_add_color_stop_rgba(g, 1, .8, 0, 0, P.hurt * .7);
            cairo_set_source(c, g); cairo_paint(c); cairo_pattern_destroy(g);
            float a = wrap(P.hurt_dir - P.yaw) - PI / 2;             // Richtung des Treffers
            cairo_set_source_rgba(c, 1, .15, .1, P.hurt); cairo_set_line_width(c, 9 * u);
            cairo_arc(c, w / 2., h / 2., 105 * u, a - .32, a + .32); cairo_stroke(c);
        }
        if (zoom && P.alive) {                                      // Zielfernrohr
            double R = h * .46; cairo_save(c); cairo_set_fill_rule(c, CAIRO_FILL_RULE_EVEN_ODD); cairo_rectangle(c, 0, 0, w, h); cairo_arc(c, w / 2., h / 2., R, 0, 2 * PI);
            cairo_set_source_rgb(c, 0, 0, 0); cairo_fill(c); cairo_restore(c); cairo_set_source_rgba(c, 0, 0, 0, .9); cairo_set_line_width(c, 1.6 * u);
            cairo_move_to(c, w / 2. - R, h / 2.); cairo_line_to(c, w / 2. + R, h / 2.); cairo_move_to(c, w / 2., h / 2. - R); cairo_line_to(c, w / 2., h / 2. + R); cairo_stroke(c);
            cairo_set_source_rgb(c, 1, .15, .1); cairo_arc(c, w / 2., h / 2., 2.2 * u, 0, 2 * PI); cairo_fill(c);
        }
        if (P.alive && !over && !zoom) {
            float g = (7 + hypotf(P.vx, P.vy) * 2.5f + P.recoil * 12 + WP[P.weapon].pspread * 700 + WP[P.weapon].spread * 250) * u, l = 9 * u;
            for (int pass = 0; pass < 2; pass++) {
                cairo_set_line_width(c, (pass ? 2 : 4) * u);
                if (pass) cairo_set_source_rgba(c, .6, 1, .9, .95); else cairo_set_source_rgba(c, 0, 0, 0, .5);
                for (int i = 0; i < 4; i++) {
                    float dx = i == 0 ? 1 : i == 1 ? -1 : 0, dy = i == 2 ? 1 : i == 3 ? -1 : 0;
                    cairo_move_to(c, w / 2. + dx * g, h / 2. + dy * g); cairo_line_to(c, w / 2. + dx * (g + l), h / 2. + dy * (g + l));
                }
                cairo_stroke(c);
            }
            if (P.hitmark > 0) {
                if (P.headmark) cairo_set_source_rgb(c, 1, .25, .15); else cairo_set_source_rgb(c, 1, 1, 1);
                cairo_set_line_width(c, 3 * u);
                for (int i = 0; i < 4; i++) {
                    float dx = i & 1 ? 1 : -1, dy = i & 2 ? 1 : -1;
                    cairo_move_to(c, w / 2. + dx * 8 * u, h / 2. + dy * 8 * u); cairo_line_to(c, w / 2. + dx * 19 * u, h / 2. + dy * 19 * u);
                }
                cairo_stroke(c);
            }
        }
        /* Leben und Munition */
        float hx = 28 * u, hy = h - 34 * u, k = P.hp / 100;
        cairo_set_source_rgba(c, 0, 0, 0, .5); cairo_rectangle(c, hx, hy, 230 * u, 12 * u); cairo_fill(c);
        cairo_set_source_rgb(c, k > .5 ? .25 : 1, k > .25 ? .85 : .2, k > .5 ? .5 : .15); cairo_rectangle(c, hx, hy, 230 * u * k, 12 * u); cairo_fill(c);
        g_snprintf(b, sizeof b, "%d", (int)ceilf(P.hp)); text(c, hx, hy - 10 * u, 40 * u, 0, b, 1, 1, 1, 1);
        text(c, hx + 92 * u, hy - 10 * u, 15 * u, 0, "LEBEN", .7, .8, .9, 1);
        if (boosted(me)) {                                          // Erdbeere wirkt noch
            float q = boost_t[me] / BOOST_TIME, by = hy - 62 * u, ex = hx + 11 * u, ey = by - 13 * u;
            cairo_set_source_rgba(c, 0, 0, 0, .5); cairo_rectangle(c, hx, by, 230 * u, 7 * u); cairo_fill(c); cairo_set_source_rgb(c, 1, .25, .28); cairo_rectangle(c, hx, by, 230 * u * q, 7 * u); cairo_fill(c);
            cairo_move_to(c, ex, ey + 9 * u); cairo_curve_to(c, ex - 14 * u, ey - 2 * u, ex - 8 * u, ey - 10 * u, ex, ey - 7 * u); cairo_curve_to(c, ex + 8 * u, ey - 10 * u, ex + 14 * u, ey - 2 * u, ex, ey + 9 * u); cairo_fill(c);
            cairo_set_source_rgb(c, .35, .75, .25); cairo_move_to(c, ex - 7 * u, ey - 9 * u); cairo_line_to(c, ex + 7 * u, ey - 9 * u); cairo_line_to(c, ex, ey - 3 * u); cairo_fill(c);
            text(c, hx + 28 * u, by - 7 * u, 14 * u, 0, "Angriff, Schutz +50 %, Sprung x2", 1, .8, .8, 1);
        }
        const Weapon *wp = &WP[P.weapon]; int mag = P.mags[P.weapon], res = P.res[P.weapon]; gboolean low = mag <= wp->mag / 4;
        g_snprintf(b, sizeof b, "%d", mag); text(c, w - 105 * u, h - 26 * u, 46 * u, 1, b, 1, low ? .35 : 1, low ? .25 : 1, 1);
        if (wp->max) g_snprintf(b, sizeof b, "/ %d", res); else g_strlcpy(b, "unbegrenzt", sizeof b);
        text(c, w - 96 * u, h - 26 * u, (wp->max ? 24 : 13) * u, 0, b, .7, .8, .9, 1);
        text(c, w - 24 * u, h - 72 * u, 15 * u, 1, wp->name, 1, .85, .4, 1);
        for (int i = 0, k = 0; i < NW; i++) if (P.own >> i & 1) {   // Waffenleiste
            float bx = w - (24 + 26 * (4 - k)) * u - 20 * u, by = h - 112 * u; k++;
            cairo_rectangle(c, bx, by, 22 * u, 20 * u); if (i == P.weapon) cairo_set_source_rgba(c, 1, .8, .3, .9); else cairo_set_source_rgba(c, 0, .1, .15, .6); cairo_fill(c);
            g_snprintf(b, sizeof b, "%d", i + 1); text(c, bx + 11 * u, by + 15 * u, 13 * u, .5, b, i == P.weapon ? .1 : .8, i == P.weapon ? .1 : .85, i == P.weapon ? .1 : .9, 1);
        }
        for (int i = 0; i < P.nades; i++) {                         // Granaten
            cairo_set_source_rgb(c, .4, .65, .3); cairo_arc(c, (285 + i * 22) * u, h - 29 * u, 7 * u, 0, 2 * PI); cairo_fill(c); cairo_rectangle(c, (282 + i * 22) * u, h - 42 * u, 6 * u, 6 * u); cairo_fill(c);
        }
        if (P.nades) text(c, 278 * u, h - 48 * u, 12 * u, 0, key_label(keymap[A_NADE]), .7, .8, .9, 1);
        if (P.reload > 0) text(c, w / 2., h * .62, 18 * u, .5, "LADE NACH …", 1, .85, .4, 1);
        else if (P.alive && !mag) g_snprintf(b, sizeof b, "%s – NACHLADEN", key_label(keymap[A_RELOAD])), text(c, w / 2., h * .62, 18 * u, .5, res || !wp->max ? b : "LEER – ANDERE WAFFE WÄHLEN ODER GRÜNE KISTE SUCHEN", 1, .4, .3, 1);
        /* Bombe */
        if (bomb.state == B_PLANTED && !over) {
            gboolean bl = bomb.beep > .06f; g_snprintf(b, sizeof b, "BOMBE BEI %s   0:%02d", hypotf(bomb.x - SITES[0][0], bomb.y - SITES[0][1]) < hypotf(bomb.x - SITES[1][0], bomb.y - SITES[1][1]) ? "A" : "B", (int)ceilf(bomb.t)); text(c, w / 2., 176 * u, 24 * u, .5, b, 1, bl ? .25 : .6, .15, 1);
        } else if (bomb.state == B_CARRY && bomb.who == me && !over) text(c, w / 2., 176 * u, 17 * u, .5, "Du hast die Bombe – leg sie bei A oder B", 1, .7, .3, 1);
        int cb = P.alive && !over ? can_bomb(me) : 0;
        if (cb && bomb.actor == me) {
            text(c, w / 2., h * .7, 17 * u, .5, cb == 1 ? "Lege Bombe …" : "Entschärfe …", 1, 1, 1, 1);
            cairo_rectangle(c, w / 2. - 130 * u, h * .715, 260 * u, 12 * u); cairo_set_source_rgba(c, 0, 0, 0, .6); cairo_fill(c);
            cairo_rectangle(c, w / 2. - 130 * u, h * .715, 260 * u * bomb.prog, 12 * u); if (cb == 1) cairo_set_source_rgb(c, 1, .5, .15); else cairo_set_source_rgb(c, .3, .85, 1); cairo_fill(c);
        } else if (cb) { g_snprintf(b, sizeof b, "%s halten – Bombe %s", key_label(keymap[A_USE]), cb == 1 ? "legen" : "entschärfen"); text(c, w / 2., h * .7, 19 * u, .5, b, 1, .85, .4, 1); }
        /* Punktestand */
        if (many()) {                                               // Rangliste
            int o[MAXP + MAXBOT], n = 0; float ty = 34 * u;
            EACH_ID(i) if (ent(i).active) o[n++] = i;
            #define FR(i) (is_ki(i) ? bots[(i) - KI].frags : pl[i].frags)
            #define KEY(i) (FR(i) - 1000 * grp(i))                  // Teams untereinander, darin nach Punkten
            for (int i = 1; i < n; i++) for (int j = i; j > 0 && KEY(o[j]) > KEY(o[j - 1]); j--) { int t = o[j]; o[j] = o[j - 1]; o[j - 1] = t; }
            cairo_set_source_rgba(c, 0, .04, .08, .5); cairo_rectangle(c, 14 * u, ty - 6 * u, 230 * u, (n * 22 + 10) * u); cairo_fill(c);
            for (int i = 0; i < n; i++) {
                const float *k2 = pcol(o[i]);
                float ly = ty + (i * 22 + 13) * u;
                cairo_set_source_rgb(c, k2[0], k2[1], k2[2]); cairo_rectangle(c, 22 * u, ly - 10 * u, 10 * u, 10 * u); cairo_fill(c);
                float v = o[i] == me ? 1 : .8f; text(c, 40 * u, ly, 15 * u, 0, who_name(o[i]), v, v, o[i] == me ? .5 : .85, 1);
                g_snprintf(b, sizeof b, "%d", FR(o[i])); text(c, 234 * u, ly, 15 * u, 1, b, 1, 1, 1, 1);
            }
            #undef FR
            #undef KEY
            if (teams) {
                g_snprintf(b, sizeof b, "ROT  %d", tscore[1]); text(c, w / 2. - 16 * u, 40 * u, 28 * u, 1, b, 1, .4, .35, 1); text(c, w / 2., 40 * u, 28 * u, .5, ":", 1, 1, 1, 1);
                g_snprintf(b, sizeof b, "%d  BLAU", tscore[2]); text(c, w / 2. + 16 * u, 40 * u, 28 * u, 0, b, .45, .65, 1, 1);
            }
        } else { g_snprintf(b, sizeof b, "DU  %d : %d  KI", P.frags, E.frags); text(c, w / 2., 40 * u, 28 * u, .5, b, 1, 1, 1, 1); }
        if (feed_t > 0) for (int i = 0; i < 4; i++) text(c, w / 2., (86 + i * 19) * u, 14 * u, .5, feed[i], .9, .9, .9, fminf(1, feed_t) * (1 - i * .22f));
        gboolean solo = FALSE; EACH_ID(i) if (ent(i).active && !grp(i)) solo = TRUE;
        if (teams && solo) g_snprintf(b, sizeof b, "Team %d, einzeln %d Punkte  ·  %s", 2 * WIN_FRAGS, WIN_FRAGS, DN[diff]); else g_snprintf(b, sizeof b, "Zuerst %d Punkte%s  ·  %s", teams ? 2 * WIN_FRAGS : WIN_FRAGS, teams ? " je Team" : "", DN[diff]);
         text(c, w / 2., 60 * u, 13 * u, .5, b, .7, .8, .9, 1);
        /* Minikarte: Gegner nur sichtbar, wenn gesehen oder gerade gefeuert */
        float s = 7 * u * BW / MW * (1 + .12f * cur_size), ox = w - MW * s - 20 * u, oy = 20 * u;
        cairo_set_source_rgba(c, 0, .04, .08, .55); cairo_rectangle(c, ox, oy, MW * s, MH * s); cairo_fill(c);
        draw_plan(c, cur_map, cur_size, ox, oy, s, 1);
        for (int i = 0; i < NI; i++) if (items[i].t <= 0) {
            if (items[i].kind >= 10) cairo_set_source_rgb(c, .3, .7, 1); else if (items[i].kind == 2) cairo_set_source_rgb(c, 1, .4, .2); else if (items[i].kind) cairo_set_source_rgb(c, 1, .8, .2); else cairo_set_source_rgb(c, .3, 1, .4);
            cairo_arc(c, ox + items[i].x * s, oy + items[i].y * s, 2.4 * u, 0, 2 * PI); cairo_fill(c);
        }
        for (int i = 0; i < 2; i++) text(c, ox + SITES[i][0] * s, oy + SITES[i][1] * s + 5 * u, 14 * u, .5, i ? "B" : "A", 1, .6, .2, 1);
        if (bomb.state == B_LYING || (bomb.state == B_PLANTED && bomb.beep > .1f)) {
            cairo_rectangle(c, ox + bomb.x * s - 3.5f * u, oy + bomb.y * s - 3.5f * u, 7 * u, 7 * u); cairo_set_source_rgb(c, 1, .25, .1); cairo_fill_preserve(c); cairo_set_line_width(c, u); cairo_set_source_rgb(c, 1, 1, 1); cairo_stroke(c);
        }
        EACH_ID(i) {                                                // das eigene Team ist immer zu sehen
            Ent q = ent(i); if (i == me || !q.alive) continue;
            float a = fabsf(wrap(atan2f(q.y - P.y, q.x - P.x) - P.yaw)), rev = is_ki(i) ? bots[i - KI].revealed : pl[i].revealed;
            if (rev <= 0 && !friends(i, me) && !(a < .8f && clear_line(P.x, P.y, q.x, q.y))) continue;
            static const float red[3] = {1, .2f, .15f}; const float *k = many() ? pcol(i) : red;
            cairo_set_source_rgb(c, k[0], k[1], k[2]); cairo_arc(c, ox + q.x * s, oy + q.y * s, 4 * u, 0, 2 * PI); cairo_fill(c);
            if (!many()) text(c, ox + MW * s, oy + MH * s + 18 * u, 13 * u, 1, STN[E.state], 1, .5, .4, 1);
        }
        cairo_save(c); cairo_translate(c, ox + P.x * s, oy + P.y * s); cairo_rotate(c, P.yaw);
        cairo_move_to(c, 6 * u, 0); cairo_line_to(c, -4 * u, 4 * u); cairo_line_to(c, -4 * u, -4 * u); cairo_close_path(c);
        cairo_set_source_rgb(c, .3, 1, .9); cairo_fill(c); cairo_restore(c);
        if (!P.alive && !over) text(c, w / 2., h * .45, 44 * u, .5, "AUSGESCHALTET", 1, .25, .2, 1);
        else if (!E.alive && !over && !many()) text(c, w / 2., h * .3, 26 * u, .5, "GEGNER ZERSTÖRT", .5, 1, .7, 1);
    }
    if (cfg_fps) { g_snprintf(b, sizeof b, "%.0f FPS  ·  %d × %d", fps, OW, OH); text(c, 14 * u, 24 * u, 14 * u, 0, b, .6, 1, .6, 1); }
    if (over && lan() && started && (captured || page != 3)) {
        gboolean gw = winner > WTEAM && winner < KI, w1 = won(me);
        if (gw) g_strlcpy(b, winner == WTEAM + 1 ? "ROT GEWINNT" : "BLAU GEWINNT", sizeof b); else if (w1) g_strlcpy(b, "DU GEWINNST!", sizeof b); else g_snprintf(b, sizeof b, "%s GEWINNT", who_name(winner));
        text(c, w / 2., h * .4, 56 * u, .5, b, w1 ? .4 : 1, w1 ? 1 : .4, w1 ? .7 : .3, 1);
        g_snprintf(b, sizeof b, "Nächste Runde in %d …", (int)ceilf(fmaxf(0, over_t))); text(c, w / 2., h * .47, 20 * u, .5, b, 1, .85, .4, 1);
    }
    if (!captured) draw_menu(c, w, h);
}

/* ----------------------------------------------------------------- GTK */
static GtkWidget *win, *area;
static void apply_fullscreen(void) {
    if (!win) return;
    if (fullscreen) gtk_window_fullscreen(GTK_WINDOW(win)); else gtk_window_unfullscreen(GTK_WINDOW(win));
}

static void centre(int *x, int *y) {
    gdk_window_get_origin(gtk_widget_get_window(area), x, y);
    *x += gtk_widget_get_allocated_width(area) / 2; *y += gtk_widget_get_allocated_height(area) / 2;
}
static GdkDevice *pointer(void) { return gdk_seat_get_pointer(gdk_display_get_default_seat(gtk_widget_get_display(area))); }
static void set_capture(gboolean on) {
    captured = on; page = 0; sel = M_PLAY; drag = edit = grab = 0; zoom = click = FALSE; memset(keys, 0, sizeof keys); trigger = FALSE;
    if (!area || !gtk_widget_get_window(area)) return;
    GdkCursor *cur = on ? gdk_cursor_new_for_display(gtk_widget_get_display(area), GDK_BLANK_CURSOR) : NULL;
    gdk_window_set_cursor(gtk_widget_get_window(win), cur);
    if (cur) g_object_unref(cur);
    if (on) { int x, y; centre(&x, &y); gdk_device_warp(pointer(), gtk_widget_get_screen(area), x, y); }
}
static int loading;                                                 // 1 = Hinweis zeigen, 2 = ist zu sehen, jetzt laden
static void menu_action(int id) {
    if (id >= M_TAB && id < M_TAB + NTAB) { tab = id - M_TAB; grab = 0; key_msg[0] = 0; return; }
    if (id >= M_KEY && id < M_KEY + NACT) { grab = id - M_KEY + 1; key_msg[0] = 0; return; }
    switch (id) {
    case M_ROBOT: page = 3; sel = M_START; break;
    case M_PLAY:
        if (!client && (!started || (over && !lan()))) { page = 3; sel = M_START; break; }      // erst die Runde einrichten
        set_capture(TRUE); break;
    case M_START: {
        cfg_save();
        if (client) { set_capture(TRUE); break; }
        if (!slots_ok()) { play(S_CLICK, .8f, .8f); break; }        // Grund steht über dem Knopf
        const gboolean anders = slots_differ() || new_map(), join = !started && nclients() && !over && !anders, neu = !join && (!started || anders || (over && !lan()));
        if (win && loading != 3 && neu && (new_map() || cfg_map == NMAP || round_size() != cur_size)) { loading = 1; return; }
        if (join) { started = hosting = TRUE; pl[0].frags = 0; spawn_player(0); }      // Mitspieler sind schon da: einsteigen
        else if (neu) { started = TRUE; new_game(); }
        set_capture(TRUE); break; }
    case M_INFO: page = 4; sel = M_BACK; break;
    case M_LAN: page = 2; sel = client ? M_CONN : R_IP; break;
    case M_HOSTP: page = 3; sel = R_TYP + 1; break;
    case M_HEND:
        for (int i = 0; i < NCONN; i++) if (conns[i].fd >= 0) drop_client(&conns[i]);
        hosting = started = FALSE; new_game(); sel = M_START; break;
    case M_CONN: if (client || up.fd >= 0) leave_server("Verbindung getrennt"); else net_connect_text(); break;
    case M_SRV: case M_SRV + 1: case M_SRV + 2: case M_SRV + 3: if (found[id - M_SRV].seen) net_connect(found[id - M_SRV].ip, found[id - M_SRV].port); break;
    case M_SET: page = 1; sel = M_TAB + tab; key_msg[0] = 0; port_bad = FALSE; break;
    case M_BACK: grab = 0;
        sel = page == 2 ? M_LAN : page == 3 ? M_PLAY : page == 4 ? M_INFO : M_SET; page = 0; cfg_save(); break;
    case M_STEST: stest = 0; stest_t = 0; break;
    case M_RESET: cfg_reset(); cfg_save(); break;
    case M_QUIT: if (win) gtk_widget_destroy(win); break;
    }
}
/* OpenGL-Kontext des Fensters, beim ersten Bild angelegt. Klappt es nicht, rechnet der Prozessor weiter. */
static gboolean gpu_window(GtkWidget *w) {
    static GdkGLContext *ctx; GError *e = NULL; if (gpu_bad) return FALSE;
    if (ctx) { gdk_gl_context_make_current(ctx); return TRUE; }
    if ((ctx = gdk_window_create_gl_context(gtk_widget_get_window(w), &e))) { gdk_gl_context_set_required_version(ctx, 3, 3); if (gdk_gl_context_realize(ctx, &e)) { gdk_gl_context_make_current(ctx); if (gl_init()) return TRUE; } }
    if (e) { g_strlcpy(gpu_why, e->message, sizeof gpu_why); g_error_free(e); }
    g_printerr("Grafikkarte nicht nutzbar, der Prozessor rechnet das Bild: %s\n", gpu_why); gdk_gl_context_clear_current(); g_clear_object(&ctx); gpu_bad = TRUE; return FALSE;
}
static gboolean on_draw(GtkWidget *w, cairo_t *c, gpointer d) {
    (void)d;
    int ww = gtk_widget_get_allocated_width(w), wh = gtk_widget_get_allocated_height(w);
    resize(ww, wh);
    int sf = gtk_widget_get_scale_factor(w); gpu = cfg_gpu && gpu_window(w) && gl_target(ww * sf, wh * sf);
    render();
    if (gpu) { gdk_cairo_draw_from_gl(c, gtk_widget_get_window(w), g.otex, GL_TEXTURE, sf, 0, 0, ww * sf, wh * sf); gdk_window_mark_paint_from_clip(gtk_widget_get_window(w), c); goto hud; }      // sonst blendet GTK Anzeige und Menü nicht ein
    cairo_save(c); cairo_scale(c, (double)ww / OW, (double)wh / OH);
    cairo_set_source_surface(c, surf, 0, 0); cairo_pattern_set_filter(cairo_get_source(c), CAIRO_FILTER_BILINEAR);
    cairo_paint(c); cairo_restore(c);
hud:
    draw_hud(c, ww, wh);
    if (loading == 1) { cairo_set_source_rgba(c, 0, .02, .05, .7); cairo_paint(c); text(c, ww / 2., wh / 2., wh / 18., .5, "Lade Karte …", .4, .95, 1, 1); loading = 2; }
    return TRUE;
}
static void mouse_look(float dx, float dy) {                        // Mausbewegung in Bildpunkten
    if (!P.alive || over) return;
    const float ms = (zoom ? .0007f : .0023f) * cfg_mouse * .01f; P.yaw = wrap(P.yaw + dx * ms); P.pitch = clampf(P.pitch - dy * ms, -.75f, .75f);
}
static gint64 ticked;
static gboolean tick(GtkWidget *w, GdkFrameClock *fc, gpointer d) {
    (void)d; (void)fc;
    gint64 t = g_get_monotonic_time(); if (ticked && t > ticked) fps += (1e6f / (t - ticked) - fps) * .05f;
    ticked = t;
    if (captured && gtk_window_is_active(GTK_WINDOW(win))) {
        int cx, cy; double x, y; centre(&cx, &cy);
        gdk_device_get_position_double(pointer(), NULL, &x, &y);
        if (fabs(x - cx) >= .5 || fabs(y - cy) >= .5) {
            mouse_look(x - cx, y - cy);
            gdk_device_warp(pointer(), gtk_widget_get_screen(area), cx, cy);
        }
    }
    if (loading == 2) { loading = 3; menu_action(M_START); loading = 0; }
    step();
    if (captured && over && !lan()) { set_capture(FALSE); menu_lock = g_get_monotonic_time() + 900000; }   // Dauerfeuer soll nichts anklicken
    gtk_widget_queue_draw(w);
    return G_SOURCE_CONTINUE;
}
static gboolean background(gpointer d) {                            // Server weiter bedienen, wenn GTK keine Bilder zeichnet
    (void)d; if (g_get_monotonic_time() - ticked > 60000) step();
    return G_SOURCE_CONTINUE;
}
static guint base_key(const GdkEventKey *e) {                       // Tastenwert ohne Umschalt und Feststelltaste
    guint k = e->keyval;
    if (e->hardware_keycode && area) { guint q; if (gdk_keymap_translate_keyboard_state(gdk_keymap_get_for_display(gtk_widget_get_display(area)), e->hardware_keycode, 0, e->group, &q, NULL, NULL, NULL)) k = q; }
    return key_norm(k);
}
static gboolean on_key(GtkWidget *w, GdkEventKey *e, gpointer d) {
    (void)w; (void)d;
    gboolean dn = e->type == GDK_KEY_PRESS; int k = -1; const guint kv = base_key(e);
    if (dn && !captured && grab) { grab_key(kv); return TRUE; }
    if (dn && !captured && edit && edit_key(e)) return TRUE;
    if (dn && !captured && menu_key(gdk_keyval_to_lower(e->keyval))) return TRUE;
    switch (action_of(kv)) {
    case A_FWD: k = K_W; break;
    case A_LEFT: k = K_A; break;
    case A_BACK: k = K_S; break;
    case A_RIGHT: k = K_D; break;
    case A_RUN: k = K_SHIFT; break;
    case A_USE: k = K_USE; break;
    case A_SHOOT: if (dn && captured && !trigger) click = TRUE; trigger = dn && captured; return TRUE;
    case A_JUMP: if (dn && captured) jump(); return TRUE;
    case A_NADE: if (dn && captured) throw_request(); return TRUE;
    case A_LAST: if (dn && captured) select_weapon(P.lastw); return TRUE;
    case A_RELOAD: if (dn && captured) start_reload(); return TRUE;
    case A_MUTE: if (dn) { set_mute(!muted); cfg_save(); } return TRUE;
    case A_FULL: if (dn) { fullscreen = !fullscreen; apply_fullscreen(); cfg_save(); } return TRUE;
    }
    if (k < 0) switch (kv) {                                        // fest belegt, siehe key_fixed()
    case GDK_KEY_Left: k = K_LEFT; break;
    case GDK_KEY_Right: k = K_RIGHT; break;
    case GDK_KEY_Up: k = K_UP; break;
    case GDK_KEY_Down: k = K_DOWN; break;
    case GDK_KEY_1: case GDK_KEY_2: case GDK_KEY_3: case GDK_KEY_4: case GDK_KEY_5: if (dn && captured) select_weapon(kv - GDK_KEY_1); return TRUE;
    case GDK_KEY_Escape: if (dn) set_capture(FALSE); return TRUE;
    default: return FALSE;
    }
    keys[k] = dn && captured;
    return TRUE;
}
static gboolean on_button(GtkWidget *w, GdkEventButton *e, gpointer d) {
    (void)w; (void)d;
    if (e->button == 3 && e->type == GDK_BUTTON_PRESS && captured) { if (P.alive && P.weapon == W_SNIPER && P.reload <= 0) zoom = !zoom; return TRUE; }
    if (e->button == 2 && e->type == GDK_BUTTON_PRESS && captured) { throw_request(); return TRUE; }
    if (e->button != 1) return FALSE;
    if (e->type == GDK_BUTTON_RELEASE) { trigger = FALSE; if (drag) { drag = 0; cfg_save(); } return TRUE; }
    if (e->type != GDK_BUTTON_PRESS) return TRUE;
    if (captured) trigger = click = TRUE; else menu_click(e->x, e->y);
    return TRUE;
}
static gboolean on_scroll(GtkWidget *w, GdkEventScroll *e, gpointer d) {
    (void)w; (void)d;
    if (captured && e->direction == GDK_SCROLL_UP) cycle_weapon(-1);
    if (captured && e->direction == GDK_SCROLL_DOWN) cycle_weapon(1);
    return TRUE;
}
static gboolean on_motion(GtkWidget *w, GdkEventMotion *e, gpointer d) {
    (void)w; (void)d;
    if (captured) return FALSE;
    if (drag) drag_to(drag, e->x);
    else { Hit *q = hit_at(e->x, e->y); if (q) sel = q->id; }
    return TRUE;
}
static gboolean on_state(GtkWidget *w, GdkEventWindowState *e, gpointer d) {
    (void)w; (void)d;
    if (e->changed_mask & GDK_WINDOW_STATE_FULLSCREEN) fullscreen = !!(e->new_window_state & GDK_WINDOW_STATE_FULLSCREEN);
    return FALSE;
}
static gboolean on_blur(GtkWidget *w, GdkEvent *e, gpointer d) { (void)w; (void)e; (void)d; if (captured) set_capture(FALSE); return FALSE; }

/* Netzwerktest: Server und Client als getrennte Prozesse über echte Sockets */
static void shot(const char *dir, const char *n, int w, int h);
static void run_net(float sec) { for (gint64 e = g_get_monotonic_time() + sec * 1e6; g_get_monotonic_time() < e;) { step(); g_usleep(8000); } }
#define UNTIL(c, sec) do { gint64 e_ = g_get_monotonic_time() + (sec) * 1e6; while (!(c) && g_get_monotonic_time() < e_) { step(); g_usleep(8000); } } while (0)
static void set_slots(int ki, int net, gboolean grp_) {              // erst KI, dann Netzwerk, Rest geschlossen; grp_: abwechselnd Rot und Blau
    for (int i = 0; i < MAXP; i++) slot[i] = (Slot){!i ? SL_LAN : i <= ki ? SL_KI : i <= ki + net ? SL_LAN : SL_OFF, NROB, grp_ ? 1 + i % 2 : 0};
    memcpy(live, slot, sizeof live);
}
static int nettest(const char *dir, int mode) {                       // 0 = Verbindung und Schüsse, 1 = Granate und Bombe, 2 = Serverausfall, 3 = Bots und Gruppen
    int bad = 0; pid_t kid, zeuge = 0; fflush(stdout);
    #define NCHECK(c, ...) do { gboolean o_ = (c); printf("%s  LAN: ", o_ ? "OK    " : "FEHLER"); printf(__VA_ARGS__); puts(""); bad += !o_; } while (0)
    #define LO(n) htonl(0x7F000000 + (n))                          // Gastgeber 127.0.0.2, Gast .3, Zeuge .4, alle auf demselben Port
    bind_ip = LO(3); port_base = 46454 + mode * 20; cfg_map = MAP_HALL; set_map(MAP_HALL); started = captured = FALSE; memset(pl, 0, sizeof pl); memset(keys, 0, sizeof keys); trigger = FALSE; set_slots(0, 2, FALSE);
    if (mode == 2) goto absturz;
    if (mode == 3) goto gruppen;
    if (!(kid = fork())) {                                          // Gastgeber steht still in der Mitte
        bind_ip = LO(2); g_strlcpy(cfg_name, "Gastgeber", NAMELEN); cfg_rob = RO_JOHNNY; net_init(); menu_action(M_START); P.hp = 100; nberry = 1; berry[0] = (Deco){22.5f, 9.1f, 1, 0, 1, 0}; int joined = 0, died = 0; gint64 end = g_get_monotonic_time() + 40e6;
        while (g_get_monotonic_time() < end) {
            if (P.alive) { P.x = 11.5f; P.y = 8.5f; P.vx = P.vy = 0; } else died = 1;
            if (mode == 1 && bomb.state == B_PLANTED && bomb.who == NOONE) bomb.t = fminf(bomb.t, 1.5f);      // Leger ist weg: nicht die volle Zeit abwarten
            step(); g_usleep(8000);
            for (int i = 1; i < MAXP; i++) if (pl[i].active && g_str_has_prefix(pname[i], "Gast")) joined = 1;
            if (!nclients() && joined && (died || mode == 1)) { run_net(.5f); _exit(humans() == 1 ? 0 : 3); }
        }
        _exit(4);
    }
    if (mode == 1 && !(zeuge = fork())) {                           // zweiter Gast bleibt da, wenn der Bombenleger geht
        bind_ip = LO(4); g_strlcpy(cfg_name, "Zeuge", NAMELEN); net_init(); page = 2; char ipt[32]; const Found *f = NULL;
        for (int i = 0; i < 300 && !f; i++) { net_search(); for (int k = 0; k < 4; k++) if (found[k].seen && !strcmp(found[k].name, "Gastgeber")) f = &found[k]; run_net(.01f); }
        if (!f) _exit(5);
        inet_ntop(AF_INET, &f->ip, ipt, sizeof ipt); g_snprintf(cfg_ip, NAMELEN, "%s:%d", ipt, f->port); menu_action(M_CONN); UNTIL(client && P.alive, 5); if (!client) _exit(6);
        UNTIL(bomb.state == B_PLANTED || !client, 25); if (bomb.state != B_PLANTED) _exit(7);
        UNTIL(bomb.state != B_PLANTED || !client, 12); run_net(1); _exit(!client ? 8 : bomb.state == B_NONE ? 0 : 9);
    }
    g_strlcpy(cfg_name, "Gast\u00fc", NAMELEN); cfg_rob = RO_ELFI; net_init(); page = 2;
    NCHECK(my_port == port_base && lfd >= 0, "Instanz ist sofort Server (Port %d)", my_port);
    Found *f = NULL;
    #define FIND() do { net_search(); f = NULL; for (int i = 0; i < 4; i++) if (found[i].seen && !strcmp(found[i].name, "Gastgeber")) f = &found[i]; } while (0)
    for (int i = 0; i < 300 && !f; i++) { FIND(); run_net(.01f); }
    NCHECK(f != NULL, "Suche findet den Gastgeber");
    if (!f) { kill(kid, SIGTERM); waitpid(kid, NULL, 0); if (zeuge) { kill(zeuge, SIGTERM); waitpid(zeuge, NULL, 0); } return bad; }
    if (!mode) shot(dir, "lan", 1280, 720);
    guint32 ip = f->ip; int port = f->port;
    for (int k = 0; k < 60 && !mode; k++) {                                  // Müll darf den Server nicht stören
        struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = ip}; int s = socket(AF_INET, SOCK_STREAM, 0); guint8 g[512];
        for (int i = 0; i < 512; i++) g[i] = rnd() * 256;
        if (k % 2) { MHello m = {MAGIC, PROTO, "Troll", 255}; guint16 l = sizeof m + 1; memcpy(g, &l, 2); g[2] = C_HELLO; memcpy(g + 3, &m, sizeof m);
            int o = 3 + sizeof m; l = sizeof(MState) + 1; memcpy(g + o, &l, 2); g[o + 2] = C_STATE; memset(g + o + 3, k % 4 == 1 ? 0xff : rnd() * 255, sizeof(MState)); }
        if (!connect(s, (void *)&a, sizeof a)) { ssize_t n = send(s, g, sizeof g, MSG_NOSIGNAL); (void)n; }
        close(s); run_net(.01f);
    }
    char ipt[32]; inet_ntop(AF_INET, &ip, ipt, sizeof ipt); g_snprintf(cfg_ip, NAMELEN, "%s:%d", ipt, port);
    menu_action(M_CONN); UNTIL(client && P.alive && pl[0].alive, 5);
    NCHECK(client && me > 0 && P.alive, "Verbinden per IP nach 60 kaputten Verbindungen (Platz %d, %s)", me, who_name(0));
    if (!client) { kill(kid, SIGTERM); waitpid(kid, NULL, 0); if (zeuge) { kill(zeuge, SIGTERM); waitpid(zeuge, NULL, 0); } return bad; }
    NCHECK(captured && !strcmp(who_name(me), "Gast\u00fc"), "Name mit Umlaut übertragen: %s", who_name(me));
    UNTIL(prob[me] == RO_ELFI, 2); NCHECK(prob[0] == RO_JOHNNY && prob[me] == RO_ELFI, "Beide sehen den gewählte Figur des anderen (%s, %s)", ROB[prob[0]].name, ROB[prob[me]].name);
    int f0; gint64 t0;
    if (mode == 1) goto bomben;
    P.x = 8.5f; P.y = 8.5f; P.yaw = 0; keys[K_W] = TRUE; run_net(.4f); keys[K_W] = FALSE; run_net(.2f);
    NCHECK(P.x > 9 && fabsf(pl[0].x - 11.5f) < .05f, "Eigene Bewegung und Position des Gastgebers");
    {   int i = -1; float a = 0; for (int k = 0; k < NI && i < 0; k++) if (items[k].t <= 0 && hypotf(items[k].x - 11.5f, items[k].y - 8.5f) > 4) for (int w = 0; w < 8 && i < 0; w++) { a = w * PI / 4; if (!blocked(items[k].x - cosf(a) * 1.5f, items[k].y - sinf(a) * 1.5f, .25f) && clear_line(items[k].x - cosf(a) * 1.5f, items[k].y - sinf(a) * 1.5f, items[k].x, items[k].y)) i = k; }
        P.x = items[i].x - cosf(a) * 1.5f; P.y = items[i].y - sinf(a) * 1.5f; P.yaw = a; P.pitch = atanf(((items[i].kind >= 10 ? .33f : .21f) - EYE) / 1.5f); run_net(.3f); click = trigger = TRUE; UNTIL(nbit > 0, 3); trigger = FALSE; run_net(.2f);
        NCHECK(nbit > 0 && items[i].t > 0 && nmark > 0 && client, "Gast zerschießt einen Gegenstand: der Server nimmt ihn weg, beim Gast fliegen %d Trümmer, %d Einschusslöcher", nbit, nmark); P.pitch = 0; P.mags[0] = WP[0].mag; }
    P.x = 9; P.y = 8.5f; P.yaw = 0; P.pitch = -.05f; shot(dir, "mitspieler", 1280, 720);
    float hp0 = pl[0].hp; trigger = TRUE; t0 = g_get_monotonic_time();
    while (P.frags < 1 && g_get_monotonic_time() < t0 + 6e6) { P.yaw = atan2f(pl[0].y - P.y, pl[0].x - P.x); P.pitch = atanf((.45f - EYE) / 2.5f); step(); g_usleep(8000); }
    trigger = FALSE; NCHECK(hp0 == 100 && P.frags == 1 && !pl[0].alive, "Treffer zählt der Server, Abschuss für den Gast (%.1f s)", (g_get_monotonic_time() - t0) / 1e6);
    UNTIL(pl[0].alive, 5); NCHECK(pl[0].alive, "Gastgeber steigt wieder ein");
    int res = P.res[0] = 20; P.x = 22.5f; P.y = 9.1f; UNTIL(P.res[0] > res, 2); NCHECK(P.res[0] == 68, "Munition aufgesammelt (%d)", P.res[0]);
    UNTIL(boosted(me) && berry_t[0] > 0, 2); NCHECK(nberry == 1 && boosted(me) && berry_t[0] > 0, "Erdbeere gegessen: Gast gestärkt (%.1f s), Frucht bei beiden weg", boost_t[me]);
    P.x = 12.5f; P.y = 15.1f; UNTIL(P.weapon == W_SHOTGUN, 2); NCHECK(P.own >> W_SHOTGUN & 1 && P.weapon == W_SHOTGUN && P.mags[W_SHOTGUN] == 6, "Schrotflinte gefunden");
    f0 = P.frags; P.x = 10; P.y = 8.5f; run_net(.3f); click = TRUE; t0 = g_get_monotonic_time();
    while (P.frags == f0 && g_get_monotonic_time() < t0 + 6e6) { if (P.fire_cd <= 0) click = TRUE; P.yaw = atan2f(pl[0].y - P.y, pl[0].x - P.x); P.pitch = -.12f; step(); g_usleep(8000); }
    NCHECK(P.frags == f0 + 1, "Abschuss mit der Schrotflinte (%.1f s)", (g_get_monotonic_time() - t0) / 1e6);
    goto ende;
bomben:
    run_net(.3f); P.y = 8.5f; P.yaw = 0; P.pitch = -.1f;
    Nade sim = {TRUE, 0, 3.12f, 8.5f, .58f, 5.6f * cosf(.1f), 0, 5.6f * sinf(-.1f) + 1.2f, 2.2f, 0}; while (sim.fuse > 0) sim_nade(&sim, 1 / 60.f);
    P.x = 11.5f - (sim.x - 3);                                      // Wurfweite vorausberechnet
    P.nades = 1; P.reload = P.fire_cd = 0; trigger = click = FALSE; run_net(.1f); P.fire_cd = 0; throw_request(); run_net(.3f);
    int fl = 0; for (int i = 0; i < NNADE; i++) fl += nades[i].on; NCHECK(fl == 1 && P.nades == 0, "Granate fliegt bei beiden");
    float hp1 = pl[0].hp; UNTIL(pl[0].hp < hp1 || !pl[0].alive, 4); NCHECK(pl[0].hp < hp1 || !pl[0].alive, "Granate verletzt den Gastgeber (%.0f)", pl[0].alive ? pl[0].hp : 0);   // Tod kann vor dem Lebenswert eintreffen
    P.x = bomb.x; P.y = bomb.y; UNTIL(bomb.state == B_CARRY && bomb.who == me, 3); P.x = SITES[1][0]; P.y = SITES[1][1]; P.vx = P.vy = 0; keys[K_USE] = TRUE;
    UNTIL(bomb.state == B_PLANTED, 5); keys[K_USE] = FALSE; NCHECK(bomb.state == B_PLANTED && bomb.who == me && bomb.t > 30, "Gast legt die Bombe (%.0f s Zeit)", bomb.t);
ende:
    menu_action(M_CONN); NCHECK(!client && me == 0 && !started && up.fd < 0 && !strcmp(who_name(0), "Gast\u00fc"), "Trennen führt zurück zum eigenen Server");
    int st = -1;
    if (zeuge) { for (int i = 0; i < 700 && waitpid(zeuge, &st, WNOHANG) == 0; i++) run_net(.02f); NCHECK(WIFEXITED(st) && WEXITSTATUS(st) == 0, "Bombe explodiert, nachdem ihr Leger gegangen ist: anderer Gast bleibt verbunden (Status %d)", WEXITSTATUS(st)); st = -1; }
    for (int i = 0; i < 300 && waitpid(kid, &st, WNOHANG) == 0; i++) run_net(.02f);
    NCHECK(WIFEXITED(st) && WEXITSTATUS(st) == 0, "Gastgeber läuft nach dem Austritt normal weiter (Status %d)", WEXITSTATUS(st));
    set_slots(1, 0, FALSE);
    return bad;
gruppen:                                                            // Gastgeber (Rot) mit drei Bots und genau einem Netzwerk-Platz (Blau)
    if (!(kid = fork())) {
        bind_ip = LO(2); g_strlcpy(cfg_name, "Gastgeber", NAMELEN); set_slots(3, 1, FALSE); net_init(); for (int i = 0; i < 5; i++) slot[i].team = (int[]){1, 1, 2, 2, 2}[i]; slot[1].fig = slot[2].fig = RO_CHRIS; menu_action(M_START); int joined = 0; gint64 t1 = g_get_monotonic_time(), t0_ = t1, end = g_get_monotonic_time() + 60e6;
        while (g_get_monotonic_time() < end) {
            step(); g_usleep(8000);
            for (int i = 1; i < MAXP; i++) if (pl[i].active) { joined = 1; }
            if (tscore[1] + tscore[2] == 0) { if (joined && g_get_monotonic_time() - t0_ > 12e6) hurt(KI + 1, 999, 0, W_RIFLE); t1 = g_get_monotonic_time(); }      // treffen sich die Bots nicht, hilft der Gastgeber nach
            if (joined && nclients() && g_get_monotonic_time() - t1 > 5e6) { slot[4].kind = SL_OFF; new_game(); }      // Platz schließen: Gast muss gehen
            if (joined && !nclients()) { run_net(.5f); _exit(nbots == 3 && teams && humans() == 1 ? 0 : 3); }
        }
        _exit(4);
    }
    g_strlcpy(cfg_name, "Gast", NAMELEN); set_slots(1, 0, FALSE); net_init(); page = 2; f = NULL;
    for (int i = 0; i < 300 && !f; i++) { FIND(); run_net(.01f); }
    NCHECK(f && f->players == 1 && f->max == 2 && f->bots == 3 && f->teams, "Suche zeigt Plätze, Bots und Teams (%d/%d, %d Bots)", f ? f->players : 0, f ? f->max : 0, f ? f->bots : 0);
    if (!f) { kill(kid, SIGTERM); waitpid(kid, NULL, 0); return bad; }
    shot(dir, "lan_suche", 1280, 720); page = 2;
    g_snprintf(cfg_ip, NAMELEN, "127.0.0.2:%d", f->port); menu_action(M_CONN); UNTIL(client && P.alive && nbots == 3 && grp(me), 5);
    NCHECK(MW == 42 && MH == 33, "Gast hat dieselbe Kartengröße wie der Gastgeber (%d × %d)", MW, MH);
    NCHECK(client && nbots == 3 && teams && me == 4 && grp(me) == 2 && grp(0) == 1, "Gast bekommt Platz 5 und dessen Team, der Gastgeber ist im anderen (%s, %s, %d Bots)", TN2[grp(me)], TN2[grp(0)], nbots);
    if (!client) { kill(kid, SIGTERM); waitpid(kid, NULL, 0); return bad; }
    int rot = 0, blau = 0, st3 = -1; EACH_ID(i) { rot += grp(i) == 1; blau += grp(i) == 2; }
    NCHECK(rot == 2 && blau == 3 && foes[0] == RO_CHRIS && foes[1] == RO_CHRIS && strcmp(who_name(KI), who_name(KI + 1)) && strcmp(who_name(KI + 1), who_name(KI + 2)), "Bots haben die gewählten Figuren und Teams (Rot %d, Blau %d): %s, %s, %s", rot, blau, who_name(KI), who_name(KI + 1), who_name(KI + 2));
    run_net(1); shot(dir, "lan_gruppen", 1280, 720);
    int port3 = f->port; fflush(stdout);
    if (!(zeuge = fork())) {                                        // der einzige Platz ist belegt
        for (int i = 0; i < NCONN; i++) conns[i].fd = -1;
        close(up.fd); up.fd = -1; client = FALSE; me = 0; my_port = 0; net_msg[0] = 0; g_snprintf(cfg_ip, NAMELEN, "127.0.0.2:%d", port3); menu_action(M_CONN); UNTIL(client || strstr(net_msg, "kein Netzwerk-Platz"), 5); _exit(!client && strstr(net_msg, "kein Netzwerk-Platz") ? 0 : 1);
    }
    for (int i = 0; i < 400 && waitpid(zeuge, &st3, WNOHANG) == 0; i++) run_net(.02f);
    NCHECK(WIFEXITED(st3) && WEXITSTATUS(st3) == 0 && client, "Ein weiterer Gast wird abgewiesen, weil alle Plätze belegt sind (Status %d)", WEXITSTATUS(st3));
    UNTIL(tscore[1] + tscore[2] > 0 || !client, 40); NCHECK(client && tscore[1] + tscore[2] > 0, "Teams sammeln gemeinsame Punkte (Rot %d, Blau %d)", tscore[1], tscore[2]);
    UNTIL(!client, 40); NCHECK(!client && !teams && !hosting && strstr(net_msg, "geschlossen"), "Platz geschlossen: %s", net_msg); run_net(.1f); NCHECK(nbots == 1, "Allein gibt es wieder genau einen KI-Gegner");
    st3 = -1; for (int i = 0; i < 300 && waitpid(kid, &st3, WNOHANG) == 0; i++) run_net(.02f);
    NCHECK(WIFEXITED(st3) && WEXITSTATUS(st3) == 0, "Beim Gastgeber spielen die Bots weiter (Status %d)", WEXITSTATUS(st3));
    set_slots(1, 0, FALSE); return bad;
absturz:                                                            // Gast erlebt, dass der Server verschwindet
    net_init(); page = 2;
    if (!(kid = fork())) { close(lfd); close(dfd); bind_ip = LO(2); cfg_map = MAP_ISLAND; net_init(); menu_action(M_START); run_net(20); _exit(0); }
    memset(found, 0, sizeof found); g_usleep(200000); g_strlcpy(cfg_ip, "127.0.0.2", NAMELEN);
    menu_action(M_CONN); UNTIL(client && P.alive, 5); gboolean was = client; NCHECK(was && cur_map == MAP_ISLAND && !blocked(P.x, P.y, .2f), "Gast übernimmt die Karte des Servers (%s)", MAPS[cur_map].name); kill(kid, SIGKILL); waitpid(kid, NULL, 0); UNTIL(!client, 5);
    NCHECK(was && !client && page == 2, "Serverabsturz erkannt: %s", net_msg);
    g_strlcpy(cfg_ip, "abc", NAMELEN); menu_action(M_CONN); NCHECK(up.fd < 0, "Ungültige Adresse: %s", net_msg);
    const int alt = port_base, neu = alt + 10; set_slots(0, 2, FALSE); fflush(stdout);      // nur der eingestellte Port zählt
    if (!(kid = fork())) { close(lfd); close(dfd); lfd = dfd = -1; bind_ip = LO(2); port_base = neu; net_init(); menu_action(M_START); UNTIL(nclients(), 15); run_net(.5f); set_port(alt + 15); run_net(20); _exit(0); }
    page = 2; memset(found, 0, sizeof found); UNTIL((net_search(), found[0].seen), 2.5f); NCHECK(!found[0].seen, "Mit anderem Port taucht das Spiel nicht in der Suche auf");
    g_snprintf(cfg_ip, NAMELEN, "127.0.0.2:%d", neu); menu_action(M_CONN); NCHECK(up.fd < 0 && strstr(net_msg, "Eingestellt ist"), "Fremder Port wird nicht angewählt: %s", net_msg);
    int ohr[2]; for (int i = 0; i < 2; i++) { struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(neu + i), .sin_addr.s_addr = LO(4)}; ohr[i] = socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK, 0); bad += !!bind(ohr[i], (void *)&a, sizeof a); }
    set_port(neu); NCHECK(my_port == neu, "Port gewechselt auf %d", my_port); UNTIL((net_search(), found[0].seen), 5); NCHECK(found[0].seen && found[0].port == neu, "Mit gleichem Port findet die Suche das Spiel");
    { Disc d; struct sockaddr_in a = {0}; socklen_t al = sizeof a; gboolean da = recvfrom(ohr[0], &d, sizeof d, 0, (void *)&a, &al) == sizeof d; NCHECK(da && ntohs(a.sin_port) == neu && recv(ohr[1], &d, sizeof d, 0) < 0, "Die Suche sendet von Port %d und nur an diesen", ntohs(a.sin_port)); close(ohr[0]); close(ohr[1]); }
    g_strlcpy(cfg_ip, "127.0.0.2", NAMELEN); menu_action(M_CONN); UNTIL(client && P.alive, 5); was = client; run_net(2); NCHECK(was && client, "IP ohne Port nutzt den eingestellten, Portwechsel trennt niemanden");
    leave_server(NULL); set_port(alt + 15); UNTIL((net_search(), found[0].seen), 5); NCHECK(found[0].port == alt + 15, "Gastgeber ist auf dem neuen Port erreichbar"); kill(kid, SIGKILL); waitpid(kid, NULL, 0);
    { const int fd = socket(AF_INET, SOCK_DGRAM, 0); struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(alt + 17), .sin_addr.s_addr = bind_ip}; bad += !!bind(fd, (void *)&a, sizeof a); set_port(alt + 17); NCHECK(!my_port && lfd < 0 && dfd < 0, "Belegter Port: kein Ausweichen"); close(fd); set_port(alt + 17); NCHECK(my_port == alt + 17, "Wieder frei: nach erneuter Eingabe offen"); }
    set_slots(1, 0, FALSE);
    return bad;
}


/* ---------------------------------------------------------- Selbsttest */
static void shot(const char *dir, const char *n, int w, int h) {
    resize(w, h);
    cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_RGB24, w, h); cairo_t *c = cairo_create(s);
    if (gpu) gl_target(OW, OH);
    render(); if (gpu) { cairo_surface_flush(surf); gl_read(out, ostride); cairo_surface_mark_dirty(surf); }
    cairo_scale(c, (double)w / OW, (double)h / OH); cairo_set_source_surface(c, surf, 0, 0); cairo_paint(c);
    cairo_identity_matrix(c); draw_hud(c, w, h);
    char *f = g_strdup_printf("%s/test_%s.png", dir, n); cairo_surface_write_to_png(s, f);
    g_free(f); cairo_destroy(c); cairo_surface_destroy(s);
}
static void press(guint kv, gboolean dn) {
    GdkEventKey e = {.type = dn ? GDK_KEY_PRESS : GDK_KEY_RELEASE, .keyval = kv}; on_key(NULL, &e, NULL);
}
/* Viele Bots ohne Menschen: kämpfen, hängen nicht fest, verletzen das eigene Team nicht */
static int bottest(int m) {
    int bad = 0, bombs = 0; klein = FALSE;
    for (int z = 1; z < NSIZE; z++) {                               // jede Größe: alles erreichbar, nichts liegt in der Wand
        map_size = z; set_map(m); int un = 0, bl = 0; bfs(spawns[0][0], spawns[0][1]); for (int j = 0; j < MH; j++) for (int i = 0; i < MW; i++) un += !solid(i, j) && field[j][i] == 9999;
        for (int i = 0; i < NI; i++) bl += blocked(items[i].x, items[i].y, .24f);
        for (int i = 0; i < NSPAWN; i++) bl += blocked(spawns[i][0], spawns[i][1], .24f);
        for (int i = 0; i < 2; i++) bl += blocked(SITES[i][0], SITES[i][1], .24f);
        NCHECK(!un && !bl && MW == BW + 2 * GOX[z] && MH == BH + 2 * GOY[z], "%s %d × %d: %d Felder unerreichbar, %d Orte verstellt, %d Startpunkte, %d Fundsachen", MAPS[m].name, MW, MH, un, bl, NSPAWN, NI);
    }
    hosting = started = TRUE; captured = TRUE; cfg_map = m; diff = 1; pl[0].active = FALSE;
    for (int mode = 0; mode < 2; mode++) {
        set_slots(7, 0, mode); started = FALSE; pl[0].active = pl[0].alive = FALSE; new_game(); int r = 0, b = 0, kills = 0, own = 0, plant = 0, rounds = 0, fr[MAXBOT] = {0}, stuck = 0, bs = 0; float sx[MAXBOT] = {0}, sy[MAXBOT] = {0}, st[MAXBOT] = {0}; double worst = 0, sum = 0; gboolean al[MAXBOT] = {0}; const int N = 240 * 60;
        for (int i = 0; i < nbots; i++) { r += grp(KI + i) == 1; b += grp(KI + i) == 2; }
        NCHECK(nbots == 7 && (mode ? r + b == 7 && abs(r - b) == 1 : !teams), "%s, %s: 7 Bots (Rot %d, Blau %d)", MAPS[m].name, mode ? "Teams" : "jeder gegen jeden", r, b);
        for (int k = 0; k < N; k++) {
            gint64 a = g_get_monotonic_time();
            gboolean o = over; if (over) new_game(); else update(1 / 60.f); double ms = (g_get_monotonic_time() - a) / 1e3; sum += ms; worst = MAX(worst, ms);
            if (o && !over) rounds++;
            plant += bomb.state == B_PLANTED && bs != B_PLANTED; bs = bomb.state; if (over) continue;
            for (int i = 0; i < 7; i++) {
                Enemy *q = &bots[i]; if (al[i] && !q->alive) kills++;
                al[i] = q->alive; if (q->frags > fr[i]) own++; fr[i] = q->frags;
                if (q->alive && friends(KI + i, q->target)) bad++;
                if (hypotf(q->x - sx[i], q->y - sy[i]) > .3f || !q->alive || q->use || q->sees || q->state == ST_COVER || (q->state == ST_BOMB && q->mission == 4)) { sx[i] = q->x; sy[i] = q->y; st[i] = 0; } else if ((st[i] += 1 / 60.f) > 5) { printf("        %s hing 5 s fest (%s, bei %.1f/%.1f)\n", who_name(KI + i), STN[q->state], q->x, q->y); stuck++; st[i] = 0; }
            }
        }
        bombs += plant; NCHECK(kills > 15 && own > 10 && !stuck, "4 Minuten: %d Ausfälle, %d Runden, %d Bomben gelegt, %d-mal festgehangen", kills, rounds, plant, stuck);
        NCHECK(sum / N < 2, "Rechenzeit für 7 Bots: %.2f ms im Mittel, höchstens %.1f ms", sum / N, worst);
    }
    NCHECK(bombs > 0 || m, "Bots legen auch im Getümmel Bomben (%d)", bombs);
    for (int i = 0; i < NCONN; i++) conns[i].fd = -1;
    up.fd = -1; pl[0].active = TRUE;
    set_slots(1, 1, FALSE); started = FALSE; menu_action(M_START); NCHECK(hosting && started && captured && lan() && P.alive && nbots == 1 && seats() == 2, "Runde mit Netzwerk-Platz: Spiel ist im LAN offen");
    menu_action(M_HEND); NCHECK(!hosting && !started && nbots == 1, "LAN-Spiel beenden: zurück im Menü");
    for (int q = 2; q <= MAXP; q++) { set_slots(q - 1, 0, FALSE); started = FALSE; menu_action(M_START); NCHECK(MW == BW + 2 * GOX[size_for(q)] && nbots == q - 1 && P.alive && !lan(), "%d Teilnehmer: %s mit %d × %d Feldern, %d Bots ohne LAN", q, MAPS[cur_map].name, MW, MH, nbots); }
    set_slots(3, 0, TRUE); started = FALSE; menu_action(M_START); int fr = P.frags; for (int i = 0; i < 3; i++) hurt(KI + i, 50, me, W_RIFLE); hurt(me, 50, KI + 1, W_RIFLE);      // Plätze 1 bis 4: Rot, Blau, Rot, Blau
    NCHECK(teams && grp(me) == 1 && bots[0].hp == 50 && bots[1].hp == 100 && bots[2].hp == 50 && P.hp == 100 && P.frags == fr, "Im selben Team kein Schaden, im anderen schon");
    hurt(KI, 999, me, W_RIFLE); NCHECK(tscore[1] == 1 && P.frags == 1, "Abschuss zählt für das Team");
    slot[0].team = slot[1].team = slot[2].team = slot[3].team = 1; set_capture(FALSE); menu_action(M_START); NCHECK(!captured && !slots_ok(), "Alle im selben Team: Start ist gesperrt");
    started = FALSE; set_capture(FALSE); set_slots(1, 0, FALSE); new_game(); return bad;
}
/* Ton: Richtung je Modus nachrechnen, dann jeden Modus mit Stille am echten Tonserver öffnen */
static int soundtest(void) {
    int bad = 0; synth(); cfg_snd[0] = cfg_snd[1] = cfg_snd[2] = 100; static float b[4096 * 8]; double e[8]; for (int i = 0; i < 24; i++) voices[i].id = -1;
    #define TCHECK(c, ...) do { gboolean o_ = (c); printf("%s  Ton: ", o_ ? "OK    " : "FEHLER"); printf(__VA_ARGS__); puts(""); bad += !o_; } while (0)
    #define MIX(ID, AZ, M, C) do { voices[0] = (Voice){.id = ID, .az = AZ, .vol = 1, .at = TRUE, .l = .8f - .56f * sinf(AZ), .r = .8f + .56f * sinf(AZ)}; mix(b, 4096, M, C); memset(e, 0, sizeof e); for (int i = 0; i < 4096; i++) for (int k = 0; k < (C); k++) e[k] += b[i * (C) + k] * b[i * (C) + k]; } while (0)
    static const int want5[8] = {C_FC, C_FR, C_RR, C_RR, C_RL, C_RL, C_RL, C_FL}, want7[8] = {C_FC, C_FR, C_SR, C_RR, C_RL, C_RL, C_SL, C_FL};
    for (int c = 6; c <= 8; c += 2) {
        int ok = 0; double lo = 1e9, hi = 0;
        for (int a = 0; a < 8; a++) {
            MIX(S_PISTOL, a * PI / 4, c == 8 ? SM_71 : SM_51, c); int m = 0; double sum = 0; for (int k = 0; k < c; k++) if (k != C_LFE) { if (e[k] > e[m] * 1.0001) m = k; sum += e[k]; }
            const int w = (c == 8 ? want7 : want5)[a]; ok += m == w || e[w] > e[m] * .8; lo = MIN(lo, sum); hi = MAX(hi, sum);
        }
        TCHECK(ok == 8 && hi < lo * 1.05, "%s: acht Richtungen kommen aus dem richtigen Lautsprecher, überall gleich laut (%d/8)", c == 8 ? "7.1" : "5.1", ok);
    }
    MIX(S_BIGBOOM, 0, SM_51, 6); double tief = e[C_LFE]; voices[0].id = -1; for (int i = 0; i < 4; i++) mix(b, 4096, SM_51, 6);      // ausklingen lassen
    MIX(S_STEP, 0, SM_51, 6); TCHECK(tief > 1 && e[C_LFE] < 1e-6, "Explosion auf dem Tieftöner (%.1f), Schritte nicht (%.1g)", tief, e[C_LFE]);
    MIX(S_PISTOL, PI / 2, SM_MONO, 2); TCHECK(e[0] > 0 && e[0] == e[1], "Mono: beide Seiten gleich");
    MIX(S_PISTOL, PI / 2, SM_STEREO, 2); TCHECK(e[1] > e[0] * 10, "Stereo: rechts ist rechts");
    MIX(S_PISTOL, PI / 2, SM_PHONES, 2); int f[2] = {-1, -1}; for (int i = 0; i < 4096; i++) for (int k = 0; k < 2; k++) if (f[k] < 0 && fabsf(b[i * 2 + k]) > 1e-4f) f[k] = i;
    TCHECK(e[1] > e[0] * 3 && f[0] - f[1] >= 25 && f[0] - f[1] <= 35, "Kopfhörer: linkes Ohr hört Geräusche von rechts leiser und %.2f ms später", (f[0] - f[1]) * 1000. / RATE);
    for (int i = 0; i < 24; i++) voices[i].id = -1;
    memset(b, 0, sizeof b); const Sinks q = find_sinks();
    if (!q.def[0]) { printf("ÜBERSPRUNGEN  Kein Tonserver erreichbar\n"); return bad; }
    printf("        Standardausgang mit %d Kanälen, Dolby-Digital-Ausgang: %s\n", q.ch, q.ac3[0] ? q.ac3 : "keiner");
    for (int m = 0; m < NSM; m++) { int mode, ch; pa_simple *pa = audio_open(m, &mode, &ch); gboolean ok = pa && pa_simple_write(pa, b, 4096 * ch * 4, NULL) >= 0; TCHECK(ok, "%s: %d Kanäle geöffnet. %s %s", SMN[m], ch, snd_info[0], snd_info[1]); if (pa) pa_simple_free(pa); }
    return bad;
}
/* Bilder für die README (make bilder): gestellte Szenen in bester Qualität. Winkel und Abstand der Figuren gelten ab der Blickrichtung. */
static int bilder(const char *dir) {
    static const struct { const char *file; int map, rob, bots; gboolean teams; float x, y, yaw; struct { int fig, team; float a, d, turn; } b[5]; } SZ[] = {
        {"kampf", MAP_HALL, RO_FRED, 2, FALSE, 8.5f, 8.5f, .1f, {{RO_CHRIS, 0, -.20f, 1.9f, .35f}, {RO_CLAUDIA, 0, .05f, 3.3f, -.3f}}},
        {"wueste", MAP_DESERT, RO_JOHNNY, 2, FALSE, 9.5f, 9.5f, -.6f, {{RO_UENI, 0, -.38f, 2.3f, .4f}, {RO_ROSI, 0, -.13f, 3.0f, -.2f}}},
        {"berge", MAP_HILLS, RO_ELFI, 2, FALSE, 12.3f, 5.6f, -.35f, {{RO_SCHNECK, 0, -.42f, 2.2f, .4f}, {RO_EIERMANN, 0, -.05f, 3.0f, -.3f}}},
        {"insel", MAP_ISLAND, RO_RUDI, 2, FALSE, 4.6f, 10.6f, -.55f, {{RO_CLAUDIA, 0, -.02f, 2.6f, -.3f}, {RO_JOHNNY, 0, -.36f, 2.0f, .4f}}},
        {"teams", MAP_HILLS, RO_JOHNNY, 4, TRUE, 2.4f, 1.6f, 1.0f, {{RO_RUDI, 1, -.36f, 1.7f, 2.7f}, {RO_ELFI, 2, -.15f, 3.0f, .1f}, {RO_EIERMANN, 2, .04f, 3.5f, -.1f}, {RO_ROSI, 1, .40f, 2.2f, 3.5f}}}};
    klein = FALSE; if (!gl_offscreen()) { printf("Grafikkarte nicht nutzbar: %s\n", gpu_why); return 1; }
    for (int i = 0; i < NCONN; i++) conns[i].fd = -1;
    gpu = TRUE; cfg_aa = 2; cfg_res = NRES - 1; g_strlcpy(pname[0], "Spieler", NAMELEN);
    for (int q = 0; q < (int)G_N_ELEMENTS(SZ); q++) {
        set_slots(SZ[q].bots, 0, FALSE); slot[0].team = SZ[q].teams; for (int i = 0; i < SZ[q].bots; i++) { slot[i + 1].fig = SZ[q].b[i].fig; slot[i + 1].team = SZ[q].b[i].team; }
        cfg_rob = prob[0] = SZ[q].rob; cfg_map = SZ[q].map; started = captured = TRUE; page = 0; new_game(); now_t = 20; feed_t = 0;
        P.x = SZ[q].x + GOX[cur_size]; P.y = SZ[q].y + GOY[cur_size]; P.yaw = SZ[q].yaw; P.pitch = -.02f; P.swap = P.walk = 0;
        for (int i = 0; i < nbots; i++) {
            Enemy *e = &bots[i]; const float a = P.yaw + SZ[q].b[i].a; e->x = P.x + cosf(a) * SZ[q].b[i].d; e->y = P.y + sinf(a) * SZ[q].b[i].d; e->yaw = a + PI + SZ[q].b[i].turn; e->vx = cosf(e->yaw) * 1.2f; e->vy = sinf(e->yaw) * 1.2f; e->walk = 1 + i * 1.3f; e->state = ST_COMBAT;
            printf("%s: %s %s\n", SZ[q].file, ROB[foes[i]].name, blocked(e->x, e->y, .2f) || !clear_line(P.x, P.y, e->x, e->y) ? "VERDECKT" : "frei");
        }
        shot(dir, SZ[q].file, 1280, 720);
    }
    started = captured = FALSE; cfg_map = MAP_HILLS; cfg_rob = RO_FRED; page = 3; my_port = PORT_BASE; g_strlcpy(my_addr, "192.168.1.20", sizeof my_addr);
    static const Slot T[MAXP] = {{SL_LAN, NROB, 1}, {SL_LAN, NROB, 1}, {SL_KI, RO_ROSI, 1}, {SL_KI, RO_EIERMANN, 2}, {SL_KI, NROB, 2}, {SL_LAN, NROB, 2}, {SL_OFF, NROB, 0}, {SL_OFF, NROB, 0}};
    memcpy(slot, T, sizeof slot); sel = R_FIG + 3; focus = 3; shot(dir, "auswahl", 1280, 720);      // erstes Bild legt die Drehung fest
    set_slots(1, 0, FALSE); cfg_map = MAP_ISLAND; new_game(); P.x = 15.6f + GOX[cur_size]; P.y = 6.4f + GOY[cur_size]; P.yaw = 1.9f; page = 1; tab = 0; sel = R_SMODE; int m, c; pa_simple *pa = audio_open(SM_AUTO, &m, &c); if (pa) pa_simple_free(pa);
    shot(dir, "einstellungen", 1280, 720); return 0;
}
/* Fotostudio für models/README.md (make modellbilder): jedes Modell einzeln, vom CPU-Renderer mit den echten Materialien gezeichnet.
 * Ein Bild zeigt mehrere Ansichten nebeneinander. Die Kamera steht erhöht und weit weg, der Boden verdeckt, was im Spiel in der Erde steckt. */
typedef struct { int id[3]; float yaw; } Foto;                      // bis zu drei Teile (-1 = keins) in einer Drehung
static void foto(const char *dir, const char *name, int w, int h, const Foto *q, int n, int rob, gboolean floor_, float up) {
    float lo[12][3], hi[12][3], wid = 0, R = 0, top = 0, bot = floor_ ? 0 : 9, sumw = 0; int tris = 0;
    for (int i = 0; i < n; i++) {
        for (int k = 0; k < 3; k++) { lo[i][k] = 99; hi[i][k] = -99; }
        if (rob >= 0) { lo[i][0] = lo[i][1] = -.28f; hi[i][0] = hi[i][1] = .28f; lo[i][2] = 0; hi[i][2] = .9f; }
        else for (int j = 0; j < 3; j++) if (q[i].id[j] >= 0) {
            const Mesh *m = &mesh[q[i].id[j]]; const float c = cosf(q[i].yaw), v = sinf(q[i].yaw); if (!i) tris += m->ni / 3;
            for (int k = 0; k < m->nv; k++) { const float *a = m->v[k].p, b[3] = {a[0] * c - a[1] * v, a[0] * v + a[1] * c, a[2]}; for (int l = 0; l < 3; l++) { lo[i][l] = fminf(lo[i][l], b[l]); hi[i][l] = fmaxf(hi[i][l], b[l]); } }
        }
        wid = fmaxf(wid, hi[i][1] - lo[i][1]); R = fmaxf(R, hi[i][0] - lo[i][0]); top = fmaxf(top, hi[i][2]); bot = floor_ ? 0 : fminf(bot, lo[i][2]);
        sumw += hi[i][1] - lo[i][1];
    }
    const float gap = n > 1 ? .12f * wid : 0, full = sumw + gap * (n - 1), D = 9 * fmaxf(full, top - bot);
    resize(w, h); cairo_surface_flush(surf); studio = TRUE; flashl = 0; cfx = 1; cfy = 0; crx = 0; cry = 1; cx0 = -D; cy0 = 0; cz0 = (top + bot) / 2 + D * up;
    SC = D * fminf(W * .88f / full, H * .84f / (top - bot + up * R)); HOR = H * .5f - D * up / D * SC;
    float y0 = -full / 2, cy[12], cr[12]; for (int i = 0; i < n; i++) { const float d = hi[i][1] - lo[i][1]; cy[i] = y0 + d / 2; cr[i] = .62f * fmaxf(d, hi[i][0] - lo[i][0]); y0 += d + gap; }
    #pragma omp parallel for schedule(static) num_threads(nth)
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        const float u = (float)x / W - .5f, v = (float)y / H, z = ((x * 73856093u ^ y * 19349663u) * 2654435761u >> 24) / 256.f; float k = 158 - 60 * v - 70 * u * u, t = 1e9f;
        if (floor_ && y > HOR + 1) {
            t = cz0 * SC / (y - HOR); const float X = t - D, Y = (x - W * .5f) / SC * t; float sh = 1;
            for (int i = 0; i < n; i++) { const float e = (X * X + (Y - cy[i]) * (Y - cy[i])) / (cr[i] * cr[i]); sh *= 1 - .5f * expf(-e * 2.2f); }
            k *= sh;
        }
        fb[y * stride + x] = pack(k * .86f + z, k * .97f + z, k * 1.12f + z); zb[y * W + x] = t;
    }
    static const float eye[3] = {.2f, .85f, 1};
    for (int i = 0; i < n; i++) {
        if (rob >= 0) { draw_bot(&(Bot){.gun = W_RIFLE, .y = cy[i], .yaw = q[i].yaw, .eye = eye, .body = ROB[rob].col, .rob = rob}); continue; }
        const float c = cosf(q[i].yaw), v = sinf(q[i].yaw), ox = -(lo[i][0] + hi[i][0]) / 2, oy = cy[i] - (lo[i][1] + hi[i][1]) / 2; Frame f = world_frame(ox, oy, 0, q[i].yaw);
        for (int j = 0; j < 3; j++) if (q[i].id[j] >= 0) {
            const int id = q[i].id[j], call = nrc; const V3 L = norm(v3(-.62f, -.5f, .68f)); Xf m = xf_at(v3(0, 0, 0), 1); const float *col = id >= NBASE && id < NNAT ? ROB[(id - NBASE) / 9].col : WHITE3;
            card_sun = v3(L.x * c + L.y * v, -L.x * v + L.y * c, L.z); card_tint = 1; draw_mesh(id, &m, &f, col, eye); if (nrc == call) continue;
            RCall *k = &rc_[call]; k->sun = card_sun; k->tint = k->fogk = 1; k->fogc[0] = k->fogc[1] = k->fogc[2] = 0; k->ox = 5; k->moss = id >= N_ROCK_A && id <= N_ROCK_C; k->house = id >= N_CABIN && id <= N_HUT;
        }
    }
    flush_meshes(); studio = FALSE; present(); cairo_surface_mark_dirty(surf);
    char *f = g_strdup_printf("%s/modell_%s.png", dir, name); cairo_surface_write_to_png(surf, f); g_free(f);
    if (rob >= 0) for (int i = 0; i < 9; i++) tris += mesh[LIMB(rob, i)].ni / 3 * (i < 3 ? 1 : 2);      // Glieder gibt es links und rechts
    float a[3] = {99, 99, 99}, b[3] = {-99, -99, -99}; if (rob < 0) for (int j = 0; j < 3; j++) if (q[0].id[j] >= 0) for (int k = 0; k < mesh[q[0].id[j]].nv; k++) for (int l = 0; l < 3; l++) { const float e = mesh[q[0].id[j]].v[k].p[l]; a[l] = fminf(a[l], e); b[l] = fmaxf(b[l], e); }
    if (rob >= 0) printf("figur\t%s\t%d\t%s\t%s\n", name, tris, ROB[rob].name, ROB[rob].text); else printf("modell\t%s\t%d\t%.2f\t%.2f\t%.2f\n", name, tris, b[0] - a[0], b[1] - a[1], b[2] - (floor_ ? fmaxf(0, a[2]) : a[2]));
}
static int modellbilder(const char *dir) {
    gpu = FALSE; cfg_aa = 2; cfg_res = NRES - 1; cfg_bri = 100; now_t = 0; set_map(MAP_HILLS); Env hell = *env; hell.fd = 0; env = &hell;
    for (int r = 0; r < NROB; r++) foto(dir, ROB[r].file, 1200, 640, (Foto[]){{{-1, -1, -1}, PI + .35f}, {{-1, -1, -1}, PI / 2}, {{-1, -1, -1}, .35f}}, 3, r, TRUE, .1f);
    Foto g[9]; for (int i = 0; i < 9; i++) g[i] = (Foto){{LIMB(RO_JOHNNY, i), -1, -1}, PI + .5f};
    foto(dir, "glieder", 1280, 400, g, 9, -1, FALSE, .1f);
    for (int w = 0; w < NW; w++) foto(dir, MESHN[GUN[w].body], 1280, 400, (Foto[]){{{GUN[w].body, GUN[w].mag, GUN[w].move}, PI / 2}, {{GUN[w].body, GUN[w].mag, GUN[w].move}, PI - .6f}}, 2, -1, FALSE, .25f);
    for (int i = M_NADE; i <= M_HAND_L; i++) foto(dir, MESHN[i], 640, 400, (Foto[]){{{i, -1, -1}, PI + .6f}}, 1, -1, FALSE, .3f);
    for (int i = NNAT; i < NMESH; i++) foto(dir, NATN[i - NNAT], 640, 480, (Foto[]){{{i, -1, -1}, i >= N_CABIN && i <= N_HUT ? PI + .6f : .6f}}, 1, -1, TRUE, i >= N_CABIN && i <= N_HUT ? .35f : .25f);
    env = &ENVS[cur_map]; return 0;
}
static int selftest(const char *dir, const char *part) {            // part: basis, ki0–ki2, netz, tempo oder NULL = alles
    int bad = 0;
    #define PART(n) (!part || !strcmp(part, n))
    #define CHECK(c, ...) do { gboolean o_ = (c); printf("%s  ", o_ ? "OK    " : "FEHLER"); printf(__VA_ARGS__); puts(""); bad += !o_; } while (0)
    if (PART("basis")) {
    shot(dir, "menue", 1280, 720);
    #define CLICK(ID, FR) do { for (int i_ = 0; i_ < nhits; i_++) if (hits[i_].id == ID) { Hit q_ = hits[i_]; menu_click(q_.vx + q_.vw * (FR), q_.y + q_.h / 2); break; } drag = 0; } while (0)
    CLICK(M_SET, .5f); CHECK(page == 1, "Klick öffnet Einstellungen");
    shot(dir, "einstellungen", 1280, 720);
    cfg_path = g_strdup_printf("%s/test_einstellungen.ini", dir);
    CHECK(tab == 0, "Einstellungen beginnen mit dem Reiter Audio"); CLICK(R_VOL, .3f); CLICK(R_MUTE, .8f); CLICK(R_SMODE, .2f); CHECK(cfg_smode == SM_DOLBY, "Tonmodus wählbar: %s", SMN[cfg_smode]); CLICK(R_SND + V_STEP, .25f); CLICK(R_SND + V_SHOT, .75f); CLICK(R_SND + V_REST, 0); CHECK(cfg_snd[V_STEP] == 50 && cfg_snd[V_SHOT] == 150 && cfg_snd[V_REST] == 0, "Regler für Laufen, Schüsse und übrige Geräusche"); CLICK(M_TAB + 1, .5f); CHECK(tab == 1, "Reiter Grafik per Maus"); shot(dir, "grafik", 1280, 720);
    CLICK(R_RES, .2f); CLICK(R_TEX, .2f); CLICK(R_FOV, 1); CLICK(R_BRI, .8f); CLICK(R_FPS, .8f); CLICK(R_GPU, .8f); CHECK(!cfg_gpu, "Berechnung per Maus auf CPU"); CLICK(R_AA, .9f); CHECK(cfg_aa == 2, "Kantenglättung per Maus auf Maximal");
    CHECK(cfg_vol == 30 && muted && cfg_res == 2 && cfg_tex == 1 && cfg_fov == 110 && cfg_bri == 130 && cfg_fps, "Alle Regler reagieren auf die Maus");
    cfg_save(); cfg_aa = 0; cfg_vol = 1; cfg_smode = 0; cfg_snd[0] = cfg_snd[1] = cfg_snd[2] = 7; cfg_res = 0; cfg_fov = 70; muted = FALSE; cfg_gpu = TRUE; cfg_load(); CHECK(!cfg_gpu, "CPU-Wahl gespeichert und geladen");
    CHECK(cfg_smode == SM_DOLBY && cfg_snd[V_STEP] == 50 && cfg_snd[V_SHOT] == 150 && cfg_snd[V_REST] == 0, "Tonmodus und Geräuschregler gespeichert und geladen");
    CHECK(cfg_vol == 30 && muted && cfg_res == 2 && cfg_fov == 110 && cfg_aa == 2, "Einstellungen gespeichert und geladen");
    shot(dir, "geaendert", 1280, 720);
    CLICK(M_RESET, .1f); CHECK(cfg_vol == 30 && muted, "Standardwerte gelten nur für den offenen Reiter");
    sel = M_TAB + 1; press(GDK_KEY_Left, TRUE); CHECK(tab == 0 && sel == M_TAB, "Reiter per Pfeiltaste"); shot(dir, "audio", 1280, 720); press(GDK_KEY_Down, TRUE); CHECK(sel == R_MUTE, "Pfeil runter führt vom Reiter in die Liste");
    sel = R_VOL; press(GDK_KEY_Right, TRUE); CHECK(cfg_vol == 35, "Regler per Pfeiltaste");
    CLICK(M_RESET, .1f); CHECK(cfg_vol == 80 && cfg_smode == SM_AUTO && cfg_snd[V_STEP] == 100 && cfg_snd[V_SHOT] == 100 && cfg_snd[V_REST] == 100 && !muted && cfg_res == 3 && cfg_fov == 90 && cfg_bri == 100 && cfg_aa == 1 && cfg_gpu, "Standardwerte");
    CLICK(M_TAB + 2, .5f); shot(dir, "tasten", 1280, 720); CLICK(M_KEY + A_NADE, .5f); CHECK(grab == A_NADE + 1, "Klick wartet auf die neue Taste"); press(GDK_KEY_f, TRUE); CHECK(!grab && keymap[A_NADE] == GDK_KEY_f, "Granate liegt auf F");
    CLICK(M_KEY + A_FWD, .5f); press(GDK_KEY_E, TRUE); CHECK(keymap[A_FWD] == GDK_KEY_e && keymap[A_USE] == GDK_KEY_w, "Belegte Taste: beide Aktionen tauschen"); shot(dir, "tasten2", 1280, 720);
    CLICK(M_KEY + A_JUMP, .5f); press(GDK_KEY_3, TRUE); CHECK(!grab && keymap[A_JUMP] == GDK_KEY_space && key_msg[0], "Fest belegte Taste wird abgelehnt"); CLICK(M_KEY + A_JUMP, .5f); press(GDK_KEY_Escape, TRUE); CHECK(!grab && page == 1 && keymap[A_JUMP] == GDK_KEY_space, "Esc bricht die Tastenwahl ab");
    keys_reset(); cfg_load(); CHECK(keymap[A_NADE] == GDK_KEY_f && keymap[A_FWD] == GDK_KEY_e && keymap[A_USE] == GDK_KEY_w, "Tasten gespeichert und geladen");
    captured = TRUE; press(GDK_KEY_e, TRUE); gboolean kw = keys[K_W] && !keys[K_USE]; press(GDK_KEY_e, FALSE); CHECK(kw && !keys[K_W], "Neue Taste wirkt im Spiel"); captured = FALSE;
    CLICK(M_RESET, .5f); CHECK(keymap[A_NADE] == GDK_KEY_g && keymap[A_FWD] == GDK_KEY_w && keymap[A_USE] == GDK_KEY_e, "Standardtasten");
    CLICK(M_TAB + 3, .5f); CHECK(tab == 3, "Reiter Maus per Maus"); shot(dir, "maus", 1280, 720); CLICK(R_MOUSE, 1); CHECK(cfg_mouse == 300, "Mausgeschwindigkeit per Regler"); sel = R_MOUSE; press(GDK_KEY_Left, TRUE); cfg_mouse = 7; cfg_load(); CHECK(cfg_mouse == 295, "Mausgeschwindigkeit gespeichert und geladen");
    { float d[3]; gboolean al = P.alive; P.alive = TRUE; for (int i = 0; i < 3; i++) { cfg_mouse = (int[]){50, 100, 200}[i]; P.yaw = 0; mouse_look(100, 0); d[i] = P.yaw; } P.yaw = 0; P.alive = al; CHECK(fabsf(d[1] - .23f) < .001f && fabsf(d[0] * 2 - d[1]) < .001f && fabsf(d[2] - d[1] * 2) < .001f, "Umsehen bei 50, 100 und 200 %%: %.3f, %.3f, %.3f", d[0], d[1], d[2]); }
    CLICK(M_RESET, .5f); CHECK(cfg_mouse == 100, "Standardwert der Maus"); cfg_save();
    CLICK(M_TAB + 4, .5f); CHECK(tab == 4, "Reiter Netzwerk per Maus"); shot(dir, "netzwerk", 1280, 720);
    #define TIPP(s) do { CLICK(R_PORT, .5f); for (int i_ = 0; i_ < 6; i_++) press(GDK_KEY_BackSpace, TRUE); for (const char *t_ = s; *t_; t_++) press(*t_, TRUE); } while (0)
    TIPP("5x00001"); CHECK(!strcmp(port_txt, "50000"), "Portfeld nimmt nur fünf Ziffern: %s", port_txt); press(GDK_KEY_Return, TRUE); CHECK(port_base == 50000 && !edit, "Enter übernimmt den Port");
    port_base = 1; cfg_load(); CHECK(port_base == 50000 && !strcmp(port_txt, "50000"), "Port gespeichert und geladen");
    TIPP("80"); press(GDK_KEY_Return, TRUE); CHECK(port_bad && port_base == 50000 && !strcmp(port_txt, "50000"), "Port 80 wird abgelehnt"); shot(dir, "netzwerk2", 1280, 720); TIPP("65536"); press(GDK_KEY_Escape, TRUE); CHECK(port_bad && port_base == 50000 && page == 1, "Port 65536 wird abgelehnt");
    TIPP("51000"); CLICK(M_TAB, .5f); CHECK(port_base == 51000 && !port_bad && tab == 0, "Klick daneben übernimmt den Port"); CLICK(M_TAB + 4, .5f); render(); shot(dir, "netzwerk2", 1280, 720); CLICK(M_RESET, .5f); CHECK(port_base == PORT_BASE && !strcmp(port_txt, "45454"), "Standardport"); cfg_save(); tab = 0; shot(dir, "einstellungen", 1280, 720);
    press(GDK_KEY_Escape, TRUE); CHECK(page == 0, "Esc führt zurück"); render(); shot(dir, "menue", 1280, 720);
    { int v[3]; CLICK(M_INFO, .5f); CHECK(page == 4 && sscanf(VERSION, "%d.%d.%d", v, v + 1, v + 2) == 3, "Informationen zeigen Version %s", VERSION); shot(dir, "informationen", 1280, 720); CLICK(M_BACK, .5f); CHECK(page == 0 && sel == M_INFO, "Zurück aus den Informationen"); }
    g_free(cfg_path); cfg_path = NULL;
    render(); shot(dir, "menue", 1280, 720); CLICK(M_PLAY, .5f); CHECK(page == 3 && !started, "Spielen öffnet die Spielertabelle");
    cfg_path = g_strdup_printf("%s/test_einstellungen.ini", dir); render(); shot(dir, "auswahl", 1280, 720);
    { gboolean weg = TRUE; for (int i = 0; i < nhits; i++) weg &= hits[i].id != R_FIG + 2 && hits[i].id != R_TEAM + 2 && hits[i].id != R_TYP; CHECK(weg && slot_count(slot, SL_OFF) == 6, "Tabelle: acht Plätze, geschlossene haben weder Figur noch Team"); }
    CLICK(R_FIG, .95f); CLICK(R_FIG, .95f); CLICK(R_FIG + 1, .95f); CLICK(R_MAP, .95f); CLICK(R_MAP, .95f); CHECK(cfg_map == MAP_HILLS, "Karte per Maus gewählt"); CHECK(cfg_rob == RO_ELFI && prob[0] == RO_ELFI && slot[1].fig == 0, "Figur per Maus gewählt (%s gegen %s)", ROB[cfg_rob].name, ROB[slot[1].fig % NROB].name);
    sel = M_START; press(GDK_KEY_Left, TRUE); CHECK(cfg_rob == RO_FRED, "Figur per Pfeiltaste"); sel = R_FIG + 1; press(GDK_KEY_Left, TRUE); CHECK(slot[1].fig == NROB, "Gegner auf Zufall"); press(GDK_KEY_Left, TRUE);
    CLICK(R_TYP + 2, .2f); CHECK(slot[2].kind == SL_LAN && seats() == 2, "Platz 3 für einen Netzwerkspieler"); CLICK(R_TYP + 3, .8f); CHECK(slot[3].kind == SL_KI && round_size() == 2, "Platz 4 für die KI, Karte wächst mit");
    shot(dir, "plaetze", 1280, 720); CLICK(R_TEAM, .8f); CLICK(R_TEAM + 1, .2f); CLICK(R_TEAM + 2, .8f); CLICK(R_FIG + 3, .8f); CHECK(slot[0].team == 1 && slot[1].team == 2 && slot[2].team == 1 && slot[3].team == 0 && slot[3].fig == 0, "Teams und Figuren je Zeile wählbar"); my_port = PORT_BASE; g_strlcpy(my_addr, "192.168.1.20", sizeof my_addr); shot(dir, "teams", 1280, 720); my_port = 0; my_addr[0] = 0;
    sel = R_FIG + 1; press(GDK_KEY_Down, TRUE); CHECK(sel == R_FIG + 3, "Pfeil runter bleibt in der Spalte und überspringt Zeilen ohne Figur"); press(GDK_KEY_Down, TRUE); CHECK(sel == R_MAP, "Unter der Tabelle folgt die Karte");
    cfg_rob = cfg_map = 0; set_slots(1, 0, FALSE); cfg_load(); CHECK(cfg_rob == RO_FRED && slot[1].fig == RO_JOHNNY && cfg_map == MAP_HILLS && slot[1].team == 2 && slot[2].kind == SL_LAN && slot[3].kind == SL_KI, "Plätze und Karte gespeichert und geladen"); set_slots(1, 0, FALSE); slot[1].fig = RO_JOHNNY; shot(dir, "auswahl2", 1280, 720);
    g_free(cfg_path); cfg_path = NULL; set_slots(0, 0, FALSE); shot(dir, "kein_gegner", 1280, 720); CLICK(M_START, .5f); CHECK(!started && page == 3, "Ohne Gegner startet keine Runde"); set_slots(1, 0, FALSE); slot[1].fig = RO_JOHNNY;
    CLICK(M_START, .5f); CHECK(started && captured && foe == RO_JOHNNY && cur_map == MAP_HILLS, "Spiel starten: Runde gegen %s (%s)", ROB[foe].name, MAPS[cur_map].name);
    set_capture(FALSE); page = 3; cfg_map = MAP_HALL; shot(dir, "auswahl3", 1280, 720); CLICK(M_START, .5f); CHECK(cur_map == MAP_HALL && captured, "Andere Karte in der Pause startet eine neue Runde");
    set_capture(FALSE); shot(dir, "pause", 1280, 720); CLICK(M_ROBOT, .5f); CHECK(page == 3, "Spielertabelle in der Pause"); shot(dir, "auswahl3", 1280, 720); int k0 = P.frags = 3; CLICK(M_START, .5f); CHECK(captured && P.frags == k0, "Runde läuft nach dem Wechsel weiter");
    set_slots(1, 0, FALSE); unsigned rs = 0; for (int i = 0; i < 200; i++) { spawn_enemy(); rs |= 1u << foe; } CHECK(rs == (1u << NROB) - 1, "Zufall bringt alle %d Figuren", NROB);
    }
    started = captured = TRUE; new_game();
    if (PART("basis")) {
    bfs(P.x, P.y); int un = 0;
    for (int j = 0; j < MH; j++) for (int i = 0; i < MW; i++) if (!solid(i, j) && field[j][i] == 9999) un++;
    CHECK(un == 0, "Karte vollständig begehbar");
    static const struct { guint k; const char *n; float f, r; } mv[] = {{GDK_KEY_w, "W vorwärts", 1, 0}, {GDK_KEY_a, "A links", 0, -1}, {GDK_KEY_s, "S rückwärts", -1, 0}, {GDK_KEY_D, "D rechts", 0, 1}};
    for (int i = 0; i < 4; i++) {
        P.x = 11.5f; P.y = 9.5f; P.vx = P.vy = 0; P.yaw = .7f; E.alive = FALSE; E.dead_t = 99;
        press(mv[i].k, TRUE); for (int k = 0; k < 30; k++) update(1 / 60.f); press(mv[i].k, FALSE);
        float dx = P.x - 11.5f, dy = P.y - 9.5f, f = dx * cosf(.7f) + dy * sinf(.7f), r = -dx * sinf(.7f) + dy * cosf(.7f);
        CHECK(f * mv[i].f + r * mv[i].r > .8f && fabsf(f * mv[i].r) + fabsf(r * mv[i].f) < .01f, "%s: vor %.2f, rechts %.2f", mv[i].n, f, r);
    }
    }
    for (int df = 0; df < 3; df++) if (PART("ki") || (part && part[0] == 'k' && part[2] == '0' + df)) {                                // KI muss einen stehenden Spieler finden und besiegen
        float sum = 0, mxt = 0; int n = 0; unsigned seen = 0; diff = df;
        for (int g = 0; g < 60; g++) {
            new_game(); float t = 0; float sx = E.x, sy = E.y, stuck = 0, ms = 0; int mst = 0;
            while (P.alive && !over && t < 400) {
                update(1 / 60.f); t += 1 / 60.f; seen |= 1u << E.state;
                if (hypotf(E.x - sx, E.y - sy) > .3f) { sx = E.x; sy = E.y; stuck = 0; } else if (E.since < 3 || E.state == ST_BOMB) stuck = 0; else { stuck += 1 / 60.f; if (stuck > ms) { ms = stuck; mst = E.state; } }
            }
            if (!P.alive || (over && winner == KI)) { sum += t; n++; mxt = fmaxf(mxt, t); }
            if (ms > 4) { printf("        KI hing %.1f s fest (%s, bei %.1f/%.1f)\n", ms, STN[mst], sx, sy); bad++; }
        }
        CHECK(n == 60, "KI %s besiegt untätigen Spieler: %d/60, im Schnitt %.0f s, längstens %.0f s, Zustände %x", DN[df], n, n ? sum / n : 0, mxt, seen);
    }
    if (PART("basis")) {
    {   /* Erdbeeren: Wirkung, Verbrauch, Nachwachsen */
        diff = 1; new_game(); nberry = 1; berry[0] = (Deco){11.5f, 4.5f, 1, 0, 1, 0}; E.x = 9.5f; E.y = 9; E.alive = FALSE; E.dead_t = 1e6f; P.x = 11.5f; P.y = 4.5f; P.z = 0; P.hp = 100;
        #define RUN(s) for (float q_ = 0; q_ < (s); q_ += 1 / 60.f) update(1 / 60.f)
        update(1 / 60.f); gboolean eat = boosted(me) && berry_t[0] > 179; hurt(me, 30, NOONE, C_C4); float d1 = 100 - P.hp; E.alive = TRUE; E.hp = 100; hurt(KI, 20, me, 0); float d2 = 100 - E.hp; E.alive = FALSE;
        RUN(4.8f); gboolean on = boosted(me); RUN(.3f); gboolean off = !boosted(me); P.hp = 100; hurt(me, 30, NOONE, C_C4); float d3 = 100 - P.hp; P.hp = 100;
        CHECK(eat && fabsf(d1 - 20) < .1f && fabsf(d2 - 30) < .1f && fabsf(d3 - 30) < .1f && on && off, "Erdbeere: Schaden 20 wird %.0f, erlittene 30 werden %.0f, nach 5 s wieder %.0f", d2, d1, d3);
        RUN(174); gboolean weg = berry_t[0] > 0 && !boosted(me); RUN(2); CHECK(weg && boosted(me), "Erdbeere: verbraucht, nach 3 Minuten wieder da");
        float top[3]; new_game(); nberry = 0; E.alive = FALSE; E.dead_t = 1e6f; P.x = 11.5f; P.y = 8.5f; roofed[8][11] = 0;
        for (int k = 0; k < 3; k++) { P.z = P.vz = top[k] = 0; P.hp = 100; boost_t[me] = k ? 5 : 0; roofed[8][11] = k == 2; jump(); for (int q = 0; q < 90; q++) { update(1 / 60.f); top[k] = fmaxf(top[k], P.z); } } roofed[8][11] = 0;
        CHECK(top[0] > .2f && top[0] < .25f && top[1] > top[0] * 1.9f && top[1] < .5f && top[2] < .3f && P.z == 0, "Erdbeere: Sprunghöhe %.2f wird %.2f, unter einem Dach %.2f", top[0], top[1], top[2]);
        new_game(); nberry = 1; berry[0] = (Deco){9.5f, 9, 1, 0, 1, 0}; E.x = 9.5f; E.y = 9; E.vx = E.vy = 0; P.x = 11.5f; P.y = 4.5f; update(1 / 60.f); CHECK(boosted(KI) && !boosted(me), "Erdbeere wirkt auch bei der KI"); nberry = 0;
        #undef RUN
    }
    diff = 1; new_game(); P.x = 11.5f; P.y = 4.5f; E.x = 9.5f; E.y = 9; E.hp = 30; E.state = ST_HUNT; P.hp = 1e6f; items[2].t = 999;
    float t = 0; gboolean ret = FALSE; while (t < 20 && E.hp < 60) { update(1 / 60.f); t += 1 / 60.f; ret |= E.state == ST_RETREAT; }
    CHECK(ret && E.hp >= 60, "Verletzte KI holt sich Medikit (%.1f s)", t);
    new_game(); P.x = 8.5f; P.y = 8.5f; P.yaw = 0; P.pitch = -.12f; E.x = 11; E.y = 8.6f; E.yaw = PI; items[2].t = 0; int h = 0;
    trigger = TRUE; for (int k = 0; k < 240 && E.alive; k++) { P.yaw = atan2f(E.y - P.y, E.x - P.x); P.pitch = atanf((.5f - EYE) / hypotf(E.x - P.x, E.y - P.y)); update(1 / 60.f); h++; }
    CHECK(!E.alive && P.frags == 1, "Spieler schaltet KI aus (%.1f s)", h / 60.f);
    trigger = FALSE; shot(dir, "explosion", 1280, 720);
    new_game(); P.x = 8.5f; P.y = 8.5f; P.yaw = .1f; E.x = 10.2f; E.y = 8.75f; E.yaw = PI - .5f; E.vx = 1; E.walk = 1; E.state = ST_COMBAT; shot(dir, "gegner", 1280, 720);
    P.x = 8.6f; P.y = 1.6f; P.yaw = 1.1f; P.pitch = 0; P.flash = .1f; P.recoil = .5f; shot(dir, "halle", 1280, 720);
    P.x = 1.6f; P.y = 5.4f; P.yaw = -.7f; P.flash = 0; P.recoil = 0; shot(dir, "raum", 1280, 720);
    P.x = 1.5f; P.y = 2.5f; P.yaw = -1.9f; P.pitch = -.2f; shot(dir, "nah", 1280, 720); P.pitch = 0;
    set_capture(FALSE); shot(dir, "hauptmenue", 1280, 720); captured = TRUE;
    }
    if (PART("basis")) {
        static const struct { int w; const char *n; } wn[] = {{W_PISTOL, "pistole"}, {W_SMG, "mp"}, {W_SHOTGUN, "schrot"}, {W_SNIPER, "sniper"}};
        for (int i = 0; i < 4; i++) {                              // jede Waffe muss die KI auf mittlere Distanz ausschalten
            new_game(); int w = wn[i].w; P.own = 31; P.mags[w] = WP[w].mag; P.res[w] = WP[w].max; select_weapon(w); P.x = 9; P.y = 8.5f; P.hp = 1e5f; E.x = 12; E.y = 8.6f; E.yaw = PI; items[2].t = 99; int h = 0;
            for (; h < 900 && E.alive; h++) { if (w == W_SNIPER) zoom = TRUE; trigger = TRUE; click = P.fire_cd <= 0; P.yaw = atan2f(E.y - P.y, E.x - P.x); P.pitch = atanf((.45f - EYE) / hypotf(E.x - P.x, E.y - P.y)); update(1 / 60.f); }
            CHECK(!E.alive, "%s schaltet KI aus (%.1f s)", WP[w].name, h / 60.f);
            trigger = click = zoom = FALSE; new_game(); P.own = 31; P.mags[w] = WP[w].mag; P.weapon = w; P.swap = 0; P.x = 8.5f; P.y = 8.5f; P.yaw = .1f; E.x = 11; E.y = 8.9f; E.yaw = PI; feed_t = 0; shot(dir, wn[i].n, 1280, 720);
            if (w == W_SNIPER) { zoom = TRUE; shot(dir, "zoom", 1280, 720); zoom = FALSE; }
        }
        #define IDLE(c, sec) do { for (int q_ = 0; q_ < (sec) * 60 && !(c); q_++) { E.alive = FALSE; E.dead_t = 9; update(1 / 60.f); } } while (0)
        new_game(); P.x = bomb.x; P.y = bomb.y; IDLE(bomb.state == B_CARRY, 1); P.x = SITES[0][0]; P.y = SITES[0][1]; press(GDK_KEY_e, TRUE); IDLE(bomb.state == B_PLANTED, 4); press(GDK_KEY_e, FALSE);
        CHECK(bomb.state == B_PLANTED, "Bombe bei A gelegt"); P.x = 18.6f; P.y = 4.5f; P.yaw = 0; P.pitch = -.2f; feed_t = 6; shot(dir, "bombe", 1280, 720);
        P.x = 2.5f; P.y = 16.5f; IDLE(bomb.state != B_PLANTED, 40); CHECK(P.frags == 2 && P.alive, "Bombe explodiert, 2 Punkte, Abstand rettet");
        P.x = 17.2f; P.y = 4.5f; P.yaw = 0; P.pitch = 0; for (int q = 0; q < 6; q++) update_fx(1 / 60.f); shot(dir, "bumm", 1280, 720);
        new_game(); bomb = (Bomb){.state = B_PLANTED, .who = KI, .actor = NOONE, .x = SITES[1][0], .y = SITES[1][1], .t = 20}; P.x = SITES[1][0] + .4f; P.y = SITES[1][1]; press(GDK_KEY_e, TRUE); IDLE(bomb.state == B_NONE, 6); press(GDK_KEY_e, FALSE);
        CHECK(bomb.state == B_NONE && P.frags == 2, "Bombe der KI entschärft, 2 Punkte");
        new_game(); P.active = P.alive = FALSE; pl[1].active = FALSE; bomb = (Bomb){.state = B_PLANTED, .who = 0, .actor = NOONE, .x = SITES[0][0], .y = SITES[0][1], .t = 35}; float q = 0;
        for (; q < 36 && bomb.state == B_PLANTED; q += 1 / 60.f) update_world(1 / 60.f);
        CHECK(E.frags == 2, "KI entschärft eine gelegte Bombe (%.0f s)", q);
        new_game(); P.active = P.alive = FALSE; gboolean pl_ = FALSE; for (q = 0; q < 90 && !pl_; q += 1 / 60.f) { update_world(1 / 60.f); pl_ = bomb.state == B_PLANTED; }
        CHECK(pl_ && bomb.who == KI, "KI holt und legt die Bombe (%.0f s)", q); P.active = TRUE;
        new_game(); P.x = 8.5f; P.y = 8.5f; P.yaw = 0; E.alive = FALSE; E.dead_t = 99; press(GDK_KEY_g, TRUE); for (int k = 0; k < 50; k++) update(1 / 60.f);
        P.pitch = -.1f; shot(dir, "granate", 1280, 720); for (int k = 0; k < 100; k++) update(1 / 60.f); int fl = 0; for (int k = 0; k < NNADE; k++) fl += nades[k].on;
        CHECK(P.nades == 0 && !fl && P.alive, "Granate geworfen und explodiert (Leben %.0f)", P.hp);
        P.x = 12.5f; P.y = 13.6f; P.yaw = PI / 2; P.pitch = -.2f; feed_t = 0; shot(dir, "fundort", 1280, 720); P.pitch = 0;
    }
    for (int m = 1; m < NMAP; m++) if (!part || (g_str_has_prefix(part, "karte") && part[5] == '0' + m)) {      // Außenkarten: begehbar, Regeln, KI
        klein = FALSE; const char *N = MAPS[m].name; cfg_map = m; diff = 1; new_game(); int un = 0, bl = 0; bfs(spawns[0][0], spawns[0][1]);
        for (int j = 0; j < MH; j++) for (int i = 0; i < MW; i++) if (!solid(i, j) && field[j][i] == 9999) { un++; printf("        nicht erreichbar: %d/%d\n", i, j); }
        for (int i = 0; i < NI; i++) bl += blocked(items[i].x, items[i].y, .24f);
        for (int i = 0; i < NSPAWN; i++) bl += blocked(spawns[i][0], spawns[i][1], .24f);
        for (int i = 0; i < 2; i++) bl += blocked(SITES[i][0], SITES[i][1], .24f) || site_at(SITES[i][0], SITES[i][1]) != i;
        CHECK(cur_map == m && !un && !bl, "%s: alles begehbar, Fundorte und Plätze frei", N);
        float hx = cmap->house[0].x + 1.5f, hy = cmap->house[0].y + 1.5f, ux = !cmap->house[0].rot, uy = !ux;      // u: Türrichtung
        CHECK(clear_wide(hx - 2.2f * ux, hy - 2.2f * uy, hx + 2.2f * ux, hy + 2.2f * uy) && !blocked(hx + 1.5f * ux, hy + 1.5f * uy, .24f) && blocked(hx + 1.5f * uy, hy + 1.5f * ux, .24f), "%s: Haus hat Türen, Fenster versperren den Weg", N);
        CHECK(clear_line(hx, hy, hx + 2 * uy, hy + 2 * ux) && !clear_line(hx + .8f * ux, hy + .8f * uy, hx + .8f * ux + 2 * uy, hy + .8f * uy + 2 * ux) && bullet(hx, hy, .3f, uy, ux, 0) < 1.5f && bullet(hx, hy, .7f, uy, ux, 0) > 1.6f, "%s: durchs Fenster sehen und schießen, Wand und Brüstung halten auf", N);
        Nade g = {TRUE, 0, hx, hy, .6f, 5.6f * uy, 5.6f * ux, 1.2f, 2, 0}; while (g.fuse > 0) sim_nade(&g, 1 / 60.f); CHECK(hypotf(g.x - hx, g.y - hy) > 1.6f && g.z < .1f, "%s: Granate fliegt durchs Fenster (%.1f weit)", N, hypotf(g.x - hx, g.y - hy));
        for (int z = 1; z < NSIZE; z++) {                           // größere Fassungen für mehr Teilnehmer
            map_size = z; set_map(m); int bad_ = 0, frei = 0, kinds = 0; float mn = 99; bfs(spawns[0][0], spawns[0][1]);
            for (int j = 0; j < MH; j++) for (int i = 0; i < MW; i++) if (!solid(i, j)) { frei++; bad_ += field[j][i] == 9999; }
            for (int i = 0; i < NI; i++) { bad_ += blocked(items[i].x, items[i].y, .24f); kinds |= 1 << items[i].kind; for (int k = 0; k < i; k++) mn = fminf(mn, hypotf(items[i].x - items[k].x, items[i].y - items[k].y)); }
            for (int i = 0; i < NSPAWN; i++) { bad_ += blocked(spawns[i][0], spawns[i][1], .24f); for (int k = 0; k < i; k++) mn = fminf(mn, hypotf(spawns[i][0] - spawns[k][0], spawns[i][1] - spawns[k][1])); }
            CHECK(!bad_ && MW == BW + 2 * GOX[z] && MH == BH + 2 * GOY[z] && NSPAWN == (z == 1 ? 10 : 14) && NI == (z == 1 ? 16 : 19 + 3 * (z - 1)) && mn > .9f && kinds == 0x7007, "%s %d × %d: %d Felder erreichbar, %d Startpunkte, %d Fundsachen", N, MW, MH, frei, NSPAWN, NI);
        }
        map_size = 1; set_map(m);
        float sum = 0, mst = 0, mx = 0, my = 0; int n = 0, G = 24; unsigned seen = 0;
        for (int q = 0; q < G; q++) {                              // KI findet und besiegt einen stehenden Spieler, ohne hängen zu bleiben
            new_game(); float t = 0, sx = E.x, sy = E.y, stuck = 0;
            while (P.alive && !over && t < 400) {
                update(1 / 60.f); t += 1 / 60.f; seen |= 1u << E.state; if (blocked(E.x, E.y, .15f)) bl++;
                if (hypotf(E.x - sx, E.y - sy) > .3f || E.since < 3 || E.state == ST_BOMB) { sx = E.x; sy = E.y; stuck = 0; } else if ((stuck += 1 / 60.f) > mst) { mst = stuck; mx = sx; my = sy; }
            }
            if (!P.alive || (over && winner == KI)) { sum += t; n++; }
        }
        CHECK(n == G && mst < 4 && !bl, "%s: KI besiegt untätigen Spieler %d/%d, im Schnitt %.0f s, längster Stillstand %.1f s (%.1f/%.1f), Zustände %x", N, n, G, n ? sum / n : 0, mst, mx, my, seen);
        int ok = 0; float q; for (int i = 0; i < 4; i++) { new_game(); P.active = P.alive = FALSE; for (q = 0; q < 120 && bomb.state != B_PLANTED; q += 1 / 60.f) update_world(1 / 60.f); ok += bomb.state == B_PLANTED && bomb.who == KI; P.active = TRUE; }
        CHECK(ok == 4, "%s: KI holt und legt die Bombe (%d/4)", N, ok);
        ok = 0; for (int i = 0; i < 2; i++) { new_game(); P.active = P.alive = FALSE; bomb = (Bomb){.state = B_PLANTED, .who = 0, .actor = NOONE, .x = SITES[i][0], .y = SITES[i][1], .t = 35}; for (q = 0; q < 36 && bomb.state == B_PLANTED; q += 1 / 60.f) update_world(1 / 60.f); ok += E.frags == 2; P.active = TRUE; }
        CHECK(ok == 2, "%s: KI entschärft bei A und B", N);
        ok = 0; for (int i = 0; i < 3000; i++) {                   // Spieler kann nirgends stecken bleiben oder hinauslaufen
            float x, y; do { x = rr(0, MW); y = rr(0, MH); } while (blocked(x, y, .24f)); for (int k = 0; k < 40; k++) { float a = rnd() * 7; move(&x, &y, cosf(a) * .1f, sinf(a) * .1f, .24f); } ok += !blocked(x, y, .24f) && x > 0 && y > 0 && x < MW && y < MH;
        }
        CHECK(ok == 3000, "%s: Kollision hält überall", N); klein = TRUE; cfg_map = MAP_HALL; new_game();
    }
    if (PART("karten")) for (int m = 1; m < NMAP; m++) {            // Aussehen und Bildzeit
        klein = FALSE; cfg_map = m; gint64 a = g_get_monotonic_time(); new_game(); float ld = (g_get_monotonic_time() - a) / 1e6f; char nm[32]; P.swap = 0; feed_t = 0; P.pitch = 0; resize(1600, 900);
        CHECK(ld < 6, "%s: in %.1f s geladen", MAPS[m].name, ld);
        { float t0 = now_t, hi = 0, lo = 9, bq, bl; wind_bend(m == MAP_ISLAND ? N_PALM_A : N_FIR_A, &bq, &bl); const float top = m == MAP_ISLAND ? 2.7f : 4.6f;      // Baumspitze bewegt sich, die Deckung am Stamm bleibt
          for (int i = 0; i < 3000; i++) { float wx, wy; now_t = i * .02f; wind_at(8, 7, &wx, &wy); float d = hypotf(wx, wy); hi = fmaxf(hi, d); lo = fminf(lo, d); } now_t = t0;
          CHECK((hi - lo) * bq * top * top > .1f && hi * bq * top * top < .8f && hi * bq < .07f, "%s: Wind bewegt die Baumspitzen um bis zu %.2f, den Stamm in Kopfhöhe nur um %.3f", MAPS[m].name, hi * bq * top * top, hi * bq); }
        { int trees = 0, raus = 0, erde = 0; const float ot = now_t;      // Tiere an jedem Baum, dicht an Rinde oder Boden, der Boden darunter ist Erde
          for (int i = 0; i < ninst; i++) { const Inst *s = &scn[i]; if (s->mesh != N_FIR_A && s->mesh != N_FIR_B && s->mesh != N_PALM_A && s->mesh != N_PALM_B) continue; trees++; erde += soil_at(s->x + .3f, s->y) > .5f || soil_at(s->x - .3f, s->y) > .5f;
              for (int t = 0; t < 4; t++) { now_t = 7 + t * 31.7f; nbug = 0; for (int k = 0; k < 4; k++) draw_worm(s, k, .5f, k * .23f); if (nbug != 36) raus++; for (int b = 0; b < nbug; b++) { const V3 *p = &bug[b].a; if (!(hypotf(p->x, p->y) < .8f && p->z > 0 && p->z < 1)) raus++; } } }
          now_t = ot; CHECK(trees > 5 && !raus && erde == trees, "%s: Würmer an %d Bäumen bleiben an Stamm und Boden (%d Ausreißer), Erde unter %d Bäumen", MAPS[m].name, trees, raus, erde); }
        { int raus = 0, miss = 0, sat = 0, full = 0; float far_ = 0; for (int i = 0; i < nberry; i++) { if (!green_at(berry[i].x, berry[i].y)) miss++; nbug = 0; draw_strawberry(&berry[i], 0, TRUE); if (nbug >= (int)G_N_ELEMENTS(bug)) full++; }
          for (int i = 0; i < nfly; i++) for (int t = 0; t < 900; t++) { float r; V3 p = fly_at(&fly[i], t * .37f, &r); far_ = fmaxf(far_, hypotf(p.x - fly[i].x, p.y - fly[i].y) - fly[i].R); if (blocked(p.x, p.y, .03f) || p.z < .1f || p.z > 1.3f) raus++; sat += r > .99f; }
          CHECK(nberry == (int)((m == MAP_DESERT ? 6 : m == MAP_HILLS ? 23 : 19) * (MW * MH / (float)(BW * BH)) + .5f) && nfly >= 5 && !raus && !miss && !full && far_ < .02f && sat, "%s: %d Erdbeerpflanzen und %d Schmetterlinge, keiner in Wand, Baum oder Wasser (%d Ausreißer, %d Pflanzen falsch), Rast auf Pflanzen: %s", MAPS[m].name, nberry, nfly, raus, miss, sat ? "ja" : "nein"); }
        for (int z = 1; z < NSIZE; z += 2) { map_size = z; set_map(m); float worst = 0, sum = 0; int wk = 0, wa = 0;
        for (int k = 0; k < NSPAWN; k++) for (int q = 0; q < 6; q++) { P.x = spawns[k][0]; P.y = spawns[k][1]; P.yaw = q * PI / 3; E.x = P.x + cosf(P.yaw); E.y = P.y + sinf(P.yaw); render(); float ms = 1e9f; for (int v = 0; v < 2; v++) { gint64 b = g_get_monotonic_time(); for (int i = 0; i < 3; i++) render(); ms = fminf(ms, (g_get_monotonic_time() - b) / 3e3f); } sum += ms; if (ms > worst) { worst = ms; wk = k; wa = q; } }
        CHECK(sum / (NSPAWN * 6) < 22 && worst < 33, "%s %d × %d: Bildzeit im Schnitt %.1f ms, höchstens %.1f ms (Start %d, Richtung %d)", MAPS[m].name, MW, MH, sum / (NSPAWN * 6), worst, wk + 1, wa); }
        map_size = 1; set_map(m);
        for (int k = 0; k < 3; k++) {
            static const float V[3][3][3] = {{{2.5f, 2.6f, .75f}, {9.5f, 9.5f, -.6f}, {16.3f, 8.9f, 3.6f}}, {{12.3f, 5.6f, -.35f}, {9.2f, 9.8f, 3.9f}, {2.4f, 1.6f, 1.0f}}, {{4.6f, 10.6f, -.55f}, {15.6f, 6.4f, 1.9f}, {9.4f, 13.4f, 2.7f}}};
            P.x = V[m - 1][k][0] + GOX[cur_size]; P.y = V[m - 1][k][1] + GOY[cur_size]; P.yaw = V[m - 1][k][2]; P.pitch = .03f; E.x = P.x + cosf(P.yaw + .22f) * 2.4f; E.y = P.y + sinf(P.yaw + .22f) * 2.4f; E.yaw = P.yaw + PI - .4f; foe = m + k; cfg_rob = m; g_snprintf(nm, sizeof nm, "karte%d_%d", m, k); shot(dir, nm, 1280, 720);
        }
        P.x = cmap->house[0].x + 2.2f; P.y = cmap->house[0].y + 1.9f; P.yaw = -1.1f; E.x = E.y = 1; g_snprintf(nm, sizeof nm, "karte%d_innen", m); shot(dir, nm, 1280, 720); P.x = SITES[0][0] - 1.6f; P.y = SITES[0][1] + 1.2f; P.yaw = -.6f; g_snprintf(nm, sizeof nm, "karte%d_platz", m); shot(dir, nm, 1280, 720); cfg_map = MAP_HALL; if (m == NMAP - 1) { klein = TRUE; new_game(); }
    }
    if (PART("einschuss")) for (int m = 0; m < NMAP; m++) {         // Löcher liegen auf dem, was man sieht; Gegenstände zerbrechen
        const char *N = MAPS[m].name; klein = FALSE; cfg_map = m; new_game(); started = FALSE; EACH_BOT E.alive = FALSE; resize(960, 540); int n = 0, lose = 0, zu = 0, kein = 0, art[4] = {0}; double ms = 0;
        for (int i = 0; i < NI; i++) items[i].t = 99;
        for (int k = 0; k < 160; k++) {
            const int q = k % NSPAWN, at = markpos; P.x = spawns[q][0]; P.y = spawns[q][1]; P.z = 0; P.yaw = rr(-PI, PI); P.pitch = rr(-.5f, .22f); P.alive = TRUE; gint64 a = g_get_monotonic_time(); fire(me, P.x, P.y, 0, P.yaw, tanf(P.pitch), W_SNIPER); ms = fmax(ms, (g_get_monotonic_time() - a) / 1e3); pn = trn = 0;
            if (at == markpos) { kein++; continue; }
            const Mark *h = &marks[at]; n++; art[h->kind]++; render(); float dx = h->p.x - cx0, dy = h->p.y - cy0, D = dx * cfx + dy * cfy, x = W * .5f + (dx * crx + dy * cry) / D * SC, y = HOR - (h->p.z - cz0) / D * SC; if (D < .1f || D > 25 || x < 0 || y < 0 || x >= W || y >= H) continue;
            float z = zb[(int)y * W + (int)x]; if (z > D + .05f + D * .02f) { lose++; printf("        schwebt: %.2f/%.2f/%.2f, Art %d, %.2f davor\n", h->p.x, h->p.y, h->p.z, h->kind, z - D); } else if (z < D - .05f - D * .02f) zu++;
        }
        CHECK(n > 70 && lose <= 2 && zu < n / 3 && ms < 12, "%s: %d Einschusslöcher (Stein %d, Holz %d, Metall %d, Boden %d), %d schweben, %d hinter Blättern, %d-mal Himmel oder Wasser, höchstens %.1f ms je Schuss", N, n, art[0], art[1], art[2], art[3], lose, zu, kein, ms);
        int heil = 0, kaputt = 0, soll = 0; nbit = 0;
        for (int i = 0; i < NI; i++) for (int w = 0; w < 16; w++) {
            const float a = w * PI / 8, x = items[i].x - cosf(a) * 1.1f, y = items[i].y - sinf(a) * 1.1f, z = items[i].kind >= 10 ? .33f : .21f; if (blocked(x, y, .1f) || !clear_line(x, y, items[i].x, items[i].y) || bullet(x, y, EYE, cosf(a), sinf(a), (z - EYE) / 1.1f) < 1.2f) continue;
            for (int k = 0; k < NI; k++) items[k].t = k == i ? 0 : 99;
            soll++; P.x = x; P.y = y; fire(me, x, y, 0, a, (z + .35f - EYE) / 1.1f, W_SNIPER); heil += items[i].t <= 0; fire(me, x, y, 0, a, (z - EYE) / 1.1f, W_SNIPER); kaputt += items[i].t > 10 && nbit > 8; break;
        }
        P.active = FALSE; for (int k = 0; k < NI; k++) items[k].t = fminf(items[k].t, 20); for (int k = 0; k < 21 * 60; k++) { for (int i = 0; i < NI; i++) if (items[i].t > 0) items[i].t -= 1 / 60.f; update_bits(1 / 60.f); } int da = 0; for (int i = 0; i < NI; i++) da += items[i].t <= 0; P.active = TRUE;
        CHECK(soll > NI / 2 && heil == soll && kaputt == soll && da == NI && !nbit, "%s: %d von %d beschossenen Gegenständen zerbrechen, knapp darüber bleiben %d heil, später sind alle %d wieder da", N, kaputt, soll, heil, da);
        {   static const float V[NMAP][3] = {{8.5f, 8.5f, .1f}, {9.5f, 9.5f, -.6f}, {12.3f, 5.6f, -.35f}, {4.6f, 10.6f, -.55f}}; new_game(); started = TRUE; EACH_BOT E.alive = FALSE; now_t = 20; feed_t = 0; P.x = V[m][0] + GOX[cur_size]; P.y = V[m][1] + GOY[cur_size]; P.yaw = V[m][2]; P.pitch = 0; P.swap = 0;
            for (int k = 0; k < 60; k++) fire(me, P.x, P.y, 0, P.yaw + rr(-.7f, .7f), rr(-.35f, .2f), (const int[]){W_RIFLE, W_SNIPER, W_PISTOL}[k % 3]);
            for (int i = 0; i < NI; i++) if (hypotf(items[i].x - P.x, items[i].y - P.y) < 5) items[i].t = 0;
            pn = trn = 0; now_t = 20; P.flash = P.recoil = shake = 0; char nm[32]; double f[2] = {0}; const gboolean gl = gl_offscreen();
            for (int g_ = 0; g_ <= gl; g_++) { gpu = g_; g_snprintf(nm, sizeof nm, "loch_%d_%s", m, g_ ? "gpu" : "cpu"); const int all = nmark; nmark = 0; g_strlcat(nm, "_ohne", sizeof nm); shot(dir, nm, 1280, 720); nm[strlen(nm) - 5] = 0; guint32 *o = g_new(guint32, 1280 * 720); for (int y = 0; y < 720; y++) memcpy(o + y * 1280, out + y * ostride, 5120);
                nmark = all; shot(dir, nm, 1280, 720); for (int y = 0; y < 720; y++) for (int x = 0; x < 1280; x++) f[g_] += abs((int)luma(out[y * ostride + x]) - (int)luma(o[y * 1280 + x])) / 16.; g_free(o); }
            {   int i = 0; for (int k = 0; k < NI; k++) if (items[k].kind == (const int[]){0, 11, 1, 2}[m] || (m == 1 && items[k].kind >= 10)) i = k;      // Nahaufnahme: Trümmer und Löcher dicht vor der Kamera
                gpu = gl; clear_marks(); float a = 0; for (int k = 0; k < 16; k++) { a = k * PI / 8; if (!blocked(items[i].x - cosf(a) * .9f, items[i].y - sinf(a) * .9f, .2f) && clear_line(items[i].x - cosf(a) * .9f, items[i].y - sinf(a) * .9f, items[i].x, items[i].y)) break; }
                P.x = items[i].x - cosf(a) * .9f; P.y = items[i].y - sinf(a) * .9f; P.yaw = a; P.pitch = -.35f; started = FALSE; items[i].t = 0; for (int k = 0; k < 14; k++) fire(me, P.x, P.y, 0, a + rr(-.45f, .45f), k ? rr(-.9f, .1f) : ((items[i].kind >= 10 ? .33f : .21f) - EYE) / .9f, k % 4);
                for (int k = 0; k < 14; k++) update_fx(1 / 60.f);
                g_snprintf(nm, sizeof nm, "loch_%d_nah", m); P.hitmark = 0; shot(dir, nm, 1280, 720); started = TRUE; }
            gpu = FALSE; if (gl) CHECK(f[0] > 3000 && fabs(f[1] / f[0] - 1) < .25, "%s: Löcher sind mit Prozessor und Grafikkarte gleich stark zu sehen (%.0f und %.0f)", N, f[0], f[1]); }
        if (m == NMAP - 1) { klein = TRUE; cfg_map = MAP_HALL; started = TRUE; new_game(); }
    }
    if (PART("tempo")) {
    new_game(); E.state = ST_COMBAT;
    P.x = 8.5f; P.y = 8.5f; P.yaw = 0; E.x = 9.1f; E.y = 8.5f; resize(1600, 900);
    for (int q = 0; q < NROB; q++) {
        foe = cfg_rob = q; render(); gint64 a = g_get_monotonic_time(); for (int i = 0; i < 120; i++) render();
        float ms = (g_get_monotonic_time() - a) / 120e3f; CHECK(ms < 16, "Bildzeit mit %s in Nahaufnahme: %.2f ms", ROB[q].name, ms);
    }
    static const char *AN[] = {"aus", "schnell", "maximal"}; guint32 *im[3]; const int n = OW * OH; P.swap = 1; double er[2] = {0}; gboolean *edge = g_new0(gboolean, n); int ne = 1;
    for (int q = 0; q < 3; q++) {
        cfg_aa = q; resize(1600, 900); render(); gint64 a = g_get_monotonic_time(); for (int i = 0; i < 60; i++) render();
        float ms = (g_get_monotonic_time() - a) / 60e3f; CHECK(ms < (q == 2 ? 50 : 16), "Bildzeit mit Kantenglättung %s: %.2f ms", AN[q], ms);
        im[q] = g_new(guint32, n); for (int y = 0; y < OH; y++) memcpy(im[q] + y * OW, out + y * ostride, OW * 4);
        if (q == 1) for (int i = W; i < n - W; i++) edge[i] = fabsf(zb[i] - zb[i - 1]) > .1f * zb[i] || fabsf(zb[i] - zb[i - W]) > .1f * zb[i];
    }
    for (int i = 0; i < n; i++) if (edge[i]) for (int q = (ne++, 0); q < 2; q++) { double d = (luma(im[q][i]) - luma(im[2][i])) / 16.; er[q] += d * d; }
    CHECK(er[1] < er[0] * .8, "Schnelle Glättung liegt an Umrissen näher am fein gerechneten Bild (Abweichung %.2f statt %.2f)", sqrt(er[1] / ne), sqrt(er[0] / ne));
    for (int q = 0; q < 3; q++) g_free(im[q]);
    g_free(edge);
    cfg_aa = 1;
    }
    if (PART("gpu")) {                                              // gleiche Szene mit beiden Wegen: Aussehen und Bildzeit
        if (!gl_offscreen()) printf("ÜBERSPRUNGEN  Grafikkarte nicht nutzbar: %s\n", gpu_why);
        else {
            klein = FALSE; printf("        Grafikkarte: %s\n", gpu_name);
            for (int m = 0; m <= NMAP; m++) for (int v = 0; v < (m == NMAP ? 1 : 3); v++) {
                char nm[32]; guint32 *a = g_new(guint32, 1280 * 720); double sum = 0, sg = 0; const int mm = m % NMAP;
                if (!v) { cfg_map = mm; new_game(); } P.swap = 0; feed_t = 0; P.pitch = -.05f; P.x = spawns[v * 2][0]; P.y = spawns[v * 2][1]; { float bl = 0; for (int k = 0; k < 16; k++) { float w = k * PI / 8, d = 0; while (d < 6 && clear_line(P.x, P.y, P.x + cosf(w) * d, P.y + sinf(w) * d)) d += .2f; if (d > bl) { bl = d; P.yaw = w; } } }
                E.x = P.x + cosf(P.yaw + .2f) * 2.2f; E.y = P.y + sinf(P.yaw + .2f) * 2.2f; E.yaw = P.yaw + PI; foe = v + m % 3; cfg_rob = m % NROB; if (m == NMAP) { page = 3; captured = FALSE; } else page = 0;
                blast_t = 0; pn = trn = 0; if (v == 1) { P.flash = .05f; for (int k = 0; k < 40; k++) parts[pn++] = (Part){.x = P.x + cosf(P.yaw - .3f) * 2 + rr(-.3f, .3f), .y = P.y + sinf(P.yaw - .3f) * 2 + rr(-.3f, .3f), .z = rr(.1f, .9f), .life = .5f, .max = 1, .size = k & 1 ? .12f : .015f, .r = 1, .g = .5f, .b = .1f}; } else P.flash = 0;
                for (int q = 0; q < 2; q++) { gpu = q; g_snprintf(nm, sizeof nm, "%s_%d_%d", q ? "gpu" : "cpu", m, v); shot(dir, nm, 1280, 720); if (!q) for (int y = 0; y < 720; y++) memcpy(a + y * 1280, out + y * ostride, 1280 * 4); }
                for (int y = 0; y < 720; y++) for (int x = 0; x < 1280; x++) for (int k = 0; k < 24; k += 8) { int d = (int)(a[y * 1280 + x] >> k & 255) - (int)(out[y * ostride + x] >> k & 255); sum += abs(d); sg += d; }
                sum /= 1280 * 720 * 3; sg /= 1280 * 720 * 3; CHECK(sum < 9 && fabs(sg) < 3, "%s, Blick %d: GPU-Bild entspricht dem CPU-Bild (Abweichung %.1f, Helligkeit %+.1f von 255)", m == NMAP ? "Auswahl" : MAPS[m].name, v + 1, sum, -sg); g_free(a);
            }
            page = 0; gpu = TRUE; cfg_res = 4; P.flash = 0; pn = 0;
            for (int m = 0; m < NMAP; m++) for (int q = 0; q < 3; q++) {
                cfg_map = m; new_game(); map_size = NSIZE - 1; set_map(m); cfg_aa = q; resize(1920, 1080); gl_target(1920, 1080); render(); glFinish(); float worst = 0, sum = 0; int n = 0;
                for (int k = 0; k < NSPAWN; k++) for (int w = 0; w < 6; w++) { P.x = spawns[k][0]; P.y = spawns[k][1]; P.yaw = w * PI / 3; E.x = P.x + cosf(P.yaw); E.y = P.y + sinf(P.yaw); render(); glFinish(); gint64 b = g_get_monotonic_time(); for (int i = 0; i < 5; i++) { render(); glFinish(); } float ms = (g_get_monotonic_time() - b) / 5e3f; sum += ms; n++; worst = fmaxf(worst, ms); }
                CHECK(sum / n < 12 && worst < 16, "%s %d × %d in 1920×1080, Kantenglättung %s: %.2f ms, höchstens %.2f ms", MAPS[m].name, MW, MH, (const char *[]){"aus", "schnell", "maximal"}[q], sum / n, worst);
            }
            CHECK(!glGetError(), "Keine OpenGL-Fehler"); gpu = FALSE; cfg_aa = 1; cfg_res = 3; klein = TRUE; cfg_map = MAP_HALL; new_game();
        }
    }
    if (part && !strcmp(part, "bilder")) return bilder(dir);
    if (part && !strcmp(part, "modellbilder")) return modellbilder(dir);
    if (part && !strcmp(part, "ton")) bad += soundtest();
    if (PART("netz")) bad += nettest(dir, 0);
    if (part && !strcmp(part, "netzbombe")) bad += nettest(dir, 1);
    if (part && !strcmp(part, "ausfall")) bad += nettest(dir, 2);
    if (part && !strcmp(part, "netzgruppen")) bad += nettest(dir, 3);
    if (part && g_str_has_prefix(part, "bots") && part[4] >= '0' && part[4] < '0' + NMAP) bad += bottest(part[4] - '0');
    printf(bad ? "%d Fehler\n" : "Alles bestanden\n", bad);
    return bad != 0;
}
int main(int argc, char **argv) {
    if (!g_getenv("OMP_WAIT_POLICY")) {                             // Renderthreads sollen schlafen statt zu warten
        g_setenv("OMP_WAIT_POLICY", "passive", TRUE); char *self = g_file_read_link("/proc/self/exe", NULL);
        if (self) execv(self, argv);
    }
    nth = CLAMP((int)g_get_num_processors() * 2 / 3, 1, 16);
    no_tex = argc > 3 && (g_str_has_prefix(argv[3], "ki") || !strcmp(argv[3], "ausfall") || !strcmp(argv[3], "netzbombe") || !strcmp(argv[3], "ton") || g_str_has_prefix(argv[3], "bots") || (g_str_has_prefix(argv[3], "karte") && g_ascii_isdigit(argv[3][5])));   // diese Tests zeichnen nichts
    if (argc > 1 && !strcmp(argv[1], "--selftest")) { klein = TRUE; map_size = 0; make_world(); new_game(); return selftest(argc > 2 ? argv[2] : ".", argc > 3 ? argv[3] : NULL); }
    g_set_application_name("Johnnys Shooter");
    rs ^= (guint32)g_get_real_time(); if (!rs) rs = 1;
    g_setenv("GDK_GL", "software-draw-surface", FALSE);             // sonst zeigt GTK mit manchen Treibern leere Flächen statt der mit cairo gezeichneten Teile
    gdk_set_allowed_backends("x11,*");                              // Mauszeiger-Zentrierung braucht X11/XWayland
    if (!gtk_init_check(&argc, &argv)) { g_printerr("Keine grafische Anzeige gefunden.\n"); return 1; }
    cfg_path = g_build_filename(g_get_user_config_dir(), "johnnys-shooter", "einstellungen.ini", NULL);
    cfg_load(); if (cfg_map == NMAP) cur_map = (int)(rnd() * NMAP) % NMAP;
    make_world(); new_game(); net_init(); audio_init();
    P.x = bomb_at[2][0]; P.y = bomb_at[2][1];
    win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(win), "Johnnys Shooter"); gtk_window_set_default_size(GTK_WINDOW(win), 1280, 720);
    gtk_window_set_position(GTK_WINDOW(win), GTK_WIN_POS_CENTER);
    area = gtk_drawing_area_new(); gtk_container_add(GTK_CONTAINER(win), area);
    gtk_widget_add_events(area, GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK | GDK_POINTER_MOTION_MASK | GDK_SCROLL_MASK);
    g_signal_connect(area, "draw", G_CALLBACK(on_draw), NULL);
    g_signal_connect(area, "button-press-event", G_CALLBACK(on_button), NULL);
    g_signal_connect(area, "button-release-event", G_CALLBACK(on_button), NULL);
    g_signal_connect(area, "scroll-event", G_CALLBACK(on_scroll), NULL);
    g_signal_connect(area, "motion-notify-event", G_CALLBACK(on_motion), NULL);
    g_signal_connect(win, "window-state-event", G_CALLBACK(on_state), NULL);
    g_signal_connect(win, "key-press-event", G_CALLBACK(on_key), NULL);
    g_signal_connect(win, "key-release-event", G_CALLBACK(on_key), NULL);
    g_signal_connect(win, "focus-out-event", G_CALLBACK(on_blur), NULL);
    g_signal_connect(win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    gtk_widget_add_tick_callback(area, tick, NULL, NULL);
    g_timeout_add(15, background, NULL);
    apply_fullscreen();
    gtk_widget_show_all(win);
    gtk_main();
    return 0;
}
