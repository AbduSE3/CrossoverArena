#ifndef MODEL_H
#define MODEL_H
/* 3D fighter models: one slot per roster entry. A slot holds either the built-in
   neutral test mannequin or a model loaded from fighters/<id>/model.obj (+ texture.tga). */

enum { PART_TORSO, PART_HEAD, PART_ARM_R_UP, PART_ARM_R_LOW, PART_ARM_L_UP, PART_ARM_L_LOW,
       PART_LEG_R_UP, PART_LEG_R_LOW, PART_LEG_L_UP, PART_LEG_L_LOW, PART_WEAPON, NPARTS };
enum { WP_SWORD, WP_FIST, WP_DAGGER, WP_SPEAR, WP_GUN };

/* projector: world point -> screen x/y + depth (bigger = farther). returns 0 if behind camera */
typedef int (*ProjFn)(const float *w, float *sx, float *sy, float *depth, void *ctx);
typedef struct {
    ProjFn pf; void *ctx;
    int persp;           /* 1: cull against camera position cam, 0: against direction dir */
    float cam[3], dir[3];
} View;

/* pose input: the same state machine values as game.c (ST_*) */
typedef struct { int st; float t, anim; } PoseIn;
enum { PS_IDLE, PS_RUN, PS_CHARGE, PS_BLOCK, PS_ATK, PS_LUNGE, PS_DASH, PS_CAST, PS_COUNTER, PS_RUSH, PS_ULTDASH, PS_HIT, PS_DOWN, PS_KO };

void model_build_default(int slot, unsigned col, unsigned col2, int weapon);
int  model_load_files(int slot, const char *dir);   /* 1 if fighters/<id>/model.obj was loaded */
int  model_is_custom(int slot);
/* draw the posed model at base (feet) facing angle face (radians, XZ plane) */
void model_draw(int slot, const float *base, float face, PoseIn pose, const View *v, float alpha, float flash);
unsigned *tga_load(const char *path, int *w, int *h); /* caller frees */
#endif
