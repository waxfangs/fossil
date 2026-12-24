/* FOSSIL - the song file (see song.h). Lengths are in tenths of a millimetre, the middle of the plate is 0 0:
 *
 *   fossil-song 1
 *   number 12
 *   way MELT
 *   height 824
 *   slices 82
 *   5 t 1 0 -14 303 12 5 3 2 1 0 0 0 t 2 180 40 61 ... o -305 303      one line a slice, every millimetre:
 *   ...                                                                its height, its towers, its outline
 *   end
 *
 * t  a tower: its number (it keeps that on its way up), where its middle is (x y), how wide (the radius of a circle just as big),
 *    and how bumpy its edge is: 8 numbers, 0 to 99, from slow bends to small teeth
 * o  what you'd see from the front: from x to x, as often as there's a gap */
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include "song.h"

#define PTS 128
typedef struct { float x, y, r; int bump[8], id; } Tower;
typedef struct { char *b; int n, cap; } Text;
static void add(Text *t, const char *f, ...) __attribute__((format(printf, 2, 3)));
static void add(Text *t, const char *f, ...) { va_list a; va_start(a, f); if (t->n < t->cap) t->n += vsnprintf(t->b + t->n, (size_t)(t->cap - t->n), f, a); va_end(a); }

/* walks round the outside of patch `me`, starting at its first dot, and measures it */
static int measure(const int16_t *who, int me, int x0, int y0, Tower *t)
{
    static float px[GN * GN], py[GN * GN]; static const int DX[4] = { 1, 0, -1, 0 }, DY[4] = { 0, 1, 0, -1 }; int n = 0, x = x0, y = y0, d = 0;
#define IS_(X, Y) ((X) >= 0 && (Y) >= 0 && (X) < GN && (Y) < GN && who[(Y) * GN + (X)] == me)
    do {                                                  /* along the sides of the dots, the patch on the right hand; the middles of the sides make the line */
        if (n == GN * GN) return 0;
        px[n] = x + DX[d] * .5f; py[n] = y + DY[d] * .5f; n++; x += DX[d]; y += DY[d];
        static const int AX[4] = { 0, -1, -1, 0 }, AY[4] = { 0, 0, -1, -1 };                 /* the dot ahead on the right, for each direction; the left one is the next one back */
        int r = IS_(x + AX[d], y + AY[d]), l = IS_(x + AX[(d + 3) & 3], y + AY[(d + 3) & 3]);
        if (!r) d = (d + 1) & 3; else if (l) d = (d + 3) & 3;
    } while (x != x0 || y != y0 || d != 0);
    double a = 0, sx = 0, sy = 0, len = 0;
    for (int i = 0; i < n; i++) { int j = i + 1 < n ? i + 1 : 0; double k = (double)px[i] * py[j] - (double)px[j] * py[i]; a += k; sx += k * (px[i] + px[j]); sy += k * (py[i] + py[j]); len += hypotf(px[j] - px[i], py[j] - py[i]); }
    if (a < 8 || len <= 0) return 0;
    t->x = (float)(sx / (3 * a)); t->y = (float)(sy / (3 * a)); t->r = (float)sqrt(a / (2 * M_PI));
    /* the same number of points for every line, evenly spaced; then how much of each wave is in it */
    float qx[PTS], qy[PTS]; double at = 0; int i = 0;
    for (int k = 0; k < PTS; k++) {
        double want = len * k / PTS, s; int j;
        for (;;) { j = i + 1 < n ? i + 1 : 0; s = hypotf(px[j] - px[i], py[j] - py[i]); if (at + s >= want || i + 1 >= n) break; at += s; i++; }
        float f = s > 0 ? (float)((want - at) / s) : 0; if (f > 1) f = 1;
        qx[k] = px[i] + (px[j] - px[i]) * f - t->x; qy[k] = py[i] + (py[j] - py[i]) * f - t->y;
    }
    float f[2][11];
    for (int k = 1; k <= 9; k++) for (int s = 0; s < 2; s++) {
        float re = 0, im = 0, w = (s ? -k : k) * (float)(2 * M_PI / PTS);
        for (int j = 0; j < PTS; j++) { float c = cosf(w * j), e = sinf(w * j); re += qx[j] * c + qy[j] * e; im += qy[j] * c - qx[j] * e; }
        f[s][k] = sqrtf(re * re + im * im);
    }
    float whole = f[0][1] > f[1][1] ? f[0][1] : f[1][1];
    for (int k = 0; k < 8; k++) { int v = whole > 0 ? (int)((f[0][k + 2] + f[1][k + 2]) / whole * 100 + .5f) : 0; t->bump[k] = v > 99 ? 99 : v; }
    return 1;
}
static int wider(const void *a, const void *b) { float d = ((const Tower *)b)->r - ((const Tower *)a)->r; return d > 0 ? 1 : d < 0 ? -1 : 0; }

int song_make(const Grid *g, const Thing *thing, int way, int id, char *out, int cap)
{
    static const char *WAY[WAYS] = { "LIFT", "SLICE", "PIECES", "FOLD", "MELT" };
    Text t = { out, 0, cap }; int16_t *who = malloc(GN * GN * 2); int *st = malloc(GN * GN * sizeof(int)), n = (int)(thing->top + .001f), next = 1, nwas = 0; Tower was[SONG_TOWERS];
    if (!who || !st || n < 1) { free(who); free(st); return 0; }
    if (n > g->nz / 2) n = g->nz / 2;
    add(&t, "fossil-song 1\nnumber %d\nway %s\nheight %d\nslices %d\n", id, WAY[way < 0 || way >= WAYS ? 0 : way], (int)(thing->top * 10 + .5f), n);
    for (int z = 0; z < n; z++) {
        const uint8_t *o = g->o + (size_t)(z * 2 + 1) * GN * GN; Tower T[64]; int m = 0, patch = 0; uint8_t seen[GN + 1] = { 0 };
        memset(who, 0, GN * GN * 2);
        for (int s = 0; s < GN * GN; s++) if (o[s] >= 128) {
            seen[s % GN] = 1;
            if (who[s] || patch > 30000) continue;
            int k = 0, cnt = 0; patch++; st[k++] = s; who[s] = (int16_t)patch;
            while (k) { int q = st[--k], x = q % GN, y = q / GN; cnt++;
#define GO(Q) if (!who[Q] && o[Q] >= 128) { who[Q] = (int16_t)patch; st[k++] = Q; }
                if (x) GO(q - 1)
                if (x < GN - 1) GO(q + 1)
                if (y) GO(q - GN)
                if (y < GN - 1) GO(q + GN)
            }
            if (cnt >= 16 && m < 64 && measure(who, patch, s % GN, s / GN, T + m)) m++;          /* smaller than 2 x 2 mm isn't a tower */
        }
        qsort(T, (size_t)m, sizeof(Tower), wider);
        if (m > SONG_TOWERS) m = SONG_TOWERS;
        /* each tower goes on with the nearest one of the slice below, or it's a new one */
        int used[SONG_TOWERS] = { 0 };
        for (int i = 0; i < m; i++) T[i].id = 0;
        for (;;) {
            int a = -1, b = -1; float best = 1e9f;
            for (int i = 0; i < m; i++) if (!T[i].id) for (int j = 0; j < nwas; j++) if (!used[j]) { float d = hypotf(T[i].x - was[j].x, T[i].y - was[j].y); if (d < best && d < (T[i].r > was[j].r ? T[i].r : was[j].r) + 2) { best = d; a = i; b = j; } }
            if (a < 0) break;
            T[a].id = was[b].id; used[b] = 1;
        }
        for (int i = 0; i < m; i++) if (!T[i].id) T[i].id = next++;
        add(&t, "%d", z * 10 + 5);
        for (int i = 0; i < m; i++) {
            add(&t, " t %d %d %d %d", T[i].id, (int)lroundf((T[i].x - GN * .5f) * GH * 10), (int)lroundf((T[i].y - GN * .5f) * GH * 10), (int)lroundf(T[i].r * GH * 10));
            for (int k = 0; k < 8; k++) add(&t, " %d", T[i].bump[k]);
        }
        for (int x = 0; x < GN; ) { if (!seen[x]) { x++; continue; } int a = x; while (x < GN && (seen[x] || seen[x + 1])) x++; add(&t, " o %d %d", (int)((a - GN * .5f) * GH * 10), (int)((x - GN * .5f) * GH * 10)); }
        add(&t, "\n");
        memcpy(was, T, (size_t)m * sizeof(Tower)); nwas = m;
    }
    add(&t, "end\n");
    free(who); free(st);
    return t.n < cap ? t.n : 0;
}
