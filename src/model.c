/* 3D fighter models: procedural test mannequin, OBJ/TGA loading, posing and shaded rendering.
   Rendering is done on the CPU (transform, light, back-face cull, depth sort) and handed to
   the 2D triangle API, so it runs the same on the PSP and in the desktop test harness. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "plat.h"
#include "model.h"

#define MAXSLOT 32
#define MAXTRI 3000
#define PI 3.14159265f

typedef struct { float p[3][3]; float uv[3][2]; unsigned col[3]; unsigned char part; } MTri;
typedef struct { MTri *tri; int n, cap; int tex, tw, th, custom; } Mesh;
static Mesh mesh[MAXSLOT];

#define RGB(x) (0xFF000000u | (((x) & 0xFFu) << 16) | ((x) & 0xFF00u) | (((x) >> 16) & 0xFFu))

/* ------------------------------------------------------------------ mesh building */
static int curPart; static Mesh *cm;
static void addtri(const float *a, const float *b, const float *c, unsigned col) {
    if (cm->n >= cm->cap) {
        int nc = cm->cap ? cm->cap * 2 : 256; if (nc > MAXTRI) nc = MAXTRI;
        if (cm->n >= nc) return;
        MTri *t = (MTri *)realloc(cm->tri, nc * sizeof(MTri)); if (!t) return; cm->tri = t; cm->cap = nc;
    }
    MTri *t = &cm->tri[cm->n++];
    memcpy(t->p[0], a, 12); memcpy(t->p[1], b, 12); memcpy(t->p[2], c, 12);
    memset(t->uv, 0, sizeof t->uv); t->col[0] = t->col[1] = t->col[2] = col; t->part = (unsigned char)curPart;
}
static void quadv(const float *a, const float *b, const float *c, const float *d, unsigned col) { addtri(a, b, c, col); addtri(a, c, d, col); }
static void cyl(float y0, float y1, float rx0, float rz0, float rx1, float rz1, int segs, unsigned col, int caps) {
    for (int i = 0; i < segs; i++) {
        float a0 = i * 2 * PI / segs, a1 = (i + 1) * 2 * PI / segs;
        float p0[3] = {cosf(a0) * rx0, y0, sinf(a0) * rz0}, p1[3] = {cosf(a1) * rx0, y0, sinf(a1) * rz0};
        float q0[3] = {cosf(a0) * rx1, y1, sinf(a0) * rz1}, q1[3] = {cosf(a1) * rx1, y1, sinf(a1) * rz1};
        quadv(p0, p1, q1, q0, col);
        if (caps) { float c0[3] = {0, y0, 0}, c1[3] = {0, y1, 0}; addtri(c0, p1, p0, col); if (rx1 > 0) addtri(c1, q0, q1, col); }
    }
}
static void ellip(float cx, float cy, float cz, float rx, float ry, float rz, int segs, int rings, float lat0, float lat1, unsigned col) {
    for (int r = 0; r < rings; r++) {
        float b0 = lat0 + (lat1 - lat0) * r / rings, b1 = lat0 + (lat1 - lat0) * (r + 1) / rings;
        for (int i = 0; i < segs; i++) {
            float a0 = i * 2 * PI / segs, a1 = (i + 1) * 2 * PI / segs;
            float p00[3] = {cx + cosf(a0) * cosf(b0) * rx, cy + sinf(b0) * ry, cz + sinf(a0) * cosf(b0) * rz};
            float p10[3] = {cx + cosf(a1) * cosf(b0) * rx, cy + sinf(b0) * ry, cz + sinf(a1) * cosf(b0) * rz};
            float p01[3] = {cx + cosf(a0) * cosf(b1) * rx, cy + sinf(b1) * ry, cz + sinf(a0) * cosf(b1) * rz};
            float p11[3] = {cx + cosf(a1) * cosf(b1) * rx, cy + sinf(b1) * ry, cz + sinf(a1) * cosf(b1) * rz};
            quadv(p00, p10, p11, p01, col);
        }
    }
}
static void box(float x0, float x1, float y0, float y1, float z0, float z1, unsigned col) {
    float v[8][3] = {{x0, y0, z0}, {x1, y0, z0}, {x1, y1, z0}, {x0, y1, z0}, {x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}};
    static const int f[6][4] = {{0, 1, 2, 3}, {5, 4, 7, 6}, {4, 0, 3, 7}, {1, 5, 6, 2}, {3, 2, 6, 7}, {4, 5, 1, 0}};
    for (int i = 0; i < 6; i++) quadv(v[f[i][0]], v[f[i][1]], v[f[i][2]], v[f[i][3]], col);
}
/* orient every triangle of the given range so that its normal points away from the centre of its own sub-shape */
static void orient(int from, const float *centre) {
    for (int i = from; i < cm->n; i++) {
        MTri *t = &cm->tri[i];
        float e1[3], e2[3], n[3], c[3];
        for (int k = 0; k < 3; k++) { e1[k] = t->p[1][k] - t->p[0][k]; e2[k] = t->p[2][k] - t->p[0][k]; c[k] = (t->p[0][k] + t->p[1][k] + t->p[2][k]) / 3 - centre[k]; }
        n[0] = e1[1] * e2[2] - e1[2] * e2[1]; n[1] = e1[2] * e2[0] - e1[0] * e2[2]; n[2] = e1[0] * e2[1] - e1[1] * e2[0];
        if (n[0] * c[0] + n[1] * c[1] + n[2] * c[2] < 0) {
            float tmp[3]; memcpy(tmp, t->p[1], 12); memcpy(t->p[1], t->p[2], 12); memcpy(t->p[2], tmp, 12);
            float tu[2]; memcpy(tu, t->uv[1], 8); memcpy(t->uv[1], t->uv[2], 8); memcpy(t->uv[2], tu, 8);
        }
    }
}
#define SHAPE(cx, cy, cz, call) do { int s_ = cm->n; call; float c_[3] = {cx, cy, cz}; orient(s_, c_); } while (0)

void model_build_default(int slot, unsigned col, unsigned col2, int weapon) {
    if (slot < 0 || slot >= MAXSLOT) return;
    cm = &mesh[slot]; cm->n = 0; cm->tex = -1; cm->custom = 0;
    const unsigned suit = RGB(0x3d4352), pants = RGB(0x2d313c), skin = RGB(0xdcc0a2), shoe = RGB(0x1b1c22), metal = RGB(0xd5dbe4), dark = RGB(0x24262c);
    curPart = PART_TORSO;
    SHAPE(0, -.25f, 0, cyl(0, -.5f, .12f, .21f, .11f, .165f, 10, suit, 1));
    SHAPE(0, -.465f, 0, cyl(-.43f, -.5f, .122f, .172f, .116f, .17f, 10, col, 0));
    SHAPE(0, -.02f, 0, cyl(.02f, -.07f, .1f, .13f, .115f, .17f, 10, col, 0));
    SHAPE(0, -.1f, .21f, ellip(0, -.06f, .21f, .07f, .06f, .07f, 6, 3, -PI / 2, PI / 2, suit));
    SHAPE(0, -.1f, -.21f, ellip(0, -.06f, -.21f, .07f, .06f, .07f, 6, 3, -PI / 2, PI / 2, suit));
    curPart = PART_HEAD;
    SHAPE(0, .04f, 0, cyl(0, .09f, .05f, .05f, .048f, .048f, 8, skin, 0));
    SHAPE(0, .2f, 0, ellip(0, .2f, 0, .112f, .135f, .112f, 10, 6, -PI / 2, PI / 2, skin));
    SHAPE(.015f, .2f, 0, ellip(.015f, .205f, 0, .123f, .145f, .123f, 10, 3, .05f, PI / 2, RGB(0x34363e)));
    SHAPE(0, .215f, 0, cyl(.2f, .235f, .121f, .121f, .121f, .121f, 10, col, 0));
    SHAPE(-.1f, .2f, .04f, box(-.118f, -.108f, .195f, .215f, .03f, .055f, dark));
    SHAPE(-.1f, .2f, -.04f, box(-.118f, -.108f, .195f, .215f, -.055f, -.03f, dark));
    for (int s = 0; s < 2; s++) {
        curPart = s ? PART_ARM_L_UP : PART_ARM_R_UP;
        SHAPE(0, -.15f, 0, cyl(0, -.31f, .055f, .055f, .047f, .047f, 8, suit, 1));
        curPart = s ? PART_ARM_L_LOW : PART_ARM_R_LOW;
        SHAPE(0, -.14f, 0, cyl(0, -.29f, .046f, .046f, .04f, .04f, 8, suit, 1));
        SHAPE(0, -.31f, 0, ellip(0, -.31f, 0, .052f, .055f, .052f, 8, 4, -PI / 2, PI / 2, col));
        curPart = s ? PART_LEG_L_UP : PART_LEG_R_UP;
        SHAPE(0, -.24f, 0, cyl(0, -.475f, .082f, .082f, .066f, .066f, 8, pants, 1));
        curPart = s ? PART_LEG_L_LOW : PART_LEG_R_LOW;
        SHAPE(0, -.22f, 0, cyl(0, -.44f, .064f, .064f, .05f, .05f, 8, pants, 1));
        SHAPE(-.05f, -.45f, 0, box(-.15f, .05f, -.475f, -.42f, -.055f, .055f, shoe));
    }
    curPart = PART_WEAPON;
    if (weapon == WP_SWORD || weapon == WP_DAGGER) {
        float len = weapon == WP_SWORD ? .95f : .5f;
        SHAPE(0, .02f, 0, cyl(.1f, -.06f, .018f, .018f, .018f, .018f, 6, dark, 1));
        SHAPE(0, -.07f, 0, box(-.025f, .025f, -.08f, -.06f, -.07f, .07f, col2));
        SHAPE(0, -len / 2, 0, box(-.009f, .009f, -.08f, -len, -.03f, .03f, metal));
    } else if (weapon == WP_SPEAR) {
        SHAPE(0, -.3f, 0, cyl(.55f, -1.15f, .02f, .02f, .02f, .02f, 6, RGB(0x6b4b2a), 1));
        SHAPE(0, -1.25f, 0, cyl(-1.15f, -1.38f, .045f, .045f, 0, 0, 6, metal, 1));
        SHAPE(0, -1.15f, 0, cyl(-1.13f, -1.17f, .05f, .05f, .05f, .05f, 6, col2, 0));
    } else if (weapon == WP_GUN) {
        SHAPE(0, -.11f, 0, box(-.028f, .028f, .02f, -.24f, -.02f, .02f, dark));
        SHAPE(.05f, .0f, 0, box(.02f, .08f, .0f, -.06f, -.018f, .018f, dark));
    }
}

/* ------------------------------------------------------------------ files: OBJ + TGA */
static unsigned char *read_file(const char *path, long *len) {
    FILE *f = fopen(path, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    unsigned char *b = (unsigned char *)malloc(n + 1);
    if (!b || fread(b, 1, n, f) != (size_t)n) { fclose(f); free(b); return 0; }
    fclose(f); b[n] = 0; *len = n; return b;
}
/* TGA (types 2 and 10, 24/32 bit) -> PSP colour order (0xAABBGGRR) */
unsigned *tga_load(const char *path, int *w, int *h) {
    long n; unsigned char *b = read_file(path, &n); if (!b || n < 18) { free(b); return 0; }
    int type = b[2], bpp = b[16], top = (b[17] & 0x20) != 0; *w = b[12] | (b[13] << 8); *h = b[14] | (b[15] << 8);
    if ((type != 2 && type != 10) || (bpp != 24 && bpp != 32) || *w <= 0 || *h <= 0 || *w > 512 || *h > 512) { free(b); return 0; }
    int bp = bpp / 8, total = *w * *h; unsigned *px = (unsigned *)malloc(total * 4);
    if (!px) { free(b); return 0; }
    long p = 18 + b[0]; int i = 0;
    while (i < total && p < n) {
        int count = 1, raw = 1;
        if (type == 10) { int hd = b[p++]; count = (hd & 0x7F) + 1; raw = !(hd & 0x80); }
        for (int k = 0; k < count && i < total; k++) {
            if (p + bp > n) break;
            unsigned B = b[p], G = b[p + 1], Rr = b[p + 2], A = bp == 4 ? b[p + 3] : 255;
            int y = i / *w, x = i % *w, row = top ? y : (*h - 1 - y);
            px[row * *w + x] = (A << 24) | (B << 16) | (G << 8) | Rr;
            i++; if (raw || type == 2) p += bp;
        }
        if (type == 10 && !raw) p += bp;
    }
    free(b); return px;
}
static int part_by_name(const char *s) {
    static const char *names[NPARTS] = {"torso", "head", "arm_r_up", "arm_r_low", "arm_l_up", "arm_l_low", "leg_r_up", "leg_r_low", "leg_l_up", "leg_l_low", "weapon"};
    for (int i = 0; i < NPARTS; i++) if (!strncmp(s, names[i], strlen(names[i]))) return i;
    return PART_TORSO;
}
int model_load_files(int slot, const char *dir) {
    char path[512]; long n;
    snprintf(path, sizeof path, "%smodel.obj", dir);
    unsigned char *src = read_file(path, &n); if (!src) return 0;
    int nv = 0, nt = 0;
    for (long i = 0; i < n; i++) if (i == 0 || src[i - 1] == '\n') { if (src[i] == 'v' && src[i + 1] == ' ') nv++; if (src[i] == 'v' && src[i + 1] == 't') nt++; }
    float *V = (float *)malloc((nv + 1) * 12), *T = (float *)malloc((nt + 1) * 8);
    if (!V || !T) { free(V); free(T); free(src); return 0; }
    cm = &mesh[slot]; cm->n = 0; cm->custom = 1; cm->tex = -1; curPart = PART_TORSO;
    int iv = 0, it = 0; char *line = (char *)src;
    while (line && *line) {
        char *next = strchr(line, '\n'); if (next) *next++ = 0;
        if (line[0] == 'v' && line[1] == ' ' && iv < nv) { sscanf(line + 2, "%f %f %f", &V[iv * 3], &V[iv * 3 + 1], &V[iv * 3 + 2]); V[iv * 3] = -V[iv * 3]; iv++; }
        else if (line[0] == 'v' && line[1] == 't' && it < nt) { sscanf(line + 3, "%f %f", &T[it * 2], &T[it * 2 + 1]); it++; }
        else if ((line[0] == 'g' || line[0] == 'o') && line[1] == ' ') curPart = part_by_name(line + 2);
        else if (line[0] == 'f' && line[1] == ' ') {
            int vi[16], ti[16], k = 0; char *s = line + 2;
            while (*s && k < 16) {
                while (*s == ' ' || *s == '\t' || *s == '\r') s++;
                if (!*s) break;
                int a = atoi(s), b = 0; char *sl = s; while (*sl && *sl != ' ' && *sl != '/') sl++;
                if (*sl == '/' && sl[1] != '/') b = atoi(sl + 1);
                vi[k] = a < 0 ? iv + a : a - 1; ti[k] = b < 0 ? it + b : b - 1; k++;
                while (*s && *s != ' ' && *s != '\t') s++;
            }
            for (int j = 1; j + 1 < k; j++) {
                int idx[3] = {vi[0], vi[j + 1], vi[j]}, tdx[3] = {ti[0], ti[j + 1], ti[j]}; /* reversed: x was mirrored */
                if (idx[0] < 0 || idx[1] < 0 || idx[2] < 0 || idx[0] >= iv || idx[1] >= iv || idx[2] >= iv) continue;
                addtri(&V[idx[0] * 3], &V[idx[1] * 3], &V[idx[2] * 3], 0xFFFFFFFFu);
                MTri *t = &cm->tri[cm->n - 1];
                for (int q = 0; q < 3; q++) if (tdx[q] >= 0 && tdx[q] < it) { t->uv[q][0] = T[tdx[q] * 2]; t->uv[q][1] = 1 - T[tdx[q] * 2 + 1]; }
            }
        }
        line = next;
    }
    free(V); free(T); free(src);
    snprintf(path, sizeof path, "%stexture.tga", dir);
    int w, h; unsigned *px = tga_load(path, &w, &h);
    if (px) { cm->tex = gfx_tex_create_rgba(px, w, h); cm->tw = w; cm->th = h; free(px); }
    return cm->n > 0;
}
int model_is_custom(int slot) { return mesh[slot].custom; }

/* ------------------------------------------------------------------ posing + drawing */
typedef struct { float a, b, c, d, e, f; } A2;
static void a_rot(A2 *m, float r) { float cs = cosf(r), sn = sinf(r); A2 n = *m; n.a = m->a * cs + m->c * sn; n.b = m->b * cs + m->d * sn; n.c = -m->a * sn + m->c * cs; n.d = -m->b * sn + m->d * cs; *m = n; }
static void a_trans(A2 *m, float x, float y) { m->e += m->a * x + m->c * y; m->f += m->b * x + m->d * y; }
typedef struct { float o[2], d[2], lat; } Bone;

static void pose_bones(PoseIn ps, Bone *bn) {
    int st = ps.st, run = st == PS_RUN; float anim = ps.anim, t = ps.t;
    float bob = sinf(anim * (run ? 14 : 3)) * .03f, lean = 0, armA = 0, armB = 0, legA = 0, legB = 0, crouch = 0; int lie = 0;
    if (run) { legA = sinf(anim * 14) * .6f; legB = -legA; armA = -legA * .8f; armB = legA * .8f; lean = .15f; }
    if (st == PS_ATK || st == PS_RUSH || st == PS_ULTDASH || st == PS_LUNGE) { float p = fminf(1, t / .12f); armA = -1.6f * p + .3f; armB = .6f; lean = .25f; legA = .5f; legB = -.4f; }
    if (st == PS_CAST) { armA = -1.5f; armB = -1.3f; lean = .1f; }
    if (st == PS_HIT) { lean = -.35f; armA = .8f; armB = 1; }
    if (st == PS_BLOCK) { armA = -2.3f; armB = -2.1f; crouch = .08f; }
    if (st == PS_CHARGE) { crouch = .22f; armA = .5f; armB = .5f; legA = .35f; legB = -.35f; }
    if (st == PS_COUNTER) { armA = -2.6f; armB = .4f; legA = .4f; legB = -.3f; }
    if (st == PS_DOWN || st == PS_KO) lie = 1;
    if (st == PS_IDLE) { armA = .25f + sinf(anim * 3) * .04f; armB = .15f; }
    A2 G = {1, 0, 0, 1, 0, 0};
    if (lie) { a_rot(&G, -PI / 2 * .95f); a_trans(&G, -.25f, -.1f); }
    a_rot(&G, lean);
    float hipY = -.95f + crouch - bob, shY = -1.45f + crouch - bob;
    Bone raw[NPARTS]; memset(raw, 0, sizeof raw);
#define SETB(i, ox, oy, ang, la) do { raw[i].o[0] = ox; raw[i].o[1] = oy; raw[i].d[0] = sinf(ang); raw[i].d[1] = cosf(ang); raw[i].lat = la; } while (0)
    SETB(PART_TORSO, 0, shY, 0, 0);
    SETB(PART_HEAD, .02f, shY - .02f, 0, 0);
    float kA = armA < -1 ? .2f : -.6f, kB = -.5f, aB = armB + .2f;
    SETB(PART_ARM_L_UP, 0, shY + .05f, aB, -.21f);
    SETB(PART_ARM_L_LOW, sinf(aB) * .31f, shY + .05f + cosf(aB) * .31f, aB + kB, -.21f);
    SETB(PART_ARM_R_UP, 0, shY + .05f, armA, .21f);
    float hx = sinf(armA) * .31f, hy = shY + .05f + cosf(armA) * .31f;
    SETB(PART_ARM_R_LOW, hx, hy, armA + kA, .21f);
    float handx = hx + sinf(armA + kA) * .31f, handy = hy + cosf(armA + kA) * .31f;
    float kLA = legA < 0 ? .4f : 0, kLB = legB < 0 ? .4f : 0;
    SETB(PART_LEG_L_UP, 0, hipY, legB, -.1f);
    SETB(PART_LEG_L_LOW, sinf(legB) * .475f, hipY + cosf(legB) * .475f, legB + kLB, -.1f);
    SETB(PART_LEG_R_UP, 0, hipY, legA, .1f);
    SETB(PART_LEG_R_LOW, sinf(legA) * .475f, hipY + cosf(legA) * .475f, legA + kLA, .1f);
    float wa = armA + .3f - (st == PS_ATK ? 1.2f : 0);
    raw[PART_WEAPON].o[0] = handx; raw[PART_WEAPON].o[1] = handy; raw[PART_WEAPON].d[0] = sinf(wa + PI * .5f); raw[PART_WEAPON].d[1] = -cosf(wa + PI * .5f); raw[PART_WEAPON].lat = .21f;
    for (int i = 0; i < NPARTS; i++) {
        float x = raw[i].o[0], y = raw[i].o[1];
        bn[i].o[0] = G.a * x + G.c * y + G.e; bn[i].o[1] = G.b * x + G.d * y + G.f;
        float dx = raw[i].d[0], dy = raw[i].d[1];
        bn[i].d[0] = G.a * dx + G.c * dy; bn[i].d[1] = G.b * dx + G.d * dy; bn[i].lat = raw[i].lat;
    }
}

typedef struct { float x[3], y[3], u[3], v[3]; unsigned c[3]; float depth; } STri;
static STri stri[MAXTRI];
static int cmp_depth(const void *a, const void *b) { float da = ((const STri *)a)->depth, db = ((const STri *)b)->depth; return da < db ? 1 : da > db ? -1 : 0; }
static unsigned shade(unsigned c, float k, float alpha, float flash) {
    float r = (c & 0xFF) * k, g = ((c >> 8) & 0xFF) * k, b = ((c >> 16) & 0xFF) * k;
    if (flash > 0) { r += (255 - r) * flash; g += (255 - g) * flash; b += (255 - b) * flash; }
    if (r > 255) r = 255; if (g > 255) g = 255; if (b > 255) b = 255;
    unsigned a = (unsigned)(((c >> 24) & 0xFF) * alpha);
    return (a << 24) | ((unsigned)b << 16) | ((unsigned)g << 8) | (unsigned)r;
}

void model_draw(int slot, const float *base, float face, PoseIn ps, const View *v, float alpha, float flash) {
    Mesh *m = &mesh[slot]; if (!m->n) return;
    Bone bn[NPARTS]; pose_bones(ps, bn);
    float fwd[3] = {cosf(face), 0, sinf(face)}, side[3] = {sinf(face), 0, -cosf(face)};
    float X[NPARTS][3], Y[NPARTS][3], Z[NPARTS][3], O[NPARTS][3];
    for (int i = 0; i < NPARTS; i++) {
        float dx = bn[i].d[0], dy = bn[i].d[1], l = sqrtf(dx * dx + dy * dy); if (l < 1e-6f) l = 1;
        float D[3] = {fwd[0] * dx / l, -dy / l, fwd[2] * dx / l};
        for (int k = 0; k < 3; k++) { Y[i][k] = -D[k]; Z[i][k] = side[k]; O[i][k] = base[k] + fwd[k] * bn[i].o[0] + side[k] * bn[i].lat; }
        O[i][1] = base[1] - bn[i].o[1];
        X[i][0] = Y[i][1] * Z[i][2] - Y[i][2] * Z[i][1]; X[i][1] = Y[i][2] * Z[i][0] - Y[i][0] * Z[i][2]; X[i][2] = Y[i][0] * Z[i][1] - Y[i][1] * Z[i][0];
    }
    const float L[3] = {-.38f, .82f, -.43f};
    int ns = 0;
    for (int i = 0; i < m->n && ns < MAXTRI; i++) {
        MTri *t = &m->tri[i]; int p = t->part;
        float w[3][3];
        for (int q = 0; q < 3; q++) for (int k = 0; k < 3; k++) w[q][k] = O[p][k] + X[p][k] * t->p[q][0] + Y[p][k] * t->p[q][1] + Z[p][k] * t->p[q][2];
        float e1[3], e2[3], n[3];
        for (int k = 0; k < 3; k++) { e1[k] = w[1][k] - w[0][k]; e2[k] = w[2][k] - w[0][k]; }
        n[0] = e1[1] * e2[2] - e1[2] * e2[1]; n[1] = e1[2] * e2[0] - e1[0] * e2[2]; n[2] = e1[0] * e2[1] - e1[1] * e2[0];
        float vd = v->persp ? n[0] * (w[0][0] - v->cam[0]) + n[1] * (w[0][1] - v->cam[1]) + n[2] * (w[0][2] - v->cam[2])
                            : n[0] * v->dir[0] + n[1] * v->dir[1] + n[2] * v->dir[2];
        if (vd >= 0) continue;
        float nl = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]); if (nl < 1e-9f) continue;
        float lit = (n[0] * L[0] + n[1] * L[1] + n[2] * L[2]) / nl / 1.0f;
        float k = .34f + .7f * (lit > 0 ? lit : 0) + .12f * (1 - fabsf(lit));
        STri *s = &stri[ns]; int ok = 1; float dsum = 0;
        for (int q = 0; q < 3 && ok; q++) {
            float d; ok = v->pf(w[q], &s->x[q], &s->y[q], &d, v->ctx); dsum += d;
            s->c[q] = shade(t->col[q], k, alpha, flash); s->u[q] = t->uv[q][0] * m->tw; s->v[q] = t->uv[q][1] * m->th;
        }
        if (!ok) continue;
        s->depth = dsum; ns++;
    }
    qsort(stri, ns, sizeof(STri), cmp_depth);
    for (int i = 0; i < ns; i++) {
        STri *s = &stri[i];
        if (m->tex >= 0) gfx_tri_tex(m->tex, s->x[0], s->y[0], s->u[0], s->v[0], s->c[0], s->x[1], s->y[1], s->u[1], s->v[1], s->c[1], s->x[2], s->y[2], s->u[2], s->v[2], s->c[2]);
        else gfx_tri(s->x[0], s->y[0], s->c[0], s->x[1], s->y[1], s->c[1], s->x[2], s->y[2], s->c[2]);
    }
}
