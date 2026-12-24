/* flying round and through an object, with the pictures and the time each took: ./flight photo.ppm way seed out */
#include <stdio.h>
#include <stdlib.h>
#include "../show.h"
static uint32_t scr[SW * SH], in[SW * SH]; static int shot; static double most;
static void save(const char *d) { char q[200]; snprintf(q, sizeof(q), "%s-%02d.ppm", d, shot++); FILE *f = fopen(q, "wb"); fprintf(f, "P6 %d %d 255\n", SW, SH); for (int i = 0; i < SW * SH; i++) { fputc(px[i] >> 16, f); fputc(px[i] >> 8, f); fputc(px[i], f); } fclose(f); }
static void go(const char *d, float s, float lx, float ly, float rx, float ry, float up)
{
    float l[2] = { lx, ly }, r[2] = { rx, ry };
    for (float t = 0; t < s; t += 1 / 30.f) { eye_move(1 / 30.f, l, r, up); double a = now_s(); show_view(1); a = now_s() - a; if (a > most) most = a; }
    save(d);
}
int main(int c, char **v)
{
    (void)c; px = scr; FILE *f = fopen(v[1], "rb"); int w, h, way = atoi(v[2]); if (!f || fscanf(f, "P6 %d %d 255", &w, &h) != 2) return 1;
    fgetc(f); uint8_t *p = malloc(w * h * 3); if (fread(p, w * 3, h, f) != (size_t)h) return 1;
    for (int i = 0; i < SW * SH; i++) in[i] = 0xff000000u | p[i * 3] << 16 | p[i * 3 + 1] << 8 | p[i * 3 + 2];
    static Photo F; photo_read(&F, p, w, h); Work W = { 0 }; Grid g; Thing T; if (!engine_make(&F, way, atoi(v[3]), &W, &g, &T)) return 1;
    show_photo(way, in, fold_sides((uint32_t)atoi(v[3]))); show_object(&g, &T); printf("%s\n", T.body);
    eye_start(.5f); show_view(1); save(v[4]); go(v[4], 1, 0, -1, 0, 0, 0); go(v[4], .8f, .5f, .8f, 0, -1, 0); go(v[4], .5f, 0, 0, 0, 1, 0);
    eye_start(.5f + 1.2f); eye_fly(1); go(v[4], 1, 0, 0, 0, 0, 0);
    for (int i = 0; i < 6; i++) go(v[4], .8f, 0, -1, 0, 0, 0);
    go(v[4], 1, 0, 0, 1, 0, 0); go(v[4], 1.2f, 0, -1, .1f, -.3f, 0); go(v[4], 2, 0, 0, 1, .5f, 0); eye_fly(0); go(v[4], .45f, 0, 0, 0, 0, 0); go(v[4], .8f, 0, 0, 0, 0, 0);
    printf("slowest %.1f ms\n", most * 1000);
    return 0;
}
