#ifndef PLAT_H
#define PLAT_H
/* Platform interface shared by the PSP build and the desktop test harness. */

/* Button bits use the PSP's own values */
#define BT_SELECT   0x000001
#define BT_START    0x000008
#define BT_UP       0x000010
#define BT_RIGHT    0x000020
#define BT_DOWN     0x000040
#define BT_LEFT     0x000080
#define BT_L        0x000100
#define BT_R        0x000200
#define BT_TRIANGLE 0x001000
#define BT_CIRCLE   0x002000
#define BT_CROSS    0x004000
#define BT_SQUARE   0x008000

typedef struct { unsigned held, pressed, released; float ax, ay; } Pad;

/* graphics: colours are 0xAABBGGRR (PSP native) */
void gfx_init(void);
void gfx_begin(unsigned clear);
void gfx_tri(float x1, float y1, unsigned c1, float x2, float y2, unsigned c2, float x3, float y3, unsigned c3);
int  gfx_tex_create(const unsigned char *a8, int w, int h); /* alpha-only bitmap, returns id */
int  gfx_tex_create_rgba(const unsigned *px, int w, int h);  /* 0xAABBGGRR pixels, returns id */
/* textured triangle, u/v in texels */
void gfx_tri_tex(int tex, float x1, float y1, float u1, float v1, unsigned c1, float x2, float y2, float u2, float v2, unsigned c2, float x3, float y3, float u3, float v3, unsigned c3);
void gfx_img(int tex, float sx, float sy, float sw, float sh, float dx, float dy, float dw, float dh, unsigned col);
void gfx_end(void);

/* audio mixer (mixer.c) */
void mix_init(const char *basedir);
void mix_render(short *stereo, int frames);   /* 44100 Hz stereo */
void mix_voice(int idx);
int  mix_load(const char *path);   /* extra clip, returns index or -1 */
void mix_sfx(int type);
enum { SFX_HIT, SFX_HEAVY, SFX_SWING, SFX_GUARD, SFX_PROJ, SFX_BOOM, SFX_SUB, SFX_CHARGE, SFX_UI };

/* game (game.c) */
void game_init(const char *basedir);
void game_frame(const Pad *pad, float dt);
int  game_quit_requested(void);
#endif
