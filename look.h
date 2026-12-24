/* FOSSIL - draws the object, live. Light and shade are worked out once, for 24 places of the sun around it, and kept at
 * every corner of its surface; so turning it is only drawing triangles, and it still looks like it stands in daylight. */
#ifndef LOOK_H
#define LOOK_H
#include "shape.h"
#include "gfx.h"
#define SUNS 24
#define FLOOR 128                        /* the ground around it, 2 mm steps */
typedef struct {
    Mesh m; int8_t *n; uint8_t *sky, *sun, *slab;       /* at each corner: which way it faces, open sky, sun from each side, which sheet it's part of */
    uint8_t *fsun, *fsky;                                /* the same for the ground */
    int slabs;
} Model;
#define SLAB 8                           /* dots in a sheet: 4 mm */
/* every: see grid_mesh; more than 2 is a coarse one for the net of triangles. slabs: cut into loose sheets. ground: shade the ground too */
int  model_make(Model *o, const Grid *g, int every, int slabs, int ground);
void model_free(Model *o);

typedef struct { float yaw, el, zoom, cx, cy, mid, jx, jy, far, ox, oy; } View;     /* radians; dots per mm in the middle; where the middle goes; its height, mm; how far off the eye is (0: 900 mm); the middle, sideways */
#define EYE_FAR 900.f
void view_at(const View *v, float x, float y, float z, float *sx, float *sy);

typedef struct { uint32_t lut[17][256]; uint8_t band[720]; } Ink;      /* the colour of every quarter mm, in every light */
void ink_make(Ink *k, const uint32_t *col, const float *cut, int cuts, float glow);
enum { L_PLAIN = 0, L_NET = 1, L_KEEPZ = 2 };          /* L_NET: white with the edges of its triangles. L_KEEPZ: goes on with the last drawing's depths */
/* only what lies between lo and hi (mm). lift: how far each sheet has been raised, or NULL */
void model_draw(const Model *o, const View *v, const Ink *k, int how, float lo, float hi, const float *lift);
/* the next drawings bend the object: at every 2.5 mm of its height, how wide, how far turned, how high and how far aside. NULL: as it is */
#define BENDS 72
typedef struct { float size[BENDS], turn[BENDS], up[BENDS], aside[BENDS]; } Bend;
void model_bend(const Bend *b);
extern int ground_card;                  /* 1: the picture on the ground is a sheet of cardboard with an edge, 0: it has a shape of its own */
/* the ground: one colour, with the object's shadow (o may be NULL). pic: a picture lying on it, pw x ph, 200 mm wide, or NULL. fade: the shadow's strength */
void ground_draw(const Model *o, const View *v, uint32_t bg, const uint32_t *pic, int pw, int ph, float fade);
/* the light on something facing (nx,ny,nz) in the object's own directions, for LIFT's columns: 0..1 is dark..bright */
float sun_dir(const View *v, float *x, float *y);      /* where the sun stands around the object, radians */
uint32_t lit(uint32_t c, float light);                 /* a colour in that much light (1: about its own brightness) */
extern volatile int *model_stop;         /* set and not 0? Then light and shade aren't worked out any further, and the model is no use */
#endif
