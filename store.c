/* FOSSIL - see store.h */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include "store.h"
#include "gfx.h"
#include "log.h"

double store_free_mb(void) { struct statvfs v; return statvfs(".", &v) == 0 ? (double)v.f_bavail * v.f_frsize / 1e6 : 1e9; }

/* ---------- numbers and files ---------- */

static int put_file(const char *path, const void *a, size_t n);
static int highest(const char *dir, const char *name, int h) { DIR *d = opendir(dir); struct dirent *e; int k; while (d && (e = readdir(d))) if (sscanf(e->d_name, name, &k) == 1 && k > h) h = k; if (d) closedir(d); return h; }
int store_next(void)
{
    static uint8_t got[MOST_ID]; int id = store_collected(got), k = 0; FILE *f = fopen("last-number.txt", "r");
    if (f) { if (fscanf(f, "%d", &k) == 1 && k > id) id = k; fclose(f); }
    id = highest("things", "%d", id); id = highest("STL", "object-%d", id); id = highest("STL", "FOSSIL-%d", id);
    return id + 1;
}
static void name_of(int id, int file, int coded, char *b, int n)
{
    static const char *E[FILES] = { "-body.stl", "-code.stl", "-song.txt", "-photo.bmp" };
    snprintf(b, (size_t)n, "FOSSIL-%03d%s", id, file == F_BODY && !coded ? ".stl" : E[file]);
}
void store_new(int id, int file, int coded, char *path, int n) { char b[40]; name_of(id, file, coded, b, sizeof(b)); snprintf(path, (size_t)n, NEW_DIR "/%s", b); }
static void clear_dir(const char *dir)
{
    DIR *d; struct dirent *e; char p[300];
    remove(dir);                                             /* (before 0.5.0 it was one file) */
    d = opendir(dir); while (d && (e = readdir(d))) if (strcmp(e->d_name, ".") && strcmp(e->d_name, "..")) { snprintf(p, sizeof(p), "%s/%s", dir, e->d_name); remove(p); }
    if (d) closedir(d);
    rmdir(dir);
}
void store_new_clear(void) { clear_dir(NEW_DIR); }
int store_file(int id, int file, char *path, int n)
{
    char b[40];
    for (int coded = 1; coded >= 0; coded--) { name_of(id, file, coded, b, sizeof(b)); snprintf(path, (size_t)n, "STL/FOSSIL-%03d/%s", id, b); if (access(path, R_OK) == 0) return 1; }
    if (file == F_BODY) snprintf(path, (size_t)n, "STL/object-%03d.stl", id); else if (file == F_SONG) snprintf(path, (size_t)n, "things/%03d/song.txt", id); else return 0;
    return access(path, R_OK) == 0;
}
int store_coded(int id) { char p[100]; return store_file(id, F_CODE, p, sizeof(p)); }
int store_put_song(int id, const char *song, int len) { char p[100]; snprintf(p, sizeof(p), "things/%03d/song.txt", id); return put_file(p, song, (size_t)len); }
int store_photo_file(const char *path, const uint8_t *rgb)
{
    const uint32_t n = PHOTO_W * PHOTO_H * 3, v[13] = { n + 54, 0, 54, 40, PHOTO_W, PHOTO_H, 1 | 24 << 16, 0, n, 2835, 2835, 0, 0 }; uint8_t *b = malloc(n + 54); int ok = 0;
    if (!b) return 0;
    b[0] = 'B'; b[1] = 'M'; memcpy(b + 2, v, 52);
    for (int y = 0; y < PHOTO_H; y++) for (int x = 0; x < PHOTO_W; x++) { const uint8_t *s = rgb + (y * PHOTO_W + x) * 3; uint8_t *d = b + 54 + ((PHOTO_H - 1 - y) * PHOTO_W + x) * 3; d[0] = s[2]; d[1] = s[1]; d[2] = s[0]; }
    ok = put_file(path, b, n + 54); free(b);
    return ok;
}

/* ---------- the list ---------- */

static int newest(const void *a, const void *b) { return *(const int *)b - *(const int *)a; }
int store_list(int *id, int max)
{
    int n = 0; DIR *d = opendir("things"); struct dirent *e;
    while (d && (e = readdir(d)) && n < max) { int i = atoi(e->d_name); char p[80]; if (i <= 0) continue; snprintf(p, sizeof(p), "things/%03d/thing", i); if (access(p, R_OK) == 0) id[n++] = i; }
    if (d) closedir(d);
    qsort(id, n, sizeof(int), newest);
    return n;
}
int store_write(const char *path, const void *a, size_t n) { return put_file(path, a, n); }
static int put_file(const char *path, const void *a, size_t n)
{
    char t[100]; snprintf(t, sizeof(t), "%s.new", path); FILE *f = fopen(t, "wb");
    if (!f) return 0;
    int ok = fwrite(a, 1, n, f) == n; fflush(f); fsync(fileno(f));
    if (fclose(f)) ok = 0;
    if (ok && rename(t, path) == 0) return 1;
    remove(t); return 0;
}
static int get_file(const char *path, void *a, size_t n) { FILE *f = fopen(path, "rb"); if (!f) return 0; int ok = fread(a, 1, n, f) == n; fclose(f); return ok; }

/* one number a line. A collected number is never given to another object, or the laptop would have two of the same name */
static pthread_mutex_t list_mu = PTHREAD_MUTEX_INITIALIZER;
int store_collected(uint8_t *got)
{
    int i, top = 0; memset(got, 0, MOST_ID); FILE *f = fopen("collected.txt", "r");
    while (f && fscanf(f, "%d", &i) == 1) if (i > 0 && i < MOST_ID) { got[i] = 1; if (i > top) top = i; }
    if (f) fclose(f);
    return top;
}
int store_collect(const int *id, int n)
{
    uint8_t *got = malloc(MOST_ID); char *b = malloc(MOST_ID * 7); int k = 0, ok = 0;
    pthread_mutex_lock(&list_mu);
    if (got && b) {
        store_collected(got);
        for (int i = 0; i < n; i++) if (id[i] > 0 && id[i] < MOST_ID) got[id[i]] = 1;
        for (int i = 1; i < MOST_ID; i++) if (got[i]) k += sprintf(b + k, "%d\n", i);
        ok = put_file("collected.txt", b, (size_t)k);
    }
    pthread_mutex_unlock(&list_mu);
    if (!ok) nlog("collected.txt couldn't be written");
    free(got); free(b);
    return ok;
}

typedef struct { char mark[4]; int nz, way, bytes; Thing t; } Head;
int store_keep(int id, const Grid *g, const Thing *t, int way, const uint32_t *photo, const uint32_t *thumb, const uint32_t *big)
{
    char p[100], q[100];
    mkdir("things", 0755); mkdir("STL", 0755);
    if (id < store_next()) { nlog("number %d is taken", id); return 0; }
    if (!put_file("last-number.txt", p, (size_t)snprintf(p, sizeof(p), "%d\n", id))) { nlog("last-number.txt couldn't be written"); return 0; }       /* first of all: from here on it's used up */
    snprintf(p, sizeof(p), "things/%03d", id);
    if (mkdir(p, 0755)) { nlog("can't make %s", p); return 0; }
    /* every row of dots as from-to pairs */
    size_t rows = (size_t)g->nz * GN, cap = rows * 60 + sizeof(Head); uint8_t *b = malloc(cap); int ok = 0;
    if (b) {
        size_t n = sizeof(Head);
        for (size_t r = 0; r < rows; r++) {
            const uint8_t *o = g->o + r * GN; size_t at = n++; int k = 0;
            for (int x = 0; x < GN && k < 29; ) { if (o[x] < 128) { x++; continue; } int a = x; while (x < GN && o[x] >= 128) x++; b[n++] = (uint8_t)a; b[n++] = (uint8_t)(x - a); k++; }
            b[at] = (uint8_t)k;
        }
        Head h = { { 'F', 'O', 'S', '1' }, g->nz, way, (int)n, *t }; memcpy(b, &h, sizeof(h));
        uint8_t *rgb = malloc(SW / 2 * SH / 2 * 3);
        if (rgb) {
            for (int y = 0; y < SH / 2; y++) for (int x = 0; x < SW / 2; x++) { uint32_t c = photo[y * 2 * SW + x * 2]; uint8_t *z = rgb + (y * SW / 2 + x) * 3; z[0] = c >> 16; z[1] = c >> 8; z[2] = c; }
            snprintf(p, sizeof(p), "things/%03d/photo.raw", id); ok = put_file(p, rgb, SW / 2 * SH / 2 * 3);
            snprintf(p, sizeof(p), "things/%03d/thumb.raw", id); ok = ok && put_file(p, thumb, THUMB_W * THUMB_H * 4);
            if (ok) store_put_big(id, big);                /* (nice to have: without it the page shows the small one) */
            snprintf(p, sizeof(p), "STL/FOSSIL-%03d", id); ok = ok && rename(NEW_DIR, p) == 0;
            snprintf(q, sizeof(q), "things/%03d/thing", id); ok = ok && put_file(q, b, n);          /* last: only then it counts */
            free(rgb);
        }
        free(b);
    }
    if (!ok) {
        nlog("object %d couldn't be saved", id);
        snprintf(p, sizeof(p), "STL/FOSSIL-%03d", id); rename(p, NEW_DIR);
        store_drop(id);                                      /* nobody has seen this number yet, so trying again may use it */
        put_file("last-number.txt", p, (size_t)snprintf(p, sizeof(p), "%d\n", id - 1)); return 0;
    }
    nlog("object %d: %s, %s, %.0f mm, %d supports", id, t->body, t->rules, t->top, t->v.spots);
    return id;
}
static int head_ok(const Head *h) { return !memcmp(h->mark, "FOS1", 4) && h->nz >= 8 && h->nz <= 400 && h->bytes >= (int)sizeof(*h) && h->bytes <= 20000000 && h->t.cuts >= 0 && h->t.cuts <= 15; }
int store_about(int id, Thing *t)
{
    char p[100]; Head h; snprintf(p, sizeof(p), "things/%03d/thing", id);
    if (!get_file(p, &h, sizeof(h)) || !head_ok(&h)) return 0;
    *t = h.t; return 1;
}
void supports_say(const Thing *t, char *b, int n)
{
    int k = t->v.spots;
    if (!k) snprintf(b, n, "No supports needed");
    else snprintf(b, n, "%d support%s%s", k, k == 1 ? "" : "s", t->v.trapped < .3f ? ", easy to reach" : "");
}
int store_load(int id, Grid *g, Thing *t, int *way, uint32_t *photo)
{
    char p[100]; Head h; g->o = NULL;
    snprintf(p, sizeof(p), "things/%03d/thing", id);
    if (!get_file(p, &h, sizeof(h)) || !head_ok(&h)) return 0;
    uint8_t *b = malloc(h.bytes), *rgb = malloc(SW / 2 * SH / 2 * 3); int ok = b && rgb && get_file(p, b, h.bytes);
    g->nz = h.nz; g->o = calloc((size_t)h.nz * GN, GN); ok = ok && g->o;
    int n = sizeof(h);
    for (size_t r = 0; ok && r < (size_t)h.nz * GN; r++) {
        if (n >= h.bytes) { ok = 0; break; }
        int k = b[n++];
        if (n + 2 * k > h.bytes) { ok = 0; break; }
        for (; k > 0; k--, n += 2) { if (b[n] + b[n + 1] > GN) { ok = 0; break; } memset(g->o + r * GN + b[n], 255, b[n + 1]); }
    }
    snprintf(p, sizeof(p), "things/%03d/photo.raw", id);
    if (ok && get_file(p, rgb, SW / 2 * SH / 2 * 3)) { for (int y = 0; y < SH; y++) for (int x = 0; x < SW; x++) { const uint8_t *z = rgb + (y / 2 * SW / 2 + x / 2) * 3; photo[y * SW + x] = 0xff000000u | (uint32_t)z[0] << 16 | (uint32_t)z[1] << 8 | z[2]; } }
    else ok = 0;
    free(b); free(rgb);
    if (!ok) { free(g->o); g->o = NULL; return 0; }
    grid_soften(g);
    h.t.body[sizeof(h.t.body) - 1] = h.t.rules[sizeof(h.t.rules) - 1] = 0;
    *t = h.t; *way = h.way < 0 || h.way >= WAYS ? 0 : h.way;
    return 1;
}
int store_thumb(int id, uint32_t *o) { char p[100]; snprintf(p, sizeof(p), "things/%03d/thumb.raw", id); return get_file(p, o, THUMB_W * THUMB_H * 4); }
int store_big(int id, uint32_t *o) { char p[100]; snprintf(p, sizeof(p), "things/%03d/big.raw", id); return get_file(p, o, BIG_W * BIG_H * 4); }
int store_put_big(int id, const uint32_t *big) { char p[100]; snprintf(p, sizeof(p), "things/%03d/big.raw", id); return put_file(p, big, BIG_W * BIG_H * 4); }
int store_photo(int id, uint8_t *rgb) { char p[100]; snprintf(p, sizeof(p), "things/%03d/photo.raw", id); return get_file(p, rgb, PHOTO_W * PHOTO_H * 3); }
void store_drop(int id)
{
    static const char *N[] = { "thing", "thing.new", "photo.raw", "photo.raw.new", "thumb.raw", "thumb.raw.new", "big.raw", "big.raw.new", "song.txt", "song.txt.new" }; char p[100];
    for (int i = 0; i < 10; i++) { snprintf(p, sizeof(p), "things/%03d/%s", id, N[i]); remove(p); }
    snprintf(p, sizeof(p), "things/%03d", id); rmdir(p); snprintf(p, sizeof(p), "STL/object-%03d.stl", id); remove(p);
    snprintf(p, sizeof(p), "STL/FOSSIL-%03d", id); clear_dir(p);
}
