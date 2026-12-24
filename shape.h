/* FOSSIL - the shape-maker: a photo goes in, a weird object that can be printed comes out.
 * photo.c reads the picture, body.c thinks up a shape, solid.c turns it into dots, carves away what
 * would hang in the air, and judges it. engine_make keeps trying until one is good. */
#ifndef SHAPE_H
#define SHAPE_H
#include "par.h"
#include "mesh.h"

#define TN 128                           /* the photo's patches and brightness, as small pictures */
#define CUTS 8
typedef struct {
    float tex[CUTS + 1][TN * TN];        /* cut-outs from the photo, as distance to their edge; [nc]: brightness, soft */
    int nc;
    float g[TN * TN], row[24];           /* brightness 0..1; the same, line by line */
    float hill[TN * TN];                 /* the same, soft, and always from 0 to 1 however dark or empty the photo is: LIFT's heights */
    float pal[6][3], share[6];           /* its six colours and how much of it they cover */
    uint32_t seed;
} Photo;
void photo_read(Photo *p, const uint8_t *rgb, int w, int h);

enum { LIFT, SLICE, PIECES, FOLD, MELT, WAYS };      /* the five ways: kept objects remember these numbers */

/* one building block: numbers for solid.c */
enum { BOX, CYL, TOR, CUT, STAR, ARCH, ELL, CAP, STAIR, GEAR, TUBE, HILL, FLOW, SHARD };
#define PF 20
typedef struct { float f[PF]; } Prim;    /* type, 1: takes away, -, place xyz, turn 3x3 (world to its own), five sizes */
#define MAX_PRIM 760
/* MELT: up to four columns that run together. Each has five places on its way up, and between them one of the photo's patches turns into the next */
#define KEYS 5
typedef struct { float z[KEYS], size[KEYS], flat[KEYS], turn[KEYS], x[KEYS], y[KEYS]; int tex[KEYS], folds, end; float deep, drift; } Stream;     /* flat: how far it's pulled out to a sail. end: how the top is finished */
/* PIECES: two forms, and up to nine chunks: each one's point, how far moved and turned, and which form it is of */
typedef struct { float s[3], off[3], m[9]; int form; } Chunk;
typedef struct { Prim form[2]; Chunk c[9]; int n; float gap, core; } Broken;
typedef struct { Prim p[MAX_PRIM]; int n; Broken b; Stream s[4]; int ns; float w[24]; float H; char body[24], rules[40]; } Plan;
int  fold_sides(uint32_t seed);          /* how often FOLD mirrors, for engine_make's seed: the same on screen as in the object */
void plan_make(Plan *P, const Photo *F, int way, uint32_t seed);

#define GN 208                           /* the box is 104 mm wide and deep */
#define GH .5f                           /* one dot, mm */
typedef struct { int nz; uint8_t *o; } Grid;         /* GN x GN x nz, 0..255, 128 and more is solid */
typedef struct {
    float support, trapped, tip, base, thin, scrag, cm3;   /* percent of the volume; degrees; cm2; percent; percent */
    int spots, legs, good;
} Verdict;
int solid_make(const Plan *P, const Photo *F, Grid *g, Verdict *v, volatile int *cancel);   /* 0: nothing, or no memory */

typedef struct {
    char body[24], rules[40];
    int tries, ncol, cuts;               /* colours change only with height: col[0] up to cut[0], and so on */
    uint32_t col[16];
    float cut[16], top;                  /* mm */
    Verdict v;
} Thing;
typedef struct { volatile int step, tries, cancel; volatile float part; } Work;
/* 1: done */
int engine_make(const Photo *F, int way, uint32_t seed, Work *w, Grid *g, Thing *t);
void paint(Thing *t, const Photo *F, uint32_t seed);
void grid_soften(Grid *g);               /* rounds off the dots */
/* the surface. every: 1 all dots (0.5 mm), 2 every second (1 mm) */
int grid_mesh(const Grid *g, int every, Mesh *m);
#endif
