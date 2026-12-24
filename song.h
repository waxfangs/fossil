/* FOSSIL - what the norns plays: the finished shape, read from the bottom to the top. A small text file; what's in it: song.c */
#ifndef SONG_H
#define SONG_H
#include "shape.h"
#define SONG_MAX (160 * 1024)
#define SONG_TOWERS 6                    /* the widest ones of a slice */
int song_make(const Grid *g, const Thing *t, int way, int id, char *out, int cap);   /* how long it is; 0: that didn't work */
#endif
