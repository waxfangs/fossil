/* a camera made of picture files. SHOW is a list: "seconds file.ppm", each shown from that moment on, 20 a second, with fresh grain */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../cam.h"
#include "../par.h"
static uint8_t *raw, *p; static int n, W, H, at = -1; static double t0, next; static struct { double t; char f[200]; } L[500];
int cam_start(int w, int h) {
    W = w; H = h; p = malloc((size_t)w * h * 4); raw = malloc((size_t)w * h * 3);
    FILE *f = fopen(getenv("SHOW"), "r");
    while (f && n < 500 && fscanf(f, "%lf %199s", &L[n].t, L[n].f) == 2) n++;
    if (f) fclose(f);
    t0 = now_s(); return 1;
}
void cam_want(int on, int s) { (void)on; (void)s; }
void cam_hold(int h) { (void)h; }
void cam_turn(int b) { (void)b; }
static int due(void) { int k = -1; for (int i = 0; i < n; i++) if (now_s() - t0 >= L[i].t) k = i; return k; }
void cam_info(CamInfo *o) { memset(o, 0, sizeof(*o)); o->found = o->live = due() >= 0; strcpy(o->name, "HD USB Camera"); }
int cam_frame(const uint8_t **r)
{
    int k = due();
    if (k < 0 || now_s() < next) return 0;
    next = now_s() + .05;
    if (k != at) { at = k; FILE *f = fopen(L[k].f, "rb"); if (!f) return 0; fseek(f, -(long)W * H * 3, SEEK_END); if (fread(raw, W * 3, H, f) != (size_t)H) { fclose(f); return 0; } fclose(f); }
    static unsigned s = 1;
    for (int i = 0; i < W * H; i++) { s = s * 1664525 + 1013904223; int g = (int)(s >> 29) - 3; for (int c = 0; c < 3; c++) { int v = raw[i * 3 + c] + g; p[i * 4 + c] = v < 0 ? 0 : v > 255 ? 255 : v; } }
    *r = p; return 1;
}
void cam_stats(char *b, int m) { snprintf(b, m, "pretend"); }
void cam_stop(void) {}
