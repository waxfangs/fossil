/* FOSSIL - the objects that were kept. STL/FOSSIL-001 has everything of number 1 that's for people: what to print, the photo, the song for the norns.
 * things/001 holds what the app needs to show it again. Objects from before 0.5.0 have one file to print, STL/object-001.stl.
 * last-number.txt: the highest number ever given, so none is given twice, whatever is deleted.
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
#define NEW_DIR "STL/new.part"                   /* the one that isn't kept yet: its files, already with their number */
enum { F_BODY, F_CODE, F_SONG, F_PHOTO, FILES };
int  store_next(void);                          /* the number the next one gets */
void store_new(int id, int file, int coded, char *path, int n);   /* where the worker puts it. coded: there's a code in the base, so the body has a second file */
void store_new_clear(void);
int  store_file(int id, int file, char *path, int n);             /* of a kept one. 0: it has none */
int  store_coded(int id);                       /* its number is in its base */
int  store_write(const char *path, const void *a, size_t n);      /* all of it or nothing */
int  store_photo_file(const char *path, const uint8_t *rgb);      /* PHOTO_W x PHOTO_H, as a .bmp */
int  store_put_song(int id, const char *song, int len);           /* for the ones from before 0.5.0 */
int  store_list(int *id, int max);              /* newest first; how many */
int  store_keep(int id, const Grid *g, const Thing *t, int way, const uint32_t *photo, const uint32_t *thumb, const uint32_t *big);   /* id: from store_next, what NEW_DIR was made for; that becomes its folder. 0: the card is full */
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
