/* many objects at a glance: ./sheet out.ppm columns first_seed picture.ppm ...   One row per way and picture (WAY=3: only that way), as the table shows them */
#include <stdio.h>
#include <stdlib.h>
#include "../look.h"
#include "../mesh.h"
static uint32_t scr[SW * SH];
int main(int c, char **v)
{
    enum { TW = 324, TH = 405 }; int cols = atoi(v[2]), s0 = atoi(v[3]), np = c - 4, only = getenv("WAY") ? atoi(getenv("WAY")) : -1, rows = (only < 0 ? WAYS : 1) * np, row = 0; uint8_t *o = calloc((size_t)cols * TW * rows * TH, 3); px = scr;
    for (int way = 0; way < WAYS; way++) for (int a = 4; a < c && (only < 0 || way == only); a++, row++) {
        FILE *f = fopen(v[a], "rb"); int w, h; if (!f || fscanf(f, "P6 %d %d 255", &w, &h) != 2) return 1;
        fgetc(f); uint8_t *p = malloc(w * h * 3); if (fread(p, w * 3, h, f) != (size_t)h) return 1;
        fclose(f); static Photo F; photo_read(&F, p, w, h); free(p);
        for (int s = 0; s < cols; s++) {
            Work W = { 0 }; Grid g; Thing t; Model m; Ink k; if (!engine_make(&F, way, s0 + s, &W, &g, &t)) continue;
            if (!model_make(&m, &g, 2, 0, 1)) return 1;
            printf("%d,%d %s, %s, %.0f mm, supports %d\n", row, s, t.body, t.rules, t.top, t.v.spots);
            View vw = { .5f, .25f, 585 / (t.top * .97f + 34), SW / 2.f, 380, t.top / 2, 0, 0 }; vw.zoom = 3.95f; vw.cy = 645 - t.top * .5f * vw.zoom * .97f;
            ink_make(&k, t.col, t.cut, t.cuts, 0); ground_draw(&m, &vw, RGB(0xf6f1ea), NULL, 0, 0, 1); model_draw(&m, &vw, &k, L_PLAIN, -1, 1e6f, NULL);
            int Hh = 720, Ww = Hh * TW / TH, x0 = SW / 2 - Ww / 2 + 14, y0 = 24;
            for (int y = 0; y < TH; y++) for (int x = 0; x < TW; x++) for (int e = 0; e < 3; e++) { unsigned q = 0, n = 0; for (int b = y0 + y * Hh / TH; b < y0 + (y + 1) * Hh / TH; b++) for (int d = x0 + x * Ww / TW; d < x0 + (x + 1) * Ww / TW; d++, n++) q += scr[b * SW + d] >> (16 - 8 * e) & 255; o[(((size_t)row * TH + y) * cols * TW + s * TW + x) * 3 + e] = (uint8_t)(q / n); }
            model_free(&m); free(g.o);
        }
    }
    FILE *f = fopen(v[1], "wb"); fprintf(f, "P6 %d %d 255\n", cols * TW, rows * TH); fwrite(o, 3, (size_t)cols * TW * rows * TH, f); fclose(f);
    return 0;
}
