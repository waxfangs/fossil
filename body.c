/* FOSSIL - thinks up shapes. Every way has its own: LIFT heights, SLICE forms and cuts, PIECES nine old bodies to break, FOLD a mirror, MELT flowing columns.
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
static float br(const Photo *F, float u, float v) { u -= floorf(u); v -= floorf(v); return F->g[(int)(v * (TN - 1)) * TN + (int)(u * (TN - 1))]; }
#define U(a, b) ru(r, a, b)
#define I(a, b) ri(r, a, b)
#define TAU 6.2831853f

static void ruin(List *L, Rnd *r, const Photo *F, float H)
{
    static const float turn[5] = { 0, 0, .26f, -.26f, .5f };
    int n = I(4, 7); float w = U(30, 38), d = U(20, 30), ox = 0, oy = 0, z = 0; Prim cp[60], sp[10]; List C = { cp, 0 }, S = { sp, 0 };
    for (int i = 0; i < n; i++) {
        float h = H / n * (.6f + .8f * F->row[(i * 4 + 2) % 24]); Mat R = rz(turn[I(0, 5)]);
        put(L, BOX, 0, ox, oy, z + h / 2, R, w, d, h / 2 + .2f, .6f, 0); put(L, BOX, 0, ox, oy, z + h, R, w + 2.2f, d + 2.2f, 1.3f, .3f, 0);
        int m = I(1, 4); float aw = fminf(w / m * .62f, h * .55f);
        for (int j = 0; j < m; j++) { float x = (j - (m - 1) / 2.f) * 2 * w / m; if (h - aw > 7) put(&C, ARCH, 1, ox + R.m[0] * x, oy + R.m[3] * x, z + h * .42f, R, aw, h * .42f - aw * .5f, 80, 0, 0); }
        if (rf(r) < .6f) { aw = fminf(d * .5f, h * .4f); put(&C, ARCH, 1, ox, oy, z + h * .4f, mm(R, rz((float)M_PI / 2)), aw, h * .38f - aw * .4f, 80, 0, 0); }
        if (rf(r) < .55f && z < H * .7f) { float a = -w, b = -(d + 5); put(&S, STAIR, 0, ox + R.m[0] * a + R.m[1] * b, oy + R.m[3] * a + R.m[4] * b, z, R, 5.5f, 3.6f, 3.4f, 7, (int)(h / 3.4f)); }
        z += h; w *= U(.68f, .96f); d *= U(.72f, .98f); ox += U(-6, 6); oy += U(-4, 4);
    }
    float a = U(-.5f, .5f);
    put(&C, BOX, 1, ox + (rf(r) < .5f ? -w : w), 0, z + 4, ry(a), w, 60, H * .16f, 0, 0);
    for (int i = 0; i < C.n && L->n < MAX_PRIM; i++) L->p[L->n++] = cp[i];
    for (int i = 0; i < S.n && L->n < MAX_PRIM; i++) L->p[L->n++] = sp[i];
}
static void tubes(List *L, Rnd *r, const Photo *F, float H)
{
    float c = U(15, 19), R = c * U(.30f, .36f); Prim hp[6]; List C = { hp, 0 }; uint8_t seen[5][5][12]; memset(seen, 0, sizeof(seen));
    static const int D[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
    int ns = I(3, 5);
    for (int s = 0; s < ns; s++) {
        int p[3] = { I(-1, 2), I(-1, 2), 0 }, last[3] = { 0, 0, 0 }, any = 0, n = I(6, 11);
        put(L, CYL, 0, p[0] * c, p[1] * c, 2, ID, R + 4, R + 3, 2.4f, 0, 0);
        for (int i = 0; i < n; i++) {
            int up = rf(r) < .35f + .5f * F->row[(i * 3 + s * 5) % 24], k = I(0, 4), slant = rf(r) < .62f, st[3] = { 0, 0, 1 };
            if (!up && i) { st[0] = D[k][0]; st[1] = D[k][1]; st[2] = slant; }
            int q[3] = { p[0] + st[0], p[1] + st[1], p[2] + st[2] };
            if (q[0] < -2 || q[0] > 2 || q[1] < -2 || q[1] > 2 || q[2] * c > H - R || q[2] > 11 || seen[q[0] + 2][q[1] + 2][q[2]]) continue;
            seen[q[0] + 2][q[1] + 2][q[2]] = 1;
            Mat T = toward(st[0], st[1], st[2]); float l = c * sqrtf(st[0] * st[0] + st[1] * st[1] + st[2] * st[2]);
            put(L, CAP, 0, p[0] * c, p[1] * c, p[2] * c, T, R, R, l, 0, 0);
            if (rf(r) < .45f) put(L, CYL, 0, (p[0] + q[0]) * c / 2, (p[1] + q[1]) * c / 2, (p[2] + q[2]) * c / 2, T, R + 2, R + 2, 1.8f, 0, 0);
            memcpy(p, q, sizeof(p)); memcpy(last, st, sizeof(last)); any = 1;
        }
        if (any) {
            float d[3] = { last[0], last[1], last[2] }; unit(d); Mat T = toward(d[0], d[1], d[2]); float e = R * 1.3f;
            put(L, CYL, 0, p[0] * c + d[0] * e, p[1] * c + d[1] * e, p[2] * c + d[2] * e, T, R + .1f, R + 3.2f, R * .8f, 0, 0);
            e += 3; put(&C, CYL, 1, p[0] * c + d[0] * e, p[1] * c + d[1] * e, p[2] * c + d[2] * e, T, R * .55f, R + .8f, R * .8f + 1, 0, 0);
        }
    }
    for (int i = 0; i < C.n && L->n < MAX_PRIM; i++) L->p[L->n++] = hp[i];
}
static void machine(List *L, Rnd *r, const Photo *F, float H)
{
    float z = 0, x = 0, y = 0;
    for (int i = 0; z < H * .92f && i < 30; i++) {
        float h = U(6, 20) * (i ? 1 : 1.3f) * (.75f + .5f * F->row[(i * 5) % 24]), w = U(12, 33) * (i ? 1 : 1.2f); int t = I(0, 6);
        if (t == 0) put(L, GEAR, 0, x, y, z + h / 2, rz(U(0, 1)), I(8, 17), w, U(3, 5.5f), h / 2 + .2f, 0);
        if (t == 1) put(L, CYL, 0, x, y, z + h / 2, ID, w, w * U(.5f, 1.1f), h / 2 + .2f, 0, 0);
        if (t == 2) put(L, BOX, 0, x, y, z + h / 2, rz(U(0, 1.5f)), w, w * U(.4f, .9f), h / 2 + .2f, .8f, 0);
        if (t == 3) { int k = (int)(h / 4) + 2; for (int j = 0; j < k; j++) put(L, CYL, 0, x, y, z + j * 4 + 1, ID, w, w, 1.15f, 0, 0); h = k * 4; put(L, CYL, 0, x, y, z + h / 2, ID, w * .72f, w * .72f, h / 2 + .3f, 0, 0); }
        if (t == 4) put(L, STAR, 0, x, y, z + h / 2, rz(U(0, 2)), I(5, 10), w, U(.5f, .75f), h / 2 + .2f, 0);
        if (t == 5) { int k = I(3, 7); put(L, CYL, 0, x, y, z + h / 2, ID, w * .35f, w * .35f, h / 2 + .2f, 0, 0); for (int j = 0; j < k; j++) { float a = j * TAU / k; put(L, BOX, 0, x + cosf(a) * w * .5f, y + sinf(a) * w * .5f, z + h / 2, rz(a), w * .5f, 2.2f, h / 2 + .2f, 0, 0); } }
        if (rf(r) < .5f) {
            float a = U(0, TAU), c = cosf(a), s = sinf(a), l = w + U(5, 14), z0 = fmaxf(z - l * .5f, 1);
            put(L, CAP, 0, x, y, z0, toward(c, s, .95f), 4, 4, l * 1.3f, 0, 0); put(L, CYL, 0, x + c * l * .92f, y + s * l * .92f, z0 + l * .95f, ID, 6.5f, 6.5f, U(5, 14), 0, 0);
        }
        z += h; x += U(-7, 7); y += U(-6, 6);
    }
    put(L, TUBE, 0, x, y, z + 4, ID, 9, 5, 6, 0, 0);
}
static void slabs(List *L, Rnd *r, const Photo *F, float H)
{
    int n = I(3, 6);
    for (int i = 0; i < n; i++) { float s = H * U(.36f, .62f) * (i ? .9f : 1.1f); put(L, CUT, 0, U(-9, 9), U(-9, 9), s * .86f, mm(rz(i * (float)M_PI / n + U(-.2f, .2f)), rx(U(-.14f, .14f))), I(0, F->nc), s, U(3, 5.5f), 0, 0); }
    put(L, BOX, 0, 0, 0, 3, rz(.4f), 17, 17, 3.2f, .5f, 0);
}
static void crystals(List *L, Rnd *r, const Photo *F, float H)
{
    int n = I(9, 17), sd = I(4, 7);
    put(L, STAR, 0, 0, 0, 4, ID, 7, 26, .8f, 4, 0);
    for (int i = 0; i < n; i++) {
        float a = i * 2.4f + U(-.3f, .3f), t = U(.05f, .72f) * powf((float)i / n, .6f), l = H * (1.02f - .75f * t) * (.45f + .55f * br(F, i * .37f, i * .61f)), w = U(5, 11), b = U(0, 13), s = sinf(t);
        float d[3] = { s * cosf(a), s * sinf(a), cosf(t) }; Mat R = toward(d[0], d[1], d[2]); float x = cosf(a) * b, y = sinf(a) * b, e = l + w * .55f;
        put(L, STAR, 0, x + d[0] * l / 2, y + d[1] * l / 2, d[2] * l / 2, mm(R, rz(U(0, 2))), sd, w, .72f, l / 2, 0);
        put(L, CYL, 0, x + d[0] * e, y + d[1] * e, d[2] * e, mm(R, rz(.3f)), w * .86f, .8f, w * .6f, 0, 0);
    }
}
static void quad(List *L, Rnd *r, const Photo *F, float H, float W, float u, float v, float s, int d)
{
    int x0 = (int)(u * TN), y0 = (int)(v * TN), k = (int)(s * TN), n = 0; double m = 0, q = 0;
    if (k < 1) k = 1;
    for (int y = y0; y < y0 + k && y < TN; y++) for (int x = x0; x < x0 + k && x < TN; x++, n++) { float g = F->g[y * TN + x]; m += g; q += g * g; }
    float b = n ? (float)(m / n) : .5f, sd = n ? sqrtf(fmaxf(0, (float)(q / n) - b * b)) : 0;
    if (d < 2 || (d < 4 && sd > .13f + .03f * d)) { for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++) quad(L, r, F, H, W, u + i * s / 2, v + j * s / 2, s / 2, d + 1); return; }
    if (b < .16f && v + s < .98f && d > 2) return;
    put(L, BOX, 0, (u + s / 2 - .5f) * W * 1.3f, (b - .5f) * 16 * (rf(r) < .7f ? 1 : -1), (1 - v - s / 2) * H, ID, s / 2 * W * 1.3f + .15f, 5 + 17 * b, s / 2 * H + .15f, .4f, 0);
}
static void blocks(List *L, Rnd *r, const Photo *F, float H) { float W = H * U(.42f, .6f); quad(L, r, F, H, W, 0, 0, 1, 0); put(L, BOX, 0, 0, 0, 2.5f, ID, W * .68f, 17, 2.6f, .3f, 0); }
static void totem(List *L, Rnd *r, const Photo *F, float H)
{
    int o[9] = { 0, 1, 2, 3, 4, 5, 6, 7, 8 }; Prim cp[8]; List C = { cp, 0 }; float z = 0;
    for (int i = 8; i > 0; i--) { int j = I(0, i + 1), t = o[i]; o[i] = o[j]; o[j] = t; }
    for (int i = 0; z < H * .93f && i < 24; i++) {
        float s = U(12, 23) * (i ? 1 : 1.15f), x = U(-3, 3), y = U(-3, 3), h = 0; Mat a = rz(U(0, 3.1f));
        switch (o[i % 9]) {
        case 0: h = s * 1.7f; put(L, TOR, 0, x, y, z + s * .86f, mm(a, rx((float)M_PI / 2)), s * .68f, s * .27f, 0, 0, 0); break;
        case 1: h = s * 1.3f; put(L, BOX, 0, x, y, z + h / 2, a, s * .8f, s * .8f, h / 2, .6f, 0); if (C.n < 8) put(&C, ARCH, 1, x, y, z + h * .42f, a, s * .42f, h * .14f, 60, 0, 0); break;
        case 2: h = s * 1.25f; put(L, CYL, 0, x, y, z + h / 2, ID, s, 3.5f, h / 2 + .3f, 0, 0); break;
        case 3: h = s * .6f; put(L, GEAR, 0, x, y, z + h / 2, a, I(7, 13), s * .95f, 4, h / 2 + .3f, 0); break;
        case 4: h = s * 1.5f; put(L, ELL, 0, x, y, z + h / 2, ID, s * .8f, s * .8f, h * .56f, 0, 0); break;
        case 5: h = s * 2; put(L, CUT, 0, x, y, z + h * .46f, a, I(0, F->nc), h * .56f, 6, 0, 0); put(L, CYL, 0, x, y, z + 3, ID, s * .7f, s * .4f, 4, 0, 0); break;
        case 6: h = s * .9f; put(L, STAR, 0, x, y, z + h / 2, a, I(4, 8), s * 1.25f, .45f, h / 2 + .3f, 0); break;
        case 7: h = s * 1.2f; for (int q = 0; q < 5; q++) put(L, CYL, 0, x + cosf(q * TAU / 5) * s * .6f, y + sinf(q * TAU / 5) * s * .6f, z + h / 2, ID, 3.4f, 3.4f, h / 2 + .5f, 0, 0); put(L, CYL, 0, x, y, z + h, ID, s * .6f, s * .95f, 2.5f, 0, 0); put(L, CYL, 0, x, y, z + h / 2, ID, 3.6f, 3.6f, h / 2, 0, 0); break;
        default: h = s * 1.2f; put(L, CYL, 0, x, y, z + h / 2, ID, 5, s * 1.05f, h / 2 + .3f, 0, 0);
        }
        put(L, CYL, 0, x, y, z, ID, 7, 7, 2.5f, 0, 0); z += h;
    }
    for (int i = 0; i < C.n && L->n < MAX_PRIM; i++) L->p[L->n++] = cp[i];
}
static void rings(List *L, Rnd *r, const Photo *F, float H)
{
    int n = I(5, 10), at = L->n; float z = 0, x = 0, y = 0, top = 1;
    for (int i = 0; i < n; i++) {
        float R = U(9, 24) * (i ? 1 : 1.2f) * (.8f + .4f * F->row[(i * 5) % 24]), t = U(3.6f, 5.4f);
        put(L, TOR, 0, x, y, z + R * .92f, mm(rz(U(0, 3.1f)), rx((float)M_PI / 2 + U(-.45f, .45f))), R, t, 0, 0, 0);
        if (z + R * 1.92f > top) top = z + R * 1.92f;
        z += R * U(.6f, 1.25f); x += U(-9, 9); y += U(-9, 9);
    }
    for (int i = at; i < L->n; i++) L->p[i].f[5] *= H / top * .98f;
    put(L, STAR, 0, 0, 0, 2.5f, ID, I(3, 8), 27, .8f, 2.7f, 0); put(L, CYL, 0, 0, 0, H * .2f, ID, 6, 3, H * .2f, 0, 0);
}
static void strata(List *L, Rnd *r, const Photo *F, float H)
{
    float z = 0;
    for (int i = 0; z < H * .95f && i < 40; i++) { float h = U(5, 17), s = U(26, 42) * (i ? 1 : 1.1f) * (1 - .3f * z / H); put(L, CUT, 0, U(-6, 6), U(-6, 6), z + h / 2, mm(rz(U(0, TAU)), rx((float)M_PI / 2)), I(0, F->nc), s, h / 2 + .2f, 0, 0); put(L, CYL, 0, 0, 0, z + h / 2, ID, 10, 10, h / 2 + .4f, 0, 0); z += h; }
}

typedef void (*Body)(List *, Rnd *, const Photo *, float);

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
    int kind = I(0, 6), round_ = rf(r) < .4f; float R = U(32, 40), p = U(1.3f, 2.4f), cx = U(-10, 10), cy = U(-8, 8), ph = U(0, 1), cell = U(8.5f, 12.5f), mid = U(.2f, .5f), most = .1f, steep = kind >= 4 ? U(1.1f, 2.1f) : p, sink = kind >= 4 ? U(.35f, .8f) : mid;
    for (int j = -8; j <= 8; j++) for (int i = -8; i <= 8; i++) { float u = i / 8.f, v = j / 8.f, q = u * u + v * v, a = q; if (q > 1) continue; if (kind < 4 && !round_) a = (u - cx / R) * (u - cx / R) + (v - cy / R) * (v - cy / R); most = fmaxf(most, powf(hill(F, u, v), steep) * (1 - sink * a)); }
    H *= fminf(1 / most, 2.6f);                          /* the highest place is as high as it should be, also when the bright part lies at the edge */
    if (kind >= 4) {                                     /* a landscape, smooth or in steps */
        put(L, HILL, 0, 0, 0, 0, rz(U(0, TAU)), R, H, steep, kind == 4 ? I(5, 12) : 0, sink);
        put(L, STAR, 0, 0, 0, 2.5f, ID, I(5, 13), R + 5, .88f, 2.7f, 0);
        return N[kind];
    }
    put(L, STAR, 0, 0, 0, 2.5f, ID, I(5, 10), R + 6, .86f, 2.7f, 0);
    for (int j = -6; j <= 6; j++) for (int i = -6; i <= 6; i++) {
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
        float d = hypotf(x, y); if (d > R) continue;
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
    int form = I(0, 6), cut = I(0, 4), nc = 0; float c[24][4], a = U(0, TAU), z = 0, x = 0, y = 0;      /* c: the spine, point by point, and how thick */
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
    int foot = I(0, 3);
    if (foot == 0) put(L, CYL, 0, 0, 0, 3, ID, 33, 31, 3.2f, 0, 0);
    if (foot == 1) put(L, STAR, 0, 0, 0, 3, rz(a), I(4, 11), 35, .84f, 3.2f, 0);
    if (foot == 2) { put(L, CUT, 0, 0, 0, 3, mm(rz(a), rx((float)M_PI / 2)), I(0, F->nc), 38, 3.2f, 0, 0); put(L, CYL, 0, 0, 0, 3, ID, 25, 24, 3.2f, 0, 0); }
    /* the cuts. Between two of them there's always 4.4 mm or more left */
    float t = U(1.5f, 1.9f), pitch = 2 * t + U(4.4f, 6.4f); int n = (int)(56 / pitch) + 1;
    if (cut < 2) {                                       /* side by side, upright or leaning */
        float lean = cut ? U(.35f, .62f) * (rf(r) < .5f ? -1 : 1) : 0; Mat q = mm(rz(a), rx(lean)); int m = cut ? n + 5 : n;
        for (int i = -m; i < m; i++) { float v = (i + .5f) * pitch / cosf(lean); put(L, BOX, 1, -sinf(a) * v, cosf(a) * v, H * .5f, q, 70, t, 120, 0, 0); }
    } else if (cut == 2) {                               /* like an orange, round the middle */
        int m = I(7, 12); for (int i = 0; i < m; i++) { float b = a + TAU * i / m; put(L, BOX, 1, cosf(b) * 69, sinf(b) * 69, H * .5f, rz(b), 60, t + .2f, 120, 0, 0); }
    } else for (int i = -n; i < n; i++) {                /* like an open book */
        float v = (i + .5f) * pitch * .8f, b = a + v * U(.010f, .016f); put(L, BOX, 1, -sinf(a) * v, cosf(a) * v, H * .5f, rz(b), 70, t, 120, 0, 0);
    }
    if (foot != 1) put(L, CYL, 0, 0, 0, 3, ID, 24, 23, 3.2f, 0, 0); else put(L, STAR, 0, 0, 0, 3, rz(a), 6, 32, .84f, 3.2f, 0);      /* back in place after the cuts: the foot and the spine */
    for (int i = 0; i + 1 < nc; i++) { float d[3] = { c[i + 1][0] - c[i][0], c[i + 1][1] - c[i][1], c[i + 1][2] - c[i][2] }; if (len3(d) > .5f) put(L, CAP, 0, c[i][0], c[i][1], c[i][2], toward(d[0], d[1], d[2]), c[i][3], c[i + 1][3], len3(d), 0, 0); }
#undef SPINE
    return N[form];
}

/* ---------- PIECES: four or five different objects are broken, and their pieces put together as one ---------- */

static void mended(List *L, Rnd *r, const Photo *F, float H)
{
    static const Body P[9] = { ruin, tubes, machine, slabs, crystals, blocks, totem, rings, strata }; static Prim q[MAX_PRIM];
    int n = I(4, 6), o[9] = { 0, 1, 2, 3, 4, 5, 6, 7, 8 }; float z = 0;
    for (int i = 8; i > 0; i--) { int j = I(0, i + 1), t = o[i]; o[i] = o[j]; o[j] = t; }
    for (int i = 0; i < n; i++) {
        List Q = { q, 0 }; P[o[i]](&Q, r, F, H); float share = .7f + .6f * F->row[(i * 5 + 2) % 24], h = H / n * share, from = H * U(.05f, .55f), ox = i ? U(-11, 11) : 0, oy = i ? U(-9, 9) : 0;
        Mat M = mm(rz(U(0, TAU)), rx(i ? U(-.42f, .42f) : 0)); if (!i) from = 0;
        for (int k = 0; k < Q.n && L->n < MAX_PRIM - 20; k++) {
            Prim p = q[k]; float *f = p.f, d[3] = { f[3], f[4], f[5] - from - h / 2 };
            if (d[2] < -h * .62f || d[2] > h * .62f) continue;
            Mat T; for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) T.m[b * 3 + a] = f[6 + a * 3 + b];
            T = mm(M, T); for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) f[6 + a * 3 + b] = T.m[b * 3 + a];
            for (int a = 0; a < 3; a++) f[3 + a] = M.m[a * 3] * d[0] + M.m[a * 3 + 1] * d[1] + M.m[a * 3 + 2] * d[2];
            f[3] += ox; f[4] += oy; f[5] += z + h / 2; L->p[L->n++] = p;
        }
        put(L, CYL, 0, ox * .5f, oy * .5f, z + h / 2, ID, 9, 9, h / 2 + 3, 0, 0);
        z += h * .92f;
    }
    put(L, STAR, 0, 0, 0, 2, ID, I(4, 8), 27, .8f, 2.2f, 0);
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
    float dir = U(0, TAU), far = kind == 4 ? U(15, 23) : U(13, 19), sway = U(3, 14), ph = U(0, TAU), big = kind == 0 ? U(.95f, 1.12f) : kind == 1 ? U(.68f, .82f) : U(.56f, .68f); int form = I(0, 6), folds = I(6, 14); float deep = U(1.8f, 4.8f), drift = U(-.06f, .06f), sail = rf(r) < .3f ? 1.1f : U(1.3f, 2.1f);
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
    if (rf(r) < .4f) put(L, CUT, 0, 0, 0, 2, mm(rz(dir), rx((float)M_PI / 2)), a0, U(38, 45), 2.2f, 0, 0);      /* where the cloth lies on the ground */
    put(L, CYL, 0, 0, 0, 2, ID, kind ? 27 : 22, kind ? 25 : 20, 2.2f, 0, 0);
    return N[kind];
}

/* ---------- a plan ---------- */

enum { TWIST, LEAN, PINCH, SPLIT, BORED, PIXEL, RIBBED, STUDS, GIANT, NR };
static const char *RN[NR] = { "twist", "lean", "pinch", "split", "bored", "pixel", "ribbed", "studs", "giant" };
static const uint8_t RULES[WAYS][5] = { { TWIST, LEAN, PINCH, TWIST, PINCH }, { PINCH, LEAN, TWIST, LEAN, SPLIT }, { SPLIT, PIXEL, STUDS, BORED, GIANT }, { TWIST, PINCH, RIBBED, TWIST, PIXEL }, { TWIST, LEAN, TWIST, SPLIT, PINCH } };
/* which of the five numbers are sizes (up to TUBE; what comes after isn't touched) */
static const uint8_t BIG[11] = { 7, 7, 3, 6, 10, 7, 7, 7, 7, 14, 7 };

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
    if (way == PIECES) mended(&L, r, F, H);
    if (way == FOLD) { int n = fold_sides(seed / 100); name = fold(&L, r, F, H, n); snprintf(P->rules + strlen(P->rules), sizeof(P->rules) - strlen(P->rules), ", %d sides", n); }
    if (way == MELT) name = melt(P, &L, r, F, H);
    static const char *W[WAYS] = { "lift", "slice", "pieces", "fold", "melt" };
    snprintf(P->body, sizeof(P->body), name ? "%s %s" : "%s", W[way], name);
    w[0] = H; w[23] = 1; P->H = way == LIFT || way == FOLD ? H + 14 : H;
    if (rule == GIANT) {                                 /* one part is far too big */
        int c[MAX_PRIM], n = 0;
        for (int i = 0; i < L.n; i++) if (L.p[i].f[1] == 0 && L.p[i].f[5] > H * .25f && (int)L.p[i].f[0] != CAP) c[n++] = i;
        if (n) { float *f = L.p[c[I(0, n)]].f, k = U(1.6f, 2.1f); for (int i = 0; i < 5; i++) if (BIG[(int)f[0]] >> i & 1) f[15 + i] = fminf(f[15 + i] * k, 46); }
    }
    if (rule == STUDS) {
        int solid[MAX_PRIM], ns = 0;
        for (int i = 0; i < L.n; i++) if (L.p[i].f[1] == 0) solid[ns++] = i;
        if (ns) for (int k = I(6, 13); k > 0; k--) {
            const float *f = L.p[solid[I(0, ns)]].f; float a = U(0, TAU), z = fmaxf(f[5] + U(-8, 8), 6), m = fminf(24, fmaxf(fmaxf(f[15], f[16]), 8)), t = U(.8f, 1.3f), l = m * 1.2f + U(5, 12);
            put(&L, CAP, 0, f[3], f[4], z, toward(cosf(a), sinf(a), t), 6, 3.6f, l, 0, 0);
        }
    }
    if (rule == BORED) for (int k = I(1, 4); k > 0; k--) { float a = (rf(r) < .5f ? 0 : 1.571f) + U(-.2f, .2f), s = U(8, 15); put(&L, ARCH, 1, U(-14, 14), U(-10, 10), U(s + 8, H * .85f), rz(a), s, s * U(.1f, .6f), 70, 0, 0); }
    if (rule == TWIST) w[1] = U(.8f, 2.2f) * (rf(r) < .5f ? -1 : 1);
    if (rule == LEAN) { static const float m[3] = { 0, .5f, .8f }; w[2] = U(12, 24) * (rf(r) < .5f ? -1 : 1); w[3] = U(-10, 10); w[4] = m[I(0, 3)]; }
    if (rule == PINCH) { w[21] = U(.3f, .5f) * (rf(r) < .5f ? -1 : 1); w[22] = H * U(.35f, .65f); w[23] = H * U(.1f, .2f); }
    if (rule == SPLIT) { float a = U(0, TAU), m = way == PIECES ? U(8, 14) : U(5, 9); w[8] = cosf(a) * .6f; w[9] = sinf(a) * .6f; w[10] = .8f; w[11] = .8f * H * U(.35f, .6f); w[12] = cosf(a + 1.571f) * m; w[13] = sinf(a + 1.571f) * m; w[14] = 0; }
    if (rule == PIXEL) { static const float q[3] = { 6, 8, 10 }; w[5] = q[I(0, 3)]; w[6] = U(0, .5f) * H; w[7] = w[6] + H * U(.3f, .5f); }
    if (rule == RIBBED) { w[15] = U(4, 7); w[16] = U(1.4f, 2.2f); w[17] = fmaxf(U(0, .4f) * H, 4); w[18] = w[17] + H * U(.35f, .6f); }
    P->n = L.n;
}
