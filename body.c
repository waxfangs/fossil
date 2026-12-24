/* FOSSIL - thinks up shapes. Every way has its own: LIFT heights, SLICE forms and cuts, PIECES two big forms to break, FOLD a mirror, MELT flowing columns.
 * Most objects also get one rule that bends the whole of it */
#include <stdio.h>
#include <string.h>
#include "shape.h"

typedef struct { float m[9]; } Mat;
static const Mat ID = { { 1, 0, 0, 0, 1, 0, 0, 0, 1 } };
static Mat rz(float a) { float c = cosf(a), s = sinf(a); return (Mat){ { c, -s, 0, s, c, 0, 0, 0, 1 } }; }
static Mat rx(float a) { float c = cosf(a), s = sinf(a); return (Mat){ { 1, 0, 0, 0, c, -s, 0, s, c } }; }
static Mat ry(float a) { float c = cosf(a), s = sinf(a); return (Mat){ { c, 0, s, 0, 1, 0, -s, 0, c } }; }
static Mat mm(Mat a, Mat b) { Mat o; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) o.m[i * 3 + j] = a.m[i * 3] * b.m[j] + a.m[i * 3 + 1] * b.m[3 + j] + a.m[i * 3 + 2] * b.m[6 + j]; return o; }
static float len3(const float *d) { return sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]); }
static void unit(float *d) { float l = len3(d) + 1e-9f; d[0] /= l; d[1] /= l; d[2] /= l; }
/* up points along d */
static Mat toward(float x, float y, float z)
{
    float d[3] = { x, y, z }; unit(d);
    if (d[2] < -.9999f) return rx((float)M_PI);
    float vx = -d[1], vy = d[0], k = 1 / (1 + d[2]);
    return (Mat){ { 1 - vy * vy * k, vx * vy * k, vy, vx * vy * k, 1 - vx * vx * k, -vx, -vy, vx, 1 - (vx * vx + vy * vy) * k } };
}
typedef struct { Prim *p; int n; } List;
static void put(List *L, int type, int away, float x, float y, float z, Mat R, float a, float b, float c, float d, float e)
{
    if (L->n >= MAX_PRIM) return;
    float *f = L->p[L->n++].f;
    f[0] = type; f[1] = away; f[2] = 0; f[3] = x; f[4] = y; f[5] = z;
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) f[6 + i * 3 + j] = R.m[j * 3 + i];
    f[15] = a; f[16] = b; f[17] = c; f[18] = d; f[19] = e;
}
#define U(a, b) ru(r, a, b)
#define I(a, b) ri(r, a, b)
#define TAU 6.2831853f



/* ---------- LIFT: the picture itself stands up. Bright rises high, dark stays low ---------- */

static float hill(const Photo *F, float u, float v)      /* u, v: -1..1 across the round part of the picture that rises */
{
    int tx = (int)((u * .46f + .5f) * (TN - 1)), ty = (int)((.5f - v * .46f) * (TN - 1)); float g = 0; int n = 0;
    for (int b = -4; b <= 4; b += 2) for (int a = -4; a <= 4; a += 2) { int x = tx + a, y = ty + b; if (x < 0 || y < 0 || x >= TN || y >= TN) continue; g += F->hill[y * TN + x]; n++; }
    return g / n;
}
static const char *rise(List *L, Rnd *r, const Photo *F, float H)
{
    static const char *N[6] = { "columns", "domes", "blocks", "spires", "terraces", "mountain" };
    int kind = I(0, 6), round_ = rf(r) < .4f, sq = rf(r) < .55f; H = H * U(.36f, .66f); float R = sq ? U(38, 43) : U(43, 47), p = U(1.3f, 2.4f), cx = U(-10, 10), cy = U(-8, 8), ph = U(0, 1), cell = U(7, 10.5f), mid = U(.2f, .5f), most = .1f, steep = kind >= 4 ? U(1.1f, 2.1f) : p, sink = kind >= 4 ? U(.35f, .8f) : mid;
    for (int j = -8; j <= 8; j++) for (int i = -8; i <= 8; i++) { float u = i / 8.f, v = j / 8.f, q = u * u + v * v, a = q; if (q > 1) continue; if (kind < 4 && !round_) a = (u - cx / R) * (u - cx / R) + (v - cy / R) * (v - cy / R); most = fmaxf(most, powf(hill(F, u, v), steep) * (1 - sink * a)); }
    H *= fminf(1 / most, 2.6f);                          /* the highest place is as high as it should be, also when the bright part lies at the edge */
    if (kind >= 4) {                                     /* a landscape, smooth or in steps */
        put(L, HILL, 0, 0, 0, 0, rz(U(0, TAU)), R, H, steep, kind == 4 ? I(5, 10) : 0, sq ? -sink * .5f : sink);
        if (sq) L->p[L->n - 1].f[6] = L->p[L->n - 1].f[10] = 1, L->p[L->n - 1].f[7] = L->p[L->n - 1].f[9] = 0;
        return N[kind];
    }
    if (sq) { round_ = 0; put(L, BOX, 0, 0, 0, 2.5f, ID, R + 5, R + 5, 2.7f, .5f, 0); }
    else put(L, CYL, 0, 0, 0, 2.5f, ID, R + 4, R + 3, 2.7f, 0, 0);
    for (int j = -7; j <= 7; j++) for (int i = -7; i <= 7; i++) {
        float x = (i + (j & 1) * .5f) * cell, y = j * cell * .866f, a = ph;
        if (round_) {                                    /* the same, but in rings round the middle */
            if (j < 0 || i < -5) continue;
            int m = j ? j * 6 : 1, k = i + 5; if (j > 6 || (k && !j)) continue;
            for (; k < m; k += 12) {
                a = TAU * k / m + ph; x = cosf(a) * j * cell; y = sinf(a) * j * cell; if (j * cell > R) break;
                float h = H * (.10f + .9f * powf(hill(F, x / R, y / R), p) * (1 - mid * (x * x + y * y) / (R * R)));
                if (kind == 1) { put(L, CYL, 0, x, y, h / 2, ID, cell * .62f, cell * .54f, h / 2, 0, 0); put(L, ELL, 0, x, y, h, ID, cell * .54f, cell * .54f, cell * .5f, 0, 0); }
                else if (kind == 3) { put(L, CYL, 0, x, y, h / 2, ID, cell * .60f, cell * .52f, h / 2, 0, 0); put(L, CYL, 0, x, y, h + cell * .7f, ID, cell * .60f, 1.2f, cell * .72f, 0, 0); }
                else put(L, BOX, 0, x, y, h / 2, rz(a), cell * .54f, fmaxf(cell * .54f, j ? j * cell * TAU / m * .53f : 0), h / 2, .5f, 0);
            }
            continue;
        }
        float d = sq ? fmaxf(fabsf(x), fabsf(y)) : hypotf(x, y); if (d > R) continue;
        float g = hill(F, x / R, y / R), away = hypotf(x - cx, y - cy) / R, h = H * (.10f + .9f * powf(g, p) * (1 - mid * away * away));
        if (kind == 0) put(L, STAR, 0, x, y, h / 2, rz(ph), 6, cell * .64f, .93f, h / 2, 0);
        if (kind == 1) { put(L, CYL, 0, x, y, h / 2, ID, cell * .62f, cell * .54f, h / 2, 0, 0); put(L, ELL, 0, x, y, h, ID, cell * .54f, cell * .54f, cell * .5f, 0, 0); }
        if (kind == 2) put(L, BOX, 0, x, y, h / 2, rz(ph + g * 1.2f), cell * .56f, cell * .56f, h / 2, .4f, 0);
        if (kind == 3) { put(L, STAR, 0, x, y, h / 2, rz(ph), 6, cell * .62f, .93f, h / 2, 0); put(L, CYL, 0, x, y, h + cell * .6f, ID, cell * .60f, 1.2f, cell * .62f, 0, 0); }
    }
    return N[kind];
}

/* ---------- SLICE: a big form, cut into slices that all hang on to a spine ---------- */

/* a patch of the picture standing up: turned so its long side is up. mid: how high its middle line reaches, -1..1 */
static Mat stand(const Photo *F, int k, float a, float *lo, float *hi)
{
    const float *t = F->tex[k]; int x0 = TN, x1 = 0, y0 = TN, y1 = 0;
    for (int y = 0; y < TN; y++) for (int x = 0; x < TN; x++) if (t[y * TN + x] < 0) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
    int side = x1 - x0 > y1 - y0; *lo = 1; *hi = -1;
    for (int i = 0; i < TN; i++) { int in = side ? t[TN / 2 * TN + i] < -.08f : t[(TN - 1 - i) * TN + TN / 2] < -.08f; float v = 2.f * i / (TN - 1) - 1; if (in) { if (v < *lo) *lo = v; if (v > *hi) *hi = v; } }
    if (*hi < *lo) *lo = *hi = 0;
    return side ? mm(rz(a), ry(-1.5708f)) : rz(a);
}
static const char *sheets(List *L, Rnd *r, const Photo *F, float H)
{
    static const char *N[6] = { "stack", "profile", "cloud", "gate", "wave", "twins" };
    int form = I(0, 6), cut = rf(r) < .6f ? 0 : I(1, 4), nc = 0; H *= 1.06f; float c[24][4], a = U(0, TAU), z = 0, x = 0, y = 0;      /* c: the spine, point by point, and how thick */
#define SPINE(X, Y, Z, R) do { if (nc < 24) { c[nc][0] = X; c[nc][1] = Y; c[nc][2] = Z; c[nc][3] = R; nc++; } } while (0)
    SPINE(0, 0, 3, 9);
    if (form == 0) for (int i = 0, n = I(3, 6); i < n; i++) {         /* forms on top of each other, as wide as the picture is bright there */
        float k = F->row[(i * 7 + 3) % 24], h = H / n * U(.8f, 1.25f), w = (i ? 14 : 22) + 18 * k; int f = I(0, 6);
        SPINE(x, y, z + 2, 9);
        if (f == 0) put(L, ELL, 0, x, y, z + h * .55f, ID, w, w * U(.6f, 1), h * .72f, 0, 0);
        if (f == 1) put(L, CYL, 0, x, y, z + h / 2, ID, w * .5f, w * 1.1f, h / 2 + 2, 0, 0);
        if (f == 2) put(L, CYL, 0, x, y, z + h / 2, ID, w * 1.1f, w * .45f, h / 2 + 2, 0, 0);
        if (f == 3) put(L, CUT, 0, x, y, z + h / 2, mm(rz(U(0, TAU)), rx((float)M_PI / 2)), I(0, F->nc), w * 1.35f, h / 2 + 1, 0, 0);
        if (f == 4) { put(L, TOR, 0, x, y, z + w * .75f, mm(rz(a + 1.57f), rx((float)M_PI / 2)), w * .8f, 9, 0, 0, 0); h = w * 1.2f; }
        if (f == 5) put(L, BOX, 0, x, y, z + h / 2, mm(rz(U(0, TAU)), rx(U(-.3f, .3f))), w, w * .7f, h / 2 + 2, 2, 0);
        z += h; SPINE(x, y, z - 2, 8); x += U(-11, 11); y += U(-9, 9);
    }
    if (form == 1) {                                     /* the outline of something in the picture, standing up, very thick */
        int k = I(0, F->nc); float s = H * .56f, b = U(-.5f, .5f), d = U(15, 25), lo, hi, lo2, hi2; Mat q = stand(F, k, a, &lo, &hi), q2 = stand(F, (k + 1) % F->nc, a + b, &lo2, &hi2);
        put(L, CUT, 0, 0, 0, s * .9f, q, k, s, d, 0, 0); put(L, CUT, 0, 0, 0, s * .6f, q2, (k + 1) % F->nc, s * .68f, d * .75f, 0, 0);
        put(L, CYL, 0, 0, 0, H * .17f, ID, 25, 9, H * .17f, 0, 0); a += 1.571f + (rf(r) < .4f ? U(-.6f, .6f) : 0);
        SPINE(0, 0, H * .22f, 8.5f); if (hi > -.3f) SPINE(0, 0, fmaxf(H * .24f, s * (.9f + hi) - 9), 6.5f);
        z = H;
    }
    if (form == 2) for (int i = 0, n = I(5, 9); i < n; i++) {         /* round forms, one growing out of the other */
        float w = U(13, 25) * (1.15f - .45f * i / n) * (.8f + .4f * F->row[(i * 5 + 1) % 24]), up = i ? w * .75f : w * .5f;
        z += up; put(L, ELL, 0, x, y, z, ID, w * 1.1f, w * U(.8f, 1.1f), w, 0, 0); SPINE(x, y, z, 8.5f);
        if (z > H * .9f) break;
        float t = U(0, TAU); x = x * .5f + cosf(t) * w * .6f; y = y * .5f + sinf(t) * w * .6f; z += w * .25f;
    }
    if (form == 3) {                                     /* a ring you could walk through, and what stands on it */
        float R = H * U(.27f, .34f), t = U(10, 14); Mat q = mm(rz(a), rx((float)M_PI / 2)); z = R + 5;
        put(L, TOR, 0, 0, 0, z, q, R, t, 0, 0, 0); put(L, CYL, 0, 0, 0, 5, ID, 27, 15, 7, 0, 0);
        nc = 0; for (int i = 0; i <= 20; i++) { float e = 1.571f + TAU * i / 20; SPINE(cosf(a) * cosf(e) * R, sinf(a) * cosf(e) * R, z + sinf(e) * R, 7.5f); }
        float s = H - 2 * R; if (s > 12) { z += R + t * .5f; put(L, CUT, 0, 0, 0, z + s * .4f, rz(a), I(0, F->nc), s * .62f, U(9, 15), 0, 0); SPINE(0, 0, z + s * .3f, 6.5f); }
        a += 1.571f; z = H;
    }
    if (form == 4) {                                     /* a horn that leans over like a wave */
        float t = U(0, TAU), bend = U(18, 34), w = U(20, 27), x0 = 0, y0 = 0, z0 = 3; x = -cosf(t) * bend * .5f; y = -sinf(t) * bend * .5f; nc = 0;
        for (int i = 0; i <= 9; i++) {
            float k = i / 9.f, u = bend * (1.35f * k * k - .5f + .25f * sinf(k * 5)), R = w * (1 - .7f * k) * (.85f + .3f * F->row[i * 2]); x = cosf(t) * u; y = sinf(t) * u; z = 3 + (H - 14) * k;
            if (i) { float d[3] = { x - x0, y - y0, z - z0 }; put(L, CAP, 0, x0, y0, z0, toward(d[0], d[1], d[2]), R * 1.08f, R, len3(d), 0, 0); }
            if (i < 8) SPINE(x, y, z, fmaxf(5.5f, 9 - 4 * k));
            x0 = x; y0 = y; z0 = z;
        }
        put(L, CUT, 0, x, y, z - 2, mm(rz(t), ry(.5f)), I(0, F->nc), U(17, 25), U(6, 9), 0, 0);       /* its crest */
        a = t + 1.571f + U(-.4f, .4f);
    }
    if (form == 5) {                                     /* two, back to back, joined halfway */
        float d = U(13, 19), ca = cosf(a), sa = sinf(a); nc = 0;
        for (int e = -1; e <= 1; e += 2) {
            float h = H * (e < 0 ? 1 : U(.55f, .85f)), w = U(13, 19); int m = I(3, 5);
            for (int i = 0; i < m; i++) {
                float k = (i + .5f) / m, R = w * (.7f + .6f * F->row[(i * 6 + (e > 0) * 3) % 24]), hh = h / m * .5f + 1.5f; int f = i == m - 1 ? I(1, 4) : I(0, 4); Mat q = mm(rz(U(0, TAU)), rx(U(-.25f, .25f)));
                if (f == 0) put(L, ELL, 0, ca * d * e, sa * d * e, h * k, ID, R * 1.2f, R, hh * 1.5f, 0, 0);
                if (f == 1) put(L, CYL, 0, ca * d * e, sa * d * e, h * k, q, R * .55f, R * 1.25f, hh, 0, 0);
                if (f == 2) put(L, BOX, 0, ca * d * e, sa * d * e, h * k, q, R, R * .8f, hh, 1, 0);
                if (f == 3) put(L, CUT, 0, ca * d * e, sa * d * e, h * k, mm(q, rx((float)M_PI / 2)), I(0, F->nc), R * 1.45f, hh, 0, 0);
            }
            if (e < 0) { SPINE(ca * d * e, sa * d * e, h * .94f, 6); SPINE(ca * d * e, sa * d * e, 4, 9); SPINE(-ca * d * e, -sa * d * e, 4, 9); } else SPINE(ca * d * e, sa * d * e, h * .92f, 6);
        }
        put(L, BOX, 0, 0, 0, H * .24f, rz(a), d, 9, H * .1f, 2, 0); a += 1.571f; z = H;
    }
    int foot = 3; put(L, BOX, 0, 0, 0, 2.5f, rz(a), 40, 34, 2.7f, .4f, 0);
    if (foot == 0) put(L, CYL, 0, 0, 0, 3, ID, 33, 31, 3.2f, 0, 0);
    if (foot == 1) put(L, STAR, 0, 0, 0, 3, rz(a), I(4, 11), 35, .84f, 3.2f, 0);
    if (foot == 2) { put(L, CUT, 0, 0, 0, 3, mm(rz(a), rx((float)M_PI / 2)), I(0, F->nc), 38, 3.2f, 0, 0); put(L, CYL, 0, 0, 0, 3, ID, 25, 24, 3.2f, 0, 0); }
    /* the cuts. Between two of them there's always 4.4 mm or more left */
    float t = U(2.2f, 3.1f), pitch = 2 * t + U(3.6f, 4.3f); int n = (int)(56 / pitch) + 1;
    if (cut < 2) {                                       /* side by side, upright or leaning */
        float lean = cut ? U(.35f, .62f) * (rf(r) < .5f ? -1 : 1) : 0; Mat q = mm(rz(a), rx(lean)); int m = cut ? n + 5 : n;
        for (int i = -m; i < m; i++) { float v = (i + .5f) * pitch / cosf(lean); put(L, BOX, 1, -sinf(a) * v, cosf(a) * v, H * .5f, q, 70, t, 120, 0, 0); }
    } else if (cut == 2) {                               /* like an orange, round the middle */
        int m = I(8, 12); t = 2.6f; for (int i = 0; i < m; i++) { float b = a + TAU * i / m; put(L, BOX, 1, cosf(b) * 69, sinf(b) * 69, H * .5f, rz(b), 60, t + .2f, 120, 0, 0); }
    } else for (int i = -n; i < n; i++) {                /* like an open book */
        float v = (i + .5f) * pitch * .8f, b = a + v * U(.010f, .016f); put(L, BOX, 1, -sinf(a) * v, cosf(a) * v, H * .5f, rz(b), 70, t, 120, 0, 0);
    }
    if (foot == 3) put(L, BOX, 0, 0, 0, 2.5f, rz(a), 40, 34, 2.7f, .4f, 0); else put(L, STAR, 0, 0, 0, 3, rz(a), 6, 32, .84f, 3.2f, 0);      /* back in place after the cuts: the foot and the spine */
    for (int i = 0; i + 1 < nc; i++) { float d[3] = { c[i + 1][0] - c[i][0], c[i + 1][1] - c[i][1], c[i + 1][2] - c[i][2] }; if (len3(d) > .5f) put(L, CAP, 0, c[i][0], c[i][1], c[i][2], toward(d[0], d[1], d[2]), c[i][3] * .72f, c[i + 1][3] * .72f, len3(d), 0, 0); }
#undef SPINE
    return N[form];
}

/* ---------- PIECES: two big forms are broken into the same chunks, and the chunks of both put together again, caught mid-fall ---------- */


static const char *smash(Plan *P, List *L, Rnd *r, const Photo *F, float H)
{
    static const char *N[6] = { "monolith", "column", "egg", "pyramid", "patch", "ring" }; Broken *B = &P->b; int k[2]; k[0] = I(0, 6); do k[1] = I(0, 5); while (k[1] == k[0]);
    for (int i = 0; i < 2; i++) { Prim q[2]; List T = { q, 0 }; float w = U(23, 30), h = H * .47f; Mat R = rz(U(0, 3)); float lo, hi; int c = I(0, F->nc);
        if (k[i] == 0) put(&T, BOX, 0, 0, 0, h, R, w, w * U(.55f, .9f), h, 0, 0);
        if (k[i] == 1) put(&T, STAR, 0, 0, 0, h, R, I(5, 9), w, .8f, h, 0);
        if (k[i] == 2) put(&T, ELL, 0, 0, 0, h * .9f, R, w * 1.25f, w * 1.15f, h * 1.05f, 0, 0);
        if (k[i] == 3) put(&T, CYL, 0, 0, 0, h, R, w * 1.45f, 5, h, 0, 0);
        if (k[i] == 4) { Mat q_ = stand(F, c, 0, &lo, &hi); put(&T, CUT, 0, 0, 0, h * .95f, mm(R, q_), c, h * 1.25f, w * .62f, 0, 0); }
        if (k[i] == 5) put(&T, TOR, 0, 0, 0, h * .84f, mm(R, rx(1.5708f)), h * .62f, h * .30f, 0, 0, 0);
        B->form[i] = q[0]; }
    B->n = I(5, 9); B->gap = U(.9f, 1.5f); B->core = U(7, 10); float dir = U(0, TAU);
    for (int i = 0; i < B->n; i++) { Chunk *c = B->c + i; float t = (i + .5f) / B->n, a = i * 2.4f + dir, d = U(9, 17), up = t * t; c->s[0] = cosf(a) * d; c->s[1] = sinf(a) * d; c->s[2] = H * t; c->form = i && rf(r) < .4f;
        float o = 2 + 7 * up, w = .06f + .36f * up; c->off[0] = cosf(a) * o + cosf(dir) * 6 * up; c->off[1] = sinf(a) * o + sinf(dir) * 6 * up; c->off[2] = U(-1, 3) * up; Mat M = mm(rz(U(-w, w)), mm(rx(U(-w, w)), ry(U(-w, w)))); memcpy(c->m, M.m, sizeof(c->m)); }
    put(L, SHARD, 0, 0, 0, 0, ID, 0, 0, 0, 0, 0);
    return N[k[0]];
}
/* ---------- FOLD: a corner of the picture, mirrored round and round ---------- */

int fold_sides(uint32_t seed) { Rnd r; rnd_seed(&r, 77, seed); return ri(&r, 3, 8); }
static const char *fold(List *L, Rnd *r, const Photo *F, float H, int n)
{
    static const char *N[3] = { "tower", "castle", "crown" };
    int plan = I(0, 3), m = plan ? I(2, 4) : I(3, 7), was = -1; if (plan == 2 && n < 5) n *= 2;
    float z = 0, full = H, wide = plan ? 1.25f : 1;
    put(L, STAR, 0, 0, 0, 2.5f, ID, n < 5 ? n * 2 : n, plan ? 42 : U(33, 39), U(.78f, .92f), 2.7f, 0);
    if (plan == 1) {                                     /* a wall round it with towers, mirrored too; the middle rises out of it */
        int by = n < 6 ? 2 : 1; float R = U(29, 33), hw = H * U(.14f, .28f);
        for (int j = 0; j < n * by; j++) {
            float a = TAU * j / (n * by), b = a + TAU / (n * by), x = cosf(a) * R, y = sinf(a) * R, X = cosf(b) * R, Y = sinf(b) * R, h = hw * (j % 2 && by == 2 ? 1.1f : 1.5f + .8f * F->row[7]), w = j % 2 && by == 2 ? 5 : 6.5f;
            put(L, CYL, 0, x, y, h / 2, ID, w, w * .86f, h / 2, 0, 0); put(L, CYL, 0, x, y, h, ID, w * .86f, w * 1.25f, 2, 0, 0); put(L, CYL, 0, x, y, h + 9, ID, w * 1.25f, 1.1f, 7.5f, 0, 0);
            put(L, BOX, 0, (x + X) / 2, (y + Y) / 2, hw * .4f, rz(atan2f(Y - y, X - x)), hypotf(X - x, Y - y) / 2, 2.4f, hw * .4f, 0, 0);
        }
        wide = .85f;
    }
    if (plan == 2) {                                     /* open in the middle: a band, and what stands round it */
        int f = I(0, 4), c = I(0, F->nc); float R = U(25, 29), hb = H * U(.18f, .3f), h = H * U(.42f, .6f), lean = U(.05f, .3f), lo, hi; Mat q0 = stand(F, c, 0, &lo, &hi);
        put(L, TUBE, 0, 0, 0, hb / 2, ID, R + 5.5f, R - 5, hb / 2, 0, 0); put(L, TOR, 0, 0, 0, hb, ID, R, 6.6f, 0, 0, 0);
        for (int j = 0; j < n; j++) {
            float a = TAU * j / n, x = cosf(a) * R, y = sinf(a) * R; Mat q = mm(rz(a), ry(lean)); float dx = q.m[2], dy = q.m[5], dz = q.m[8], tall = h * (n % 2 == 0 && j % 2 ? .66f : 1);
            if (f == 0) {                                /* (on a stem, wherever the patch itself begins) */
                float s = tall * 1.05f / (hi - lo + .3f), mid = fmaxf(4, -lo * s - 5); s = fminf(s, tall); put(L, CUT, 0, x + dx * mid, y + dy * mid, hb + dz * mid, mm(q, mm(rz(1.5708f), q0)), c, s, 3.4f, 0, 0);
                put(L, CAP, 0, x, y, hb - 2, q, 5.5f, 4, fmaxf(mid * .8f, 6), 0, 0);
            }
            if (f == 1) put(L, ELL, 0, x + dx * tall * .36f, y + dy * tall * .36f, hb + dz * tall * .36f, q, 4.6f, fminf(R * 2.9f / n, 14), tall * .62f, 0, 0);
            if (f == 2) { put(L, CYL, 0, x + dx * tall * .4f, y + dy * tall * .4f, hb + dz * tall * .4f, q, 6, 4.4f, tall * .42f, 0, 0); put(L, CYL, 0, x + dx * tall * .93f, y + dy * tall * .93f, hb + dz * tall * .93f, q, 6.6f, 1.1f, tall * .14f + 3, 0, 0); }
            if (f == 3) for (int e = -1; e <= 1; e += 2) { float t = .5f * TAU / n * e; Mat T = toward(cosf(a + t) * R * 1.1f - x, sinf(a + t) * R * 1.1f - y, tall * .8f); put(L, CAP, 0, x, y, hb - 2, T, 5.2f, 4.2f, sqrtf(tall * tall * .64f + R * R * .06f + 60), 0, 0); }
        }
        full = H * U(.3f, .62f); wide = .62f;            /* something small stands inside */
        if (rf(r) < .3f) return N[plan];
    }
    for (int i = 0; i < m && z < full * .92f; i++) {
        float k = F->row[(i * 5 + 2) % 24], h = full / m * U(.9f, 1.6f), R = (31 - 20.f * z / full) * (.5f + .7f * k) * wide, lean = U(-.5f, .45f), turn = U(0, 1), w = U(3.8f, 6.2f); int f, c = I(0, F->nc);
        do f = I(0, 8); while (f == was);                /* (never the same storey twice in a row) */
        was = f;
        for (int j = 0; j < n; j++) for (int e = 0; e < (f == 1 || f == 7 ? 2 : 1); e++) {       /* e: its mirror image */
            float a = TAU * (j + (e ? -turn : turn) * .5f) / n; Mat q = rz(a); float x = cosf(a) * R, y = sinf(a) * R;
            if (f == 0) put(L, CUT, 0, x * .55f, y * .55f, z + h * .5f, mm(q, ry(lean * .6f)), c, h * .62f, w * .6f, 0, 0);                    /* the patch itself, as a wing */
            if (f == 1) put(L, CAP, 0, x, y, z, toward(-cosf(a) * .45f + sinf(a) * (e ? -.5f : .5f), -sinf(a) * .45f - cosf(a) * (e ? -.5f : .5f), 1), w, w * .8f, h * 1.15f, 0, 0);
            if (f == 2) put(L, BOX, 0, x * .7f, y * .7f, z + h / 2, mm(q, ry(lean * .5f)), R * .35f + 3, w, h / 2 + 2, .5f, 0);
            if (f == 3) { put(L, CYL, 0, x, y, z + h * .45f, ID, w * .8f, w * 1.5f, h * .5f, 0, 0); put(L, CYL, 0, x, y, z + h * 1.1f, ID, w * 1.5f, 1, h * .18f + 2, 0, 0); }      /* little towers */
            if (f == 4) put(L, TOR, 0, x * .6f, y * .6f, z + h * .5f, mm(q, rx((float)M_PI / 2)), h * .42f, w * .8f, 0, 0, 0);
            if (f == 5) { float l = h * .8f; put(L, ELL, 0, x * .72f, y * .72f, z + l * .62f, mm(q, ry(.38f)), w * .85f, fmaxf(R * 2.4f / n, 6), l, 0, 0); }                    /* petals */
            if (f == 6) { put(L, CAP, 0, x * 1.05f, y * 1.05f, z, toward(-cosf(a) * .7f, -sinf(a) * .7f, 1), w * .9f, w * .8f, h * 1.1f, 0, 0); put(L, CYL, 0, x * 1.05f, y * 1.05f, z + 4, ID, w * 1.3f, 1.2f, h * .5f, 0, 0); }        /* flying buttresses */
            if (f == 7) put(L, BOX, 0, x * .8f, y * .8f, z + h * .4f, mm(q, rz(e ? -.8f : .8f)), R * .4f + 3, w * .7f, h * (.4f + .1f * k) + 2, .5f, 0);                        /* folded walls, like paper */
        }
        put(L, CYL, 0, 0, 0, z + h / 2, ID, R * .55f + 4, R * .35f + 4, h / 2 + 3, 0, 0);
        z += h * .82f;
    }
    int top = I(0, 4);
    if (top == 0) put(L, CYL, 0, 0, 0, z + 8, ID, 9, 1.2f, U(10, 17), 0, 0);
    if (top == 1) { put(L, CYL, 0, 0, 0, z + 2, ID, 7.5f, 11, 7, 0, 0); for (int j = 0; j < n; j++) { float a = TAU * j / n; put(L, CYL, 0, cosf(a) * 9, sinf(a) * 9, z + 12, ID, 4.2f, 1.1f, 7, 0, 0); } }      /* a crown */
    if (top == 2) { put(L, CYL, 0, 0, 0, z, ID, 8, 8, 5, 0, 0); put(L, STAR, 0, 0, 0, z + 9, ID, n + 2, 14, .7f, 2.5f, 0); put(L, CYL, 0, 0, 0, z + 14, ID, 8, 1.1f, 6, 0, 0); }
    if (top == 3) put(L, STAR, 0, 0, 0, z + 5, ID, n, 11, .62f, 8, 0);
    return N[plan];
}

/* ---------- MELT: one patch of the picture turns into the next on its way up, and hangs in folds like cloth ---------- */

static const char *melt(Plan *P, List *L, Rnd *r, const Photo *F, float H)
{
    static const char *N[5] = { "statue", "pair", "gathering", "parting", "veil" };
    float q = rf(r); int kind = q < .40f ? 0 : q < .58f ? 1 : q < .70f ? 2 : q < .80f ? 3 : 4, a0 = I(0, F->nc);
    /* size on the way up: a robe with shoulders, a long coat, two hips, one that opens in the middle, a tall hood, a cup; and how far each is pulled out flat */
    static const float A[6][KEYS] = { { 40, 21, 14, 25, 17 }, { 35, 31, 18, 25, 19 }, { 38, 16, 25, 14, 22 }, { 30, 18, 31, 23, 15 }, { 44, 27, 16, 11, 7 }, { 34, 15, 16, 25, 30 } };
    P->ns = kind == 0 ? 1 : kind == 1 ? 2 : kind == 4 ? I(2, 5) : 3;
    float dir = U(0, TAU), far = kind == 4 ? U(15, 23) : U(13, 19), sway = U(3, 14), ph = U(0, TAU), big = kind == 0 ? U(.95f, 1.12f) : kind == 1 ? U(.68f, .82f) : U(.56f, .68f); int form = I(0, 6), folds = I(5, 10); float deep = U(3.4f, 6.8f), drift = U(-.06f, .06f), sail = rf(r) < .3f ? 1.1f : U(1.3f, 2.1f);
    for (int i = 0; i < P->ns; i++) {
        Stream *s = P->s + i; float d = dir + TAU * i / P->ns + U(-.3f, .3f), top = H * (i ? U(.5f, .92f) : 1), t = U(0, TAU), w = U(-1.6f, 1.6f);
        s->folds = kind ? folds * 2 / 3 + 1 : folds; s->deep = deep * (kind ? .8f : 1); s->drift = drift; s->end = kind == 4 ? 0 : I(0, 3);
        for (int k = 0; k < KEYS; k++) {
            float u = (k + (k && k < KEYS - 1 ? U(-.22f, .22f) : 0)) / (KEYS - 1), at = kind == 1 ? 1 - .9f * sinf(u * 3.1f) : kind == 2 ? 1 - .92f * u : kind == 3 ? .25f + .95f * u * u : kind == 4 ? 1 : 0; int m = kind == 4 ? 4 : form;
            s->z[k] = u * top; s->size[k] = A[m][k] * big * U(.85f, 1.18f) * (.86f + .28f * F->row[(k * 5 + i * 3 + 1) % 24]); s->flat[k] = fminf(1 + (sail - 1) * (.25f + .3f * k) * U(.7f, 1.2f), s->size[k] / 5.2f); if (s->flat[k] < 1) s->flat[k] = 1;
            s->turn[k] = t; t += w * U(.5f, 1.4f) / 2; s->tex[k] = (a0 + i + (k + 1) / 2) % F->nc;
            s->x[k] = cosf(d) * far * at + sinf(u * 4.2f + ph) * sway * u; s->y[k] = sinf(d) * far * at + cosf(u * 3.6f + ph) * sway * .7f * u;
        }
        s->z[0] = 0;
    }
    put(L, FLOW, 0, 0, 0, 0, ID, 0, 0, 0, 0, 0);
    if (kind) put(L, CYL, 0, 0, 0, 1.6f, ID, 20, 18, 1.8f, 0, 0);
    return N[kind];
}

/* ---------- a plan ---------- */

enum { NONE = -1, TWIST, LEAN, PINCH, PIXEL, RIBBED, NR };
static const char *RN[NR] = { "twist", "lean", "pinch", "pixel", "ribbed" };
static const int8_t RULES[WAYS][5] = { { NONE, NONE, NONE, NONE, NONE }, { LEAN, LEAN, LEAN, LEAN, LEAN }, { NONE, NONE, NONE, NONE, NONE }, { TWIST, PINCH, RIBBED, TWIST, PIXEL }, { TWIST, LEAN, TWIST, LEAN, PINCH } };
void plan_make(Plan *P, const Photo *F, int way, uint32_t seed)
{
    Rnd rr, *r = &rr;
    rnd_seed(r, F->seed ^ (uint32_t)way * 0x9e3779b9u, seed);
    P->n = P->ns = 0; memset(P->w, 0, sizeof(P->w));
    float H = U(84, 128), *w = P->w; List L = { P->p, 0 }; const char *name = NULL; int rule = RULES[way][I(0, 5)];
    if (rf(r) < .35f) rule = -1;
    snprintf(P->rules, sizeof(P->rules), "%s", rule < 0 ? "plain" : RN[rule]);
    if (way == LIFT) name = rise(&L, r, F, H);
    if (way == SLICE) name = sheets(&L, r, F, H);
    if (way == PIECES) name = smash(P, &L, r, F, H);
    if (way == FOLD) { int n = fold_sides(seed / 100); name = fold(&L, r, F, H, n); snprintf(P->rules + strlen(P->rules), sizeof(P->rules) - strlen(P->rules), ", %d sides", n); }
    if (way == MELT) name = melt(P, &L, r, F, H);
    static const char *W[WAYS] = { "lift", "slice", "pieces", "fold", "melt" };
    snprintf(P->body, sizeof(P->body), name ? "%s %s" : "%s", W[way], name);
    w[0] = H; w[23] = 1; P->H = way == LIFT || way == FOLD ? H + 14 : H;
    if (rule == TWIST) w[1] = U(.8f, 2.2f) * (rf(r) < .5f ? -1 : 1);
    if (rule == LEAN) { static const float m[3] = { 0, .5f, .8f }; w[2] = U(12, 24) * (rf(r) < .5f ? -1 : 1); w[3] = U(-10, 10); w[4] = m[I(0, 3)]; }
    if (rule == PINCH) { w[21] = U(.3f, .5f) * (rf(r) < .5f ? -1 : 1); w[22] = H * U(.35f, .65f); w[23] = H * U(.1f, .2f); }
    if (rule == PIXEL) { static const float q[3] = { 6, 8, 10 }; w[5] = q[I(0, 3)]; w[6] = U(0, .5f) * H; w[7] = w[6] + H * U(.3f, .5f); }
    if (rule == RIBBED) { w[15] = U(4, 7); w[16] = U(1.4f, 2.2f); w[17] = fmaxf(U(0, .4f) * H, 4); w[18] = w[17] + H * U(.35f, .6f); }
    P->n = L.n;
}
