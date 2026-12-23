/* FOSSIL - the objects that were kept. STL/object-001.stl is the file to print; things/001 holds what the app needs to show it again */
#ifndef STORE_H
#define STORE_H
#include "shape.h"
#define THUMB_W 128
#define THUMB_H 148
#define TABLE_BG 0xfff3f3efu
#define NEW_STL "STL/new.part"
int  store_list(int *id, int max);              /* newest first; how many */
int  store_keep(const Grid *g, const Thing *t, int way, const uint32_t *photo, const uint32_t *thumb);   /* gives it a number (0: the card is full), and NEW_STL its name */
int  store_load(int id, Grid *g, Thing *t, int *way, uint32_t *photo);
int  store_thumb(int id, uint32_t *out);
void store_drop(int id);
double store_free_mb(void);
#endif
