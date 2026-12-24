/* FOSSIL - see show.h */
#include <stdlib.h>
#include <string.h>
#include "show.h"

const Skin SKIN[WAYS] = { { RGB(0xe9eef2), RGB(0x0b1b26), RGB(0xffffff) }, { RGB(0xf8d4e2), RGB(0x182ceb), RGB(0xf8d4e2) }, { RGB(0xffd43b), RGB(0x17130f), RGB(0xffffff) },
    { RGB(0xe3dcf6), RGB(0x3b2163), RGB(0xffffff) }, { RGB(0xfbdccb), RGB(0x6b1c33), RGB(0xffffff) } };
#define SKY  RGB(0x8fd6f7)
#define ROSE RGB(0xff9ec4)
#define HOT  RGB(0xff5c38)
#define TOPH (SH - BAR)

static int way;
static uint32_t photo[SW * SH], *pic;                   /* pic: half size, lies on the ground in LIFT */
static const Grid *grid; static Thing thing;
static Model body, sheets, net;
static Ink ink, plain;                                  /* plain: not painted yet (FOLD and MELT) */
static float top;

static float clamp(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float ease(float x) { x = clamp(x, 0, 1); return x * x * (3 - 2 * x); }
static float out3(float x) { x = 1 - clamp(x, 0, 1); return 1 - x * x * x; }
static float lerp(float a, float b, float k) { return a + (b - a) * k; }
static uint32_t avg(const uint32_t *p, int x0, int y0, int x1, int y1, int w)
{
    unsigned r = 0, g = 0, b = 0, n = 0;
    for (int y = y0; y < y1; y += 2) for (int x = x0; x < x1; x += 2, n++) { uint32_t c = p[y * w + x]; r += c >> 16 & 255; g += c >> 8 & 255; b += c & 255; }
    return n ? 0xff000000u | (r / n) << 16 | (g / n) << 8 | b / n : 0xff000000u;
}
static float light_of(uint32_t c) { return ((c >> 16 & 255) + (c >> 8 & 255) + (c & 255)) / 765.f; }

void show_way(int w) { way = w; }

/* ---------- the object, from where each way looks at it ---------- */

static View look_from(float yaw)
{
    int flat = way == LIFT || way > PIECES;              /* the photo lies under it, so it's seen from a little higher */
    View v = { yaw, way == LIFT ? .52f : flat ? .43f : .25f, 0, SW / 2.f, 0, top / 2, 0, 0, 0, 0, 0 };
    if (flat) { v.zoom = clamp(560 / (top * .87f + 52), 2.6f, 3.9f); v.mid = top * .36f; v.cy = 366 + (top * .5f - v.mid) * v.zoom * .3f; }
    else { v.zoom = clamp(585 / (top * .97f + 34), 3, 6); v.cy = 352; }
    return v;
}

/* ---------- LIFT: little squares of the photo rise into columns ---------- */

enum { CX = 48, CY = 36 };
static uint32_t ccol[CX * CY], ctop[CX * CY]; static float clum[CX * CY], cobj[CX * CY], cjit[CX * CY];
static uint8_t LT[64][256];
static void lights(void) { if (!LT[63][255]) for (int l = 0; l < 64; l++) for (int i = 0; i < 256; i++) LT[l][i] = (uint8_t)(lit((uint32_t)i, l / 63.f * 1.05f) & 255); }
static uint32_t lamp(uint32_t c, float l) { int k = (int)(l / 2.6f * 63 * .92f); const uint8_t *t = LT[k < 0 ? 0 : k > 63 ? 63 : k]; return 0xff000000u | (uint32_t)t[c >> 16 & 255] << 16 | (uint32_t)t[c >> 8 & 255] << 8 | t[c & 255]; }

static void quad(const float *x, const float *y, uint32_t c)
{
    float lo = fminf(fminf(y[0], y[1]), fminf(y[2], y[3])), hi = fmaxf(fmaxf(y[0], y[1]), fmaxf(y[2], y[3]));
    int a = (int)ceilf(lo), b = (int)floorf(hi);
    if (a < 0) a = 0;
    if (b >= TOPH) b = TOPH - 1;
    for (int j = a; j <= b; j++) {
        float l = 1e9f, r = -1e9f;
        for (int i = 0; i < 4; i++) { int k = (i + 1) & 3; float y0 = y[i], y1 = y[k]; if ((y0 <= j && y1 >= j) || (y1 <= j && y0 >= j)) { float f = y1 != y0 ? (j - y0) / (y1 - y0) : 0, X = x[i] + (x[k] - x[i]) * f; if (X < l) l = X; if (X > r) r = X; if (y0 == y1) { l = fminf(l, x[k]); r = fmaxf(r, x[k]); } } }
        int p = (int)ceilf(l), q = (int)ceilf(r);
        if (p < 0) p = 0;
        if (q > SW) q = SW;
        for (uint32_t *o = px + j * SW + p, *e = px + j * SW + q; o < e; o++) *o = c;
    }
}
static void columns(const View *v, const float *h, const uint32_t *col, float least)
{
    static float shade[CX * CY];
    float P = 200.f / CX, s = sinf(v->yaw), c = cosf(v->yaw), ux, uy;
    sun_dir(v, &ux, &uy);
    for (int j = 0; j < CY; j++) for (int i = 0; i < CX; i++) {        /* does a neighbour stand in the sun? */
        float H = h[j * CX + i], block = 0, x = i + .5f, y = j + .5f, sky = 0;
        for (int k = 1; k < 16; k++) { int a = (int)(x + ux * k), b = (int)(y - uy * k); if (a < 0 || b < 0 || a >= CX || b >= CY) break; float up = h[b * CX + a] - H - k * P * .99f; if (up > 0) { block = fmaxf(block, clamp(up / 4, 0, 1)); if (block >= 1) break; } }
        for (int d = 0; d < 4; d++) { int a = i + (d == 0) - (d == 1), b = j + (d == 2) - (d == 3); if (a >= 0 && b >= 0 && a < CX && b < CY) sky += clamp((h[b * CX + a] - H) / 30, 0, 1); }
        shade[j * CX + i] = 1.23f * (1 - block) + .98f * (1 - sky * .16f);
    }
    float lx = (s > 0 ? -1 : 1), ly = (c > 0 ? -1 : 1), nx = 1.75f * fmaxf(0, lx * ux * .711f), ny = 1.75f * fmaxf(0, ly * uy * .711f);
    for (int jj = 0; jj < CY; jj++) for (int ii = 0; ii < CX; ii++) {     /* the far ones first */
        int i = s > 0 ? CX - 1 - ii : ii, j = c > 0 ? jj : CY - 1 - jj;    /* (row 0 is the top of the photo: y up) */
        float H = h[j * CX + i];
        if (H < least) continue;
        float x0 = -100 + i * P, x1 = x0 + P + .05f, y1 = 75 - j * P, y0 = y1 - P - .05f, X[4], Y[4], sun = shade[j * CX + i] > 1.5f ? 1 : .35f; uint32_t k = col[j * CX + i];
        float ex = lx > 0 ? x1 : x0, ey = ly > 0 ? y1 : y0; int ni = i + (int)lx, nj = j - (int)ly;
        float hx = ni >= 0 && ni < CX ? h[j * CX + ni] : 0, hy = nj >= 0 && nj < CY ? h[nj * CX + i] : 0;
        for (int side = 0; side < 2; side++) {
            float base = side ? hy : hx, lamp_ = (side ? ny : nx) * sun + .80f, n = 3;
            if (H - base < .2f) continue;
            for (int q = 0; q < n; q++) {                /* darker further down, between the others */
                float a = base + (H - base) * q / n, b = base + (H - base) * (q + 1) / n, m = lamp_ * (.62f + .38f * (q + 1) / n);
                float ax = side ? x0 : ex, ay = side ? ey : y0, bx = side ? x1 : ex, by = side ? ey : y1;
                view_at(v, ax, ay, a, X, Y); view_at(v, bx, by, a, X + 1, Y + 1); view_at(v, bx, by, b, X + 2, Y + 2); view_at(v, ax, ay, b, X + 3, Y + 3);
                quad(X, Y, lamp(k, m));
            }
        }
        view_at(v, x0, y0, H, X, Y); view_at(v, x1, y0, H, X + 1, Y + 1); view_at(v, x1, y1, H, X + 2, Y + 2); view_at(v, x0, y1, H, X + 3, Y + 3);
        quad(X, Y, lamp(k, shade[j * CX + i]));
    }
}
static uint32_t other[SW * SH];                          /* a second screen, to fade between two pictures */
static void blend(const uint32_t *b, float k) { int q = (int)(k * 256); for (int i = 0; i < SW * TOPH; i++) px[i] = mix(px[i], b[i], q); }

static int form_lift(double t, double since)
{
    static float h[CX * CY]; static uint32_t c[CX * CY];
    View to = since >= 0 ? look_from(.49f) : (View){ .49f, .52f, 3.7f, SW / 2, 372, 42, 0, 0, 0, 0, 0 }, v = to; static View was; static int have;
    if (t < .02) have = 0;
    if (since >= 0 && have) { float k = ease((float)since / 1.2f); v.zoom = lerp(was.zoom, to.zoom, k); v.cy = lerp(was.cy, to.cy, k); v.mid = lerp(was.mid, to.mid, k); }
    if (since < 0) { was = to; have = 1; }
    float a = ease((float)t / 1.25f), up = ease(((float)t - .85f) / 1.3f), cross = since < 0 ? 0 : ease(((float)since - 1.75f) / .6f);
    v.el = lerp((float)M_PI / 2 - .001f, v.el, a); v.yaw = lerp(0, v.yaw, a); v.zoom = lerp(SW / 200.f, v.zoom, a); v.cy = lerp(SH / 2, v.cy, a); v.mid = lerp(0, v.mid, a);
    for (int j = 0; j < CY; j++) for (int i = 0; i < CX; i++) {
        int k = j * CX + i; float r = hypotf((i - CX / 2 + .5f) / (CX / 2), (j - CY / 2 + .5f) / (CY / 2)), m = since < 0 ? 0 : ease(((float)since - r * .45f - cjit[k] * .2f) / 1.05f);
        float w = clum[k] * 30 * clamp(1.2f - r, 0, 1) * (.72f + .28f * sinf((float)t * 2.1f + r * 5 + cjit[k] * 2)) + 1.2f;
        h[k] = lerp(w * up, cobj[k], m); c[k] = m > 0 ? mix(ccol[k], ctop[k], (int)(m * 256)) : ccol[k];
    }
    if (cross < 1) { ground_draw(since < 0 ? NULL : &body, &v, SKIN[LIFT].ground, pic, SW / 2, SH / 2, since < 0 ? 0 : ease((float)since / 1.3f)); if (up > 0) columns(&v, h, c, since > 0 ? .5f : .05f); }
    if (cross > 0) {
        uint32_t *keep = px; if (cross < 1) px = other;
        ground_draw(&body, &v, SKIN[LIFT].ground, pic, SW / 2, SH / 2, 1); model_draw(&body, &v, &ink, L_PLAIN, -1, 1e6f, NULL);
        px = keep; if (cross < 1) blend(other, cross);
    }
    return since > 2.6;
}
static void make_lift(double t, float part)
{
    float lift[256], open = ease((float)t / 1.0f) * (1 - ease((part - .97f) / .03f)); int n = (int)(top / 4) + 1; float b = part * n;
    View v = look_from(.49f); float k = open; v.zoom *= 1 - .10f * k; v.cy += 34 * k; v.cx += 118 * k;
    for (int s = 0; s < 256; s++) { float d = s - b; lift[s] = open * (d <= -1 ? 0 : d < 0 ? ease(d + 1) * 10 : 10 + d * 4); }
    ground_draw(&body, &v, SKIN[LIFT].ground, pic, SW / 2, SH / 2, 1);
    if (open > .001f) model_draw(&sheets, &v, &ink, L_PLAIN, -1, 1e6f, lift); else model_draw(&body, &v, &ink, L_PLAIN, -1, 1e6f, NULL);
}

/* ---------- SLICE: the photo becomes lines ---------- */

enum { LW = SW / 2, LH = SH / 2 };
static float *lum, *far_;                                 /* brightness, soft; distance to the object's outline (below 0: inside) */
static int have_far; static uint8_t WAVE[1024];
static void box(float *a, float *b, int r)               /* one soft pass, both ways */
{
    for (int y = 0; y < LH; y++) { float s = 0; const float *p = a + y * LW; for (int x = -r; x <= r; x++) s += p[x < 0 ? 0 : x]; for (int x = 0; x < LW; x++) { b[y * LW + x] = s / (2 * r + 1); s += p[x + r + 1 < LW ? x + r + 1 : LW - 1] - p[x - r < 0 ? 0 : x - r]; } }
    for (int x = 0; x < LW; x++) { float s = 0; for (int y = -r; y <= r; y++) s += b[(y < 0 ? 0 : y) * LW + x]; for (int y = 0; y < LH; y++) { a[y * LW + x] = s / (2 * r + 1); s += b[(y + r + 1 < LH ? y + r + 1 : LH - 1) * LW + x] - b[(y - r < 0 ? 0 : y - r) * LW + x]; } }
}
static void edt1(const float *f, float *d, int n, int *v, float *z)
{
    int k = 0; v[0] = 0; z[0] = -1e18f; z[1] = 1e18f;
    for (int q = 1; q < n; q++) { float s; while ((s = ((f[q] + (float)q * q) - (f[v[k]] + (float)v[k] * v[k])) / (2 * q - 2 * v[k])) <= z[k]) k--; v[++k] = q; z[k] = s; z[k + 1] = 1e18f; }
    k = 0;
    for (int q = 0; q < n; q++) { while (z[k + 1] < q) k++; d[q] = (float)(q - v[k]) * (q - v[k]) + f[v[k]]; }
}
static void distance_to(const uint8_t *m, int on, float *o)
{
    static float a[LW], b[LW], z[LW + 1]; static int v[LW];
    for (int y = 0; y < LH; y++) { for (int x = 0; x < LW; x++) a[x] = m[y * LW + x] == on ? 0 : 1e8f; edt1(a, o + y * LW, LW, v, z); }
    for (int x = 0; x < LW; x++) { for (int y = 0; y < LH; y++) a[y] = o[y * LW + x]; edt1(a, b, LH, v, z); for (int y = 0; y < LH; y++) o[y * LW + x] = sqrtf(b[y]); }
}
static void outline(void)                                /* where the object will stand */
{
    static uint8_t m[LW * LH]; static float in[LW * LH]; uint32_t *keep = px; View v = look_from(.5f);
    px = other; for (int i = 0; i < SW * SH; i++) px[i] = 0;
    model_draw(&body, &v, &ink, L_PLAIN, -1, 1e6f, NULL); px = keep;
    for (int y = 0; y < LH; y++) for (int x = 0; x < LW; x++) m[y * LW + x] = other[y * 2 * SW + x * 2] != 0;
    distance_to(m, 1, far_); distance_to(m, 0, in);
    for (int i = 0; i < LW * LH; i++) far_[i] -= in[i];
    box(far_, in, 1);
    have_far = 1;
}
typedef struct { float t, on, tight, hot; const float *f; } LJob;
static float field[LW * LH];
static void field_rows(int b, void *arg)
{
    LJob *J = arg;
    for (int y = LH * b / 16; y < LH * (b + 1) / 16; y++) for (int x = 0; x < LW; x++) {
        int i = y * LW + x; float f = lum[i] * 8 + J->t * .32f;
        if (J->tight > 0) { float d = far_[i], w = d <= 0 ? 1 : 1 - d / (190 * J->tight + 1); w = w <= 0 ? 0 : powf(w, .7f); w *= J->tight; f = f * (1 - w) + (d / 23 + J->t * .32f) * w; }
        field[i] = f;
    }
}
static void line_rows(int b, void *arg)
{
    LJob *J = arg; const uint32_t P = SKIN[SLICE].ground, I = SKIN[SLICE].ink; int on = (int)(J->on * 256);
    for (int y = TOPH * b / 16; y < TOPH * (b + 1) / 16; y++) {
        int v = y / 2 < LH - 2 ? y / 2 : LH - 2; float fy = (y & 1) * .5f; uint32_t *o = px + y * SW;
        for (int x = 0; x < SW; x++) {
            int u = x / 2 < LW - 2 ? x / 2 : LW - 2; const float *p = field + v * LW + u; float fx = (x & 1) * .5f, a = p[0] + (p[1] - p[0]) * fx, c = p[LW] + (p[LW + 1] - p[LW]) * fx, f = a + (c - a) * fy;
            float g = fabsf(p[1] - p[0]) + fabsf(p[LW] - p[0]);              /* how close the lines are here */
            float s = (WAVE[(int)((f - floorf(f)) * 1024) & 1023] / 127.5f - 1) * .22f / (g + .004f) + .5f;
            int k = s <= 0 ? 0 : s >= 1 ? 256 : (int)(s * 256); uint32_t n = I;
            if (J->hot > 0 && far_[v * LW + u] < 0) n = mix(I, HOT, (int)(J->hot * 256));
            uint32_t q = mix(P, n, k);
            o[x] = on >= 256 ? q : mix(photo[y * SW + x], q, on);
        }
    }
}
static int form_slice(double t, double since)
{
    if (since >= 0 && !have_far) outline();
    LJob J = { (float)t, ease((float)t / 1.0f), since < 0 ? 0 : ease((float)since / 1.9f), since < 0 ? 0 : ease(((float)since - .7f) / .9f), NULL };
    if (!have_far) J.tight = J.hot = 0;
    par(16, field_rows, &J); par(16, line_rows, &J);
    return since > 3;
}
/* one layer of the object, seen from above: into px, `scale` dots per mm, squashed by `sq` */
static void slice_draw(int k, float cx, float cy, float scale, float sq, uint32_t in, uint32_t edge, int line)
{
    if (k < 0) k = 0;
    if (k >= grid->nz) k = grid->nz - 1;
    const uint8_t *g = grid->o + (size_t)k * GN * GN; float r = 52 * scale, st = 1 / (scale * GH), soft = line ? 1 : fmaxf(scale * GH * 2.6f, 3.4f);
    int y0 = (int)(cy - r * sq), y1 = (int)(cy + r * sq), x0 = (int)(cx - r), x1 = (int)(cx + r);
    for (int y = y0 < 0 ? 0 : y0; y <= y1 && y < SH; y++) {
        float v = GN / 2 - .5f - (cy - y) / sq * st; int j = (int)v;
        v = GN - 1 - v; j = (int)v;                       /* (the far side is up) */
        if (v < 0 || j >= GN - 1) continue;
        float fy = v - j; uint32_t *o = px + y * SW;
        for (int x = x0 < 0 ? 0 : x0; x <= x1 && x < SW; x++) {
            float u = GN / 2 - .5f + (x - cx) * st; int i = (int)u;
            if (u < 0 || i >= GN - 1) continue;
            const uint8_t *p = g + j * GN + i;
            if (!(p[0] | p[1] | p[GN] | p[GN + 1])) continue;
            float fx = u - i, a = (p[0] * (1 - fx) + p[1] * fx) * (1 - fy) + (p[GN] * (1 - fx) + p[GN + 1] * fx) * fy;
            if (line) { if (a >= 200) o[x] = in; else if (a > 40) { int e = (int)(a < 90 ? (a - 40) * 5.1f : a > 150 ? (200 - a) * 5.1f : 256); o[x] = mix(a > 128 ? in : o[x], edge, e > 256 ? 256 : e); } }
            else { int e = (int)((a - 128) * soft + 128); if (e > 0) o[x] = mix(o[x], in, e > 256 ? 256 : e); }
        }
    }
}
static uint32_t *stack; static int stacked;
static void make_slice(double t, float part)
{
    int n = (int)(top / GH), k = (int)(part * n); (void)t;
    float hz = clamp(500 / (top + 1), 2.4f, 4), sc = 3.2f; const Skin *s = &SKIN[SLICE];
    if (k > n) k = n;
    if (stacked < 0) { for (int i = 0; i < SW * SH; i++) stack[i] = s->ground; stacked = 0; }
    uint32_t *keep = px; px = stack;
    for (; stacked <= k; stacked += 4) slice_draw(stacked, 236, 602 - stacked * GH * hz, sc, .42f, s->ground, s->ink, 1);
    px = keep; memcpy(px, stack, SW * SH * 4);
    slice_draw(k, 236, 602 - k * GH * hz, sc, .42f, HOT, HOT, 0);
    slice_draw(k, 696, 352, 5.5f, 1, s->ink, s->ink, 0);
}
/* ---------- PIECES: the photo comes apart ---------- */

enum { MAXP = 26, SQ = 4 };
#define FRAME 26
#define FS ((SW - 2 * FRAME) / (float)SW)                 /* the photo has a border here */
typedef struct { int x0, y0, w, h; uint32_t *p; uint8_t *sh; int sw, shh; float cx, cy, turn, depth, tx, ty; } Bit;
static Bit bit[MAXP]; static int nbit;

static void bits_free(void) { for (int i = 0; i < nbit; i++) { free(bit[i].p); free(bit[i].sh); } nbit = 0; }
static int bits_make(void)
{
    enum { W = 160, H = 120 }; static float f[W * H][5], m[MAXP][5]; static uint8_t id[W * H]; static float soft[W * H], tmp[W * H]; Rnd r; rnd_seed(&r, 11, photo[SW * 200 + 300]);
    bits_free();
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { uint32_t c = avg(photo, x * SW / W, y * SH / H, (x + 1) * SW / W, (y + 1) * SH / H, SW); float R = c >> 16 & 255, G = c >> 8 & 255, B = c & 255, *q = f[y * W + x]; q[0] = (R + G + B) / 7.6f; q[1] = (R - G) / 2.4f; q[2] = (B - (R + G) / 2) / 3; q[3] = x * .78f; q[4] = y * .78f; }
    for (int k = 0; k < MAXP; k++) memcpy(m[k], f[ri(&r, 0, H) * W + ri(&r, 0, W)], sizeof(m[k]));
    for (int it = 0; it < 9; it++) {
        static double s[MAXP][6]; memset(s, 0, sizeof(s));
        for (int i = 0; i < W * H; i++) { float best = 1e18f; int b = 0; for (int k = 0; k < MAXP; k++) { float d = 0; for (int e = 0; e < 5; e++) { float t = f[i][e] - m[k][e]; d += t * t; } if (d < best) { best = d; b = k; } } id[i] = (uint8_t)b; for (int e = 0; e < 5; e++) s[b][e] += f[i][e]; s[b][5]++; }
        for (int k = 0; k < MAXP; k++) if (s[k][5] > 0) for (int e = 0; e < 5; e++) m[k][e] = (float)(s[k][e] / s[k][5]); else memcpy(m[k], f[ri(&r, 0, W * H)], sizeof(m[k]));
    }
    float sx = (float)SW / W; const int thick = 11, pad = 6;
    for (int k = 0; k < MAXP; k++) {
        for (int i = 0; i < W * H; i++) soft[i] = id[i] == k;
        for (int pass = 0; pass < 3; pass++) { memcpy(tmp, soft, sizeof(soft)); for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { float s = 0; for (int v = -1; v <= 1; v++) for (int u = -1; u <= 1; u++) { int a = x + u, b = y + v; a = a < 0 ? 0 : a >= W ? W - 1 : a; b = b < 0 ? 0 : b >= H ? H - 1 : b; s += tmp[b * W + a]; } soft[y * W + x] = s / 9; } }
        int x0 = W, y0 = H, x1 = -1, y1 = -1, n = 0;
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if (soft[y * W + x] > .56f) { n++; if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
        if (n < 60) continue;
        Bit *b = &bit[nbit]; memset(b, 0, sizeof(*b));
        b->x0 = (int)(x0 * sx) - pad - 8; b->y0 = (int)(y0 * sx) - pad - 8; b->w = (int)((x1 - x0 + 1) * sx) + 2 * pad + 16 + thick; b->h = (int)((y1 - y0 + 1) * sx) + 2 * pad + 16 + thick;
        b->p = calloc((size_t)b->w * b->h, 4); uint8_t *in = malloc((size_t)b->w * b->h); b->sw = b->w / SQ + 12; b->shh = b->h / SQ + 12; b->sh = calloc(b->sw * b->shh, 1);
        if (!b->p || !in || !b->sh) { free(b->p); free(in); free(b->sh); return nbit > 0; }
        double cx = 0, cy = 0, cn = 0;
        for (int y = 0; y < b->h; y++) for (int x = 0; x < b->w; x++) {
            float u = (b->x0 + x + .5f) / sx - .5f, v = (b->y0 + y + .5f) / sx - .5f, a = 0;
            if (u > -1 && v > -1 && u < W && v < H) { u = clamp(u, 0, W - 1.01f); v = clamp(v, 0, H - 1.01f); int i = (int)u, j = (int)v; float fx = u - i, fy = v - j; const float *q = soft + j * W + i; a = (q[0] * (1 - fx) + q[1] * fx) * (1 - fy) + (q[W] * (1 - fx) + q[W + 1] * fx) * fy; }
            int X = b->x0 + x, Y = b->y0 + y; a = X < 0 || Y < 0 || X >= SW || Y >= SH ? 0 : clamp((a - .56f) * 9 + .5f, 0, 1);
            in[y * b->w + x] = (uint8_t)(a * 255); if (a > .5f) { cx += X; cy += Y; cn++; }
        }
        b->cx = (float)(cx / (cn + 1e-9)); b->cy = (float)(cy / (cn + 1e-9));
        for (int y = 0; y < b->h; y++) for (int x = 0; x < b->w; x++) {
            int X = b->x0 + x, Y = b->y0 + y, a = in[y * b->w + x], side = 0;
            for (int d = 1; d <= thick && a < 255; d++) if (x - d >= 0 && y - d >= 0 && in[(y - d) * b->w + x - d] > side) side = in[(y - d) * b->w + x - d];
            int al = a > side ? a : side;
            if (!al) continue;
            int px_ = X < 0 ? 0 : X >= SW ? SW - 1 : X, py = Y < 0 ? 0 : Y >= SH ? SH - 1 : Y; uint32_t c = photo[py * SW + px_], edge = mix(c, RGB(0x1c1206), 150);
            if (a) {                                     /* a thin edge of light, up and to the left */
                int e = a - (x > 2 && y > 2 ? in[(y - 3) * b->w + x - 3] : 0), g = (x < b->w - 3 && y < b->h - 3 ? in[(y + 3) * b->w + x + 3] : 0); uint32_t f_ = e > 60 ? mix(c, RGB(0xffffff), e * 110 / 255) : g < 128 ? mix(c, RGB(0), 50) : c;
                c = mix(edge, f_, a + (a >> 7));
            } else c = edge;
            b->p[y * b->w + x] = (c & 0xffffff) | (uint32_t)al << 24;
            b->sh[((y / SQ) + 6) * b->sw + x / SQ + 6] = (uint8_t)al;
        }
        free(in);
        uint8_t *t = malloc(b->sw * b->shh);
        for (int pass = 0; t && pass < 4; pass++) { memcpy(t, b->sh, b->sw * b->shh); for (int y = 1; y < b->shh - 1; y++) for (int x = 1; x < b->sw - 1; x++) { const uint8_t *q = t + y * b->sw + x; b->sh[y * b->sw + x] = (uint8_t)((q[0] * 4 + (q[1] + q[-1] + q[b->sw] + q[-b->sw]) * 2 + q[b->sw + 1] + q[b->sw - 1] + q[-b->sw + 1] + q[-b->sw - 1]) >> 4); } }
        free(t);
        b->turn = ru(&r, -.30f, .30f); b->depth = rf(&r);
        nbit++;
    }
    for (int i = 0; i < nbit; i++) for (int j = i; j > 0 && bit[j].depth < bit[j - 1].depth; j--) { Bit t = bit[j]; bit[j] = bit[j - 1]; bit[j - 1] = t; }
    return nbit > 0;
}
typedef struct { const Bit *b; float x, y, turn, size, fade; int shadow; } PJob;
static void bit_rows(int band, void *arg)
{
    PJob *J = arg; const Bit *b = J->b; int sq = J->shadow ? SQ : 1, w = J->shadow ? b->sw : b->w, h = J->shadow ? b->shh : b->h;
    float c = cosf(J->turn), s = sinf(J->turn), i = 1 / (J->size * sq), ox = (b->cx - b->x0) / sq + (J->shadow ? 6 : 0), oy = (b->cy - b->y0) / sq + (J->shadow ? 6 : 0), rx = 0, ry = 0;
    for (int k = 0; k < 4; k++) { float u = ((k & 1 ? w : 0) - ox) / i, v = ((k & 2 ? h : 0) - oy) / i; rx = fmaxf(rx, fabsf(c * u - s * v)); ry = fmaxf(ry, fabsf(s * u + c * v)); }
    int y0 = (int)(J->y - ry), y1 = (int)(J->y + ry) + 1, a0 = TOPH * band / 8, a1 = TOPH * (band + 1) / 8, x0 = (int)(J->x - rx), x1 = (int)(J->x + rx) + 1, k = (int)(J->fade * 256);
    if (y0 < a0) y0 = a0;
    if (y1 > a1) y1 = a1;
    if (x0 < 0) x0 = 0;
    if (x1 > SW) x1 = SW;
    for (int y = y0; y < y1; y++) {
        float dx = x0 - J->x + .5f, dy = y - J->y + .5f, u = (c * dx + s * dy) * i + ox, v = (-s * dx + c * dy) * i + oy, du = c * i, dv = -s * i;
        for (int x = x0; x < x1; x++, u += du, v += dv) {
            int U = (int)u, V = (int)v;
            if (u < 0 || v < 0 || U >= w || V >= h) continue;
            uint32_t *o = px + y * SW + x;
            if (J->shadow) { int a = b->sh[V * w + U]; if (a) *o = mix(*o, RGB(0x3a2400), a * k >> 8); }
            else { uint32_t q = b->p[V * w + U]; int a = q >> 24; if (a) *o = a == 255 && k == 256 ? q : mix(*o, q, a * k >> 8); }
        }
    }
}
static int form_pieces(double t, double since)
{
    static uint32_t bg; float gone = since < 0 ? 0 : ease(((float)since - .9f) / .8f); View v; const Skin *s = &SKIN[PIECES];
    bg = mix(s->ground, SKY, (int)(gone * 256));
    if (since >= 0) {
        v = look_from(.42f);
        float up = ease(((float)since - .55f) / 1.35f);
        ground_draw(&body, &v, bg, NULL, 0, 0, up);
        if (up > 0) model_draw(&body, &v, &ink, L_PLAIN, -1, top * up + .5f, NULL);
        if (since < .1) { Rnd r; rnd_seed(&r, 5, (uint32_t)nbit); for (int i = 0; i < nbit; i++) for (int k = 0; k < 30; k++) { const float *p = body.m.v + ri(&r, 0, body.m.nv) * 3; view_at(&v, p[0], p[1], p[2], &bit[i].tx, &bit[i].ty); if (bit[i].ty < TOPH - 20) break; } }
    } else g_fill(bg);
    if (t < .4) { for (int y = FRAME; y < TOPH; y++) for (int x = FRAME; x < SW - FRAME; x++) px[y * SW + x] = photo[(int)((y - FRAME) / FS) * SW + (int)((x - FRAME) / FS)]; }
    else for (int sh = 1; sh >= 0; sh--) for (int i = 0; i < nbit; i++) {
        const Bit *b = &bit[i]; float e = out3(((float)t - .4f) / 1.5f), fly = since < 0 ? 0 : ease(((float)since - b->depth * .5f) / .95f), q = (float)t * .8f + b->depth * 9;
        float hx = FRAME + b->cx * FS, hy = FRAME + b->cy * FS, x = hx + (hx - SW / 2) * .12f * e + sinf(q) * 7 * e, y = hy + (hy - TOPH / 2 - 20) * .05f * e + cosf(q * .8f) * 7 * e;
        PJob J = { b, lerp(x, b->tx, fly), lerp(y, b->ty, fly) - sinf(fly * (float)M_PI) * 70, (b->turn + sinf(q * .6f) * .05f) * e + fly * b->turn * 8, FS * (1 - .10f * e) * lerp(1, .10f, fly), 1 - ease((fly - .85f) / .15f), sh };
        if (J.fade <= 0) continue;
        if (sh) { float d = (10 + b->depth * 26) * e * (1 - fly); J.x += d; J.y += d * 1.2f; J.fade *= .42f * e * (1 - fly); if (J.fade < .02f) continue; }
        par(8, bit_rows, &J);
    }
    return since > 2.1;
}
float show_yaw(double t) { return way == PIECES ? .42f + ease((float)t / 2) * (float)t * .16f : way == LIFT ? .49f : .5f; }
static void make_pieces(double t, float part)
{
    View v = look_from(show_yaw(t)); float h = part * (top + 2);
    ground_draw(&body, &v, SKY, NULL, 0, 0, 1);
    model_draw(&net, &v, &ink, L_NET, -1, h, NULL);
    model_draw(&body, &v, &ink, L_KEEPZ, h, 1e6f, NULL);
}

/* ---------- FOLD: a corner of the photo is mirrored round and round, and the pattern stands up ---------- */

static uint32_t *cloth; static int cloth_done;            /* half size, lies on the ground. It borrows SLICE's `stack` */
static const float *ang, *rad; static int petals;          /* where every dot of it is, round the middle: borrowed from SLICE's `lum` and `far_` */
typedef struct { float open, spin, in, cut; float cs[257][2]; } KJob;
static void fold_rows(int b, void *arg)
{
    const KJob *J = arg; const float half = J->in; const uint32_t bg = SKIN[FOLD].ground;
    for (int y = LH * b / 16; y < LH * (b + 1) / 16; y++) for (int x = 0; x < LW; x++) {
        int i = y * LW + x; float r = rad[i], a = ang[i], k = J->open - (a < .5f ? a : 1 - a) * 2, u = x, v = y; uint32_t c;          /* a: 0..1 round; it opens like a fan, from the top to both sides */
        if (k > 0) {
            float t = a * 2 * petals + J->spin; int m = (int)t; t -= m; if (m & 1) t = 1 - t;
            const float *q = J->cs[(int)(t * 256)]; float U = half + r * q[0] * .9f, V = half * .75f + r * q[1] * .9f;
            U = fabsf(U); if (U > LW - 1) U = 2 * (LW - 1) - U; V = fabsf(V); if (V > LH - 1) V = 2 * (LH - 1) - V;
            k = k >= .14f ? 1 : ease(k / .14f); u += (U - u) * k; v += (V - v) * k;
        }
        int U = u < 0 ? 0 : u > LW - 1 ? LW - 1 : (int)u, V = v < 0 ? 0 : v > LH - 1 ? LH - 1 : (int)v; c = pic[V * LW + U];
        if (J->cut > 0) {                                /* its edge: petals, closing in from outside */
            float t = a * petals + J->spin * .5f; t -= (int)t; float e = r - lerp(340, 186 + 14 * sinf(t * 2 * (float)M_PI), J->cut);
            if (e > -1) c = e >= 0 ? bg : mix(c, bg, (int)((e + 1) * 256));
            else if (e > -5) c = mix(c, bg, 120);
        }
        cloth[i] = c;
    }
}
static void fold_cloth(double t, double since)
{
    static KJob J; float end = since < 0 ? 0 : (float)since, w = (float)t;
    if (cloth_done) return;
    J.open = ease((w - .35f) / 2.6f) * 1.16f; J.cut = since < 0 ? 0 : ease(end / 1.2f); J.in = 150 + 46 * sinf(w * .23f);
    J.spin = 2 * petals + .16f * w; float base = .5f + .35f * sinf(w * .17f);
    if (since >= 0) { static double at; if (since < .05) at = t - since; float s = (float)at + 1.2f * out3(end / 2.4f); J.in = 150 + 46 * sinf(s * .23f); J.spin = 2 * petals + .16f * s; base = .5f + .35f * sinf(s * .17f); if (since > 2.5) cloth_done = 1; }
    for (int i = 0; i <= 256; i++) { float a = base + (float)M_PI / petals * i / 256; J.cs[i][0] = cosf(a); J.cs[i][1] = sinf(a); }
    par(16, fold_rows, &J);
}
static View tip_over(double since)                       /* from straight above, where the photo fills the screen, down to where the object is looked at */
{
    View to = look_from(.5f), v = { 0, (float)M_PI / 2 - .001f, SW / 200.f, SW / 2, SH / 2, 0, 0, 0, 0, 0, 0 };
    float k = since < 0 ? 0 : ease((float)since / 1.7f);
    v.el = lerp(v.el, to.el, k); v.yaw = lerp(0, to.yaw, k); v.zoom = lerp(v.zoom, to.zoom, k); v.cy = lerp(v.cy, to.cy, k); v.mid = lerp(0, to.mid, k);
    return v;
}
static int form_fold(double t, double since)
{
    fold_cloth(t, since); View v = tip_over(since); float up = since < 0 ? 0 : ease(((float)since - .7f) / 1.7f); static Bend b;
    ground_card = 0; ground_draw(since < 0 ? NULL : &body, &v, SKIN[FOLD].ground, cloth, LW, LH, up); ground_card = 1;
    if (up <= .004f) return 0;
    for (int i = 0; i < BENDS; i++) {                    /* it stands up out of the pattern and unwinds, the top last */
        float z = i * 2.5f, q = ease(((float)since - .7f - .5f * z / (top + 1)) / 1.35f);
        b.up[i] = z * (.02f + .98f * up); b.turn[i] = (1 - q) * 2.6f * (.25f + z / (top + 1)); b.size[i] = .25f + .75f * q; b.aside[i] = 0;
    }
    model_bend(since < 2.7 ? &b : NULL); model_draw(&body, &v, &ink, L_PLAIN, -1, 1e6f, NULL); model_bend(NULL);
    return since > 3;
}
/* painted up to a height, plain above it, and the shape gives a little there: FOLD turns, MELT swells */
static void make_soft(double t, float part)
{
    View v = look_from(.5f); static Bend b; float h = part * (top + 6) - 3, on = ease((float)t / .8f) * (1 - ease((part - .94f) / .06f));
    for (int i = 0; i < BENDS; i++) {
        float z = i * 2.5f, e = (z - h) / 9, g = expf(-e * e) * on;
        b.up[i] = z; b.aside[i] = way == MELT ? on * 1.6f * sinf(z * .06f - (float)t * 1.5f) * z / (top + 1) : 0; b.size[i] = 1 + (way == MELT ? .13f : .06f) * g; b.turn[i] = way == FOLD ? on * .30f / (1 + expf(-e)) - on * .30f : 0;
    }
    if (way == FOLD) for (int i = 0; i < BENDS; i++) b.turn[i] = -b.turn[i];
    ground_card = 0; ground_draw(&body, &v, SKIN[way].ground, cloth, LW, LH, 1); ground_card = 1;
    model_bend(on > .001f ? &b : NULL);
    model_draw(&body, &v, &ink, L_PLAIN, -1, h, NULL); if (h < top) model_draw(&body, &v, &plain, L_KEEPZ, h, 1e6f, NULL);
    model_bend(NULL);
}

/* ---------- MELT: the photo hangs like silk, slides down, and the object flows up behind it ---------- */

typedef struct { float u, v, l; } Knot;
static Knot knots[TOPH / 8 + 2][SW / 8 + 1]; static short hem[SW];
typedef struct { float t, on, fall; } SilkJob;
static void silk_knots(int j, void *arg)
{
    const SilkJob *J = arg; float t = J->t, y = j * 8, w = J->on;
    for (int i = 0; i <= SW / 8; i++) {
        float x = i * 8, d = y / SH, a = x * .021f + 1.3f * sinf(y * .0042f + t * .31f) + .9f * sinf(x * .0052f - t * .23f), b = x * .047f + 1.1f * sinf(y * .0061f - t * .27f + 2), s = sinf(a), c = cosf(a), e = cosf(b); Knot *k = &knots[j][i];
        k->u = x + w * (30 * s * (.4f + d) + 11 * sinf(b)); k->v = y - J->fall + w * (26 * sinf(a * .5f + t * .4f) * (.3f + d) - 16 * d * (1 + c));
        k->l = 256 * (1 + w * (.36f * c + .20f * e) * (.6f + .6f * d));
    }
}
static void silk_rows(int b, void *arg)
{
    (void)arg;
    for (int y = TOPH * b / 16; y < TOPH * (b + 1) / 16; y++) {
        const Knot *p = knots[y / 8], *q = knots[y / 8 + 1]; float f = (y & 7) / 8.f; uint32_t *o = px + y * SW;
        for (int i = 0; i < SW / 8; i++, p++, q++) {
#define L_(m, n) (p[n].m + (q[n].m - p[n].m) * f)
            float u0 = L_(u, 0), v0 = L_(v, 0), l0 = L_(l, 0); int u = (int)(u0 * 4096), v = (int)(v0 * 4096), l = (int)(l0 * 64), du = (int)((L_(u, 1) - u0) * 512), dv = (int)((L_(v, 1) - v0) * 512), dl = (int)((L_(l, 1) - l0) * 8);
#undef L_
            for (int x = i * 8; x < i * 8 + 8; x++, u += du, v += dv, l += dl) {
                if (y < hem[x]) continue;
                int U = u >> 12, V = v >> 12, g = l >> 6; U = U < 0 ? -U : U >= SW ? 2 * SW - 1 - U : U; V = V < 0 ? -V : V >= SH ? 2 * SH - 1 - V : V; if (V < 0) V = 0; if (V >= SH) V = SH - 1;
                uint32_t c = photo[V * SW + U]; if (y < hem[x] + 3) g = g * 5 / 4;
                int R_ = (int)(c >> 16 & 255) * g >> 8, G_ = (int)(c >> 8 & 255) * g >> 8, B_ = (int)(c & 255) * g >> 8;
                o[x] = 0xff000000u | (uint32_t)(R_ > 255 ? 255 : R_) << 16 | (uint32_t)(G_ > 255 ? 255 : G_) << 8 | (uint32_t)(B_ > 255 ? 255 : B_);
            }
        }
    }
}
static void pool(void)                                   /* what's left of the silk, on the ground round its feet */
{
    if (cloth_done) return;
    for (int y = 0; y < LH; y++) for (int x = 0; x < LW; x++) {
        float X = x - LW / 2 + .5f, Y = y - LH / 2 + .5f, r = hypotf(X, Y), a = atan2f(Y, X), e = r - (158 + 15 * sinf(3 * a + 1) + 9 * sinf(5 * a + 2) + 4 * sinf(11 * a)), g = sinf(a * 16 + 3 * sinf(r * .03f + a * 2)) * clamp((r - 40) / 90, 0, 1); uint32_t c = SKIN[MELT].ground;
        if (e < 0) { float s = 1 + .055f * r / 60 * sinf(a * 8); int u = (int)(LW / 2 + X * 1.5f * s), v = (int)(LH / 2 + Y * 1.18f * s); u = u < 0 ? 0 : u >= LW ? LW - 1 : u; v = v < 0 ? 0 : v >= LH ? LH - 1 : v; uint32_t q = lamp(pic[v * LW + u], 1.95f * (1 + .22f * g)); c = e > -1 ? mix(c, q, (int)(-e * 256)) : e > -4 ? mix(q, RGB(0xffffff), 50) : q; }
        cloth[y * LW + x] = c;
    }
    cloth_done = 1;
}
static int form_melt(double t, double since)
{
    float s = (float)since, go = since < 0 ? 0 : ease(s / 2.5f); SilkJob J = { (float)t, ease(((float)t - .2f) / 1.8f), go * go * 260 };
    for (int x = 0; x < SW; x++) hem[x] = since < 0 ? 0 : (short)(lerp(-130, TOPH + 130, go) + 46 * sinf(x * .0083f + 1.1f) + 24 * sinf(x * .021f + (float)t * .9f) + 9 * fabsf(sinf(x * .034f)) );
    if (since >= 0) {
        View v = look_from(.5f); static Bend b; float up = ease((s - .5f) / 2.1f); pool();
        ground_card = 0; ground_draw(&body, &v, SKIN[MELT].ground, cloth, LW, LH, up); ground_card = 1;
        for (int i = 0; i < BENDS; i++) {                /* it's drawn up like something soft, and sways until it stands */
            float z = i * 2.5f, k = z / (top + 1), q = ease((s - .5f - .35f * k) / 1.9f), r = 1 - q;
            b.up[i] = z * (.08f + .92f * up); b.size[i] = 1 + r * (.55f * (1 - k) - .45f * k); b.turn[i] = r * .8f * k; b.aside[i] = r * 13 * k * sinf(z * .035f - s * 2.2f);
        }
        if (up > .01f) { model_bend(s < 2.95f ? &b : NULL); model_draw(&body, &v, &ink, L_PLAIN, -1, 1e6f, NULL); model_bend(NULL); }
    }
    if (go < 1) { par(TOPH / 8 + 2, silk_knots, &J); par(16, silk_rows, &J); }
    return since > 3.1;
}

/* ---------- for all of them ---------- */

int show_photo(int w, const uint32_t *argb, int sides)
{
    show_way(w); lights();
    if (!pic) pic = malloc(SW * SH);
    if (!lum) lum = malloc(LW * LH * 4);
    if (!far_) far_ = malloc(LW * LH * 4);
    if (!stack) stack = malloc(SW * SH * 4);
    if (!pic || !lum || !far_ || !stack) return 0;
    memcpy(photo, argb, sizeof(photo));
    for (int y = 0; y < SH / 2; y++) for (int x = 0; x < SW / 2; x++) { const uint32_t *p = photo + y * 2 * SW + x * 2; pic[y * SW / 2 + x] = mix(mix(p[0], p[1], 128), mix(p[SW], p[SW + 1], 128), 128); }
    have_far = 0; stacked = -1; cloth = stack; cloth_done = 0;
    if (w == LIFT) {
        Rnd r; rnd_seed(&r, 7, 7); float lo = 1, hi = 0;
        for (int j = 0; j < CY; j++) for (int i = 0; i < CX; i++) { int k = j * CX + i; ccol[k] = avg(photo, i * SW / CX, j * SH / CY, (i + 1) * SW / CX, (j + 1) * SH / CY, SW); clum[k] = light_of(ccol[k]); lo = fminf(lo, clum[k]); hi = fmaxf(hi, clum[k]); cjit[k] = rf(&r); }
        for (int k = 0; k < CX * CY; k++) clum[k] = (clum[k] - lo) / (hi - lo + .05f);
    } else if (w == SLICE) {
        float *t = malloc(LW * LH * 4), lo = 1, hi = 0;
        if (!t) return 0;
        for (int i = 0; i < LW * LH; i++) lum[i] = light_of(pic[i]);
        for (int k = 0; k < 3; k++) box(lum, t, 4);
        for (int i = 0; i < LW * LH; i += 3) { lo = fminf(lo, lum[i]); hi = fmaxf(hi, lum[i]); }
        for (int i = 0; i < LW * LH; i++) lum[i] = (lum[i] - lo) / (hi - lo + .05f);
        for (int i = 0; i < 1024; i++) WAVE[i] = (uint8_t)(127.5f + 127 * sinf(i * 2 * (float)M_PI / 1024));
        free(t);
    } else if (w == PIECES) return bits_make();
    else if (w == FOLD) {
        Rnd r; rnd_seed(&r, 13, photo[SW * 300 + 500]); petals = sides > 1 && sides < 20 ? sides : ri(&r, 3, 8); ang = lum; rad = far_;
        for (int y = 0; y < LH; y++) for (int x = 0; x < LW; x++) { float X = x - LW / 2 + .5f, Y = y - LH / 2 + .5f, a = atan2f(X, -Y) / (2 * (float)M_PI); far_[y * LW + x] = hypotf(X, Y); lum[y * LW + x] = clamp(a < 0 ? a + 1 : a, 0, .99999f); }
    }
    return 1;
}
int show_object(const Grid *g, const Thing *t)
{
    model_free(&body); model_free(&sheets); model_free(&net);
    grid = g; thing = *t; top = t->top; lights();
    if (!model_make(&body, g, 2, 0, 1)) return 0;
    if (way == LIFT) {
        if (!model_make(&sheets, g, 2, 1, 0)) return 0;
        for (int j = 0; j < CY; j++) for (int i = 0; i < CX; i++) {       /* how high the object is over every little square */
            float P = 200.f / CX, h = 0; int x0 = (int)((-100 + i * P) / GH + GN / 2), y0 = (int)((75 - (j + 1) * P) / GH + GN / 2);
            for (int y = y0; y < y0 + 8; y += 2) for (int x = x0; x < x0 + 8; x += 2) if (x >= 0 && y >= 0 && x < GN && y < GN) { int k = g->nz - 1; while (k >= 0 && g->o[((size_t)k * GN + y) * GN + x] < 128) k -= 2; if (k * GH > h) h = k * GH; }
            int b = 0; while (b < t->cuts && h >= t->cut[b]) b++;
            cobj[j * CX + i] = h; ctop[j * CX + i] = h > .6f ? t->col[b] : ccol[j * CX + i];
        }
    }
    if (way == PIECES && !model_make(&net, g, 7, 0, 0)) return 0;
    if (way == SLICE) {                                   /* two inks, a line every 2.2 mm */
        uint32_t c[2] = { SKIN[SLICE].ink, RGB(0xf9dce8) }; ink_make(&ink, c, NULL, 0, 0); Ink other_; ink_make(&other_, c + 1, NULL, 0, .10f);
        memcpy(ink.lut[1], other_.lut[0], sizeof(ink.lut[1]));
        for (int i = 0; i < 720; i++) ink.band[i] = (uint8_t)(1 - ((int)(i * .25f / 2.2f) & 1));
    } else ink_make(&ink, t->col, t->cut, t->cuts, 0);
    if (way > PIECES) { uint32_t c = mix(SKIN[way].ground, RGB(0xffffff), 170); ink_make(&plain, &c, NULL, 0, 0); }
    return 1;
}
int show_form(double t, double since) { return way == LIFT ? form_lift(t, since) : way == SLICE ? form_slice(t, since) : way == PIECES ? form_pieces(t, since) : way == FOLD ? form_fold(t, since) : form_melt(t, since); }
void show_make(double t, float p) { if (way == LIFT) make_lift(t, p); else if (way == SLICE) make_slice(t, p); else if (way == PIECES) make_pieces(t, p); else make_soft(t, p); }

static uint16_t *sum; static int nsum;
int show_sharp(void) { return nsum >= 8; }
/* where the eye is: a place it looks at, and how far off it is. Round the object it's far away; flying, that place is always 60 mm ahead */
typedef struct { float yaw, el, x, y, z, far, zoom, cy; } Eye;
#define LENS 760.f                                       /* flying it sees 68 degrees */
#define AHEAD 60.f
static Eye eye, from; static int flying; static float change = 1, tilt, near_ = 1, vel[6], fx, fy, fz;       /* fx fy fz: where it flies */
static Eye round_it(float yaw) { View v = look_from(yaw); return (Eye){ yaw, tilt, 0, 0, v.mid, EYE_FAR, v.zoom * near_, v.cy }; }
void eye_start(float yaw) { near_ = 1; tilt = look_from(yaw).el; flying = 0; change = 1; memset(vel, 0, sizeof(vel)); eye = round_it(yaw); }
void eye_turn(float yaw) { eye.yaw = yaw; }
int eye_flying(void) { return flying; }
static int solid_at(float x, float y, float z)
{
    int i = (int)floorf(x / GH + GN * .5f), j = (int)floorf(y / GH + GN * .5f), k = (int)floorf(z / GH);
    return grid && i >= 0 && j >= 0 && k >= 0 && i < GN && j < GN && k < grid->nz && grid->o[((size_t)k * GN + j) * GN + i] >= 128;
}
static int room(float x, float y, float z, float r)      /* is there nothing within r of it? */
{
    if (z < r || solid_at(x, y, z)) return 0;
    for (int k = 0; k < 26; k++) { float w = 1 - (2 * k + 1) / 26.f, h = sqrtf(1 - w * w), a = k * 2.39996f; if (solid_at(x + r * h * cosf(a), y + r * h * sinf(a), z + r * w)) return 0; }
    return 1;
}
/* which way is it open? Away from whatever is within r, so it glides round things and into openings instead of standing with its nose against them */
static void open_way(float r, float *o)
{
    o[0] = o[1] = o[2] = 0; if (fz < r) o[2] = 1 - fz / r;
    for (int k = 0; k < 40; k++) { float w = 1 - (2 * k + 1) / 40.f, h = sqrtf(1 - w * w), a = k * 2.39996f, d[3] = { h * cosf(a), h * sinf(a), w }; for (float q = 2.5f; q <= r; q += 1.5f) if (solid_at(fx + q * d[0], fy + q * d[1], fz + q * d[2])) { for (int i = 0; i < 3; i++) o[i] -= d[i] * (1 - (q - 2) / r) * .16f; break; } }
}
static void eye_ahead(void)                              /* the place it looks at, from where it flies */
{
    float c = cosf(eye.yaw), s = sinf(eye.yaw), cp = cosf(eye.el), sp = sinf(eye.el);
    eye.x = fx + s * cp * AHEAD; eye.y = fy + c * cp * AHEAD; eye.z = fz - sp * AHEAD; eye.far = AHEAD; eye.zoom = LENS / AHEAD; eye.cy = TOPH / 2;
}
void eye_fly(int on)
{
    if (on == flying) return;
    from = eye; change = 0; flying = on; memset(vel, 0, sizeof(vel));
    if (on) {                                            /* it begins where the object looks just as big as it did */
        float d = clamp(LENS / eye.zoom, 40, 260), c = cosf(eye.yaw), s = sinf(eye.yaw), cp = cosf(eye.el), sp = sinf(eye.el);
        for (; d < 300; d += 5) { fx = eye.x - s * cp * d; fy = eye.y - c * cp * d; fz = fmaxf(eye.z + sp * d, 3); if (room(fx, fy, fz, 6)) break; }
        eye_ahead();
    } else { tilt = look_from(eye.yaw).el; near_ = 1; eye = round_it(eye.yaw); }
}
int eye_move(float dt, const float *l, const float *r, float rise)
{
    float want[6] = { l[0], l[1], r[0], r[1], rise, 0 }, most = 0;
    for (int i = 0; i < 5; i++) { vel[i] += (want[i] - vel[i]) * fminf(1, dt * (flying ? 5 : 11)); if (fabsf(vel[i]) < .004f && want[i] == 0) vel[i] = 0; most = fmaxf(most, fabsf(vel[i])); }      /* it glides to a stop */
    if (change < 1) { change = fminf(1, change + dt / .9f); if (most == 0) return 1; }
    if (most == 0) return 0;
    if (!flying) {
        float yaw = eye.yaw + (vel[0] + vel[2]) * 2 * dt;
        tilt = clamp(tilt - vel[1] * 1.3f * dt, .02f, 1.53f); near_ = clamp(near_ * expf((vel[4] - vel[3]) * 1.3f * dt), .75f, 3.4f);
        eye = round_it(yaw);
        return 1;
    }
    eye.yaw += vel[2] * 1.7f * dt; eye.el = clamp(eye.el + vel[3] * 1.3f * dt, -1.45f, 1.5f);
    float space = 4; for (float q = 6; q < 60 && room(fx, fy, fz, q); q *= 1.5f) space = q;      /* slower where it's narrow */
    float v = (14 + space * 1.5f) * dt, c = cosf(eye.yaw), s = sinf(eye.yaw), cp = cosf(eye.el), sp = sinf(eye.el), go = -vel[1] * v, side = vel[0] * v;
    float d[3] = { c * side + s * cp * go, -s * side + c * cp * go, vel[4] * v - sp * go };
    float o[3], push = v * fminf(1, fabsf(vel[0]) + fabsf(vel[1]) + fabsf(vel[4])) * 1.1f; open_way(9, o); for (int k = 0; k < 3; k++) d[k] += o[k] * push;
    int n = (int)(sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) / .8f) + 1;
    for (int k = 0; k < 3; k++) d[k] /= n;
    for (; n > 0; n--) for (int k = 0; k < 3; k++) {     /* small steps, each direction by itself: along a wall it slides */
        float q[3] = { fx, fy, fz }; q[k] += d[k];
        if (fabsf(q[0]) < 220 && fabsf(q[1]) < 220 && q[2] < 260 && room(q[0], q[1], q[2], 1.9f)) { fx = q[0]; fy = q[1]; fz = q[2]; }
    }
    eye_ahead();
    return 1;
}
static View eye_view(void)
{
    Eye e = eye; float k = ease(change);
    if (k < 1) {
        float turn = remainderf(e.yaw - from.yaw, 2 * (float)M_PI);
        e.yaw = from.yaw + turn * k; e.el = lerp(from.el, e.el, k); e.x = lerp(from.x, e.x, k); e.y = lerp(from.y, e.y, k); e.z = lerp(from.z, e.z, k); e.cy = lerp(from.cy, e.cy, k);
        e.far = expf(lerp(logf(from.far), logf(e.far), k)); e.zoom = expf(lerp(logf(from.zoom), logf(e.zoom), k));
    }
    return (View){ e.yaw, e.el, e.zoom, SW / 2.f, e.cy, e.z, 0, 0, e.far, e.x, e.y };
}
void show_view(int fresh)
{
    static const float jx[8] = { 0, .25f, -.375f, .125f, -.125f, .375f, -.25f, .4375f }, jy[8] = { 0, -.375f, .125f, .4375f, -.25f, .0625f, .3125f, -.125f };
    View v = eye_view(); uint32_t bg = way == PIECES ? ROSE : SKIN[way].ground;
    if (!sum) sum = malloc(SW * SH * 3 * 2);
    if (fresh || !sum) nsum = 0;
    if (nsum >= 8) return;
    v.jx = jx[nsum]; v.jy = jy[nsum];
    if (way > PIECES && !cloth_done) { if (way == MELT) pool(); else fold_cloth(6, 6); }         /* (opened from the table: it didn't see it form) */
    ground_card = way == LIFT && v.far > 850; ground_draw(&body, &v, bg, way == LIFT ? pic : way > PIECES ? cloth : NULL, SW / 2, SH / 2, 1); ground_card = 1;
    model_draw(&body, &v, &ink, L_PLAIN, -1, 1e6f, NULL);
    nsum++;
    if (!sum) return;
    int n = nsum;                                         /* every still moment it adds another look, a fraction of a dot aside: smooth edges */
    for (int i = 0; i < SW * TOPH; i++) {
        uint32_t c = px[i]; uint16_t *s = sum + i * 3;
        if (n == 1) { s[0] = c >> 16 & 255; s[1] = c >> 8 & 255; s[2] = c & 255; }
        else { s[0] += c >> 16 & 255; s[1] += c >> 8 & 255; s[2] += c & 255; px[i] = 0xff000000u | (uint32_t)(s[0] / n) << 16 | (uint32_t)(s[1] / n) << 8 | s[2] / n; }
    }
}
void show_card(int n, const uint8_t *qr, int x, int y, int size, uint32_t dark, uint32_t light)
{
    int k = size / (n + 8), all = k * (n + 8), o = (size - all) / 2 + 4 * k;
    for (int i = 0; i < 14; i++) g_rect(x + 6 - i / 2 + 6, y + 8 - i / 2 + 6, size + i - 6, size + i - 6, RGB(0x10202c), .012f);
    g_rect(x, y, size, size, light, 1);
    for (int r = 0; r < n; r++) for (int c = 0; c < n; c++) if (qr[r * n + c]) g_rect(x + o + c * k, y + o + r * k, k, k, dark, 1);
}
/* a small picture of it, for the table */
void show_thumb(uint32_t *out, int w, int h, uint32_t ground)
{
    View v = look_from(.5f); int keep = way; uint32_t *was = px; float s = 4;
    way = PIECES; v = look_from(.5f); way = keep;
    float k = clamp(4.4f / v.zoom, .5f, 1); v.zoom *= k; v.cy = 372; (void)s;
    Ink c; ink_make(&c, thing.col, thing.cut, thing.cuts, 0);
    px = other; ground_draw(&body, &v, ground, NULL, 0, 0, 1); model_draw(&body, &v, &c, L_PLAIN, -1, 1e6f, NULL); px = was;
    int H = 720, W = H * w / h, x0 = SW / 2 - W / 2 + 20, y0 = 10;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) out[y * w + x] = avg(other, x0 + x * W / w, y0 + y * H / h, x0 + (x + 1) * W / w, y0 + (y + 1) * H / h, SW);
}
void show_live(const uint32_t *a)
{
    if (way != PIECES) { memcpy(px, a, SW * SH * 4); return; }
    g_fill(SKIN[PIECES].ground);
    static int col[SW]; if (!col[SW - FRAME - 1]) for (int x = FRAME; x < SW - FRAME; x++) col[x] = (int)((x - FRAME) / FS);
    for (int y = FRAME; y < TOPH; y++) { const uint32_t *r = a + (int)((y - FRAME) / FS) * SW; uint32_t *o = px + y * SW; for (int x = FRAME; x < SW - FRAME; x++) o[x] = r[col[x]]; }
}
void show_clear(void) { model_free(&body); model_free(&sheets); model_free(&net); bits_free(); grid = NULL; have_far = 0; stacked = -1; nsum = 0; cloth_done = 0; }
