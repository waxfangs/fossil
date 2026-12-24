/* FOSSIL - see look.h */
#include <stdlib.h>
#include <string.h>
#include "look.h"

#define FAR (v->far > 0 ? v->far : EYE_FAR)              /* the eye's distance, mm */
#define NEAR 1.f                                        /* nothing closer than this is drawn */
static const float SU = -.545f, SD = -.457f, SZ = .703f;   /* the sun: from the upper left, a little behind us (right, away, up) */

/* ---------- light and shade, worked out once ---------- */

typedef struct { uint64_t b[104][2]; } Sl;
static int full(const Sl *s, int nz, float x, float y, float z)
{
    int i = (int)(x + 52), j = (int)(y + 52), k = (int)z;
    return i >= 0 && j >= 0 && k >= 0 && i < 104 && j < 104 && k < nz && (s[k].b[j][i >> 6] >> (i & 63) & 1);
}
/* 1: hits the object, 2: the ground, 0: the sky */
static int ray(const Sl *s, int nz, float x, float y, float z, const float *d)
{
    for (int i = 0; i < 190; i++) {
        if (z > nz) { if (d[2] >= 0) return 0; } else if (z < 0) return 2;
        else if (x > -52 && x < 52 && y > -52 && y < 52) { if (full(s, nz, x, y, z)) return 1; }
        else if (x * d[0] + y * d[1] > 0 && (fabsf(x) > 52 ? x * d[0] > 0 : y * d[1] > 0)) return d[2] < 0 ? 2 : 0;
        x += d[0]; y += d[1]; z += d[2];
    }
    return 0;
}
enum { DIRS = 48 };
static float dir[DIRS][3], sund[SUNS][3];
volatile int *model_stop;
#define STOPPED (model_stop && *model_stop)
typedef struct { Model *o; const Sl *s; int nz; } Bake;
static void bake(int b, void *arg)
{
    Bake *J = arg; Model *o = J->o; const Mesh *m = &o->m;
    int from = (int)((int64_t)m->nv * b / 32), to = (int)((int64_t)m->nv * (b + 1) / 32);
    for (int i = from; i < to && !STOPPED; i++) {
        const float *p = m->v + i * 3; float n[3] = { o->n[i * 3] / 127.f, o->n[i * 3 + 1] / 127.f, o->n[i * 3 + 2] / 127.f };
        float x = p[0] + n[0] * 1.7f, y = p[1] + n[1] * 1.7f, z = p[2] + n[2] * 1.7f, sum = 0, w = 0;
        if (z < .3f) z = .3f;
        for (int k = 0; k < DIRS; k++) { float c = dir[k][0] * n[0] + dir[k][1] * n[1] + dir[k][2] * n[2]; if (c < .08f) continue; int h = ray(J->s, J->nz, x, y, z, dir[k]); w += c; sum += c * (h == 0 ? 1 : h == 2 ? .6f : .10f); }
        o->sky[i] = (uint8_t)(w > 0 ? sum / w * 255 : 255);
        for (int k = 0; k < SUNS; k++) o->sun[i * SUNS + k] = sund[k][0] * n[0] + sund[k][1] * n[1] + sund[k][2] * n[2] > -.05f && !ray(J->s, J->nz, x, y, z, sund[k]) ? 255 : 0;
        if (o->slab && fabsf(n[2]) > .8f && full(J->s, J->nz, p[0], p[1], p[2] + .5f) && full(J->s, J->nz, p[0], p[1], p[2] - 1)) { o->sky[i] = 215; memset(o->sun + i * SUNS, 255, SUNS); }   /* where it was cut */
    }
}
static void bake_ground(int j, void *arg)
{
    Bake *J = arg; Model *o = J->o;
    for (int i = 0; i < FLOOR && !STOPPED; i++) {
        float x = (i - FLOOR / 2 + .5f) * 2, y = (j - FLOOR / 2 + .5f) * 2, sum = 0, w = 0;
        for (int k = 0; k < DIRS; k++) { if (dir[k][2] < .1f) continue; w += dir[k][2]; if (!ray(J->s, J->nz, x, y, .6f, dir[k])) sum += dir[k][2]; }
        o->fsky[j * FLOOR + i] = (uint8_t)(sum / w * 255);
        for (int k = 0; k < SUNS; k++) {
            int open = 0;                                /* four rays: a softer edge */
            for (int q = 0; q < 4; q++) open += !ray(J->s, J->nz, x + (q & 1 ? .5f : -.5f), y + (q & 2 ? .5f : -.5f), .6f, sund[k]);
            o->fsun[(k * FLOOR + j) * FLOOR + i] = (uint8_t)(open * 255 / 4);
        }
    }
}
static void soften(uint8_t *a, uint8_t *t)
{
    for (int r = 0; r < 2; r++) {
        memcpy(t, a, FLOOR * FLOOR);
        for (int y = 1; y < FLOOR - 1; y++) for (int x = 1; x < FLOOR - 1; x++) { const uint8_t *p = t + y * FLOOR + x; a[y * FLOOR + x] = (uint8_t)((p[0] * 4 + (p[-1] + p[1] + p[-FLOOR] + p[FLOOR]) * 2 + p[-FLOOR - 1] + p[-FLOOR + 1] + p[FLOOR - 1] + p[FLOOR + 1]) >> 4); }
    }
}

void model_free(Model *o) { mesh_free(&o->m); free(o->n); free(o->sky); free(o->sun); free(o->slab); free(o->fsun); free(o->fsky); memset(o, 0, sizeof(*o)); }

/* a coarse net: the average of every `e` dots */
static int coarse(const Grid *g, int e, Mesh *m)
{
    Field F; int c = GN / e; memset(m, 0, sizeof(*m));
    F.nx = F.ny = c + 2; F.nz = g->nz / e + 3; F.h = GH * e; F.org[0] = F.org[1] = (-GN * .5f + .5f * e - e) * GH; F.org[2] = -.5f * F.h;
    size_t sl = (size_t)F.nx * F.ny; F.f = malloc(sl * F.nz * 2);
    if (!F.f) return 0;
    for (size_t i = 0; i < sl * F.nz; i++) F.f[i] = -1000;
    for (int k = 0; k < F.nz - 2; k++) for (int y = 0; y < c; y++) for (int x = 0; x < c; x++) {
        int s = 0, n = 0;
        for (int d = 0; d < e; d++) for (int b = 0; b < e; b++) for (int a = 0; a < e; a += 2) { int kk = k * e + d; n++; if (kk < g->nz) s += g->o[((size_t)kk * GN + y * e + b) * GN + x * e + a]; }
        int v = (int)(s / (float)n * 1000 / 255) - 330;  /* (a little fat, so thin parts don't vanish) */
        F.f[((size_t)(k + 1) * F.ny + y + 1) * F.nx + x + 1] = (int16_t)(v ? v : -1);
    }
    for (size_t i = 0; i < sl; i++) { int v = F.f[i + sl]; F.f[i] = (int16_t)(v > 0 ? -v : v); }
    int ok = field_one_piece(&F, NULL) && mesh_from(&F, m);
    free(F.f);
    return ok;
}
/* the object, cut into sheets: an empty layer between them, taken out again afterwards */
static int sheets(const Grid *g, Model *o)
{
    int per = SLAB / 2, n = g->nz / SLAB + 1, nx = GN / 2 + 2, rows = n * (per + 1) + 2;
    Field F = { nx, nx, rows, 1, { -52.5f - .5f + .5f, -52.5f, 0 }, NULL }; size_t sl = (size_t)nx * nx;
    F.org[0] = F.org[1] = -52.5f; F.org[2] = 0;
    F.f = malloc(sl * rows * 2);
    if (!F.f) return 0;
    for (size_t i = 0; i < sl * rows; i++) F.f[i] = -1020;
    for (int k = 0; k < g->nz / 2; k++) {
        int row = k / per * (per + 1) + k % per + 1;
        for (int y = 0; y < GN / 2; y++) for (int x = 0; x < GN / 2; x++) {
            const uint8_t *a = g->o + ((size_t)k * 2 * GN + y * 2) * GN + x * 2; int v = 0;
            for (int q = 0; q < 8; q++) v += a[(q & 1) + (q >> 1 & 1) * GN + (size_t)(q >> 2) * GN * GN];
            F.f[((size_t)row * nx + y + 1) * nx + x + 1] = (int16_t)(v - 1020 ? v - 1020 : -1);
        }
    }
    for (int y = 0; y < nx; y++) for (int x = 0; x < nx; x++) for (int s = 0; s <= n; s++) {        /* flat cuts, halfway */
        size_t e = ((size_t)(s * (per + 1)) * nx + y) * nx + x; int below = s ? F.f[e - sl] : -1020, above = s < n ? F.f[e + sl] : -1020, v = below > above ? below : above;
        F.f[e] = (int16_t)(v > 0 ? -v : -1020);
    }
    int ok = mesh_from(&F, &o->m);
    free(F.f);
    if (!ok) return 0;
    o->slab = malloc(o->m.nv); o->slabs = n;
    if (!o->slab) return 0;
    for (int i = 0; i < o->m.nv; i++) {                  /* row r sits at height r; sheet s covers rows s*(per+1)+1 .. +per */
        float *z = o->m.v + i * 3 + 2; int s = (int)(*z / (per + 1)); if (s > n - 1) s = n - 1;
        o->slab[i] = (uint8_t)s;
        float in = (*z - s * (per + 1) - .5f) / per; in = in < 0 ? 0 : in > 1 ? 1 : in;
        *z = (s + in) * per;
    }
    return 1;
}

int model_make(Model *o, const Grid *g, int every, int slabs, int ground)
{
    memset(o, 0, sizeof(*o));
    if (slabs ? !sheets(g, o) : every > 2 ? !coarse(g, every, &o->m) : !grid_mesh(g, every, &o->m)) goto fail;
    Mesh *m = &o->m;
    if (!slabs && every <= 2) mesh_smooth(m, 1, .4f);
    float *a = calloc(m->nv, 12); int nz = g->nz / 2;
    Sl *s = calloc(nz, sizeof(Sl));
    o->n = malloc((size_t)m->nv * 3); o->sky = malloc(m->nv); o->sun = malloc((size_t)m->nv * SUNS);
    if (ground) { o->fsun = malloc(SUNS * FLOOR * FLOOR); o->fsky = malloc(FLOOR * FLOOR); }
    if (!a || !s || !o->n || !o->sky || !o->sun || (ground && (!o->fsun || !o->fsky))) { free(a); free(s); goto fail; }
    for (int i = 0; i < m->nt; i++) {
        const uint32_t *t = m->t + i * 3; const float *p = m->v + t[0] * 3, *q = m->v + t[1] * 3, *r = m->v + t[2] * 3;
        float u[3] = { q[0] - p[0], q[1] - p[1], q[2] - p[2] }, v[3] = { r[0] - p[0], r[1] - p[1], r[2] - p[2] }, n[3] = { u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0] };
        for (int k = 0; k < 3; k++) for (int d = 0; d < 3; d++) a[t[k] * 3 + d] += n[d];
    }
    for (int i = 0; i < m->nv; i++) { float *n = a + i * 3, l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]); for (int d = 0; d < 3; d++) o->n[i * 3 + d] = (int8_t)(l > 0 ? n[d] / l * 127 : 0); }
    free(a);
    for (int k = 0; k < nz; k++) for (int y = 0; y < 104; y++) for (int x = 0; x < 104; x++) { const uint8_t *p = g->o + ((size_t)k * 2 * GN + y * 2) * GN + x * 2; if (p[0] + p[1] + p[GN] + p[GN + 1] + p[GN * GN] + p[GN * GN + 1] + p[GN * GN + GN] + p[GN * GN + GN + 1] > 1020) s[k].b[y][x >> 6] |= 1ULL << (x & 63); }
    for (int k = 0; k < DIRS; k++) { float z = 1 - (2 * k + 1.f) / DIRS, r = sqrtf(1 - z * z), t = k * 2.39996f; dir[k][0] = r * cosf(t); dir[k][1] = r * sinf(t); dir[k][2] = z; }
    for (int k = 0; k < SUNS; k++) { float t = k * 2 * (float)M_PI / SUNS, r = sqrtf(1 - SZ * SZ); sund[k][0] = r * cosf(t); sund[k][1] = r * sinf(t); sund[k][2] = SZ; }
    Bake J = { o, s, nz };
    par(32, bake, &J);
    if (ground) {
        par(FLOOR, bake_ground, &J);
        uint8_t *t = malloc(FLOOR * FLOOR);
        if (t) { soften(o->fsky, t); for (int k = 0; k < SUNS; k++) soften(o->fsun + k * FLOOR * FLOOR, t); free(t); }
    }
    free(s);
    /* the shadows' edges, softened along the surface */
    if (every <= 2) {
        uint16_t *q = malloc((size_t)m->nv * SUNS * 2); uint8_t *c = malloc(m->nv);
        if (q && c) for (int r = 0; r < 2; r++) {
            for (int i = 0; i < m->nv; i++) { c[i] = 2; for (int k = 0; k < SUNS; k++) q[(size_t)i * SUNS + k] = o->sun[(size_t)i * SUNS + k] * 2; }
            for (int i = 0; i < m->nt; i++) for (int e = 0; e < 3; e++) { uint32_t p = m->t[i * 3 + e], u = m->t[i * 3 + (e + 1) % 3]; if (c[p] > 200) continue; c[p]++; for (int k = 0; k < SUNS; k++) q[(size_t)p * SUNS + k] += o->sun[(size_t)u * SUNS + k]; }
            for (int i = 0; i < m->nv; i++) for (int k = 0; k < SUNS; k++) o->sun[(size_t)i * SUNS + k] = (uint8_t)(q[(size_t)i * SUNS + k] / c[i]);
        }
        free(q); free(c);
    }
    return 1;
fail:
    model_free(o);
    return 0;
}

/* ---------- colours in light ---------- */

static float lin(int v) { float c = v / 255.f; return c <= .04045f ? c / 12.92f : powf((c + .055f) / 1.055f, 2.4f); }
static float tone(float c) { c = c * (1 + c / 9) / (1 + c * .42f); return c <= .0031308f ? c * 12.92f : 1.055f * powf(c, 1 / 2.4f) - .055f; }
uint32_t lit(uint32_t c, float l)
{
    uint32_t o = 0xff;
    for (int s = 16; s >= 0; s -= 8) { int v = (int)(tone(lin(c >> s & 255) * l * 1.35f) * 255 + .5f); o = o << 8 | (uint32_t)(v > 255 ? 255 : v); }
    return o;
}
void ink_make(Ink *k, const uint32_t *col, const float *cut, int cuts, float glow)
{
    for (int b = 0; b <= cuts && b < 17; b++) for (int i = 0; i < 256; i++) k->lut[b][i] = lit(col[b], i / 255.f * 2.6f * .40f / 1.35f * 1.25f + glow);
    for (int i = 0, b = 0; i < 720; i++) { while (b < cuts && b < 16 && i * .25f >= cut[b]) b++; k->band[i] = (uint8_t)b; }
}

/* ---------- drawing ---------- */

void view_at(const View *v, float x, float y, float z, float *sx, float *sy)
{
    float c = cosf(v->yaw), s = sinf(v->yaw), cp = cosf(v->el), sp = sinf(v->el); x -= v->ox; y -= v->oy; float u = c * x - s * y, d = s * x + c * y, w = z - v->mid, k = v->zoom * FAR / (FAR + d * cp - w * sp);
    *sx = v->cx + v->jx + u * k; *sy = v->cy + v->jy - (w * cp + d * sp) * k;
}
float sun_dir(const View *v, float *x, float *y)
{
    float c = cosf(v->yaw), s = sinf(v->yaw), X = c * SU + s * SD, Y = -s * SU + c * SD, l = sqrtf(X * X + Y * Y);
    if (x) { *x = X / l; *y = Y / l; }
    float a = atan2f(Y, X); return a < 0 ? a + 2 * (float)M_PI : a;
}

static const Bend *bend; int ground_card = 1;
void model_bend(const Bend *b) { bend = b; }
static float zb[SW * SH];
static uint32_t *at_px;
typedef struct { float x, y, d, l, h; } Pt;
typedef struct { const Model *o; const View *v; const Ink *k; Pt *p; int how, a, b, bands; float lo, hi, f, sx, sy; const float *lift; } Job;
static void corners(int b, void *arg)
{
    Job *J = arg; const Model *o = J->o; const Mesh *m = &o->m; const View *v = J->v;
    int from = (int)((int64_t)m->nv * b / 16), to = (int)((int64_t)m->nv * (b + 1) / 16);
    float c = cosf(v->yaw), s = sinf(v->yaw), cp = cosf(v->el), sp = sinf(v->el), hx = J->sx * .711f, hy = J->sy * .711f, cx = v->cx + v->jx, cy = v->cy + v->jy, fa = FAR, zf = v->zoom * fa;
    for (int i = from; i < to; i++) {
        const float *p = m->v + i * 3; const int8_t *n = o->n + i * 3; Pt *q = J->p + i; float at[3], nx = n[0], ny = n[1], h = p[2] * 4;
        if (bend) {
            float f = p[2] * .4f; int k = f < 0 ? 0 : f > BENDS - 2 ? BENDS - 2 : (int)f; f -= k; if (f < 0) f = 0;
#define B_(a) (bend->a[k] + (bend->a[k + 1] - bend->a[k]) * f)
            float t = B_(turn), C = 1, S = 0, g = B_(size); if (t > 1e-3f || t < -1e-3f) { C = cosf(t); S = sinf(t); }
            at[0] = (C * p[0] - S * p[1]) * g + B_(aside); at[1] = (S * p[0] + C * p[1]) * g; at[2] = B_(up); nx = C * n[0] - S * n[1]; ny = S * n[0] + C * n[1]; p = at;
#undef B_
        }
        float w = p[2] - v->mid + (J->lift ? J->lift[o->slab[i]] : 0), X = p[0] - v->ox, Y = p[1] - v->oy, u = c * X - s * Y, d = s * X + c * Y, e = fa + d * cp - w * sp, k = zf / (e > NEAR ? e : NEAR);
        q->x = cx + u * k; q->y = cy - (w * cp + d * sp) * k; q->d = e; q->h = h;
        float N = (hx * nx + hy * ny + SZ * n[2]) / 127, sun = o->sun[i * SUNS + J->a] + (o->sun[i * SUNS + J->b] - o->sun[i * SUNS + J->a]) * J->f, sky = o->sky[i] / 255.f;
        float l = (N > 0 ? 1.75f * N * sun / 255 : 0) + (.80f + .18f * n[2] / 127) * (sky + (1 - sky) * .12f);
        l *= 255 / 2.6f; q->l = l > 255 ? 255 : l;
    }
}
static void band(int b, void *arg)
{
    Job *J = arg; const Mesh *m = &J->o->m; int y0 = SH * b / J->bands, y1 = SH * (b + 1) / J->bands, net = J->how & L_NET; float lo = J->lo * 4, hi = J->hi * 4;
    if (!(J->how & L_KEEPZ)) for (int i = y0 * SW; i < y1 * SW; i++) zb[i] = 1e9f;
    for (int i = 0; i < m->nt; i++) {
        const uint32_t *t = m->t + i * 3; const Pt *p = J->p + t[0], *q = J->p + t[1], *r = J->p + t[2];
        if (p->d < NEAR || q->d < NEAR || r->d < NEAR) continue;
        float ylo = fminf(p->y, fminf(q->y, r->y)), yhi = fmaxf(p->y, fmaxf(q->y, r->y));
        if (yhi < y0 || ylo >= y1) continue;
        if ((p->h < lo && q->h < lo && r->h < lo) || (p->h > hi && q->h > hi && r->h > hi)) continue;
        float ax = q->x - p->x, ay = q->y - p->y, bx = r->x - p->x, by = r->y - p->y, ar = ax * by - ay * bx;
        if (ar >= -1e-6f) continue;                      /* faces away */
        float xlo = fminf(p->x, fminf(q->x, r->x)), xhi = fmaxf(p->x, fmaxf(q->x, r->x));
        int ya = (int)ceilf(ylo), yb = (int)floorf(yhi), xa = (int)ceilf(xlo), xb = (int)floorf(xhi);
        if (ya < y0) ya = y0;
        if (yb >= y1) yb = y1 - 1;
        if (xa < 0) xa = 0;
        if (xb >= SW) xb = SW - 1;
        if (xa > xb) continue;
        float ia = 1 / ar, wbx = by * ia, wby = -bx * ia, wcx = -ay * ia, wcy = ax * ia;
        float la = 0, lb = 0, lc = 0; if (net) { la = -ar / hypotf(bx - ax, by - ay); lb = -ar / hypotf(bx, by); lc = -ar / hypotf(ax, ay); }
        for (int y = ya; y <= yb; y++) {
            float X = xa - p->x, Y = y - p->y, wb = X * wbx + Y * wby, wc = X * wcx + Y * wcy; float *z = zb + y * SW + xa; uint32_t *o = at_px + y * SW + xa;
            for (int x = xa; x <= xb; x++, wb += wbx, wc += wcx, z++, o++) {
                float wa = 1 - wb - wc;
                if (wa < -1e-4f || wb < -1e-4f || wc < -1e-4f) continue;
                float d = p->d * wa + q->d * wb + r->d * wc;
                if (d >= *z) continue;
                float h = p->h * wa + q->h * wb + r->h * wc;
                if (h < lo || h > hi) continue;
                int l = (int)(p->l * wa + q->l * wb + r->l * wc);
                *z = d;
                if (net) {
                    float e = fminf(wa * la, fminf(wb * lb, wc * lc)), k = e < .35f ? 1 : e > 1.25f ? 0 : (1.25f - e) / .9f;
                    uint32_t w = mix(RGB(0x9fb9c8), RGB(0xffffff), l > 200 ? 256 : l * 256 / 200);
                    *o = k > 0 ? mix(w, RGB(0x12294d), (int)(k * 235)) : w;
                } else { int g = h < 0 ? 0 : h > 719 ? 719 : (int)h; *o = J->k->lut[J->k->band[g]][l]; }
            }
        }
    }
}
void model_draw(const Model *o, const View *v, const Ink *k, int how, float lo, float hi, const float *lift)
{
    if (!o->m.nt) return;
    static Pt *p; static int cap;
    if (cap < o->m.nv) { free(p); p = malloc((cap = o->m.nv + 1000) * sizeof(Pt)); if (!p) { cap = 0; return; } }
    Job J = { o, v, k, p, how, 0, 0, 12, lo, hi, 0, 0, 0, o->slab ? lift : NULL };
    float a = sun_dir(v, &J.sx, &J.sy) * SUNS / (2 * (float)M_PI);
    J.a = (int)a % SUNS; J.b = (J.a + 1) % SUNS; J.f = a - floorf(a);
    at_px = px;
    par(16, corners, &J); par(J.bands, band, &J);
}

/* ---------- the ground ---------- */

typedef struct { const Model *o; const View *v; uint32_t bg; const uint32_t *pic; int pw, ph, a, b; float f, fade; float (*g)[SW / 8 + 2]; } GJob;
/* where the line of sight through a row and column meets the ground: x and y change evenly along a row */
static int row_hits(const View *v, float sy, float *x0, float *y0, float *dx, float *dy)
{
    float c = cosf(v->yaw), s = sinf(v->yaw), cp = cosf(v->el), sp = sinf(v->el), f = v->zoom * FAR, up = v->cy + v->jy - sy, dz = -sp * f + cp * up;
    if (dz > -1) return 0;
    float t = -(v->mid + FAR * sp) / dz, d = -FAR * cp + t * (cp * f + sp * up), u = -t * (v->cx + v->jx);
    *x0 = c * u + s * d + v->ox; *y0 = -s * u + c * d + v->oy; *dx = c * t; *dy = -s * t;
    return 1;
}
static float soft_at(const uint8_t *a, float x, float y)
{
    x = x / 2 + FLOOR / 2 - .5f; y = y / 2 + FLOOR / 2 - .5f;
    if (x < 0 || y < 0 || x >= FLOOR - 1 || y >= FLOOR - 1) return 255;
    int i = (int)x, j = (int)y;
    if (i > FLOOR - 2) i = FLOOR - 2;                    /* (-ffast-math may round the test above and this one differently) */
    if (j > FLOOR - 2) j = FLOOR - 2;
    float f = x - i, g = y - j; const uint8_t *p = a + j * FLOOR + i;
    return (p[0] * (1 - f) + p[1] * f) * (1 - g) + (p[FLOOR] * (1 - f) + p[FLOOR + 1] * f) * g;
}
static void shade_rows(int j, void *arg)
{
    GJob *J = arg; float x, y, dx, dy, *g = J->g[j]; int hit = row_hits(J->v, j * 8, &x, &y, &dx, &dy);
    for (int i = 0; i <= SW / 8; i++) {
        float m = 1;
        if (hit && J->o) {
            float X = x + dx * i * 8, Y = y + dy * i * 8, far = fmaxf(fabsf(X), fabsf(Y));
            if (far < FLOOR - 1) {
                float s = soft_at(J->o->fsun + J->a * FLOOR * FLOOR, X, Y) * (1 - J->f) + soft_at(J->o->fsun + J->b * FLOOR * FLOOR, X, Y) * J->f, k = soft_at(J->o->fsky, X, Y);
                m = powf((1.41f * s + .82f * k) / (2.23f * 255), .6f);
                float e = (FLOOR - 1 - far) / 24; if (e < 1) m = 1 - (1 - m) * e;
                m = 1 - (1 - m) * J->fade;
            }
        }
        g[i] = m * 256;
    }
}
static void ground_rows(int b, void *arg)
{
    GJob *J = arg; int y0 = SH * b / 16, y1 = SH * (b + 1) / 16; float pw = 200, ph = 200.f * J->ph / (J->pw ? J->pw : 1);
    for (int y = y0; y < y1; y++) {
        const float *g0 = J->g[y / 8], *g1 = J->g[y / 8 + 1]; float fy = (y & 7) / 8.f, X = 0, Y = 0, dx = 0, dy = 0; uint32_t *o = px + y * SW;
        int hit = J->pic && row_hits(J->v, y, &X, &Y, &dx, &dy); float kx = J->pw / pw, ky = J->ph / ph;
        float U = (X + pw / 2) * kx, V = (ph / 2 - Y) * ky, du = dx * kx, dv = -dy * ky;
        for (int x = 0; x < SW; x += 8) {
            float a = g0[x / 8] + (g1[x / 8] - g0[x / 8]) * fy, c = (g0[x / 8 + 1] + (g1[x / 8 + 1] - g0[x / 8 + 1]) * fy - a) / 8;
            for (int i = 0; i < 8; i++, a += c, U += du, V += dv) {
                uint32_t q = J->bg;
                int iu = (int)U, iv = (int)V;
                if (hit && U >= 0 && V >= 0 && iu < J->pw && iv < J->ph) q = J->pic[iv * J->pw + iu];
                int m = (int)a;
                *o++ = m >= 255 ? q : 0xff000000u | (((q & 0xff00ff) * m >> 8) & 0xff00ff) | (((q & 0xff00) * m >> 8) & 0xff00);
            }
        }
    }
}
void ground_draw(const Model *o, const View *v, uint32_t bg, const uint32_t *pic, int pw, int ph, float fade)
{
    static float g[SH / 8 + 2][SW / 8 + 2];
    GJob J = { o && o->fsun ? o : NULL, v, bg, pic, pw, ph, 0, 0, 0, fade, g };
    float a = sun_dir(v, NULL, NULL) * SUNS / (2 * (float)M_PI); J.a = (int)a % SUNS; J.b = (J.a + 1) % SUNS; J.f = a - floorf(a);
    par(SH / 8 + 1, shade_rows, &J);
    memcpy(g[SH / 8 + 1], g[SH / 8], sizeof(g[0]));
    if (pic) {                                           /* the picture is as thick as cardboard */
        float w = 100, h = 100.f * ph / pw, q[4][2] = { { -w, -h }, { w, -h }, { w, h }, { -w, h } };
        par(16, ground_rows, &J);
        for (int i = 0; i < 4 && ground_card; i++) {
            const float *A = q[i], *B = q[(i + 1) & 3]; float nx = B[1] - A[1], ny = A[0] - B[0], away = sinf(v->yaw) * nx + cosf(v->yaw) * ny;
            if (away >= 0) continue;
            float x0, y0, x1, y1, x2, y2, x3, y3;
            view_at(v, A[0], A[1], 0, &x0, &y0); view_at(v, B[0], B[1], 0, &x1, &y1); view_at(v, B[0], B[1], -3.5f, &x2, &y2); view_at(v, A[0], A[1], -3.5f, &x3, &y3);
            if (x0 > x1) { float t; t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; t = x2; x2 = x3; x3 = t; t = y2; y2 = y3; y3 = t; }
            if (x1 - x0 < 1) continue;
            for (int x = (int)x0 < 0 ? 0 : (int)x0; x <= x1 && x < SW; x++) {
                float f = (x - x0) / (x1 - x0), a = y0 + (y1 - y0) * f, b = y3 + (y2 - y3) * f;
                for (int y = (int)a + 1; y <= b; y++) if (y >= 0 && y < SH) { int up = (int)a - 1; uint32_t c = up >= 0 && up < SH ? px[up * SW + x] : bg; px[y * SW + x] = mix(c, RGB(0x05080c), 130); }
            }
        }
    } else par(16, ground_rows, &J);
}
