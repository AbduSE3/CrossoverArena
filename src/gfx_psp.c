/* PSP renderer: batched untextured triangles + textured sprites via sceGu (2D through mode). */
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <psputils.h>
#include <string.h>
#include <stdlib.h>
#include <malloc.h>
#include "plat.h"

#define BUF_W 512
#define SCR_W 480
#define SCR_H 272

static unsigned int __attribute__((aligned(16))) list[524288]; /* 2 MB display list */

typedef struct { unsigned int c; float x, y, z; } CV;                 /* GU_COLOR_8888 | GU_VERTEX_32BITF */
typedef struct { float u, v; unsigned int c; float x, y, z; } TV;     /* + GU_TEXTURE_32BITF */
#define CV_FMT (GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D)
#define TV_FMT (GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D)

#define MAXV 6144
static CV cbuf[MAXV]; static int nc;
static TV tbuf[3072]; static int nt; static int curTex = -1, curPrim = GU_SPRITES;

typedef struct { int w, h, tw, th; unsigned int *px; } Tex;
static Tex texs[128]; static int ntex;

static int pow2(int v) { int p = 8; while (p < v) p <<= 1; return p; }

static int tex_alloc(int w, int h) {
    if (ntex >= 128) return -1;
    Tex *t = &texs[ntex];
    t->w = w; t->h = h; t->tw = pow2(w); t->th = pow2(h);
    if (t->tw > 512) t->tw = 512; if (t->th > 512) t->th = 512;
    t->px = (unsigned int *)memalign(16, t->tw * t->th * 4);
    if (!t->px) return -1;
    memset(t->px, 0, t->tw * t->th * 4);
    return ntex++;
}
int gfx_tex_create_rgba(const unsigned *px, int w, int h) {
    int id = tex_alloc(w, h); if (id < 0) return -1;
    Tex *t = &texs[id];
    for (int y = 0; y < h && y < t->th; y++) memcpy(&t->px[y * t->tw], &px[y * w], (w < t->tw ? w : t->tw) * 4);
    sceKernelDcacheWritebackAll();
    return id;
}
int gfx_tex_create(const unsigned char *a8, int w, int h) {
    if (ntex >= 128) return 0;
    Tex *t = &texs[ntex];
    t->w = w; t->h = h; t->tw = pow2(w); t->th = pow2(h);
    if (t->tw > 512) t->tw = 512; if (t->th > 512) t->th = 512;
    t->px = (unsigned int *)memalign(16, t->tw * t->th * 4);
    if (!t->px) return 0;
    memset(t->px, 0, t->tw * t->th * 4);
    for (int y = 0; y < h && y < t->th; y++)
        for (int x = 0; x < w && x < t->tw; x++)
            t->px[y * t->tw + x] = ((unsigned int)a8[y * w + x] << 24) | 0x00FFFFFFu;
    sceKernelDcacheWritebackAll();
    return ntex++;
}

static void flush_tris(void) {
    if (!nc) return;
    CV *v = (CV *)sceGuGetMemory(nc * sizeof(CV));
    memcpy(v, cbuf, nc * sizeof(CV));
    sceGuDisable(GU_TEXTURE_2D);
    sceGuDrawArray(GU_TRIANGLES, CV_FMT, nc, 0, v);
    nc = 0;
}
static void flush_tex(void) {
    if (!nt) return;
    Tex *t = &texs[curTex];
    TV *v = (TV *)sceGuGetMemory(nt * sizeof(TV));
    memcpy(v, tbuf, nt * sizeof(TV));
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(GU_PSM_8888, 0, 0, 0);
    sceGuTexImage(0, t->tw, t->th, t->tw, t->px);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    sceGuTexFilter(GU_LINEAR, GU_LINEAR);
    sceGuTexFlush();
    sceGuDrawArray(curPrim, TV_FMT, nt, 0, v);
    sceGuDisable(GU_TEXTURE_2D);
    nt = 0;
}

void gfx_tri(float x1, float y1, unsigned c1, float x2, float y2, unsigned c2, float x3, float y3, unsigned c3) {
    if (nt) flush_tex();
    if (nc + 3 > MAXV) flush_tris();
    CV *v = &cbuf[nc];
    v[0].c = c1; v[0].x = x1; v[0].y = y1; v[0].z = 0;
    v[1].c = c2; v[1].x = x2; v[1].y = y2; v[1].z = 0;
    v[2].c = c3; v[2].x = x3; v[2].y = y3; v[2].z = 0;
    nc += 3;
}

void gfx_img(int tex, float sx, float sy, float sw, float sh, float dx, float dy, float dw, float dh, unsigned col) {
    if (tex < 0 || tex >= ntex) return;
    if (nc) flush_tris();
    if (nt && (curTex != tex || curPrim != GU_SPRITES || nt + 2 > 3072)) flush_tex();
    curTex = tex; curPrim = GU_SPRITES;
    TV *v = &tbuf[nt];
    v[0].u = sx; v[0].v = sy; v[0].c = col; v[0].x = dx; v[0].y = dy; v[0].z = 0;
    v[1].u = sx + sw; v[1].v = sy + sh; v[1].c = col; v[1].x = dx + dw; v[1].y = dy + dh; v[1].z = 0;
    nt += 2;
}

void gfx_tri_tex(int tex, float x1, float y1, float u1, float v1, unsigned c1, float x2, float y2, float u2, float v2, unsigned c2, float x3, float y3, float u3, float v3, unsigned c3) {
    if (tex < 0 || tex >= ntex) return;
    if (nc) flush_tris();
    if (nt && (curTex != tex || curPrim != GU_TRIANGLES || nt + 3 > 3072)) flush_tex();
    curTex = tex; curPrim = GU_TRIANGLES;
    TV *v = &tbuf[nt];
    v[0].u = u1; v[0].v = v1; v[0].c = c1; v[0].x = x1; v[0].y = y1; v[0].z = 0;
    v[1].u = u2; v[1].v = v2; v[1].c = c2; v[1].x = x2; v[1].y = y2; v[1].z = 0;
    v[2].u = u3; v[2].v = v3; v[2].c = c3; v[2].x = x3; v[2].y = y3; v[2].z = 0;
    nt += 3;
}

void gfx_init(void) {
    sceGuInit();
    sceGuStart(GU_DIRECT, list);
    sceGuDrawBuffer(GU_PSM_8888, (void *)0, BUF_W);
    sceGuDispBuffer(SCR_W, SCR_H, (void *)0x88000, BUF_W);
    sceGuDepthBuffer((void *)0x110000, BUF_W);
    sceGuOffset(2048 - (SCR_W / 2), 2048 - (SCR_H / 2));
    sceGuViewport(2048, 2048, SCR_W, SCR_H);
    sceGuDepthRange(65535, 0);
    sceGuScissor(0, 0, SCR_W, SCR_H);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuDisable(GU_CULL_FACE);
    sceGuShadeModel(GU_SMOOTH);
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGuTexWrap(GU_CLAMP, GU_CLAMP);
    sceGuFinish();
    sceGuSync(GU_SYNC_FINISH, GU_SYNC_WHAT_DONE);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
}

void gfx_begin(unsigned clear) {
    sceGuStart(GU_DIRECT, list);
    sceGuClearColor(clear);
    sceGuClear(GU_COLOR_BUFFER_BIT);
    nc = nt = 0;
}

void gfx_end(void) {
    flush_tris(); flush_tex();
    sceGuFinish();
    sceGuSync(GU_SYNC_FINISH, GU_SYNC_WHAT_DONE);
    sceDisplayWaitVblankStart();
    sceGuSwapBuffers();
}
