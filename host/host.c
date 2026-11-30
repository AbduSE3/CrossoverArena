/* Desktop test harness: runs the exact PSP game code with a software rasterizer.
   Usage: host video <frames.rgb> <audio.raw> <maxframes>   (scripted play-through)
          host stress <matches>                              (no rendering, many CPU matches) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "plat.h"

#define SW 480
#define SH 272
static float fb[SH][SW][3];
static int norender;

typedef struct { int w, h; const unsigned char *a8; unsigned *rgba; } HTex;
static HTex tex[128]; static int ntex;
int gfx_tex_create(const unsigned char *a8, int w, int h) { tex[ntex].w = w; tex[ntex].h = h; tex[ntex].a8 = a8; tex[ntex].rgba = 0; return ntex++; }
int gfx_tex_create_rgba(const unsigned *px, int w, int h) { tex[ntex].w = w; tex[ntex].h = h; tex[ntex].a8 = 0; tex[ntex].rgba = malloc(w * h * 4); memcpy(tex[ntex].rgba, px, w * h * 4); return ntex++; }
void gfx_init(void) {}
void gfx_begin(unsigned clear) {
    if (norender) return;
    float r = (clear & 0xFF) / 255.f, g = ((clear >> 8) & 0xFF) / 255.f, b = ((clear >> 16) & 0xFF) / 255.f;
    for (int y = 0; y < SH; y++) for (int x = 0; x < SW; x++) { fb[y][x][0] = r; fb[y][x][1] = g; fb[y][x][2] = b; }
}
static void unpack(unsigned c, float *o) { o[0] = (c & 0xFF) / 255.f; o[1] = ((c >> 8) & 0xFF) / 255.f; o[2] = ((c >> 16) & 0xFF) / 255.f; o[3] = ((c >> 24) & 0xFF) / 255.f; }
static inline void blend(int x, int y, const float *c) {
    float a = c[3]; float *p = fb[y][x];
    p[0] = p[0] * (1 - a) + c[0] * a; p[1] = p[1] * (1 - a) + c[1] * a; p[2] = p[2] * (1 - a) + c[2] * a;
}
void gfx_tri(float x1, float y1, unsigned c1, float x2, float y2, unsigned c2, float x3, float y3, unsigned c3) {
    if (norender) return;
    float area = (x2 - x1) * (y3 - y1) - (x3 - x1) * (y2 - y1);
    if (fabsf(area) < 1e-6f) return;
    int minx = (int)floorf(fminf(x1, fminf(x2, x3))), maxx = (int)ceilf(fmaxf(x1, fmaxf(x2, x3)));
    int miny = (int)floorf(fminf(y1, fminf(y2, y3))), maxy = (int)ceilf(fmaxf(y1, fmaxf(y2, y3)));
    if (minx < 0) minx = 0; if (miny < 0) miny = 0; if (maxx > SW - 1) maxx = SW - 1; if (maxy > SH - 1) maxy = SH - 1;
    float A[4], B[4], Cc[4]; unpack(c1, A); unpack(c2, B); unpack(c3, Cc);
    int same = c1 == c2 && c2 == c3;
    for (int y = miny; y <= maxy; y++) for (int x = minx; x <= maxx; x++) {
        float px = x + .5f, py = y + .5f;
        float w0 = ((x2 - px) * (y3 - py) - (x3 - px) * (y2 - py)) / area;
        float w1 = ((x3 - px) * (y1 - py) - (x1 - px) * (y3 - py)) / area;
        float w2 = 1 - w0 - w1;
        if (w0 < 0 || w1 < 0 || w2 < 0) continue;
        if (same) blend(x, y, A);
        else { float c[4]; for (int k = 0; k < 4; k++) c[k] = A[k] * w0 + B[k] * w1 + Cc[k] * w2; blend(x, y, c); }
    }
}
void gfx_img(int t, float sx, float sy, float sw, float sh, float dx, float dy, float dw, float dh, unsigned col) {
    if (norender || t < 0 || t >= ntex) return;
    float C4[4]; unpack(col, C4); HTex *T = &tex[t];
    int x0 = (int)floorf(dx), x1 = (int)ceilf(dx + dw), y0 = (int)floorf(dy), y1 = (int)ceilf(dy + dh);
    for (int y = y0; y < y1; y++) {
        if (y < 0 || y >= SH) continue;
        for (int x = x0; x < x1; x++) {
            if (x < 0 || x >= SW) continue;
            int u = (int)(sx + (x + .5f - dx) / dw * sw), v = (int)(sy + (y + .5f - dy) / dh * sh);
            if (u < 0 || v < 0 || u >= T->w || v >= T->h) continue;
            if (T->rgba) { float tc[4]; unpack(T->rgba[v * T->w + u], tc); float c[4] = {C4[0] * tc[0], C4[1] * tc[1], C4[2] * tc[2], C4[3] * tc[3]}; if (c[3] > 0) blend(x, y, c); continue; }
            float a = T->a8[v * T->w + u] / 255.f * C4[3];
            if (a <= 0) continue;
            float c[4] = {C4[0], C4[1], C4[2], a}; blend(x, y, c);
        }
    }
}
void gfx_tri_tex(int t, float x1, float y1, float u1, float v1, unsigned c1, float x2, float y2, float u2, float v2, unsigned c2, float x3, float y3, float u3, float v3, unsigned c3) {
    if (norender || t < 0 || t >= ntex) return;
    HTex *T = &tex[t];
    float area = (x2 - x1) * (y3 - y1) - (x3 - x1) * (y2 - y1);
    if (fabsf(area) < 1e-6f) return;
    int minx = (int)floorf(fminf(x1, fminf(x2, x3))), maxx = (int)ceilf(fmaxf(x1, fmaxf(x2, x3)));
    int miny = (int)floorf(fminf(y1, fminf(y2, y3))), maxy = (int)ceilf(fmaxf(y1, fmaxf(y2, y3)));
    if (minx < 0) minx = 0; if (miny < 0) miny = 0; if (maxx > SW - 1) maxx = SW - 1; if (maxy > SH - 1) maxy = SH - 1;
    float A[4], B[4], Cc[4]; unpack(c1, A); unpack(c2, B); unpack(c3, Cc);
    for (int y = miny; y <= maxy; y++) for (int x = minx; x <= maxx; x++) {
        float px = x + .5f, py = y + .5f;
        float w0 = ((x2 - px) * (y3 - py) - (x3 - px) * (y2 - py)) / area;
        float w1 = ((x3 - px) * (y1 - py) - (x1 - px) * (y3 - py)) / area;
        float w2 = 1 - w0 - w1;
        if (w0 < 0 || w1 < 0 || w2 < 0) continue;
        int u = (int)(u1 * w0 + u2 * w1 + u3 * w2), v = (int)(v1 * w0 + v2 * w1 + v3 * w2);
        if (u < 0) u = 0; if (v < 0) v = 0; if (u >= T->w) u = T->w - 1; if (v >= T->h) v = T->h - 1;
        float tc[4] = {1, 1, 1, 1};
        if (T->rgba) unpack(T->rgba[v * T->w + u], tc); else tc[3] = T->a8[v * T->w + u] / 255.f;
        float c[4]; for (int k = 0; k < 4; k++) c[k] = (A[k] * w0 + B[k] * w1 + Cc[k] * w2) * tc[k];
        if (c[3] > 0) blend(x, y, c);
    }
}
static FILE *vout;
void gfx_end(void) {
    if (norender || !vout) return;
    static unsigned char row[SW * 3];
    for (int y = 0; y < SH; y++) {
        for (int x = 0; x < SW; x++) for (int k = 0; k < 3; k++) { float v = fb[y][x][k]; row[x * 3 + k] = (unsigned char)(v < 0 ? 0 : v > 1 ? 255 : v * 255); }
        fwrite(row, 1, sizeof row, vout);
    }
}

void game_set_demo(void);
int game_finished(void);
int game_winner(void);

/* scripted pad for the video: menu navigation then an aggressive human player */
typedef struct { int f; unsigned b; int hold; } Ev;
static const Ev menu_script[] = {
    {80, BT_START, 2}, {110, BT_DOWN, 2}, {122, BT_DOWN, 2}, {134, BT_DOWN, 2}, {150, BT_LEFT, 2}, /* CPU level: Easy */
    {170, BT_UP, 2}, {182, BT_UP, 2}, {194, BT_UP, 2}, {210, BT_CROSS, 2},                     /* VS CPU */
    {240, BT_RIGHT, 2}, {255, BT_RIGHT, 2}, {270, BT_CROSS, 2},  /* leader: FROST */
    {290, BT_RIGHT, 2}, {305, BT_CROSS, 2},                      /* support: AZURE */
    {325, BT_LEFT, 2}, {340, BT_LEFT, 2}, {355, BT_LEFT, 2}, {370, BT_CROSS, 2}, /* support: FLAME */
    {390, BT_R, 2}, {420, BT_START, 2}, {0, 0, 0}};
static unsigned script_buttons(int f, int fightStart) {
    unsigned b = 0;
    for (const Ev *e = menu_script; e->f; e++) if (f >= e->f && f < e->f + e->hold) b |= e->b;
    if (fightStart && f > fightStart) {
        int t = (f - fightStart) % 240;
        static const struct { int a, b; unsigned m; } pat[] = {
            {0, 40, BT_RIGHT}, {4, 6, BT_CIRCLE}, {12, 14, BT_CIRCLE}, {20, 22, BT_CIRCLE}, {28, 30, BT_CIRCLE}, {36, 38, BT_CIRCLE},
            {44, 70, BT_R}, {72, 74, BT_TRIANGLE}, {78, 80, BT_CIRCLE},
            {90, 92, BT_CIRCLE}, {98, 100, BT_CIRCLE}, {106, 108, BT_CIRCLE}, {114, 116, BT_CIRCLE}, {122, 124, BT_CIRCLE},
            {130, 132, BT_TRIANGLE}, {136, 138, BT_TRIANGLE}, {142, 144, BT_CIRCLE},
            {150, 175, BT_TRIANGLE}, {178, 180, BT_L | BT_SQUARE}, {184, 186, BT_CIRCLE}, {192, 194, BT_CIRCLE}, {200, 202, BT_CIRCLE},
            {206, 208, BT_L | BT_TRIANGLE}, {212, 214, BT_SELECT}, {218, 220, BT_SQUARE}, {226, 238, BT_R}};
        for (unsigned i = 0; i < sizeof pat / sizeof pat[0]; i++) if (t >= pat[i].a && t < pat[i].b) b |= pat[i].m;
    }
    return b;
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage\n"); return 1; }
    srand(7);
    gfx_init(); mix_init("../"); game_init("../");
    Pad pad; memset(&pad, 0, sizeof pad); unsigned prev = 0;
    if (!strcmp(argv[1], "stress")) {
        norender = 1; int matches = atoi(argv[2]), done = 0; long frames = 0;
        game_set_demo();
        while (done < matches && frames < 60L * 60 * 200) {
            game_frame(&pad, 1 / 60.f); frames++;
            if (game_finished()) { done++; game_set_demo(); }
        }
        printf("stress: %d matches in %ld frames (%.1f s game time)\n", done, frames, frames / 60.0);
        return 0;
    }
    vout = fopen(argv[2], "wb"); FILE *aout = fopen(argv[3], "wb"); int maxf = atoi(argv[4]);
    static short abuf[735 * 2];
    int fightStart = 435, after = 0;
    if (argc > 5) srand(atoi(argv[5]));
    for (int f = 0; f < maxf; f++) {
        if (game_finished() && ++after > 200) { printf("end at frame %d winner %d\n", f, game_winner()); break; }
        unsigned b = script_buttons(f, fightStart);
        pad.held = b; pad.pressed = b & ~prev; pad.released = prev & ~b; prev = b; pad.ax = pad.ay = 0;
        game_frame(&pad, 1 / 60.f);
        mix_render(abuf, 735); fwrite(abuf, 2, 735 * 2, aout);
        if (f % 2) { /* keep 30 fps video: drop every second frame */
        }
    }
    fclose(vout); fclose(aout);
    return 0;
}
