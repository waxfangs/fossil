/* FOSSIL - reads the picture: its colours, its patches, where it is light and dark */
#include <stdlib.h>
#include <string.h>
#include "shape.h"

static void blur(float *a, int w, int h, float s)
{
    int r = (int)(s * 3 + 1); float k[40], sum = 0, *t = malloc(sizeof(float) * (w > h ? w : h));
    if (r > 19) r = 19;
    if (!t) return;
    for (int i = -r; i <= r; i++) sum += k[i + r] = expf(-i * i / (2 * s * s));
    for (int i = 0; i <= 2 * r; i++) k[i] /= sum;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) { float v = 0; for (int i = -r; i <= r; i++) { int q = x + i; q = q < 0 ? 0 : q >= w ? w - 1 : q; v += k[i + r] * a[y * w + q]; } t[x] = v; }
        memcpy(a + y * w, t, w * sizeof(float));
    }
    for (int x = 0; x < w; x++) {
        for (int y = 0; y < h; y++) { float v = 0; for (int i = -r; i <= r; i++) { int q = y + i; q = q < 0 ? 0 : q >= h ? h - 1 : q; v += k[i + r] * a[q * w + x]; } t[y] = v; }
        for (int y = 0; y < h; y++) a[y * w + x] = t[y];
    }
    free(t);
}
static int cmpf(const void *a, const void *b) { float x = *(const float *)a, y = *(const float *)b; return x < y ? -1 : x > y; }
static void norm(float *a, int n, float lo, float hi)
{
    float *s = malloc(n * sizeof(float));
    if (!s) return;
    memcpy(s, a, n * sizeof(float)); qsort(s, n, sizeof(float), cmpf);
    float l = s[(int)(lo * (n - 1))], h = s[(int)(hi * (n - 1))];
    free(s);
    for (int i = 0; i < n; i++) { float v = h - l > 1e-4f ? (a[i] - l) / (h - l) : .5f; a[i] = v < 0 ? 0 : v > 1 ? 1 : v; }
}
/* distance to the nearest 1, squared, exact (Felzenszwalb) */
static void edt1(const float *f, float *d, int n)
{
    int v[TN + 1], k = 0; float z[TN + 2];
    v[0] = 0; z[0] = -1e9f; z[1] = 1e9f;
    for (int q = 1; q < n; q++) {
        float s;
        while ((s = ((f[q] + q * q) - (f[v[k]] + v[k] * v[k])) / (2 * q - 2 * v[k])) <= z[k]) k--;
        v[++k] = q; z[k] = s; z[k + 1] = 1e9f;
    }
    k = 0;
    for (int q = 0; q < n; q++) { while (z[k + 1] < q) k++; d[q] = (q - v[k]) * (q - v[k]) + f[v[k]]; }
}
static void edt(const uint8_t *m, int on, float *o)
{
    float a[TN], b[TN];
    for (int y = 0; y < TN; y++) { for (int x = 0; x < TN; x++) a[x] = m[y * TN + x] == on ? 0 : 1e6f; edt1(a, o + y * TN, TN); }
    for (int x = 0; x < TN; x++) { for (int y = 0; y < TN; y++) a[y] = o[y * TN + x]; edt1(a, b, TN); for (int y = 0; y < TN; y++) o[y * TN + x] = sqrtf(b[y]); }
}
static void grow(uint8_t *m, float by, int on) { static float d[TN * TN]; edt(m, on, d); for (int i = 0; i < TN * TN; i++) if (d[i] <= by) m[i] = on; }

static void lab(const float *c, float *o)
{
    float r[3];
    for (int i = 0; i < 3; i++) r[i] = c[i] <= .04045f ? c[i] / 12.92f : powf((c[i] + .055f) / 1.055f, 2.4f);
    float x = (.4124f * r[0] + .3576f * r[1] + .1805f * r[2]) / .9505f, y = .2126f * r[0] + .7152f * r[1] + .0722f * r[2], z = (.0193f * r[0] + .1192f * r[1] + .9505f * r[2]) / 1.089f;
    x = cbrtf(x + .0088f); y = cbrtf(y + .0088f); z = cbrtf(z + .0088f);
    o[0] = 116 * y - 24; o[1] = 500 * (x - y); o[2] = 200 * (y - z);
}

void photo_read(Photo *P, const uint8_t *rgb, int W, int H)
{
    enum { MW = 320 };
    memset(P, 0, sizeof(*P));
    int w = W >= H ? MW : MW * W / H, h = W >= H ? MW * H / W : MW, n = w * h;
    float *c[3], *L = malloc(n * 12); uint8_t *id = malloc(n), *seen = calloc(n, 1); int *st = malloc(n * sizeof(int));
    for (int i = 0; i < 3; i++) c[i] = malloc(n * sizeof(float));
    if (!c[0] || !c[1] || !c[2] || !L || !id || !seen || !st) goto end;
    uint32_t hash = 2166136261u;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        int x0 = x * W / w, x1 = (x + 1) * W / w, y0 = y * H / h, y1 = (y + 1) * H / h, s[3] = { 0, 0, 0 }, m = 0;
        if (x1 <= x0) x1 = x0 + 1;
        if (y1 <= y0) y1 = y0 + 1;
        for (int j = y0; j < y1; j++) for (int i = x0; i < x1; i++, m++) for (int k = 0; k < 3; k++) s[k] += rgb[(j * W + i) * 3 + k];
        for (int k = 0; k < 3; k++) { c[k][y * w + x] = s[k] / (255.f * m); hash = (hash ^ (uint32_t)(s[k] / m)) * 16777619u; }
    }
    P->seed = hash;
    /* light and dark */
    for (int y = 0; y < TN; y++) for (int x = 0; x < TN; x++) {
        float fx = (x + .5f) * w / TN - .5f, fy = (y + .5f) * h / TN - .5f;
        int a = fx < 0 ? 0 : fx > w - 2 ? w - 2 : (int)fx, b = fy < 0 ? 0 : fy > h - 2 ? h - 2 : (int)fy;
        float v = 0; for (int k = 0; k < 3; k++) v += c[k][b * w + a] + c[k][b * w + a + 1] + c[k][(b + 1) * w + a] + c[k][(b + 1) * w + a + 1];
        P->g[y * TN + x] = v / 12;
    }
    blur(P->g, TN, TN, .8f); norm(P->g, TN * TN, .02f, .98f);
    for (int i = 0; i < 24; i++) { float v = 0; int a = i * TN / 24, b = (i + 1) * TN / 24; for (int y = a; y < b; y++) for (int x = 0; x < TN; x++) v += P->g[y * TN + x]; P->row[i] = v / ((b - a) * TN); }
    norm(P->row, 24, 0, 1);
    memcpy(P->hill, P->g, sizeof(P->g)); blur(P->hill, TN, TN, 3.2f);
    { float lo = 9, hi = -9; Rnd q; rnd_seed(&q, P->seed, 17); for (int i = 0; i < TN * TN; i++) { lo = fminf(lo, P->hill[i]); hi = fmaxf(hi, P->hill[i]); }
      if (hi - lo < .02f) { float a = ru(&q, 1.5f, 3), b = ru(&q, 1.5f, 3), c0 = ru(&q, 0, 6), d = ru(&q, 0, 6); for (int i = 0; i < TN * TN; i++) { float u = (i % TN) / 64.f, v = (i / TN) / 64.f; P->hill[i] = sinf(u * a + c0 + sinf(v * b)) + sinf(v * a + d + 1.3f * sinf(u * b + c0)); } }   /* nothing to see: soft waves of its own */
      norm(P->hill, TN * TN, .01f, .99f);
      static int many[257]; memset(many, 0, sizeof(many)); for (int i = 0; i < TN * TN; i++) many[1 + (int)(fminf(1, fmaxf(0, P->hill[i])) * 255)]++;       /* half as it is, half by rank: dark photos get hills too */
      for (int i = 0; i < 256; i++) many[i + 1] += many[i];
      for (int i = 0; i < TN * TN; i++) { float h = fminf(1, fmaxf(0, P->hill[i])); P->hill[i] = .5f * h + .5f * many[(int)(h * 255)] / (TN * TN); } }
    /* its six colours */
    for (int k = 0; k < 3; k++) blur(c[k], w, h, 1.7f);
    for (int i = 0; i < n; i++) { float q[3] = { c[0][i], c[1][i], c[2][i] }; lab(q, L + i * 3); }
    float m[6][3]; Rnd r; rnd_seed(&r, 3, 3);
    memcpy(m[0], L + ri(&r, 0, n) * 3, 12);
    for (int k = 1; k < 6; k++) {                  /* start with colours far from each other */
        double sum = 0, at;
        for (int pass = 0; pass < 2; pass++) {
            at = pass ? rf(&r) * sum : 0;
            for (int i = 0; i < n; i += 5) {
                float best = 1e9f;
                for (int q = 0; q < k; q++) { float d = 0; for (int e = 0; e < 3; e++) { float t = L[i * 3 + e] - m[q][e]; d += t * t; } if (d < best) best = d; }
                if (!pass) sum += best; else if ((at -= best) <= 0 || i + 5 >= n) { memcpy(m[k], L + i * 3, 12); break; }
            }
        }
    }
    double cs[6][3]; int cn[6];
    for (int it = 0; it < 14; it++) {
        double s[6][3]; memset(s, 0, sizeof(s)); memset(cs, 0, sizeof(cs)); memset(cn, 0, sizeof(cn));
        for (int i = 0; i < n; i++) {
            float best = 1e18f; int b = 0;
            for (int q = 0; q < 6; q++) { float d = 0; for (int e = 0; e < 3; e++) { float t = L[i * 3 + e] - m[q][e]; d += t * t; } if (d < best) { best = d; b = q; } }
            id[i] = (uint8_t)b; cn[b]++;
            for (int e = 0; e < 3; e++) { s[b][e] += L[i * 3 + e]; cs[b][e] += c[e][i]; }
        }
        for (int q = 0; q < 6; q++) if (cn[q]) for (int e = 0; e < 3; e++) m[q][e] = (float)(s[q][e] / cn[q]);
    }
    for (int q = 0; q < 6; q++) { P->share[q] = cn[q] / (float)n; for (int e = 0; e < 3; e++) P->pal[q][e] = cn[q] ? (float)(cs[q][e] / cn[q]) : .5f; }
    /* its patches: the biggest, most solid ones become cut-outs */
    struct { float score; int at, area, x0, y0, x1, y1; } best[CUTS], t; int nb = 0;
    for (int i = 0; i < n; i++) {
        if (seen[i]) continue;
        int k = 0, a = 0, col = id[i]; t.at = i; t.x0 = t.y0 = 1 << 20; t.x1 = t.y1 = 0;
        st[k++] = i; seen[i] = 1;
        while (k) {
            int q = st[--k], x = q % w, y = q / w; a++;
            if (x < t.x0) t.x0 = x;
            if (x > t.x1) t.x1 = x;
            if (y < t.y0) t.y0 = y;
            if (y > t.y1) t.y1 = y;
#define TRY(o, ok) if ((ok) && !seen[q + (o)] && id[q + (o)] == col) { seen[q + (o)] = 1; st[k++] = q + (o); }
            TRY(-1, x) TRY(1, x < w - 1) TRY(-w, y) TRY(w, y < h - 1)
        }
        int bw = t.x1 - t.x0 + 1, bh = t.y1 - t.y0 + 1;
        if (a < 450 || bw < 12 || bh < 12) continue;
        float full = a / ((float)bw * bh);
        t.area = a; t.score = sqrtf(a) * full * (full * 3 < 1 ? full * 3 : 1);
        if (nb == CUTS && best[nb - 1].score >= t.score) continue;
        int j = nb < CUTS ? nb++ : CUTS - 1;
        while (j > 0 && best[j - 1].score < t.score) { best[j] = best[j - 1]; j--; }
        best[j] = t;
    }
    static uint8_t mask[TN * TN]; static float soft[TN * TN], out[TN * TN], in[TN * TN];
    for (int b = 0; b < nb && P->nc < CUTS; b++) {
        /* fill it once more, this time into a small picture */
        memset(seen, 0, n); int k = 0, col = id[best[b].at]; st[k++] = best[b].at; seen[best[b].at] = 1;
        while (k) { int q = st[--k], x = q % w, y = q / w; TRY(-1, x) TRY(1, x < w - 1) TRY(-w, y) TRY(w, y < h - 1) }
        int bw = best[b].x1 - best[b].x0 + 1, bh = best[b].y1 - best[b].y0 + 1; float s = (float)(TN - 18) / (bw > bh ? bw : bh);
        for (int y = 0; y < TN; y++) for (int x = 0; x < TN; x++) {
            int u = (int)floorf(best[b].x0 + bw / 2.f + (x + .5f - TN / 2) / s), v = (int)floorf(best[b].y0 + bh / 2.f + (y + .5f - TN / 2) / s);
            soft[y * TN + x] = u >= best[b].x0 && u <= best[b].x1 && v >= best[b].y0 && v <= best[b].y1 && seen[v * w + u];
        }
        blur(soft, TN, TN, 2.6f);
        int area = 0;
        for (int i = 0; i < TN * TN; i++) mask[i] = soft[i] > .5f;
        grow(mask, 5.5f, 1); grow(mask, 12, 0); grow(mask, 6.5f, 1);          /* holes close, thin bits go, the rest comes back rounded */
        for (int i = 0; i < TN * TN; i++) area += mask[i];
        if (area < 900 || area > TN * TN * 9 / 10) continue;
        edt(mask, 1, out); edt(mask, 0, in);
        for (int i = 0; i < TN * TN; i++) P->tex[P->nc][i] = (out[i] - in[i]) * 2 / (TN - 1);
        P->nc++;
    }
    /* a picture with nothing in it still gets a few shapes, from its own number */
    rnd_seed(&r, P->seed, 9);
    while (P->nc < 3) {
        float a = ru(&r, 0, 6), b = ru(&r, .1f, .28f), e = ru(&r, .05f, .16f); int f1 = ri(&r, 2, 5), f2 = ri(&r, 5, 9);
        for (int y = 0; y < TN; y++) for (int x = 0; x < TN; x++) { float u = (x - 63.5f) / 63.5f, v = (y - 63.5f) / 63.5f, q = atan2f(v, u); P->tex[P->nc][y * TN + x] = (hypotf(u, v) - (.62f + b * sinf(q * f1 + a) + e * sinf(q * f2))) * .7f; }
        P->nc++;
    }
    memcpy(P->tex[P->nc], P->g, sizeof(P->g));
    blur(P->tex[P->nc], TN, TN, 5);
    for (int i = 0; i < TN * TN; i++) P->tex[P->nc][i] -= .5f;
end:
    for (int i = 0; i < 3; i++) free(c[i]);
    free(L); free(id); free(seen); free(st);
}
