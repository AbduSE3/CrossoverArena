/* Software audio mixer: Japanese voice clips (22050 Hz mono WAV) + synthesized SFX.
   Output: 44100 Hz interleaved stereo 16-bit. Shared by PSP and desktop builds. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "plat.h"

#define NVOICE 42
#define NCLIP 256
#define NSFX 10
typedef struct { short *data; int len; } Clip;
static Clip clips[NCLIP]; static int nclips = NVOICE;
static volatile int vIdx = -1;
static volatile float vPos = 0;

typedef struct { int on, noise, hp; float t, dur, f1, f2, vol, phase, lp; } Sfx;
static Sfx sfx[NSFX];
static unsigned rng = 12345;
static float frand(void) { rng = rng * 1664525u + 1013904223u; return ((rng >> 9) & 0x7FFF) / 16383.5f - 1.0f; }

static int rd32(const unsigned char *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (p[3] << 24); }

static void load_clip(const char *path, Clip *c) {
    FILE *f = fopen(path, "rb");
    c->data = 0; c->len = 0;
    if (!f) return;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    if (n < 44) { fclose(f); return; }
    unsigned char *buf = (unsigned char *)malloc(n);
    if (!buf) { fclose(f); return; }
    if (fread(buf, 1, n, f) != (size_t)n) { free(buf); fclose(f); return; }
    fclose(f);
    long p = 12;
    while (p + 8 <= n) {
        int sz = rd32(buf + p + 4);
        if (!memcmp(buf + p, "data", 4)) {
            if (sz > n - p - 8) sz = (int)(n - p - 8);
            c->len = sz / 2;
            c->data = (short *)malloc(c->len * 2);
            if (c->data) memcpy(c->data, buf + p + 8, c->len * 2); else c->len = 0;
            break;
        }
        p += 8 + sz + (sz & 1);
    }
    free(buf);
}

void mix_init(const char *basedir) {
    char path[512];
    for (int i = 0; i < NVOICE; i++) {
        snprintf(path, sizeof path, "%svoice/v%02d.wav", basedir, i);
        load_clip(path, &clips[i]);
    }
}

int mix_load(const char *path) {
    if (nclips >= NCLIP) return -1;
    load_clip(path, &clips[nclips]);
    if (!clips[nclips].data) return -1;
    return nclips++;
}

void mix_voice(int idx) {
    if (idx < 0 || idx >= nclips || !clips[idx].data) return;
    vPos = 0; vIdx = idx;
}

void mix_sfx(int type) {
    int k = 0;
    for (int i = 0; i < NSFX; i++) if (!sfx[i].on) { k = i; break; }
    Sfx s; memset(&s, 0, sizeof s); s.on = 1;
    switch (type) {
    case SFX_HIT:    s.noise = 1; s.dur = .12f; s.f1 = 1800; s.f2 = 400; s.vol = .5f; break;
    case SFX_HEAVY:  s.noise = 1; s.dur = .28f; s.f1 = 1200; s.f2 = 100; s.vol = .7f; break;
    case SFX_SWING:  s.noise = 1; s.hp = 1; s.dur = .1f; s.f1 = 3000; s.f2 = 6000; s.vol = .22f; break;
    case SFX_GUARD:  s.dur = .08f; s.f1 = 900; s.f2 = 600; s.vol = .25f; break;
    case SFX_PROJ:   s.dur = .15f; s.f1 = 500; s.f2 = 1200; s.vol = .2f; break;
    case SFX_BOOM:   s.noise = 1; s.dur = .8f; s.f1 = 700; s.f2 = 50; s.vol = .9f; break;
    case SFX_SUB:    s.noise = 1; s.dur = .25f; s.f1 = 800; s.f2 = 2000; s.vol = .3f; break;
    case SFX_CHARGE: s.dur = .2f; s.f1 = 200; s.f2 = 400; s.vol = .08f; break;
    default:         s.dur = .06f; s.f1 = 700; s.f2 = 900; s.vol = .15f; break;
    }
    sfx[k] = s;
    if (type == SFX_HIT || type == SFX_HEAVY || type == SFX_BOOM) { /* add a low thump */
        for (int i = 0; i < NSFX; i++) if (!sfx[i].on) {
            Sfx t; memset(&t, 0, sizeof t); t.on = 1; t.dur = type == SFX_HIT ? .12f : .35f;
            t.f1 = type == SFX_HIT ? 160 : 110; t.f2 = 35; t.vol = type == SFX_HIT ? .5f : .9f; sfx[i] = t; break;
        }
    }
}

void mix_render(short *out, int frames) {
    const float dt = 1.0f / 44100.0f;
    for (int i = 0; i < frames; i++) {
        float m = 0;
        for (int k = 0; k < NSFX; k++) {
            Sfx *s = &sfx[k];
            if (!s->on) continue;
            float q = s->t / s->dur;
            if (q >= 1) { s->on = 0; continue; }
            float f = s->f1 * powf(s->f2 / s->f1, q);
            float env = (1 - q) * (1 - q);
            float v;
            if (s->noise) {
                float a = f / 44100.0f * 6.28f; if (a > 1) a = 1;
                s->lp += (frand() - s->lp) * a;
                v = s->hp ? (frand() - s->lp) : s->lp * 2.5f;
            } else {
                s->phase += f * dt; if (s->phase > 1) s->phase -= 1;
                v = sinf(s->phase * 6.2831853f);
            }
            m += v * env * s->vol;
            s->t += dt;
        }
        int vi = vIdx;
        if (vi >= 0) {
            int p = (int)vPos;
            if (p >= clips[vi].len) vIdx = -1;
            else { m += clips[vi].data[p] / 32768.0f * 0.95f; vPos += 0.5f; }
        }
        if (m > 1) m = 1; if (m < -1) m = -1;
        short s16 = (short)(m * 30000);
        out[2 * i] = s16; out[2 * i + 1] = s16;
    }
}
