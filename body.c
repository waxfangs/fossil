/* FOSSIL - thinks up shapes. 13 bodies and 12 rules; every object gets one body and two or three rules */
#include <stdio.h>
#include <string.h>
#include "shape.h"

typedef struct { float m[9]; } Mat;
static const Mat ID = { { 1, 0, 0, 0, 1, 0, 0, 0, 1 } };
static Mat rz(float a) { float c = cosf(a), s = sinf(a); return (Mat){ { c, -s, 0, s, c, 0, 0, 0, 1 } }; }
static Mat rx(float a) { float c = cosf(a), s = sinf(a); return (Mat){ { 1, 0, 0, 0, c, -s, 0, s, c } }; }
static Mat ry(float a) { float c = cosf(a), s = sinf(a); return (Mat){ { c, 0, s, 0, 1, 0, -s, 0, c } }; }
static Mat mm(Mat a, Mat b) { Mat o; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) o.m[i * 3 + j] = a.m[i * 3] * b.m[j] + a.m[i * 3 + 1] * b.m[3 + j] + a.m[i * 3 + 2] * b.m[6 + j]; return o; }
static Mat axes(const float *a, const float *b, const float *c) { return (Mat){ { a[0], b[0], c[0], a[1], b[1], c[1], a[2], b[2], c[2] } }; }
static float len3(const float *d) { return sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]); }
static void unit(float *d) { float l = len3(d) + 1e-9f; d[0] /= l; d[1] /= l; d[2] /= l; }
static void cross(const float *a, const float *b, float *o) { float x = a[1] * b[2] - a[2] * b[1], y = a[2] * b[0] - a[0] * b[2], z = a[0] * b[1] - a[1] * b[0]; o[0] = x; o[1] = y; o[2] = z; }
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
static void legs(List *L, Rnd *r, const Photo *F, float H)
{
    int n = I(4, 8); float zt = H * U(.34f, .52f), S = U(8, 16);
    for (int i = 0; i < n; i++) {
        float a = i * TAU / n + U(-.25f, .25f), c = cosf(a), s = sinf(a), f = S + zt * .62f, t = S * .6f, k = (f + t) / 2 + U(-3, 9);
        float A[3] = { c * f, s * f, 2 }, K[3] = { c * k, s * k, zt / 2 }, T[3] = { c * t, s * t, zt };
        put(L, CAP, 0, A[0], A[1], A[2], toward(K[0] - A[0], K[1] - A[1], K[2] - A[2]), U(3.6f, 6), 4.6f, sqrtf((k - f) * (k - f) + zt * zt / 4), 0, 0);
        put(L, CAP, 0, K[0], K[1], K[2], toward(T[0] - K[0], T[1] - K[1], T[2] - K[2]), 5.2f, 6.5f, sqrtf((k - t) * (k - t) + zt * zt / 4), 0, 0);
        put(L, CYL, 0, A[0], A[1], 1.5f, ID, 8, 6, 1.7f, 0, 0);
    }
    put(L, CYL, 0, 0, 0, zt, ID, S * .8f, S + 9, 8, 0, 0);
    float z = zt + 7, w = S + 9; int k = I(0, 3);
    if (k == 0) { put(L, CUT, 0, 0, 0, z + (H - z) * .46f, rz(U(0, 3)), I(0, F->nc), (H - z) * .56f, 8, 0, 0); put(L, CUT, 0, 0, 0, z + (H - z) * .4f, rz(U(0, 3)), I(0, F->nc), (H - z) * .5f, 6, 0, 0); }
    else if (k == 1) while (z < H) { float h = U(7, 17); put(L, BOX, 0, U(-7, 7), U(-7, 7), z + h / 2, rz(U(0, 1.5f)), w * U(.5f, 1), w * U(.4f, 1), h / 2 + .3f, .6f, 0); z += h; w *= .86f; }
    else for (int i = 0; i < 8; i++) { float a = U(0, TAU), t = U(0, .75f), u = U(.45f, 1); put(L, CAP, 0, 0, 0, z - 3, toward(cosf(a) * t, sinf(a) * t, 1), 6, 3.2f, (H - z) * u, 0, 0); }
}
static void bar(List *L, const float *a, const float *b, float w) { float d[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }; put(L, CAP, 0, a[0], a[1], a[2], toward(d[0], d[1], d[2]), w, w, len3(d), 0, 0); }
static void lattice(List *L, Rnd *r, const Photo *F, float H)
{
    int n = I(3, 7), N = I(4, 7); float ph = 0, tw = U(-.5f, .5f), q[7][7][3], Rr[8];
    put(L, CYL, 0, 0, 0, 2, ID, 34, 33, 2, 0, 0);
    for (int i = 0; i <= N; i++) { float R = 14 + 20 * F->row[(i * 3 + I(0, 3)) % 24] * (1 - .25f * i / N) + (i ? 0 : 6); Rr[i] = R; ph += tw; for (int j = 0; j < n; j++) { float a = ph + j * TAU / n; q[i][j][0] = R * cosf(a); q[i][j][1] = R * sinf(a); q[i][j][2] = 2 + i * (H - 4) / N; } }
    for (int i = 0; i < N; i++) {
        for (int j = 0; j < n; j++) { bar(L, q[i][j], q[i + 1][j], 2.9f); bar(L, q[i][j], q[i + 1][(j + 1) % n], 2.6f); put(L, ELL, 0, q[i + 1][j][0], q[i + 1][j][1], q[i + 1][j][2], ID, 4.4f, 4.4f, 4.4f, 0, 0); }
        if (rf(r) < .45f) put(L, CYL, 0, 0, 0, q[i + 1][0][2] - 2, ID, fmaxf(Rr[i + 1] - 6, 3), Rr[i + 1] + 1, 3.2f, 0, 0);
    }
    put(L, STAR, 0, 0, 0, H * .27f, rz(1), I(4, 8), 10, .6f, H * .27f, 0); put(L, CYL, 0, 0, 0, H * .56f, ID, 8, 1.5f, H * .06f, 0, 0);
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
static void ribbon(List *L, Rnd *r, const Photo *F, float H)
{
    enum { N = 150 }; float a = U(1.2f, 2.6f) * TAU, p0 = U(0, 6), w = U(10, 17), tq = U(.5f, 1.6f) * (float)M_PI, C[N][3]; int k = I(2, 5);
    for (int i = 0; i < N; i++) { float t = i / (N - 1.f), R = 20 * (1 + .45f * sinf(k * (float)M_PI * t + p0)) * (1 - .2f * t); C[i][0] = R * cosf(a * t); C[i][1] = R * sinf(a * t); C[i][2] = 3 + (H - 6) * (t + .05f * sinf(TAU * t * k)); }
    for (int i = 0; i < N; i++) {
        const float *A = C[i ? i - 1 : 0], *B = C[i < N - 1 ? i + 1 : i]; float t = i / (N - 1.f), d[3] = { B[0] - A[0], B[1] - A[1], B[2] - A[2] }, up[3] = { 0, 0, 1 }, u[3], v[3], e[3], g[3], f = tq * t;
        unit(d); cross(up, d, u); unit(u); cross(d, u, v);
        for (int q = 0; q < 3; q++) e[q] = u[q] * cosf(f) + v[q] * sinf(f);
        cross(d, e, g);
        put(L, BOX, 0, C[i][0], C[i][1], C[i][2], axes(e, g, d), w * (.55f + .6f * F->row[(int)(t * 23)]), 2.6f, 2.2f, .4f, 0);
    }
    put(L, STAR, 0, 0, 0, 2, ID, I(5, 10), 32, .75f, 2.2f, 0); put(L, CYL, 0, 0, 0, H * .36f, ID, 6, 4, H * .36f, 0, 0);
}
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
static void fins(List *L, Rnd *r, const Photo *F, float H)
{
    int n = I(5, 12), c = I(0, F->nc);
    put(L, CYL, 0, 0, 0, H * .4f, ID, 7, 4, H * .4f, 0, 0);
    for (int i = 0; i < n; i++) {
        float s = H * (.30f + .26f * br(F, (float)i / n, .5f)), a = TAU * i / n; Mat q = rz(a);
        put(L, CUT, 0, q.m[0] * s * .42f, q.m[3] * s * .42f, s * .8f + H * .38f * ((i * I(1, 4)) % n) / n * .9f, mm(q, ry(U(-.2f, .35f))), (c + i % 2) % F->nc, s * .72f, 2.6f, 0, 0);
    }
    put(L, CYL, 0, 0, 0, 2, ID, 27, 24, 2.2f, 0, 0);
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
enum { NB = 13, NR = 12 };
static const struct { const char *name; Body f; } B[NB] = { { "ruin", ruin }, { "tubes", tubes }, { "machine", machine }, { "slabs", slabs }, { "crystals", crystals }, { "legs", legs }, { "lattice", lattice },
    { "blocks", blocks }, { "ribbon", ribbon }, { "totem", totem }, { "fins", fins }, { "rings", rings }, { "strata", strata } };
enum { TWIST, LEAN, PINCH, SPLIT, BORED, PIXEL, RIBBED, STUDS, GIANT, SWAP, SKIN, DOUBLE };
static const char *RN[NR] = { "twist", "lean", "pinch", "split", "bored", "pixel", "ribbed", "studs", "giant", "swap", "skin", "double" };
/* which of the five numbers are sizes */
static const uint8_t SIZE[11] = { 15, 7, 3, 6, 10, 7, 7, 7, 15, 14, 7 }, BIG[11] = { 7, 7, 3, 6, 10, 7, 7, 7, 7, 14, 7 };

/* what takes away comes last */
static void away_last(List *L)
{
    static Prim t[MAX_PRIM]; int n = 0;
    for (int w = 0; w < 2; w++) for (int i = 0; i < L->n; i++) if ((L->p[i].f[1] > 0) == w) t[n++] = L->p[i];
    memcpy(L->p, t, n * sizeof(Prim));
}

void plan_make(Plan *P, const Photo *F, uint32_t seed)
{
    Rnd rr, *r = &rr;
    rnd_seed(r, F->seed, seed);
    P->n = 0; memset(P->w, 0, sizeof(P->w));
    int b = I(0, NB), nr = rf(r) < .7f ? 2 : 3, rule[3]; unsigned has = 0;
    float H = U(84, 132), *w = P->w; List L = { P->p, 0 };
    P->rules[0] = 0;
    for (int i = 0; i < nr; i++) { do rule[i] = I(0, NR); while (has >> rule[i] & 1); has |= 1u << rule[i]; }
    for (int i = 0; i < nr; i++) snprintf(P->rules + strlen(P->rules), sizeof(P->rules) - strlen(P->rules), "%s%s", i ? " " : "", RN[rule[i]]);
#define HAS(x) (has >> (x) & 1)
    B[b].f(&L, r, F, H);
    snprintf(P->body, sizeof(P->body), "%s", B[b].name);
    w[0] = H; w[23] = 1; P->H = H;
    if (HAS(SWAP)) {                                   /* the upper half is something else */
        static Prim q[MAX_PRIM]; List Q = { q, 0 }; int b2 = (b + 1 + I(0, NB - 1)) % NB, n = 0; float c = H * U(.4f, .6f);
        B[b2].f(&Q, r, F, H);
        for (int i = 0; i < L.n; i++) if (L.p[i].f[5] < c) L.p[n++] = L.p[i];
        L.n = n;
        for (int i = 0; i < Q.n && L.n < MAX_PRIM; i++) if (q[i].f[5] >= c - 4) L.p[L.n++] = q[i];
        put(&L, CYL, 0, 0, 0, c * .5f, ID, 8, 8, c * .5f + 6, 0, 0);
        snprintf(P->body, sizeof(P->body), "%s+%s", B[b].name, B[b2].name);
    }
    if (HAS(GIANT)) {                                  /* one part is far too big */
        int c[MAX_PRIM], n = 0;
        for (int i = 0; i < L.n; i++) if (L.p[i].f[1] == 0 && L.p[i].f[5] > H * .25f && (int)L.p[i].f[0] != CAP) c[n++] = i;
        if (n) { float *f = L.p[c[I(0, n)]].f, k = U(1.6f, 2.1f); for (int i = 0; i < 5; i++) if (BIG[(int)f[0]] >> i & 1) f[15 + i] = fminf(f[15 + i] * k, 46); }
    }
    if (HAS(DOUBLE)) {                                 /* a small one beside it */
        float s = U(.45f, .65f), ox = U(22, 28) * (rf(r) < .5f ? -1 : 1), oy = U(-8, 8); int n = L.n;
        for (int i = 0; i < n && L.n < MAX_PRIM; i++) {
            Prim q = L.p[i]; for (int d = 0; d < 3; d++) q.f[3 + d] *= s;
            q.f[3] += ox; q.f[4] += oy;
            for (int k = 0; k < 5; k++) if (SIZE[(int)q.f[0]] >> k & 1) q.f[15 + k] *= s;
            L.p[L.n++] = q;
        }
        for (int i = 0; i < n; i++) L.p[i].f[3] -= ox * .35f;
        /* (the small one's openings would cut the big one: leave them out) */
        int k = n; for (int i = n; i < L.n; i++) if (L.p[i].f[1] == 0) L.p[k++] = L.p[i];
        L.n = k; away_last(&L);
    }
    int solid[MAX_PRIM], ns = 0;
    for (int i = 0; i < L.n; i++) if (L.p[i].f[1] == 0) solid[ns++] = i;
    if (HAS(STUDS) && ns) for (int k = I(6, 13); k > 0; k--) {
        const float *f = L.p[solid[I(0, ns)]].f; float a = U(0, TAU), z = fmaxf(f[5] + U(-8, 8), 6), m = fminf(24, fmaxf(fmaxf(f[15], f[16]), 8)), t = U(.8f, 1.3f), l = m * 1.2f + U(5, 12);
        put(&L, CAP, 0, f[3], f[4], z, toward(cosf(a), sinf(a), t), 6, 3.6f, l, 0, 0);
    }
    if (HAS(BORED)) for (int k = I(1, 4); k > 0; k--) { float a = (rf(r) < .5f ? 0 : 1.571f) + U(-.2f, .2f), s = U(8, 15); put(&L, ARCH, 1, U(-14, 14), U(-10, 10), U(s + 8, H * .85f), rz(a), s, s * U(.1f, .6f), 70, 0, 0); }
    if (HAS(TWIST)) w[1] = U(.8f, 2.2f) * (rf(r) < .5f ? -1 : 1);
    if (HAS(LEAN)) { static const float m[3] = { 0, .5f, .8f }; w[2] = U(12, 24) * (rf(r) < .5f ? -1 : 1); w[3] = U(-10, 10); w[4] = m[I(0, 3)]; }
    if (HAS(PINCH)) { w[21] = U(.3f, .5f) * (rf(r) < .5f ? -1 : 1); w[22] = H * U(.35f, .65f); w[23] = H * U(.1f, .2f); }
    if (HAS(SPLIT)) { float a = U(0, TAU), m = U(8, 14); w[8] = cosf(a) * .6f; w[9] = sinf(a) * .6f; w[10] = .8f; w[11] = .8f * H * U(.35f, .6f); w[12] = cosf(a + 1.571f) * m; w[13] = sinf(a + 1.571f) * m; w[14] = 0; }
    if (HAS(PIXEL)) { static const float q[3] = { 6, 8, 10 }; w[5] = q[I(0, 3)]; w[6] = U(0, .5f) * H; w[7] = w[6] + H * U(.3f, .5f); }
    if (HAS(RIBBED)) { w[15] = U(4, 7); w[16] = U(1.4f, 2.2f); w[17] = fmaxf(U(0, .4f) * H, 4); w[18] = w[17] + H * U(.35f, .6f); }
    if (HAS(SKIN)) { w[19] = U(2.5f, 4.5f); w[20] = F->nc; }
    P->n = L.n;
}
