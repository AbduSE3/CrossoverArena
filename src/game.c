/* Anime Crossover Arena - PSP prototype
   Storm-style 3D arena fighter with placeholder fighters. 480x272. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "plat.h"
#include "assets.h"
#include "model.h"

#define W 480.0f
#define H 272.0f
#define R_ARENA 13.0f
#define FOC 470.0f
#define TAU 6.2831853f
#define PI 3.14159265f

/* ------------------------------------------------------------------ colours */
#define C(x) (0xFF000000u | (((x) & 0xFFu) << 16) | ((x) & 0xFF00u) | (((x) >> 16) & 0xFFu))
static unsigned withA(unsigned c, float a) {
    if (a < 0) a = 0; if (a > 1) a = 1;
    unsigned ca = (unsigned)(((c >> 24) & 0xFF) * a);
    return (c & 0x00FFFFFFu) | (ca << 24);
}
static unsigned mixc(unsigned a, unsigned b, float t) {
    unsigned r = 0;
    for (int s = 0; s < 32; s += 8) {
        float x = ((a >> s) & 0xFF) * (1 - t) + ((b >> s) & 0xFF) * t;
        r |= ((unsigned)x & 0xFF) << s;
    }
    return r;
}
static float frnd(void) { return rand() / (float)RAND_MAX; }
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

/* ------------------------------------------------------------------ roster (roster.txt) */
enum { SPK_RUSH, SPK_ORB, SPK_ICE, SPK_WAVE, SPK_COUNTER };
enum { KEY_START, KEY_SP, KEY_ULT, KEY_HIT, KEY_WIN, KEY_AWK, KEY_SUB };
typedef struct {
    char id[20], name[20], full[40], series[24], style[40], sp[40], ult[40], awk[40];
    const char *res;
    unsigned col, col2; int weapon; float spd, hp; int spk, voiceset, flagN, flagR, flagO;
    int portrait, voice[7];
} Unit;
#define MAXU 32
static Unit UNITS[MAXU]; static int NU;
static const char *VOICE_EN[6][7] = {
 {"Let's settle this!", "Blaze up!", "Secret art: Sun Cyclone!", "Ngh!", "The win is mine!", "It's not over yet!", "Too slow!"},
 {"Come at me.", "Get pulled in!", "Domain, expand!", "Tch!", "Wrong opponent.", "Time to get serious.", "Too late!"},
 {"Here I go.", "Freeze!", "Full power, fire and ice!", "Guh!", "As expected.", "Beyond my limit!", "I saw that!"},
 {"I'll burn you up!", "Blue flames!", "Burn it all away!", "Ow!", "How's that!", "Flames, break free!", "Over here!"},
 {"Let's have fun.", "Right back at you!", "The king's strike!", "Whoa!", "That was fun.", "Full magic power!", "Too bad!"},
 {"Bring it on!", "Outta my way!", "I will never fall!", "Didn't feel that!", "Thanks to my crew.", "Now it really starts!", "Saw it coming!"}};
static const char *series_res(const char *s) {
    if (strstr(s, "Demon")) return "Breath"; if (strstr(s, "Jujutsu")) return "Cursed Energy"; if (strstr(s, "Hero")) return "Quirk";
    if (strstr(s, "Exorcist")) return "Flames"; if (strstr(s, "Sins")) return "Magic"; if (strstr(s, "Revengers")) return "Fighting Spirit";
    return "Energy";
}
static unsigned hexcol(const char *h) { unsigned v = (unsigned)strtoul(h, 0, 16); return C(v); }
static void field(char *dst, int n, const char *src) { snprintf(dst, n, "%s", src); }
static void parse_roster(const char *txt) {
    NU = 0;
    const char *p = txt;
    while (*p && NU < MAXU) {
        const char *e = strchr(p, '\n'); int len = e ? (int)(e - p) : (int)strlen(p);
        char line[512]; if (len > 511) len = 511; memcpy(line, p, len); line[len] = 0;
        if (len && line[len - 1] == '\r') line[--len] = 0;
        p = e ? e + 1 : p + len;
        if (!len || line[0] == '#') continue;
        char *f[16]; int nf = 0; char *q = line; f[nf++] = q;
        while (*q && nf < 16) { if (*q == '|') { *q = 0; f[nf++] = q + 1; } q++; }
        if (nf < 15) continue;
        Unit *u = &UNITS[NU]; memset(u, 0, sizeof *u);
        field(u->id, sizeof u->id, f[0]); field(u->name, sizeof u->name, f[1]); field(u->full, sizeof u->full, f[2]);
        field(u->series, sizeof u->series, f[3]); field(u->style, sizeof u->style, f[4]); field(u->sp, sizeof u->sp, f[5]);
        field(u->ult, sizeof u->ult, f[6]); field(u->awk, sizeof u->awk, f[7]);
        u->hp = (float)atof(f[8]); u->spd = (float)atof(f[9]); if (u->hp < 100) u->hp = 1000; if (u->spd < 3) u->spd = 7;
        u->weapon = !strcmp(f[10], "sword") ? WP_SWORD : !strcmp(f[10], "dagger") ? WP_DAGGER : !strcmp(f[10], "spear") ? WP_SPEAR : !strcmp(f[10], "gun") ? WP_GUN : WP_FIST;
        u->spk = !strcmp(f[11], "orb") ? SPK_ORB : !strcmp(f[11], "ice") ? SPK_ICE : !strcmp(f[11], "wave") ? SPK_WAVE : !strcmp(f[11], "counter") ? SPK_COUNTER : SPK_RUSH;
        u->col = hexcol(f[12]); u->col2 = hexcol(f[13]); u->voiceset = atoi(f[14]) % 6; if (u->voiceset < 0) u->voiceset = 0;
        const char *fl = nf > 15 ? f[15] : "";
        u->flagN = strchr(fl, 'N') != 0; u->flagR = strchr(fl, 'R') != 0; u->flagO = strchr(fl, 'O') != 0;
        u->res = series_res(u->series); u->portrait = -1;
        for (int k = 0; k < 7; k++) u->voice[k] = -1;
        NU++;
    }
}
extern const char roster_default[];
typedef struct { const char *name; unsigned sky0, sky1, sky2, ground, ring, ring2, far; int night; } Stage;
static const Stage STAGES[2] = {
 {"Nexus Plaza - Dusk", C(0xff9a5a), C(0xffcf8a), C(0xffe9c2), C(0x7d8a52), C(0xc9b89a), C(0xa8977a), C(0x7a4a6a), 0},
 {"Nexus City - Night", C(0x0b1030), C(0x1d2a5c), C(0x3b4a86), C(0x2a3042), C(0x5a6178), C(0x474d63), C(0x141a36), 1},
};

/* ------------------------------------------------------------------ 2D drawing with a transform */
typedef struct { float a, b, c, d, e, f; } Mat;
static Mat M = {1, 0, 0, 1, 0, 0};
static float galpha = 1;
static void mreset(void) { Mat id = {1, 0, 0, 1, 0, 0}; M = id; }
static void mtrans(float x, float y) { M.e += M.a * x + M.c * y; M.f += M.b * x + M.d * y; }
static void mrot(float r) {
    float cs = cosf(r), sn = sinf(r); Mat n = M;
    n.a = M.a * cs + M.c * sn; n.b = M.b * cs + M.d * sn;
    n.c = -M.a * sn + M.c * cs; n.d = -M.b * sn + M.d * cs; M = n;
}
static void tp(float x, float y, float *ox, float *oy) { *ox = M.a * x + M.c * y + M.e; *oy = M.b * x + M.d * y + M.f; }
static void tri3(float x1, float y1, unsigned c1, float x2, float y2, unsigned c2, float x3, float y3, unsigned c3) {
    float a, b, c, d, e, f;
    tp(x1, y1, &a, &b); tp(x2, y2, &c, &d); tp(x3, y3, &e, &f);
    if (galpha < 1) { c1 = withA(c1, ((c1 >> 24) / 255.f) * galpha); c2 = withA(c2, ((c2 >> 24) / 255.f) * galpha); c3 = withA(c3, ((c3 >> 24) / 255.f) * galpha); }
    gfx_tri(a, b, c1, c, d, c2, e, f, c3);
}
static void tri(float x1, float y1, float x2, float y2, float x3, float y3, unsigned c) { tri3(x1, y1, c, x2, y2, c, x3, y3, c); }
static void quad(float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4, unsigned c) {
    tri(x1, y1, x2, y2, x3, y3, c); tri(x1, y1, x3, y3, x4, y4, c);
}
static void rect(float x, float y, float w, float h, unsigned c) { quad(x, y, x + w, y, x + w, y + h, x, y + h, c); }
static void vgrad(float x, float y, float w, float h, unsigned top, unsigned bot) {
    tri3(x, y, top, x + w, y, top, x + w, y + h, bot); tri3(x, y, top, x + w, y + h, bot, x, y + h, bot);
}
static void ellipse(float x, float y, float rx, float ry, unsigned c, int seg) {
    float px = x + rx, py = y;
    for (int i = 1; i <= seg; i++) {
        float a = i * TAU / seg, nx = x + cosf(a) * rx, ny = y + sinf(a) * ry;
        tri(x, y, px, py, nx, ny, c); px = nx; py = ny;
    }
}
static void circle(float x, float y, float r, unsigned c) { ellipse(x, y, r, r, c, 12); }
static void glow(float x, float y, float rx, float ry, unsigned c) {
    unsigned e = withA(c, 0); float px = x + rx, py = y;
    for (int i = 1; i <= 16; i++) {
        float a = i * TAU / 16, nx = x + cosf(a) * rx, ny = y + sinf(a) * ry;
        tri3(x, y, c, px, py, e, nx, ny, e); px = nx; py = ny;
    }
}
static void line(float x1, float y1, float x2, float y2, float w, unsigned c, int caps) {
    float dx = x2 - x1, dy = y2 - y1, l = sqrtf(dx * dx + dy * dy);
    if (l < 1e-5f) { if (caps) ellipse(x1, y1, w / 2, w / 2, c, 8); return; }
    float nx = -dy / l * w / 2, ny = dx / l * w / 2;
    quad(x1 + nx, y1 + ny, x2 + nx, y2 + ny, x2 - nx, y2 - ny, x1 - nx, y1 - ny, c);
    if (caps) { ellipse(x1, y1, w / 2, w / 2, c, 8); ellipse(x2, y2, w / 2, w / 2, c, 8); }
}
static void ringline(float x, float y, float r, float a0, float a1, float w, unsigned c) {
    int seg = 14; float px = x + cosf(a0) * r, py = y + sinf(a0) * r;
    for (int i = 1; i <= seg; i++) {
        float a = a0 + (a1 - a0) * i / seg, nx = x + cosf(a) * r, ny = y + sinf(a) * r;
        line(px, py, nx, ny, w, c, 0); px = nx; py = ny;
    }
}

/* text */
static int fontTex, jpTex[JP_LINES];
static float text_w(int f, const char *s) {
    float w = 0;
    for (; *s; s++) { int ch = (unsigned char)*s; if (ch < 32 || ch > 126) ch = 32; w += fonts[f].g[ch - 32].adv; }
    return w;
}
static void text_raw(int f, float x, float y, const char *s, unsigned col) {
    for (; *s; s++) {
        int ch = (unsigned char)*s; if (ch < 32 || ch > 126) ch = 32;
        const Glyph *g = &fonts[f].g[ch - 32];
        if (g->w) { float gx, gy; tp(x + g->ox, y + g->oy, &gx, &gy); gfx_img(fontTex, g->x, g->y, g->w, g->h, gx, gy, g->w, g->h, withA(col, ((col >> 24) / 255.f) * galpha)); }
        x += g->adv;
    }
}
/* align: 0 left, 1 centre, 2 right. outline: pixels of black outline */
static void text(int f, float x, float y, const char *s, unsigned col, int align, int outline) {
    float w = text_w(f, s);
    if (align == 1) x -= w / 2; else if (align == 2) x -= w;
    if (outline) {
        unsigned k = withA(C(0x000000), (col >> 24) / 255.f);
        for (int dy = -outline; dy <= outline; dy += outline) for (int dx = -outline; dx <= outline; dx += outline)
            if (dx || dy) text_raw(f, x + dx, y + dy, s, k);
    }
    text_raw(f, x, y, s, col);
}

/* ------------------------------------------------------------------ game state */
enum { ST_IDLE, ST_RUN, ST_CHARGE, ST_BLOCK, ST_ATK, ST_LUNGE, ST_DASH, ST_CAST, ST_COUNTER, ST_RUSH, ST_ULTDASH, ST_HIT, ST_DOWN, ST_KO };
typedef struct { float mx, mz; int jump, atk, rng, charge, sp, ult, dash, guard, sub, s1, s2, awk; } In;
typedef struct { float t, mx, mz, guard, charge; int strafe; } AI;
typedef struct Fighter {
    const Unit *u; int ui, side, team[3], cpu;
    float x, z, y, vy, kx, kz, face, hp, maxhp, ch; int subs; float subT;
    int st; float t, anim; int combo; float comboT; int hitDone; float inv, awk; int awkUsed;
    float sup[2]; int hits; float hitsT, rngCd, lastVo, dashA; int dashHome;
    AI ai;
} Fighter;
typedef struct { float x, y, z, vx, vy, vz, life, max, size; unsigned col; } Part;
typedef struct { float x, y, z, vx, vz, dmg, r, life; int owner, kind, big; unsigned col, col2; } Proj;
enum { FX_RING, FX_SLASH, FX_LOG, FX_FLASH };
typedef struct { int k; float x, y, z, t, max; unsigned col; int flip, big; } Fx;
typedef struct { int ui; float x, y, z, t, face; int owner, hit; } Sup;
enum { HK_LIGHT, HK_LAUNCH, HK_BIG };

#define MAXP 260
#define MAXPR 24
#define MAXFX 48
static Part parts[MAXP]; static int np;
static Proj projs[MAXPR]; static int npr;
static Fx fxs[MAXFX]; static int nfx;
static Sup sups[4]; static int nsup;
static Fighter P[2];
enum { PH_INTRO, PH_FIGHT, PH_KO, PH_OVER };
enum { MODE_VS, MODE_DEMO, MODE_TRAIN };
static int cpuLevel = 1;
static const float AIK[3] = {.4f, 1, 1.6f};
static int phase, mode, attract, stageIdx, winner, saidIntro, goIntro, active;
static float phaseT, timer, shake, hitstop, slowmo = 1, gclock;
static struct { const char *txt; unsigned col; float t; } big;
static struct { int line; const char *en; unsigned col; float t; } subt;
static struct { int on, a; float time, dur; int hits; } cut;
static float camx, camz, camd = 16;
static int lastTeams[2][3];

static float dist(const Fighter *a, const Fighter *b) { return hypotf(a->x - b->x, a->z - b->z); }
static float fmult(const Fighter *f) { return f->awk > 0 ? 1.35f : 1; }

static void say(Fighter *f, int key, int force) {
    if (!force && gclock - f->lastVo < 1.4f) return;
    f->lastVo = gclock;
    int cv = f->u->voice[key];
    if (cv >= 0) { subt.line = -1; subt.en = f->u->full; } else { subt.line = f->u->voiceset * 7 + key; subt.en = VOICE_EN[f->u->voiceset][key]; }
    subt.col = f->u->col2; subt.t = 2.2f;
    if (!attract) mix_voice(cv >= 0 ? cv : f->u->voiceset * 7 + key);
}
static void sfx(int t) { if (!attract) mix_sfx(t); }

static void burst(float x, float y, float z, unsigned col, int n, float sp, float size, float life) {
    for (int i = 0; i < n && np < MAXP; i++) {
        float a = frnd() * TAU, b = frnd() * PI - .3f, s = sp * (.4f + frnd() * .8f);
        Part *p = &parts[np++];
        p->x = x; p->y = y; p->z = z; p->vx = cosf(a) * cosf(b) * s; p->vy = sinf(b) * s + 1; p->vz = sinf(a) * cosf(b) * s;
        p->life = life * (.6f + frnd() * .6f); p->max = life; p->col = col; p->size = size * (.6f + frnd() * .8f);
    }
}
static void addfx(int k, float x, float y, float z, unsigned col, float max, int flip, int bigf) {
    if (nfx >= MAXFX) return;
    Fx *e = &fxs[nfx++]; e->k = k; e->x = x; e->y = y; e->z = z; e->col = col; e->t = 0; e->max = max; e->flip = flip; e->big = bigf;
}
static void bigtext(const char *t, unsigned col, float time) { big.txt = t; big.col = col; big.t = time; }

static void init_fighter(Fighter *f, const int *team, int side, int cpu) {
    memset(f, 0, sizeof *f);
    f->ui = team[0]; f->u = &UNITS[team[0]]; memcpy(f->team, team, sizeof f->team);
    f->side = side; f->cpu = cpu; f->x = side ? 5 : -5; f->face = side ? PI : 0;
    f->hp = f->maxhp = f->u->hp; f->ch = 100; f->subs = f->u->flagN ? 2 : 4; f->st = ST_IDLE; f->lastVo = -10;
}
static void start_match(const int *t1, const int *t2, int m, int isAttract) {
    mode = m; attract = isAttract;
    init_fighter(&P[0], t1, 0, m == MODE_DEMO || isAttract);
    init_fighter(&P[1], t2, 1, 1);
    phase = PH_INTRO; phaseT = 0; timer = 99; winner = -1; saidIntro = goIntro = 0;
    np = npr = nfx = nsup = 0; cut.on = 0; big.t = 0; subt.t = 0; camx = camz = 0; camd = 16; slowmo = 1; hitstop = 0;
    if (!isAttract) { memcpy(lastTeams[0], t1, sizeof lastTeams[0]); memcpy(lastTeams[1], t2, sizeof lastTeams[1]); }
    active = 1;
}
static void rand_team(int *out, const int *ex, int nex) {
    int a[MAXU], n = 0;
    for (int i = 0; i < NU; i++) { int skip = 0; for (int j = 0; j < nex; j++) if (ex[j] == i) skip = 1; if (!skip) a[n++] = i; }
    for (int i = n - 1; i > 0; i--) { int j = rand() % (i + 1); int t = a[i]; a[i] = a[j]; a[j] = t; }
    for (int i = 0; i < 3; i++) out[i] = n ? a[i % n] : 0;
}
static void start_attract(void) { int a[3], b[3]; rand_team(a, 0, 0); rand_team(b, a, 3); start_match(a, b, MODE_DEMO, 1); }

/* ------------------------------------------------------------------ combat */
static void ko(Fighter *t, Fighter *a);
static int apply_hit(Fighter *a, Fighter *t, float dmg, int kind, int unblock);
static void counter_hit(Fighter *t, Fighter *a) {
    t->st = ST_ATK; t->t = 0; t->hitDone = 1; bigtext("COUNTER!", t->u->col, 1);
    addfx(FX_FLASH, 0, 0, 0, 0, .15f, 0, 0); t->inv = .3f;
    apply_hit(t, a, 170, HK_BIG, 1); say(t, KEY_SP, 1);
}
static int apply_hit(Fighter *a, Fighter *t, float dmg, int kind, int unblock) {
    if (t->inv > 0 || t->st == ST_KO || phase != PH_FIGHT) return 0;
    dmg *= .6f;
    if (t->st == ST_COUNTER && !unblock) { counter_hit(t, a); return 0; }
    int facing = cosf(atan2f(a->z - t->z, a->x - t->x) - t->face) > 0;
    if (t->st == ST_BLOCK && facing && kind != HK_BIG && !unblock) {
        t->hp -= dmg * (a->u->flagN ? .5f : .12f); t->kx = cosf(t->face) * -4; t->kz = sinf(t->face) * -4;
        burst(t->x, 1.1f, t->z, C(0x8fd0ff), 8, 5, .12f, .3f); sfx(SFX_GUARD); t->ch += 4; return 1;
    }
    t->hp -= dmg * fmult(a);
    a->ch = fminf(300, a->ch + 4); t->ch = fminf(300, t->ch + 2);
    float ang = atan2f(t->z - a->z, t->x - a->x);
    if (kind == HK_LAUNCH || kind == HK_BIG) {
        t->st = ST_DOWN; t->t = kind == HK_BIG ? 1.1f : .9f; t->kx = cosf(ang) * 12; t->kz = sinf(ang) * 12; t->vy = 7;
        hitstop = .12f; shake = 6; sfx(SFX_HEAVY);
    } else {
        t->st = ST_HIT; t->t = .32f; t->kx = cosf(ang) * 3; t->kz = sinf(ang) * 3; hitstop = .06f; if (shake < 2) shake = 2; sfx(SFX_HIT);
    }
    t->combo = 0; a->hits = (a->hitsT > 0 ? a->hits : 0) + 1; a->hitsT = 1.3f;
    burst(t->x, 1.1f + t->y, t->z, C(0xffffff), 5, 7, .1f, .25f);
    burst(t->x, 1.1f + t->y, t->z, a->u->col, 8, 8, .14f, .4f);
    addfx(FX_RING, t->x, 1.1f + t->y, t->z, a->u->col2, .25f, 0, 0);
    if (frnd() < .3f) say(t, KEY_HIT, 0);
    if (t->hp <= 0) { t->hp = 0; ko(t, a); }
    return 1;
}
static void ko(Fighter *t, Fighter *a) {
    t->st = ST_KO; t->t = 0; t->vy = 8; phase = PH_KO; phaseT = 0; winner = a->side; slowmo = .25f;
    bigtext("K.O.", C(0xff3b3b), 2.5f); sfx(SFX_BOOM);
}
static void start_attack(Fighter *f) {
    f->st = ST_ATK; f->t = 0; f->hitDone = 0; f->combo = f->comboT > 0 ? (f->combo % 5) + 1 : 1; f->comboT = 0; sfx(SFX_SWING);
}
static void do_special(Fighter *f, Fighter *o) {
    f->ch -= 100; say(f, KEY_SP, 1);
    float ang = atan2f(o->z - f->z, o->x - f->x); f->face = ang;
    int k = f->u->spk;
    if (k == SPK_RUSH) { f->st = ST_RUSH; f->t = 0; f->hitDone = 0; }
    else if (k == SPK_COUNTER) { f->st = ST_COUNTER; f->t = 0; addfx(FX_RING, f->x, 1, f->z, f->u->col, .6f, 0, 0); }
    else if (npr < MAXPR) {
        f->st = ST_CAST; f->t = 0;
        float sp = k == SPK_ORB ? 11 : k == SPK_ICE ? 22 : 17;
        Proj *p = &projs[npr++];
        p->x = f->x + cosf(ang); p->y = 1; p->z = f->z + sinf(ang); p->vx = cosf(ang) * sp; p->vz = sinf(ang) * sp;
        p->owner = f->side; p->dmg = 150; p->kind = HK_BIG; p->r = k == SPK_ORB ? 1.2f : 1; p->life = 1.6f;
        p->col = f->u->col; p->col2 = f->u->col2; p->big = k + 1; sfx(SFX_PROJ); shake = 3;
    }
}
static void do_ult(Fighter *f) {
    f->ch -= 200; f->st = ST_ULTDASH; f->t = 0; say(f, KEY_ULT, 1);
    addfx(FX_FLASH, 0, 0, 0, 0, .12f, 0, 0); burst(f->x, 1, f->z, f->u->col, 24, 9, .18f, .6f);
}
static void start_cutin(Fighter *a, Fighter *t) { cut.on = 1; cut.a = a->side; cut.time = 0; cut.dur = 3.4f; cut.hits = 0; t->st = ST_HIT; t->t = 9; sfx(SFX_BOOM); }
static void end_cutin(void) {
    Fighter *a = &P[cut.a], *t = &P[1 - cut.a];
    cut.on = 0; t->st = ST_IDLE; t->inv = 0;
    float ang = atan2f(t->z - a->z, t->x - a->x);
    apply_hit(a, t, 330, HK_BIG, 1);
    if (t->st == ST_DOWN) { t->kx = cosf(ang) * 16; t->kz = sinf(ang) * 16; }
    a->st = ST_IDLE;
}
static void do_sub(Fighter *f, Fighter *o) {
    float ox = f->x, oz = f->z, ang = atan2f(f->z - o->z, f->x - o->x);
    f->x = o->x - cosf(ang) * 2.2f; f->z = o->z - sinf(ang) * 2.2f; f->st = ST_IDLE; f->t = 0; f->inv = .45f; f->subs--;
    f->kx = f->kz = 0; f->vy = 0; f->y = 0;
    addfx(FX_LOG, ox, 0, oz, 0, .9f, 0, 0); burst(ox, 1, oz, C(0xdddddd), 14, 3, .35f, .6f); sfx(SFX_SUB); say(f, KEY_SUB, 0);
    if (o->st == ST_ATK || o->st == ST_LUNGE) o->hitDone = 1;
}
static void call_support(Fighter *f, int i) {
    if (f->sup[i] > 0 || nsup >= 4) return;
    f->sup[i] = 12;
    float side = i ? 1 : -1, ang = f->face + side * 1.2f;
    Sup *s = &sups[nsup++];
    s->ui = f->team[i + 1]; s->x = f->x + cosf(ang) * 2.5f; s->z = f->z + sinf(ang) * 2.5f; s->y = 3; s->owner = f->side; s->t = 0; s->hit = 0; s->face = f->face;
    burst(s->x, 1, s->z, C(0xffffff), 12, 3, .3f, .5f);
}

/* ------------------------------------------------------------------ AI */
static In ai_input(Fighter *f, Fighter *o, float dt) {
    In in; memset(&in, 0, sizeof in); AI *a = &f->ai; float d = dist(f, o);
    float K = (mode == MODE_VS && f->side == 1) ? AIK[cpuLevel] : 1; a->t -= dt * K;
    if (mode == MODE_TRAIN && f->side == 1) { if (f->st == ST_HIT && f->subs > 0 && frnd() < dt * .6f) in.sub = 1; return in; }
    if (f->st == ST_HIT && f->subs > 0 && frnd() < dt * 1.3f * K) in.sub = 1;
    if ((o->st == ST_ATK || o->st == ST_LUNGE || o->st == ST_RUSH) && d < 4 && a->guard <= 0 && frnd() < dt * 3 * K) a->guard = .35f;
    if (f->st == ST_ATK && f->t > .14f && f->combo < 5 && frnd() < .5f * fminf(K, 1.4f)) in.atk = 1;
    if (f->comboT > 0 && d < 2.8f && frnd() < .6f) in.atk = 1;
    if (a->t <= 0) {
        a->t = .18f + frnd() * .3f; float r = frnd(); a->strafe = frnd() < .5f ? 1 : -1;
        if (f->hp < f->maxhp * .3f && !f->awkUsed && f->ch >= 100 && r < .5f) in.awk = 1;
        else if (d > 8) { if (f->ch < 140 && r < .35f) a->charge = .9f; else if (r < .6f) in.dash = 1; else if (r < .85f) in.rng = 1; else in.s1 = 1; }
        else if (d > 2.6f) {
            if (f->ch >= 200 && r < .16f) in.ult = 1; else if (f->ch >= 100 && r < .32f) in.sp = 1; else if (r < .62f) in.atk = 1;
            else if (r < .74f) in.rng = 1; else if (r < .8f) { if (frnd() < .5f) in.s1 = 1; else in.s2 = 1; } else if (r < .86f) in.jump = 1;
        } else { if (f->ch >= 200 && r < .08f) in.ult = 1; else if (f->ch >= 100 && r < .15f) in.sp = 1; else if (r < .75f) in.atk = 1; else a->guard = .3f; }
    }
    if (a->guard > 0) { a->guard -= dt; in.guard = 1; }
    if (a->charge > 0) { a->charge -= dt; in.charge = d > 5; }
    if (!in.guard && !in.charge) {
        float ang = atan2f(o->z - f->z, o->x - f->x), mx = 0, mz = 0;
        if (d > 3.2f) { mx = cosf(ang); mz = sinf(ang); }
        float s = d < 6 ? .8f : .3f; mx += -sinf(ang) * a->strafe * s; mz += cosf(ang) * a->strafe * s; in.mx = mx; in.mz = mz;
    }
    return in;
}

/* ------------------------------------------------------------------ human input (PSP layout) */
static float triSeq[3]; static int ntri; static float lHold; static int lUsed;
static In human_input(const Pad *p, float dt) {
    In in; memset(&in, 0, sizeof in);
    float ax = p->ax, ay = p->ay;
    if (fabsf(ax) < .25f && fabsf(ay) < .25f) { ax = ay = 0; }
    if (p->held & BT_LEFT) ax = -1; if (p->held & BT_RIGHT) ax = 1; if (p->held & BT_UP) ay = -1; if (p->held & BT_DOWN) ay = 1;
    in.mx = ax; in.mz = -ay;
    int L = p->held & BT_L;
    if (L) {
        lHold += dt;
        if (p->pressed & BT_SQUARE) { in.s1 = 1; lUsed = 1; }
        if (p->pressed & BT_TRIANGLE) { in.s2 = 1; lUsed = 1; }
    } else {
        if ((p->released & BT_L) && !lUsed && lHold < .35f) in.dash = 1;
        lHold = 0; lUsed = 0;
        if (p->pressed & BT_SQUARE) in.rng = 1;
        if (p->pressed & BT_TRIANGLE && ntri < 3) triSeq[ntri++] = gclock;
    }
    while (ntri > 0 && gclock - triSeq[0] > .45f) { for (int i = 1; i < ntri; i++) triSeq[i - 1] = triSeq[i]; ntri--; }
    if (p->pressed & BT_CIRCLE) {
        if (ntri >= 2) { in.ult = 1; ntri = 0; } else if (ntri == 1) { in.sp = 1; ntri = 0; } else in.atk = 1;
    }
    if ((p->held & BT_TRIANGLE) && !L && ntri == 0) in.charge = 1;
    if (p->pressed & BT_CROSS) in.jump = 1;
    if (p->held & BT_R) in.guard = 1;
    if (p->pressed & BT_R) in.sub = 1;
    if (p->pressed & BT_SELECT) in.awk = 1;
    return in;
}

/* ------------------------------------------------------------------ update */
static int is_free(int st) { return st == ST_IDLE || st == ST_RUN || st == ST_CHARGE || st == ST_BLOCK; }
static void upd_fighter(Fighter *f, Fighter *o, In *in, float dt) {
    f->anim += dt; if (f->inv > 0) f->inv -= dt; if (f->comboT > 0) f->comboT -= dt; if (f->hitsT > 0) f->hitsT -= dt; if (f->rngCd > 0) f->rngCd -= dt;
    for (int k = 0; k < 2; k++) if (f->sup[k] > 0) f->sup[k] -= dt;
    if (f->subs < (f->u->flagN ? 2 : 4)) { f->subT += dt; if (f->subT > 7) { f->subs++; f->subT = 0; } }
    if (f->awk > 0) { f->awk -= dt; if (frnd() < dt * 20) burst(f->x, .4f + frnd() * 1.5f, f->z, f->u->col, 1, 1.5f, .2f, .5f); }
    f->ch = fminf(300, f->ch + dt * (mode == MODE_TRAIN && !f->cpu ? 60 : 6));
    if (f->u->flagO && !f->awkUsed && mode != MODE_TRAIN && phase == PH_FIGHT && timer < 30 && f->st != ST_KO) {
        f->awkUsed = 1; f->awk = 30; say(f, KEY_AWK, 1); bigtext("OVERTIME", f->u->col2, 1.2f); burst(f->x, 1, f->z, f->u->col2, 30, 10, .25f, .8f);
    }
    float d = dist(f, o), ang = atan2f(o->z - f->z, o->x - f->x);
    f->y += f->vy * dt; f->vy -= 28 * dt; if (f->y <= 0) { f->y = 0; f->vy = 0; }
    f->x += f->kx * dt; f->z += f->kz * dt; float kd = powf(.02f, dt); f->kx *= kd; f->kz *= kd;
    if (f->st == ST_KO) { f->t += dt; return; }
    if (f->st == ST_HIT || f->st == ST_DOWN) {
        f->t -= dt;
        if (in->sub && f->subs > 0 && (f->st == ST_HIT || f->t > .4f)) { do_sub(f, o); return; }
        if (f->t <= 0) { if (f->st == ST_DOWN) f->inv = .5f; f->st = ST_IDLE; }
        return;
    }
    if (is_free(f->st)) f->face = ang;
    float spd = f->u->spd * (f->awk > 0 ? 1.2f : 1);
    switch (f->st) {
    case ST_ATK: {
        f->t += dt; int fin = f->combo == 5;
        if (d > 1.6f && f->t < .12f) { f->x += cosf(ang) * 5 * dt; f->z += sinf(ang) * 5 * dt; }
        if (!f->hitDone && f->t >= .1f) {
            f->hitDone = 1;
            addfx(FX_SLASH, f->x + cosf(f->face) * 1.1f, 1.1f + f->y, f->z + sinf(f->face) * 1.1f, f->u->col2, .18f, f->combo % 2, fin);
            if (d < 2.7f && cosf(ang - f->face) > .3f) {
                float dmg = fin ? 75 : 42;
                if (f->u->flagR && f->combo == 3) { dmg *= 1.5f; bigtext("7:3 CRITICAL", f->u->col2, .7f); }
                apply_hit(f, o, dmg, fin ? HK_LAUNCH : HK_LIGHT, 0);
            }
        }
        if (f->t >= (fin ? .42f : .27f)) { f->st = ST_IDLE; f->comboT = fin ? 0 : .35f; if (fin) f->combo = 0; }
    } break;
    case ST_LUNGE:
        f->t += dt; f->face = ang; f->x += cosf(ang) * 20 * dt; f->z += sinf(ang) * 20 * dt;
        if (frnd() < .6f) burst(f->x, .5f, f->z, 0x88FFFFFF, 1, .5f, .15f, .3f);
        if (d < 2.1f) { f->comboT = 0; start_attack(f); } else if (f->t > .45f) f->st = ST_IDLE;
        break;
    case ST_DASH:
        f->t += dt; f->x += cosf(f->dashA) * 23 * dt; f->z += sinf(f->dashA) * 23 * dt; burst(f->x, .3f, f->z, 0x88FFFFFF, 1, .5f, .18f, .3f);
        if (f->t > .33f || (d < 2 && f->dashHome)) f->st = ST_IDLE;
        break;
    case ST_CAST: f->t += dt; if (f->t > .4f) f->st = ST_IDLE; break;
    case ST_COUNTER: f->t += dt; if (f->t > .9f) f->st = ST_IDLE; break;
    case ST_RUSH:
        f->t += dt; f->face = ang;
        if (f->t > .12f) { f->x += cosf(ang) * 26 * dt; f->z += sinf(ang) * 26 * dt; burst(f->x, 1, f->z, f->u->col, 2, 2, .2f, .4f); }
        if (!f->hitDone && f->t > .12f && d < 1.8f) { f->hitDone = 1; apply_hit(f, o, 155, HK_BIG, 0); addfx(FX_RING, o->x, 1, o->z, f->u->col, .4f, 0, 0); }
        if (f->t > .6f || (f->hitDone && f->t > .3f)) f->st = ST_IDLE;
        break;
    case ST_ULTDASH:
        f->t += dt; f->face = ang;
        if (f->t > .2f) { f->x += cosf(ang) * 28 * dt; f->z += sinf(ang) * 28 * dt; burst(f->x, 1, f->z, f->u->col, 3, 2, .25f, .4f); }
        if (f->t > .2f && d < 2.2f && o->inv <= 0 && o->st != ST_KO) start_cutin(f, o);
        else if (f->t > .75f) f->st = ST_IDLE;
        break;
    default: {
        if (in->guard && f->y == 0) { f->st = ST_BLOCK; break; }
        if (in->charge && f->y == 0) {
            if (f->st != ST_CHARGE) sfx(SFX_CHARGE);
            f->st = ST_CHARGE; f->ch = fminf(300, f->ch + 120 * dt);
            if (frnd() < dt * 25) burst(f->x + (frnd() - .5f), .1f, f->z + (frnd() - .5f) * .6f, f->u->col, 1, 1, .22f, .6f);
            break;
        }
        f->st = ST_IDLE;
        float mx = in->mx, mz = in->mz, m = hypotf(mx, mz);
        if (m > 1) { mx /= m; mz /= m; }
        if (m > .15f) { f->x += mx * spd * dt; f->z += mz * spd * dt; f->st = ST_RUN; }
        if (in->jump && f->y == 0) f->vy = 11;
        if (in->awk && !f->awkUsed && (f->hp < f->maxhp * .3f || mode == MODE_TRAIN) && f->ch >= 100) {
            f->awkUsed = 1; f->awk = 16; f->ch -= 100; say(f, KEY_AWK, 1); bigtext("AWAKENING", f->u->col, 1.2f);
            addfx(FX_FLASH, 0, 0, 0, 0, .2f, 0, 0); burst(f->x, 1, f->z, f->u->col, 30, 10, .25f, .8f); shake = 5; break;
        }
        if (in->ult && f->ch >= 200) { do_ult(f); break; }
        if (in->sp && f->ch >= 100) { do_special(f, o); break; }
        if (in->s1) call_support(f, 0);
        if (in->s2) call_support(f, 1);
        if (in->dash) { f->st = ST_DASH; f->t = 0; f->dashHome = m < .15f; f->dashA = m > .15f ? atan2f(mz, mx) : ang; sfx(SFX_SWING); break; }
        if (in->atk) { if (d > 2.8f && d < 11) { f->st = ST_LUNGE; f->t = 0; } else start_attack(f); break; }
        if (in->rng && f->rngCd <= 0 && npr < MAXPR) {
            f->rngCd = .45f; f->st = ST_CAST; f->t = .2f;
            Proj *p = &projs[npr++];
            p->x = f->x + cosf(ang); p->y = 1.1f + f->y; p->z = f->z + sinf(ang); p->vx = cosf(ang) * 24; p->vz = sinf(ang) * 24;
            p->owner = f->side; p->dmg = 28; p->kind = HK_LIGHT; p->r = .4f; p->life = .9f; p->col = f->u->col; p->col2 = f->u->col2; p->big = 0;
            sfx(SFX_PROJ);
        }
    }
    }
    float dd = dist(f, o);
    if (dd < 1.1f && dd > 0) { float p = (1.1f - dd) / 2; f->x -= (o->x - f->x) / dd * p; f->z -= (o->z - f->z) / dd * p; }
    float rr = hypotf(f->x, f->z); if (rr > R_ARENA) { f->x *= R_ARENA / rr; f->z *= R_ARENA / rr; }
}

static int finished;
static void update(const Pad *pad, float dt) {
    if (!active) return;
    for (int i = 0; i < np; i++) { Part *p = &parts[i]; p->x += p->vx * dt; p->y += p->vy * dt; p->z += p->vz * dt; p->vy -= 6 * dt; p->life -= dt; }
    { int j = 0; for (int i = 0; i < np; i++) if (parts[i].life > 0) parts[j++] = parts[i]; np = j; }
    { int j = 0; for (int i = 0; i < nfx; i++) { fxs[i].t += dt; if (fxs[i].t < fxs[i].max) fxs[j++] = fxs[i]; } nfx = j; }
    if (big.t > 0) big.t -= dt;
    if (subt.t > 0) subt.t -= dt;
    if (shake > 0) shake = fmaxf(0, shake - dt * 16);
    Fighter *a = &P[0], *b = &P[1];
    if (cut.on) {
        cut.time += dt; float ph = cut.time;
        if (ph > 1 && ph < 2.7f && (int)(ph * 14) != cut.hits) { cut.hits = (int)(ph * 14); sfx(SFX_HIT); shake = 3; }
        if (ph >= cut.dur) end_cutin();
        return;
    }
    if (phase == PH_INTRO) {
        phaseT += dt;
        if (phaseT < .05f && big.t <= 0) bigtext("READY", C(0xffffff), 1.1f);
        if (phaseT > .3f && !saidIntro) { saidIntro = 1; say(a, KEY_START, 1); }
        if (phaseT > 1.2f && saidIntro == 1) { saidIntro = 2; say(b, KEY_START, 1); }
        if (phaseT > 1.3f && !goIntro) { goIntro = 1; bigtext("FIGHT!", C(0xff6b2c), .9f); sfx(SFX_HEAVY); }
        if (phaseT > 1.6f) phase = PH_FIGHT;
    }
    if (hitstop > 0) { hitstop -= dt; return; }
    float sdt = dt * slowmo;
    if (phase == PH_FIGHT || phase == PH_KO) {
        In ia, ib; memset(&ia, 0, sizeof ia); memset(&ib, 0, sizeof ib);
        if (phase == PH_FIGHT) { ia = a->cpu ? ai_input(a, b, sdt) : human_input(pad, sdt); ib = ai_input(b, a, sdt); }
        upd_fighter(a, b, &ia, sdt); upd_fighter(b, a, &ib, sdt);
        if (mode == MODE_TRAIN && b->hp < b->maxhp * .15f) b->hp = b->maxhp;
        for (int i = 0; i < npr; i++) {
            Proj *p = &projs[i]; p->x += p->vx * sdt; p->z += p->vz * sdt; p->life -= sdt;
            Fighter *t = &P[1 - p->owner];
            if (frnd() < .7f && np < MAXP) { Part *q = &parts[np++]; q->x = p->x; q->y = p->y; q->z = p->z; q->vx = q->vz = 0; q->vy = .5f; q->life = q->max = .25f; q->col = p->col; q->size = p->r * .5f; }
            if (hypotf(p->x - t->x, p->z - t->z) < p->r + .6f && fabsf(p->y - (t->y + 1)) < 1.4f && t->inv <= 0 && t->st != ST_KO) {
                if (t->st == ST_COUNTER) { p->vx *= -1.3f; p->vz *= -1.3f; p->owner = t->side; p->col = t->u->col; addfx(FX_RING, t->x, 1, t->z, t->u->col, .3f, 0, 0); bigtext("REFLECT!", t->u->col, .8f); continue; }
                apply_hit(&P[p->owner], t, p->dmg, p->kind, 0); p->life = 0; burst(p->x, p->y, p->z, p->col, p->big ? 16 : 6, p->big ? 8 : 4, .2f, .4f);
            }
        }
        { int j = 0; for (int i = 0; i < npr; i++) if (projs[i].life > 0 && hypotf(projs[i].x, projs[i].z) < R_ARENA + 4) projs[j++] = projs[i]; npr = j; }
        for (int i = 0; i < nsup; i++) {
            Sup *s = &sups[i]; Fighter *tg = &P[1 - s->owner]; s->t += sdt;
            float ang = atan2f(tg->z - s->z, tg->x - s->x); s->face = ang; s->y = fmaxf(0, s->y - sdt * 12);
            if (s->t > .25f && s->t < .6f) { s->x += cosf(ang) * 22 * sdt; s->z += sinf(ang) * 22 * sdt; }
            if (!s->hit && s->t > .25f && hypotf(tg->x - s->x, tg->z - s->z) < 1.9f) {
                s->hit = 1; apply_hit(&P[s->owner], tg, 65, HK_LAUNCH, 0); addfx(FX_SLASH, tg->x, 1.1f, tg->z, UNITS[s->ui].col2, .2f, 0, 1);
            }
        }
        { int j = 0; for (int i = 0; i < nsup; i++) { if (sups[i].t > 1) burst(sups[i].x, 1, sups[i].z, C(0xffffff), 8, 3, .25f, .4f); else sups[j++] = sups[i]; } nsup = j; }
        if (phase == PH_FIGHT && mode != MODE_TRAIN) {
            timer -= sdt;
            if (timer <= 0) { timer = 0; Fighter *w = a->hp / a->maxhp >= b->hp / b->maxhp ? a : b; ko(w == a ? b : a, w); bigtext("TIME", C(0xffffff), 2.5f); }
        }
        if (phase == PH_KO) {
            phaseT += dt; if (phaseT > 1.2f) slowmo = fminf(1, slowmo + dt);
            if (phaseT > .9f && saidIntro < 3) { saidIntro = 3; say(&P[winner], KEY_WIN, 1); }
            if (phaseT > 3.2f) { phase = PH_OVER; finished = 1; }
        }
    }
    float mx = (a->x + b->x) / 2, mz = (a->z + b->z) / 2, td = clampf(10 + dist(a, b) * .85f, 12, 26);
    camx += (mx - camx) * fminf(1, dt * 4); camz += (mz - camz) * fminf(1, dt * 4); camd += (td - camd) * fminf(1, dt * 3);
}

/* ------------------------------------------------------------------ projection + scene */
static float sinP, cosP, camY, camZ0, camX0;
typedef struct { float x, y, k; int ok; } Pt;
static void set_cam(void) {
    float camH = 2 + camd * .1f, pitch = atan2f(camH - 1, camd);
    sinP = sinf(pitch); cosP = cosf(pitch); camY = camH; camZ0 = camz - camd; camX0 = camx;
}
static Pt proj(float x, float y, float z) {
    Pt p; float rx = x - camX0, ry = y - camY, rz = z - camZ0;
    float depth = -ry * sinP + rz * cosP, up = ry * cosP + rz * sinP;
    if (depth < .5f) { p.ok = 0; p.x = p.y = p.k = 0; return p; }
    p.k = FOC / depth; p.x = W / 2 + rx * p.k; p.y = H * .52f - up * p.k; p.ok = 1; return p;
}
static void ring_fill(float r, unsigned c) {
    Pt cen = proj(0, 0, 0); Pt prev = proj(r, 0, 0);
    for (int i = 1; i <= 40; i++) {
        float a = i * TAU / 40; Pt q = proj(cosf(a) * r, 0, sinf(a) * r);
        if (cen.ok && prev.ok && q.ok) tri(cen.x, cen.y, prev.x, prev.y, q.x, q.y, c);
        prev = q;
    }
}
static void ring_line(float r, float w, unsigned c) {
    Pt prev = proj(r, 0, 0);
    for (int i = 1; i <= 40; i++) {
        float a = i * TAU / 40; Pt q = proj(cosf(a) * r, 0, sinf(a) * r);
        if (prev.ok && q.ok) line(prev.x, prev.y, q.x, q.y, w, c, 0);
        prev = q;
    }
}
static void draw_stage(void) {
    const Stage *S = &STAGES[stageIdx];
    float hy = H * .52f - sinP / cosP * FOC;
    if (hy > 0) { vgrad(0, 0, W, hy * .6f, S->sky0, S->sky1); vgrad(0, hy * .6f, W, hy * .4f + 1, S->sky1, S->sky2); }
    if (S->night) {
        for (int i = 0; i < 50; i++) {
            float sx = fmodf(i * 97 - camX0 * 2 + W * 4, W), sy = fmodf(i * 37.f, fmaxf(1, hy - 12));
            rect(sx, sy, 1.2f, 1.2f, withA(C(0xffffff), .3f + (i % 5) / 8.f));
        }
        circle(W * .78f - camX0, hy * .35f, 13, C(0xf3f0d8));
    } else circle(W * .25f - camX0, hy * .7f, 18, withA(C(0xfff3d0), .9f));
    for (int i = -2; i <= 26; i++) {
        int cell = (int)floorf(camX0 * 2.4f / 23); float off = fmodf(camX0 * 2.4f, 23); if (off < 0) off += 23;
        float bx = i * 23 - off, hh = 15 + ((i + cell) * 37 % 7 + 7) % 7 * 6 + (S->night ? 11 : 0);
        if (S->night) rect(bx, hy - hh, 19, hh, S->far);
        else tri(bx - 8, hy, bx + 11, hy - hh, bx + 31, hy, S->far);
        if (S->night && ((i + cell) & 1)) { rect(bx + 4, hy - hh + 5, 2, 2, C(0xffd86b)); rect(bx + 11, hy - hh + 11, 2, 2, C(0xffd86b)); }
    }
    rect(0, hy, W, H - hy + 1, S->ground);
    ring_fill(R_ARENA + .6f, S->ring2); ring_fill(R_ARENA, S->ring);
    ring_line(4, 1, 0x22000000); ring_line(8.5f, 1, 0x22000000);
    for (int i = 0; i < 12; i++) {
        float a = i / 12.f * TAU; Pt p1 = proj(cosf(a) * 2, 0, sinf(a) * 2), p2 = proj(cosf(a) * R_ARENA, 0, sinf(a) * R_ARENA);
        if (p1.ok && p2.ok) line(p1.x, p1.y, p2.x, p2.y, 1, 0x22000000, 0);
    }
    ring_line(R_ARENA, 1.6f, 0x44000000);
}

/* ------------------------------------------------------------------ 3D model views */
static int persp_pf(const float *w, float *sx, float *sy, float *d, void *ctx) {
    (void)ctx; float rx = w[0] - camX0, ry = w[1] - camY, rz = w[2] - camZ0;
    float depth = -ry * sinP + rz * cosP, up = ry * cosP + rz * sinP;
    if (depth < .5f) return 0;
    float k = FOC / depth; *sx = W / 2 + rx * k; *sy = H * .52f - up * k; *d = depth; return 1;
}
typedef struct { float cx, cy, s; } Ortho;
static int ortho_pf(const float *w, float *sx, float *sy, float *d, void *ctx) {
    Ortho *o = (Ortho *)ctx; *sx = o->cx + w[0] * o->s; *sy = o->cy - w[1] * o->s; *d = w[2]; return 1;
}
static void draw_model_world(int ui, float x, float y, float z, float face, int st, float t, float anim, float alpha, float flash) {
    View v; v.pf = persp_pf; v.ctx = 0; v.persp = 1; v.cam[0] = camX0; v.cam[1] = camY; v.cam[2] = camZ0;
    float base[3] = {x, y, z}; PoseIn ps = {st, t, anim};
    model_draw(ui, base, face, ps, &v, alpha * galpha, flash);
}
/* model in screen space: feet at (cx, cy), s pixels per metre; face 0 = looking right */
static void draw_model_screen(int ui, float cx, float cy, float s, float face, int st, float t, float anim) {
    Ortho o = {cx, cy, s}; View v; v.pf = ortho_pf; v.ctx = &o; v.persp = 0; v.dir[0] = 0; v.dir[1] = 0; v.dir[2] = 1;
    float base[3] = {0, 0, 0}; PoseIn ps = {st, t, anim};
    model_draw(ui, base, face, ps, &v, galpha, 0);
}
static void draw_fighter(Fighter *f) {
    Pt p = proj(f->x, f->y, f->z), g = proj(f->x, 0, f->z);
    if (!p.ok || !g.ok) return;
    mreset();
    ellipse(g.x, g.y, .55f * g.k, .16f * g.k, 0x55000000, 14);
    if (f->st == ST_CHARGE || f->awk > 0) glow(p.x, p.y - p.k, p.k, 1.4f * p.k, withA(f->u->col2, .55f));
    if (f->st == ST_COUNTER) { float a = .6f + sinf(f->anim * 30) * .3f; ringline(p.x, p.y - .95f * p.k, .9f * p.k, 0, TAU, 1.6f, withA(f->u->col2, a)); }
    float alpha = (f->inv > 0 && f->st != ST_DOWN) ? .55f : 1;
    float flash = (f->st == ST_HIT && ((int)(f->anim * 30)) % 2) ? .45f : 0;
    draw_model_world(f->ui, f->x, f->y, f->z, f->face, f->st, f->t, f->anim, alpha, flash);
    mreset();
}
static void draw_proj(Proj *pr) {
    Pt s = proj(pr->x, pr->y, pr->z); if (!s.ok) return;
    float r = pr->r * s.k * .6f;
    glow(s.x, s.y, r * 1.8f, r * 1.8f, withA(pr->col2, .9f));
    circle(s.x, s.y, r * .5f, C(0xffffff));
    if (pr->big == SPK_WAVE + 1) ringline(s.x, s.y, r * 1.4f, -1.2f, 1.2f, r * .4f, pr->col);
    if (pr->big == SPK_ORB + 1) circle(s.x, s.y, r * .6f, C(0x14001f));
    if (pr->big == SPK_ICE + 1) for (int i = 0; i < 3; i++) tri(s.x - r + i * r * .7f, s.y + r * .8f, s.x - r * .7f + i * r * .7f, s.y - r * 1.6f, s.x - r * .4f + i * r * .7f, s.y + r * .8f, C(0xe8fbff));
}
static void draw_sup(Sup *s) {
    float a = s->t < .15f ? s->t / .15f : s->t > .8f ? (1 - s->t) / .2f : 1;
    draw_model_world(s->ui, s->x, s->y, s->z, s->face, s->t > .25f && s->t < .6f ? ST_RUSH : ST_IDLE, s->t, s->t * 3, fmaxf(0, a) * .85f, .15f);
}
static void draw_fx(Fx *e) {
    float q = e->t / e->max;
    if (e->k == FX_RING) { Pt p = proj(e->x, e->y, e->z); if (!p.ok) return; ringline(p.x, p.y, (.3f + q * 1.6f) * p.k, 0, TAU, 2.5f * (1 - q) + .5f, withA(e->col, 1 - q)); }
    if (e->k == FX_SLASH) {
        Pt p = proj(e->x, e->y, e->z); if (!p.ok) return;
        float r = (e->big ? 1.4f : 1) * p.k, a0 = e->flip ? -2.4f : .4f, a1 = e->flip ? -.6f : 2.2f;
        ringline(p.x, p.y, r, a0 + q * .5f, a1 + q * .5f, (e->big ? .25f : .14f) * p.k * (1 - q), withA(e->col, 1 - q));
    }
    if (e->k == FX_LOG) {
        Pt p = proj(e->x, 0, e->z); if (!p.ok) return;
        float ga = galpha; galpha = 1 - q;
        mreset(); mtrans(p.x, p.y - .5f * p.k); mrot(.3f + q * 2);
        rect(-.2f * p.k, -.52f * p.k, .4f * p.k, 1.04f * p.k, C(0x000000)); rect(-.18f * p.k, -.5f * p.k, .36f * p.k, p.k, C(0x8a5a32));
        mreset(); galpha = ga;
    }
}
static void draw_parts(void) {
    for (int i = 0; i < np; i++) {
        Part *p = &parts[i]; Pt s = proj(p->x, p->y, p->z); if (!s.ok) continue;
        float r = p->size * s.k * .5f; if (r < .6f) r = .6f;
        ellipse(s.x, s.y, r, r, withA(p->col, ((p->col >> 24) / 255.f) * fmaxf(0, p->life / p->max)), 6);
    }
}

/* ------------------------------------------------------------------ HUD + overlays */
static void portrait(float cx, float cy, float r, int ui, float s) {
    circle(cx, cy, r + 2, C(0x000000)); circle(cx, cy, r, UNITS[ui].col);
    if (UNITS[ui].portrait >= 0) { gfx_img(UNITS[ui].portrait, 0, 0, 64, 64, cx - r, cy - r, 2 * r, 2 * r, C(0xffffff)); return; }
    draw_model_screen(ui, cx + r * .1f * s, cy + r * 2.25f, r * 1.25f, s > 0 ? -.4f : PI + .4f, ST_IDLE, 0, 0);
}
static void hud(void) {
    char buf[32];
    for (int k = 0; k < 2; k++) {
        Fighter *f = &P[k]; int L = k == 0; float s = L ? 1 : -1, x0 = L ? 4 : W - 4;
        portrait(x0 + s * 17, 21, 15, f->ui, s);
        float bx = x0 + s * 36, bw = 168, hf = f->hp / f->maxhp;
        /* hp bar as slanted parallelogram */
        float x1 = L ? bx : bx - bw;
        quad(x1 + 3, 6, x1 + bw + 3, 6, x1 + bw, 16, x1, 16, C(0x000000));
        float hw = (bw - 4) * hf, hx = L ? x1 + 2 : x1 + bw - 2 - hw;
        unsigned top = C(0xfff27a), bot = hf < .3f ? C(0xff3b2f) : C(0xffa21f);
        tri3(hx + 3, 7.5f, top, hx + hw + 3, 7.5f, top, hx + hw + 1, 14.5f, bot); tri3(hx + 3, 7.5f, top, hx + hw + 1, 14.5f, bot, hx + 1, 14.5f, bot);
        float cw = 126, cx = L ? bx : bx - cw;
        rect(cx, 18, cw, 6, C(0x000000));
        for (int i = 0; i < 3; i++) {
            float fill = clampf((f->ch - i * 100) / 100, 0, 1), segx = L ? cx + 1 + i * 41.6f : cx + cw - 1 - (i + 1) * 41.6f + .6f;
            rect(segx, 19, 41, 4, C(0x163a66));
            rect(L ? segx : segx + 41 * (1 - fill), 19, 41 * fill, 4, fill >= 1 ? C(0x5cc8ff) : C(0x2f86d8));
        }
        snprintf(buf, sizeof buf, "%s%s", f->u->name, f->awk > 0 ? "  AWAKENED" : "");
        text(0, L ? bx : bx, 26, buf, C(0xffffff), L ? 0 : 2, 1);
        for (int i = 0; i < 4; i++) {
            float dx = x0 + s * (40 + i * 8), dy = 46;
            quad(dx, dy - 3.5f, dx + 3.5f, dy, dx, dy + 3.5f, dx - 3.5f, dy, C(0x000000));
            quad(dx, dy - 2.5f, dx + 2.5f, dy, dx, dy + 2.5f, dx - 2.5f, dy, i < f->subs ? C(0x9cff6a) : C(0x333333));
        }
        for (int i = 0; i < 2; i++) {
            float cxx = x0 + s * (84 + i * 13), cy = 46; int ui = f->team[i + 1];
            circle(cxx, cy, 5.5f, C(0x000000)); circle(cxx, cy, 4.5f, UNITS[ui].col);
            if (f->sup[i] > 0) { float a0 = -PI / 2, a1 = a0 + TAU * f->sup[i] / 12; float px = cxx + cosf(a0) * 4.5f, py = cy + sinf(a0) * 4.5f;
                for (int j = 1; j <= 10; j++) { float a = a0 + (a1 - a0) * j / 10, nx = cxx + cosf(a) * 4.5f, ny = cy + sinf(a) * 4.5f; tri(cxx, cy, px, py, nx, ny, 0xAA000000); px = nx; py = ny; } }
        }
        if (f->hitsT > 0 && f->hits > 1) { snprintf(buf, sizeof buf, "%d HITS", f->hits); text(1, L ? 10 : W - 10, 70, buf, f->u->col2, L ? 0 : 2, 2); }
    }
    if (mode != MODE_TRAIN) {
        circle(W / 2, 20, 15, C(0x000000));
        snprintf(buf, sizeof buf, "%d", (int)ceilf(timer)); text(1, W / 2, 9, buf, C(0xffffff), 1, 0);
    } else text(0, W / 2, 56, "TRAINING  -  energy refills  -  SELECT = awakening", C(0xffffff), 1, 1);
}
static void draw_big(void) {
    if (big.t <= 0) return;
    mreset(); mtrans(W / 2, H * .36f); mrot(-.05f);
    text(2, 0, -20, big.txt, big.col, 1, 3);
    mreset();
}
static void draw_sub(void) {
    if (subt.t <= 0) return;
    float a = fminf(1, subt.t * 3), ga = galpha; galpha = a;
    float bw = subt.line >= 0 ? jp_lines[subt.line].w : 0;
    float w = fmaxf(bw, text_w(0, subt.en)) + 24, x = W / 2 - w / 2, y = H - 44;
    rect(x, y, w, 36, 0xBB000000); rect(x, y, 3, 36, subt.col);
    if (subt.line >= 0) { const Bitmap *b = &jp_lines[subt.line]; gfx_img(jpTex[subt.line], 0, 0, b->w, b->h, W / 2 - b->w / 2, y + 3, b->w, b->h, withA(C(0xffffff), a)); }
    text(0, W / 2, y + 22, subt.en, C(0xcccccc), 1, 0);
    galpha = ga;
}
static void draw_cutin(void) {
    Fighter *a = &P[cut.a], *tg = &P[1 - cut.a]; float t = cut.time; char buf[48];
    rect(0, 0, W, H, withA(C(0x000000), fminf(.88f, t * 3)));
    if (t < 1.1f) {
        float sl = fminf(1, t / .25f); mreset(); mtrans((1 - sl) * -W, 0);
        quad(0, H * .2f, W, H * .08f, W, H * .78f, 0, H * .9f, a->u->col);
        for (int i = 0; i < 24; i++) { float y = fmodf(i * 23 + t * 900, H); line(0, y, W, y - 30, 1, 0x66FFFFFF, 0); }
        draw_model_screen(a->ui, W * .26f + (1 - sl) * -W, H * .92f, 125, -.35f, ST_ATK, .2f, t * 4);
        char ub[48]; int i = 0; for (const char *s = a->u->ult; *s && i < 47; s++) ub[i++] = (*s >= 'a' && *s <= 'z') ? *s - 32 : *s; ub[i] = 0;
        { int fnt = text_w(2, ub) > W * .5f ? 1 : 2; text(fnt, W * .47f, H * .26f + (fnt == 1 ? 14 : 0), ub, C(0xffffff), 0, fnt == 1 ? 2 : 3); }
        snprintf(buf, sizeof buf, "ULTIMATE - %s", a->u->name); text(1, W * .47f, H * .48f, buf, a->u->col2, 0, 2);
        mreset();
    } else if (t < 2.75f) {
        int k = (int)(t * 14);
        mreset(); draw_model_screen(tg->ui, W / 2 + (frnd() - .5f) * 8, H * .86f, 100, k % 2 ? 0 : PI, ST_HIT, 0, t);
        for (int i = 0; i < 5; i++) {
            float an = fmodf(k * 1.7f + i * 1.3f, TAU);
            line(W / 2 + cosf(an) * 300, H * .5f + sinf(an) * 300, W / 2 - cosf(an) * 300, H * .5f - sinf(an) * 300, 7 - i, i % 2 ? a->u->col : a->u->col2, 0);
        }
        snprintf(buf, sizeof buf, "%d HITS", cut.hits - 13); text(1, W - 14, 12, buf, C(0xffffff), 2, 2);
    } else rect(0, 0, W, H, withA(C(0xffffff), 1 - (t - 2.75f) / .65f));
}
typedef struct { float z; int kind, i; } DrawItem;
static void render_world(void) {
    set_cam(); mreset();
    float sx = shake > 0 ? (frnd() - .5f) * shake : 0, sy = shake > 0 ? (frnd() - .5f) * shake : 0;
    camX0 -= sx / 30; (void)sy;
    draw_stage();
    /* depth sort: fighters, projectiles, supports (far first) */
    DrawItem it[2 + MAXPR + 4]; int n = 0;
    for (int i = 0; i < 2; i++) { it[n].z = P[i].z; it[n].kind = 0; it[n++].i = i; }
    for (int i = 0; i < npr; i++) { it[n].z = projs[i].z; it[n].kind = 1; it[n++].i = i; }
    for (int i = 0; i < nsup; i++) { it[n].z = sups[i].z; it[n].kind = 2; it[n++].i = i; }
    for (int i = 1; i < n; i++) for (int j = i; j > 0 && it[j].z > it[j - 1].z; j--) { DrawItem tmp = it[j]; it[j] = it[j - 1]; it[j - 1] = tmp; }
    for (int i = 0; i < n; i++) { if (it[i].kind == 0) draw_fighter(&P[it[i].i]); else if (it[i].kind == 1) draw_proj(&projs[it[i].i]); else draw_sup(&sups[it[i].i]); }
    for (int i = 0; i < nfx; i++) draw_fx(&fxs[i]);
    draw_parts();
    for (int i = 0; i < nfx; i++) if (fxs[i].k == FX_FLASH) { rect(0, 0, W, H, 0x99FFFFFF); break; }
}

/* ------------------------------------------------------------------ menus */
enum { SC_TITLE, SC_MENU, SC_CTL, SC_SELECT, SC_FIGHT, SC_RESULT };
static int scene = SC_TITLE, paused, menuSel, pauseSel, resSel, selCur, picks[3], npick, pendingMode, quitReq;
static float sceneT;
static const char *MENU_ITEMS[] = {"VS CPU", "CPU vs CPU (Demo)", "Training", "CPU level", "Controls", "Exit"};
static const char *LEVELS[] = {"Easy", "Normal", "Hard"};
static void dim(float a) { rect(0, 0, W, H, withA(C(0x000000), a)); }
static void button(float x, float y, float w, const char *label, int sel) {
    quad(x + 6, y + 2, x + w + 6, y + 2, x + w + 2, y + 22, x + 2, y + 22, C(0x000000));
    quad(x + 4, y, x + w + 4, y, x + w, y + 20, x, y + 20, sel ? C(0xff6b2c) : C(0xffffff));
    text(0, x + w / 2 + 2, y + 4, label, sel ? C(0xffffff) : C(0x111111), 1, 0);
}
static void logo(float y) {
    mreset(); mtrans(W / 2, y); mrot(-.05f);
    text(2, 3, 3, "ANIME CROSSOVER", C(0xff6b2c), 1, 0); text(2, 0, 0, "ANIME CROSSOVER", C(0xffffff), 1, 2);
    text(2, 3, 41, "ARENA", C(0xff6b2c), 1, 0); text(2, 0, 38, "ARENA", C(0xffffff), 1, 2);
    mreset();
}
static int nav(const Pad *p, int sel, int n) {
    if (p->pressed & BT_UP) { sel = (sel + n - 1) % n; mix_sfx(SFX_UI); }
    if (p->pressed & BT_DOWN) { sel = (sel + 1) % n; mix_sfx(SFX_UI); }
    return sel;
}
static void begin_fight(void) {
    if (npick < 3) { int r[3]; rand_team(r, picks, npick); for (int i = 0; npick < 3; i++) picks[npick++] = r[i]; }
    int cpu[3];
    rand_team(cpu, picks, 3);
    start_match(picks, cpu, pendingMode, 0); scene = SC_FIGHT; paused = 0; finished = 0;
}
#define SEL_COLS 7
static void select_screen(const Pad *p) {
    char buf[96];
    int rows = (NU + SEL_COLS - 1) / SEL_COLS, col = selCur % SEL_COLS, row = selCur / SEL_COLS;
    if (p->pressed & BT_LEFT) { col = (col + SEL_COLS - 1) % SEL_COLS; mix_sfx(SFX_UI); }
    if (p->pressed & BT_RIGHT) { col = (col + 1) % SEL_COLS; mix_sfx(SFX_UI); }
    if (p->pressed & BT_UP) { row = (row + rows - 1) % rows; mix_sfx(SFX_UI); }
    if (p->pressed & BT_DOWN) { row = (row + 1) % rows; mix_sfx(SFX_UI); }
    selCur = row * SEL_COLS + col; if (selCur >= NU) selCur = NU - 1;
    if (p->pressed & (BT_L | BT_R)) { stageIdx ^= 1; mix_sfx(SFX_UI); }
    if (p->pressed & BT_CROSS) {
        int ix = -1; for (int i = 0; i < npick; i++) if (picks[i] == selCur) ix = i;
        if (ix >= 0) { for (int i = ix + 1; i < npick; i++) picks[i - 1] = picks[i]; npick--; }
        else if (npick < 3) picks[npick++] = selCur; else { begin_fight(); return; }
        mix_sfx(SFX_UI);
    }
    if (p->pressed & BT_TRIANGLE) { rand_team(picks, 0, 0); npick = 3; mix_sfx(SFX_UI); }
    if (p->pressed & BT_START) { begin_fight(); return; }
    if (p->pressed & BT_CIRCLE) { if (npick) npick--; else scene = SC_MENU; mix_sfx(SFX_UI); }
    dim(.7f);
    text(1, W / 2, 3, npick == 0 ? "CHOOSE YOUR LEADER" : npick < 3 ? (npick == 1 ? "CHOOSE SUPPORT 1" : "CHOOSE SUPPORT 2") : "TEAM READY - PRESS START", C(0xffffff), 1, 1);
    const float cw = 64, ch = 43, gx = (W - SEL_COLS * (cw + 3)) / 2 + 1.5f, gy = 26;
    for (int i = 0; i < NU; i++) {
        const Unit *u = &UNITS[i]; float cx = gx + (i % SEL_COLS) * (cw + 3), cy = gy + (i / SEL_COLS) * (ch + 3);
        int sel = i == selCur, ix = -1; for (int j = 0; j < npick; j++) if (picks[j] == i) ix = j;
        rect(cx - 1, cy - 1, cw + 2, ch + 2, sel ? C(0xffffff) : ix >= 0 ? C(0xff6b2c) : withA(u->col, .9f));
        vgrad(cx, cy, cw, ch, mixc(u->col, C(0x14161d), .35f), C(0x14161d));
        if (u->portrait >= 0) gfx_img(u->portrait, 0, 0, 64, 64, cx + 1, cy + 1, ch - 12, ch - 12, C(0xffffff));
        else draw_model_screen(i, cx + cw * .5f, cy + ch - 12, 17, -.5f + (sel ? sinf(sceneT * 2) * .5f : 0), sel ? ST_RUN : ST_IDLE, 0, sel ? sceneT : 0);
        rect(cx, cy + ch - 11, cw, 11, 0xCC000000);
        text(0, cx + cw / 2, cy + ch - 12, u->name, sel ? C(0xffd23f) : C(0xffffff), 1, 0);
        if (ix >= 0) { const char *tg = ix == 0 ? "L" : ix == 1 ? "S1" : "S2"; rect(cx + cw - 14, cy + 1, 13, 11, C(0xff6b2c)); text(0, cx + cw - 7.5f, cy, tg, C(0xffffff), 1, 0); }
    }
    const Unit *u = &UNITS[selCur];
    float iy = gy + rows * (ch + 3) + 2;
    snprintf(buf, sizeof buf, "%s  -  %s  -  %s", u->full, u->series, u->style); text(0, W / 2, iy, buf, C(0xffffff), 1, 1);
    snprintf(buf, sizeof buf, "Special: %s   Ultimate: %s", u->sp, u->ult); text(0, W / 2, iy + 13, buf, u->col2, 1, 1);
    snprintf(buf, sizeof buf, "Awakening: %s%s", u->awk, model_is_custom(selCur) ? "   [custom model]" : "   [test model]"); text(0, W / 2, iy + 26, buf, C(0xcccccc), 1, 1);
    snprintf(buf, sizeof buf, "L/R stage: %s    X pick   O back   /\\ random   START fight", STAGES[stageIdx].name); text(0, W / 2, 259, buf, C(0xbbbbbb), 1, 0);
}
static void controls_screen(void) {
    static const char *rows[][2] = {
        {"Move", "Analog stick / D-pad"}, {"Melee combo", "O  (far away = homing lunge)"}, {"Ranged", "[]"},
        {"Charge energy", "Hold /\\"}, {"Special (1 bar)", "/\\ then O"}, {"Ultimate (2 bars)", "/\\ /\\ then O"},
        {"Jump", "X"}, {"Dash", "Tap L"}, {"Guard", "Hold R"}, {"Substitution", "R while being hit (uses 1 of 4)"},
        {"Support 1 / 2", "L + [] / L + /\\"}, {"Awakening", "SELECT under 30% health"}, {"Pause", "START"}};
    dim(.75f);
    text(1, W / 2, 8, "CONTROLS", C(0xffffff), 1, 1);
    for (int i = 0; i < 13; i++) {
        float y = 36 + i * 16;
        text(0, 70, y, rows[i][0], C(0xffcf9e), 0, 0); text(0, 200, y, rows[i][1], C(0xffffff), 0, 0);
        rect(70, y + 14, 340, 1, 0x33FFFFFF);
    }
    text(0, W / 2, 254, "O  back", C(0xbbbbbb), 1, 0);
}

/* ------------------------------------------------------------------ public */
static char base[256];
void game_init(const char *basedir) {
    snprintf(base, sizeof base, "%s", basedir);
    fontTex = gfx_tex_create(font_atlas, FONT_ATLAS_W, FONT_ATLAS_H);
    { /* roster.txt next to EBOOT.PBP overrides the built-in roster */
        char path[320]; snprintf(path, sizeof path, "%.255sroster.txt", base);
        FILE *f = fopen(path, "rb"); char *txt = 0;
        if (f) { fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET); txt = (char *)malloc(n + 1); if (txt && fread(txt, 1, n, f) == (size_t)n) txt[n] = 0; else { free(txt); txt = 0; } fclose(f); }
        if (txt) { parse_roster(txt); free(txt); }
        if (NU < 2) parse_roster(roster_default);
    }
    for (int i = 0; i < NU; i++) {
        Unit *u = &UNITS[i]; char dir[300], path[360];
        snprintf(dir, sizeof dir, "%.255sfighters/%.19s/", base, u->id);
        if (!model_load_files(i, dir)) model_build_default(i, u->col, u->col2, u->weapon);
        snprintf(path, sizeof path, "%.299sportrait.tga", dir);
        int w, h; unsigned *px = tga_load(path, &w, &h);
        if (px) { if (w == 64 && h == 64) u->portrait = gfx_tex_create_rgba(px, w, h); free(px); }
        static const char *vk[7] = {"start", "special", "ultimate", "hit", "win", "awakening", "substitution"};
        for (int k = 0; k < 7; k++) { snprintf(path, sizeof path, "%.299svoice/%s.wav", dir, vk[k]); u->voice[k] = mix_load(path); }
    }
    for (int i = 0; i < JP_LINES; i++) jpTex[i] = gfx_tex_create(jp_lines[i].px, jp_lines[i].w, jp_lines[i].h);
    start_attract();
}
int game_quit_requested(void) { return quitReq; }
void game_set_demo(void) { int a[3], b[3]; rand_team(a, 0, 0); rand_team(b, a, 3); start_match(a, b, MODE_DEMO, 0); scene = SC_FIGHT; finished = 0; }
int game_finished(void) { return scene == SC_RESULT; }

void game_frame(const Pad *p, float dt) {
    gclock += dt; sceneT += dt;
    Pad none; memset(&none, 0, sizeof none);
    int inFight = scene == SC_FIGHT && !paused;
    if (scene == SC_FIGHT && (p->pressed & BT_START) && phase != PH_OVER && phase != PH_KO) { paused = !paused; pauseSel = 0; mix_sfx(SFX_UI); inFight = 0; }
    if (!paused) update(inFight ? p : &none, dt);
    if (attract && finished && scene != SC_FIGHT) { finished = 0; start_attract(); }
    if (scene == SC_FIGHT && finished) { finished = 0; scene = SC_RESULT; resSel = 0; }

    gfx_begin(0xFF000000);
    galpha = 1; mreset();
    render_world();
    mreset();
    if (!attract && scene != SC_TITLE && scene != SC_MENU && scene != SC_CTL && scene != SC_SELECT) {
        if (cut.on) draw_cutin(); else { hud(); draw_big(); }
        draw_sub();
    }
    mreset();
    char buf[64];
    switch (scene) {
    case SC_TITLE:
        dim(.5f); logo(70);
        text(0, W / 2, 168, "Prototype build - 26 fighters - test models - JP voice", C(0xdddddd), 1, 1);
        if (((int)(sceneT * 2)) % 2 == 0) text(1, W / 2, 200, "PRESS START", C(0xffffff), 1, 2);
        text(0, W / 2, 254, "Licensed models go into fighters/<id>/  -  see MODELS.txt", C(0x999999), 1, 0);
        if (p->pressed & (BT_START | BT_CROSS)) { scene = SC_MENU; menuSel = 0; mix_sfx(SFX_UI); }
        break;
    case SC_MENU:
        dim(.55f);
        mreset(); mtrans(W / 2, 40); mrot(-.04f);
        text(1, 2, 2, "ANIME CROSSOVER ARENA", C(0xff6b2c), 1, 0); text(1, 0, 0, "ANIME CROSSOVER ARENA", C(0xffffff), 1, 2);
        mreset();
        text(0, W / 2, 72, "Up/Down select   X confirm   O back   Left/Right CPU level", C(0xbbbbbb), 1, 0);
        menuSel = nav(p, menuSel, 6);
        for (int i = 0; i < 6; i++) {
            if (i == 3) { snprintf(buf, sizeof buf, "CPU level: %s", LEVELS[cpuLevel]); button(W / 2 - 80, 108 + i * 26, 160, buf, i == menuSel); }
            else button(W / 2 - 80, 108 + i * 26, 160, MENU_ITEMS[i], i == menuSel);
        }
        if (menuSel == 3 && (p->pressed & BT_LEFT)) { cpuLevel = (cpuLevel + 2) % 3; mix_sfx(SFX_UI); }
        if (menuSel == 3 && (p->pressed & BT_RIGHT)) { cpuLevel = (cpuLevel + 1) % 3; mix_sfx(SFX_UI); }
        if (p->pressed & BT_CIRCLE) { scene = SC_TITLE; mix_sfx(SFX_UI); }
        if (p->pressed & BT_CROSS) {
            mix_sfx(SFX_UI);
            if (menuSel <= 2) { pendingMode = menuSel == 0 ? MODE_VS : menuSel == 1 ? MODE_DEMO : MODE_TRAIN; npick = 0; selCur = 0; scene = SC_SELECT; }
            else if (menuSel == 3) cpuLevel = (cpuLevel + 1) % 3;
            else if (menuSel == 4) scene = SC_CTL; else quitReq = 1;
        }
        break;
    case SC_CTL:
        controls_screen();
        if (p->pressed & (BT_CIRCLE | BT_CROSS)) { scene = SC_MENU; mix_sfx(SFX_UI); }
        break;
    case SC_SELECT: select_screen(p); break;
    case SC_FIGHT:
        if (paused) {
            static const char *it[] = {"Resume", "Character select", "Quit to title"};
            dim(.55f); text(2, W / 2, 50, "PAUSE", C(0xffffff), 1, 2);
            pauseSel = nav(p, pauseSel, 3);
            for (int i = 0; i < 3; i++) button(W / 2 - 80, 120 + i * 28, 160, it[i], i == pauseSel);
            if (p->pressed & BT_CROSS) {
                mix_sfx(SFX_UI);
                if (pauseSel == 0) paused = 0;
                else { paused = 0; start_attract(); scene = pauseSel == 1 ? SC_SELECT : SC_TITLE; npick = 0; }
            }
        }
        break;
    case SC_RESULT: {
        static const char *it[] = {"Rematch", "Character select", "Title"};
        dim(.55f);
        Fighter *w = &P[winner < 0 ? 0 : winner];
        if (mode == MODE_VS) snprintf(buf, sizeof buf, "%s", winner == 0 ? "YOU WIN" : "YOU LOSE"); else snprintf(buf, sizeof buf, "%s WINS", w->u->name);
        mreset(); mtrans(W / 2, 40); mrot(-.05f); text(2, 3, 3, buf, C(0xff6b2c), 1, 0); text(2, 0, 0, buf, C(0xffffff), 1, 2); mreset();
        snprintf(buf, sizeof buf, "%s  -  %s  -  %d HP left", w->u->name, w->u->res, (int)w->hp); text(0, W / 2, 98, buf, C(0xdddddd), 1, 1);
        resSel = nav(p, resSel, 3);
        for (int i = 0; i < 3; i++) button(W / 2 - 80, 130 + i * 28, 160, it[i], i == resSel);
        if (p->pressed & BT_CROSS) {
            mix_sfx(SFX_UI);
            if (resSel == 0) { start_match(lastTeams[0], lastTeams[1], mode, 0); scene = SC_FIGHT; finished = 0; }
            else { start_attract(); scene = resSel == 1 ? SC_SELECT : SC_TITLE; npick = 0; }
        }
    } break;
    }
    gfx_end();
}
int game_winner(void) { return winner; }
