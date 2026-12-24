/* FOSSIL - what you see: three ways a picture turns into an object */
#ifndef SHOW_H
#define SHOW_H
#include "look.h"
#define BAR 92                                  /* the strip with the buttons, at the bottom */
#define PH SH                                   /* the photo fills the screen: 1024 x 768 */
typedef struct { uint32_t ground, ink, on; } Skin;                /* behind everything; letters; letters on the round buttons */
extern const Skin SKIN[WAYS];

/* on the worker's thread: gets the picture ready, then the object */
int  show_photo(int way, const uint32_t *argb, int sides);     /* SW x SH. sides: how often FOLD mirrors it (0: as you like) */
int  show_object(const Grid *g, const Thing *t);    /* keeps the grid's address: don't free it before show_clear */
/* on the screen's thread. t: seconds since it began; since: seconds since the object was ready, or -1. 1: it's done */
int  show_form(double t, double since);
float show_yaw(double t);                          /* how far round it has turned while the file was made */
void show_make(double t, float part);               /* the file is being made: 0..1 */
void show_view(int fresh);                          /* the object, from where the eye is. fresh: 0 if nothing moved, then it gets finer */
/* the eye: round the object, or flying anywhere, also through its openings. It never goes into anything solid */
void eye_start(float yaw);                          /* where it stands at first */
void eye_turn(float yaw);
int  eye_move(float dt, const float *left, const float *right, float rise);     /* the sticks, x y; rise: up or closer. 1: it moved */
void eye_fly(int on);
int  eye_flying(void);
int  show_sharp(void);                              /* 1: it can't get any finer, no need to draw again */
void show_card(int qr_n, const uint8_t *qr, int x, int y, int size, uint32_t dark, uint32_t light);
void show_thumb(uint32_t *out, int w, int h, uint32_t ground);
void show_live(const uint32_t *argb);               /* the camera's picture as this way shows it */
void show_way(int way);
void show_clear(void);
#endif
