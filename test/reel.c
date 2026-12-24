/* pictures of every way at every moment, without the app around it: ./reel photo.ppm way seed out */
#include <stdio.h>
#include <stdlib.h>
#include "../show.h"
static uint32_t scr[SW * SH], in[SW * SH];
static void save(const char *d, int n) { char q[200]; snprintf(q, sizeof(q), "%s-%02d.ppm", d, n); FILE *f = fopen(q, "wb"); fprintf(f, "P6 %d %d 255\n", SW, SH); for (int i = 0; i < SW * SH; i++) { fputc(px[i] >> 16, f); fputc(px[i] >> 8, f); fputc(px[i], f); } fclose(f); }
int main(int c, char **v)
{
    (void)c; px = scr; FILE *f = fopen(v[1], "rb"); int w, h, way = atoi(v[2]), n = 0; if (!f || fscanf(f, "P6 %d %d 255", &w, &h) != 2) return 1;
    fgetc(f); uint8_t *p = malloc(w * h * 3); if (fread(p, w * 3, h, f) != (size_t)h) return 1;
    for (int i = 0; i < SW * SH; i++) in[i] = 0xff000000u | p[i * 3] << 16 | p[i * 3 + 1] << 8 | p[i * 3 + 2];
    static Photo F; photo_read(&F, p, w, h); Work W = { 0 }; Grid g; Thing T; if (!engine_make(&F, way, atoi(v[3]), &W, &g, &T)) return 1;
    double t0 = now_s(); show_photo(way, in, fold_sides((uint32_t)atoi(v[3]))); printf("prep %.2f s\n", now_s() - t0);
    static const double A[] = { .1, .7, 1.6, 2.6 }, S[] = { .5, 1.1, 1.8, 2.3 };
    double most = 0;
#define TIMED(x) do { double a_ = now_s(); x; a_ = now_s() - a_; if (a_ > most) most = a_; } while (0)
    for (int i = 0; i < 4; i++) { TIMED(show_form(A[i], -1)); save(v[4], n++); }
    printf("form, slowest %.1f ms\n", most * 1000); t0 = now_s(); if (!show_object(&g, &T)) return 1;
    printf("object %.2f s\n", now_s() - t0); show_form(3.2, 0); most = 0;
    for (int i = 0; i < 4; i++) { TIMED(show_form(3.2 + S[i], S[i])); save(v[4], n++); }
    printf("arrives, slowest %.1f ms\n", most * 1000); most = 0;
    for (int i = 0; i < 3; i++) { TIMED(show_make(1.5 + i * 2, .15f + i * .3f)); save(v[4], n++); }
    printf("making, slowest %.1f ms\n", most * 1000);
    eye_start(.5f); for (int i = 0; i < 8; i++) show_view(!i);
    save(v[4], n++);
    return 0;
}
