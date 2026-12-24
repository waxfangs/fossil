/* FOSSIL - the objects that were kept. STL/object-001.stl is the file to print; things/001 holds what the app needs to show it again.
 * collected.txt: the numbers whose file has reached a computer */
#ifndef STORE_H
#define STORE_H
#include "shape.h"
#define THUMB_W 128
#define THUMB_H 148
#define BIG_W 248                                /* the larger picture, for the catalogue. Objects from before 0.3.0 get one when they're looked at */
#define BIG_H 288
#define PHOTO_W 512
#define PHOTO_H 384
#define MOST 2000                                /* objects the table and the page can hold */
#define MOST_ID 20000                            /* numbers collected.txt goes up to */
#define TABLE_BG 0xfff3f3efu
#define NEW_STL "STL/new.part"
int  store_list(int *id, int max);              /* newest first; how many */
int  store_keep(const Grid *g, const Thing *t, int way, const uint32_t *photo, const uint32_t *thumb, const uint32_t *big);   /* gives it a number (0: the card is full), and NEW_STL its name */
int  store_load(int id, Grid *g, Thing *t, int *way, uint32_t *photo);
int  store_thumb(int id, uint32_t *out);
int  store_big(int id, uint32_t *out);
int  store_put_big(int id, const uint32_t *big);
int  store_photo(int id, uint8_t *rgb);         /* PHOTO_W x PHOTO_H */
int  store_about(int id, Thing *t);              /* only what's known about it. Quick */
int  store_collected(uint8_t *got);              /* MOST_ID flags. Returns the highest number in it */
int  store_collect(const int *id, int n);        /* these have arrived */
void supports_say(const Thing *t, char *b, int n);
void store_drop(int id);
double store_free_mb(void);
#endif
