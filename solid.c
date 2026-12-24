/* FOSSIL - from a plan to solid dots. Carves away what would hang in the air, lets the rest grow legs, and judges the result.
 * Layers are kept as bits, 208 to a row, so growing and comparing whole layers takes next to no time even on the Brick. */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "shape.h"

/* ---------- the building blocks, as distances: below 0 is inside ---------- */

static inline float mx(float a, float b) { return a > b ? a : b; }
static inline float mn(float a, float b) { return a < b ? a : b; }
static float box3(float x, float y, float z, float a, float b, float c, float r)
{
    float qx = fabsf(x) - a + r, qy = fabsf(y) - b + r, qz = fabsf(z) - c + r, ox = mx(qx, 0), oy = mx(qy, 0), oz = mx(qz, 0);
    return sqrtf(ox * ox + oy * oy + oz * oz) + mn(mx(qx, mx(qy, qz)), 0) - r;
}
static float tex(const float *T, float u, float v)
{
    float x = (u * .5f + .5f) * (TN - 1), y = (.5f - v * .5f) * (TN - 1), o = 0;
    if (x < 0) { o -= x; x = 0; }
    if (y < 0) { o -= y; y = 0; }
    if (x > TN - 1.01f) { o += x - (TN - 1.01f); x = TN - 1.01f; }
    if (y > TN - 1.01f) { o += y - (TN - 1.01f); y = TN - 1.01f; }
    int a = (int)x, b = (int)y; float f = x - a, g = y - b; const float *t = T + b * TN + a;
    return (t[0] * (1 - f) + t[1] * f) * (1 - g) + (t[TN] * (1 - f) + t[TN + 1] * f) * g + o * 2.f / (TN - 1);
}
/* MELT's flowing column: its outline at this height, halfway between two of the photo's patches, in folds like cloth */
static float flow(const Stream *s, const Photo *F, float X, float Y, float Z)
{
    int k = 0; while (k < KEYS - 2 && Z > s->z[k + 1]) k++;
    float t = (Z - s->z[k]) / (s->z[k + 1] - s->z[k]); t = t < 0 ? 0 : t > 1 ? 1 : t; t = t * t * (3 - 2 * t);
#define AT_(f) (s->f[k] + (s->f[k + 1] - s->f[k]) * t)
    float size = AT_(size) * (1 + .75f * expf(-Z / 5)), wide = AT_(flat), x = X - AT_(x), y = Y - AT_(y), r = sqrtf(x * x + y * y), end = mx(Z - s->z[KEYS - 1], -Z);
    if (r > size * wide * 1.5f + 14) return r - size * wide * 1.5f;
    float a = AT_(turn), c = cosf(a), q = sinf(a), p = c * x + q * y, u = p / (size * wide), v = (c * y - q * x) * wide / size;
    float d = (tex(F->tex[s->tex[k]], u, v) * (1 - t) + tex(F->tex[s->tex[k + 1]], u, v) * t) * size / wide;
    d = mn(d, r - mn(size / wide * .6f, 8));             /* (never thinner than this, whatever the two patches do) */
    if (r > 3) {                                         /* folds: round outside, sharp inside, deeper towards the hem */
        float up = mx(0, 1 - Z / s->z[KEYS - 1]), th = atan2f(y, x), e = 1 - fabsf(sinf((th * s->folds + s->drift * Z * s->folds + 1.7f * sinf(Z * .045f)) * .5f));
        d += s->deep * (.3f + .7f * up) * mn(1, r / 16) * (e * e * (1.1f + .5f * sinf(th * 2 + 1)) - .25f);
        if (Z > s->z[KEYS - 1] - 26) {                   /* the top: a leaf, a lily, or points, never a dome */
            float low = s->end == 0 ? 20 * mn(1, u * u) + 3 * v : s->end == 1 ? 5.5f * (1 + sinf(th * (s->folds / 2) + 1)) * mn(1, r / 9) : 21 * fabsf(sinf(th * (s->folds / 2 + 1) * .5f + 1)) * mn(1, r / 7);
            end = mx((Z - s->z[KEYS - 1] + low) * .5f, end);
        }
    }
    return mx(d * .8f, end);
#undef AT_
}
static float prim(const float *q, const Photo *F, float X, float Y, float Z);
/* PIECES: every chunk is the part of its form that lies nearest to its own point, moved and turned a little. Heights count less, so the cracks stand steep and print without help */
static float shards(const Plan *P, const Photo *F, float X, float Y, float Z)
{
    const Broken *B = &P->b; float d = prim(B->form[0].f, F, X, Y, Z) + B->core;      /* what holds them together, deep inside */
    for (int i = 0; i < B->n; i++) {
        const Chunk *c = B->c + i; float a = X - c->s[0] - c->off[0], b = Y - c->s[1] - c->off[1], e = Z - c->s[2] - c->off[2], p[3]; const float *m = c->m;
        for (int k = 0; k < 3; k++) p[k] = m[k] * a + m[3 + k] * b + m[6 + k] * e + c->s[k];
        float q = prim(B->form[c->form].f, F, p[0], p[1], p[2]); if (q > 12) { d = mn(d, q); continue; }
        for (int j = 0; j < B->n; j++) if (j != i) { const float *s = B->c[j].s, W = .42f; float n[3] = { s[0] - c->s[0], s[1] - c->s[1], (s[2] - c->s[2]) * W }, l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]) + 1e-3f;
            q = mx(q, ((p[0] - (s[0] + c->s[0]) / 2) * n[0] + (p[1] - (s[1] + c->s[1]) / 2) * n[1] + (p[2] - (s[2] + c->s[2]) / 2) * W * n[2]) / l + B->gap); }
        d = mn(d, q);
    }
    return mx(d, -Z);
}
static float flows(const Plan *P, const Photo *F, float X, float Y, float Z)
{
    float d = 1e6f;
    for (int i = 0; i < P->ns; i++) { float e = flow(P->s + i, F, X, Y, Z), h = mx(0, 1 - fabsf(d - e) / 13); d = mn(d, e) - h * h * 13 * .25f; }     /* they run together softly */
    return d;
}
static float prim(const float *q, const Photo *F, float X, float Y, float Z)
{
    X -= q[3]; Y -= q[4]; Z -= q[5];
    float x = q[6] * X + q[7] * Y + q[8] * Z, y = q[9] * X + q[10] * Y + q[11] * Z, z = q[12] * X + q[13] * Y + q[14] * Z;
    const float *a = q + 15;
    switch ((int)q[0]) {
    case BOX: return box3(x, y, z, a[0], a[1], a[2], a[3]);
    case CYL: { float r = a[0] + (a[1] - a[0]) * (z / a[2] * .5f + .5f), s = (a[0] - a[1]) / (2 * a[2]); return mx((sqrtf(x * x + y * y) - r) / sqrtf(1 + s * s), fabsf(z) - a[2]); }
    case TOR: { float r = sqrtf(x * x + y * y) - a[0]; return sqrtf(r * r + z * z) - a[1]; }
    case CUT: { float d = fabsf(y) - a[2]; return d > 9 ? d : mx(tex(F->tex[(int)a[0]], x / a[1], z / a[1]) * a[1], d); }
    case STAR: { float d = fabsf(z) - a[3], r = sqrtf(x * x + y * y); if (d > 9 || r > a[1] + 14) return mx(d, (r - a[1]) * .75f); float t = atan2f(y, x) * a[0] / 6.2831853f; t = fabsf(t - floorf(t) - .5f) * 2; return mx((r - a[1] * (a[2] + (1 - a[2]) * t)) * .75f, d); }
    case ARCH: { float d = mx(fabsf(x) - a[0], -z - a[1]); d = mx(d, (z - a[1] + fabsf(x) - a[0]) * .707f); return mx(d, fabsf(y) - a[2]); }
    case ELL: { float k = sqrtf(x * x / (a[0] * a[0]) + y * y / (a[1] * a[1]) + z * z / (a[2] * a[2])); return (k - 1) * mn(a[0], mn(a[1], a[2])); }
    case CAP: { float t = mn(1, mx(0, z / a[2])); z -= t * a[2]; return sqrtf(x * x + y * y + z * z) - (a[0] + (a[1] - a[0]) * t); }
    case STAIR: { float s = a[2] * (floorf(x / a[1]) + 1), d = mx(z - s, (x * a[2] / a[1] - a[3] - z) * .7f); d = mx(d, mx(-x, x - a[1] * a[4])); d = mx(d, -z); return mx(d * .8f, fabsf(y) - a[0]); }
    case GEAR: { float d = fabsf(z) - a[3], r = sqrtf(x * x + y * y); if (d > 9 || r > a[1] + a[2] + 12) return mx(d, r - a[1] - a[2]); float t = atan2f(y, x) * a[0] / 6.2831853f; t -= floorf(t); return mx(r - a[1] - (t > .25f && t < .75f ? a[2] : 0), d); }
    case HILL: {                                         /* the picture as a landscape: radius, height, how steep, terraces (0: none), how much the middle rises */
        int sq = a[4] < 0; float r = sqrtf(x * x + y * y) / a[0], ed = sq ? mx(fabsf(x), fabsf(y)) / a[0] : r; if (ed > 1.6f) return (ed - 1) * a[0];
        float g = mn(1, mx(0, tex(F->hill, x / a[0] * .92f, y / a[0] * .92f))); g = powf(g, a[2]) * (1 - fabsf(a[4]) * r * r); if (g < 0) g = 0;
        if (a[3] > 0) { float s = g * a[3], f = floorf(s); s -= f; g = (f + mn(1, s * 5)) / a[3]; }
        return mx((z - a[1] * (.08f + .92f * g)) * .16f, (ed - 1) * a[0]); }
    default: { float r = sqrtf(x * x + y * y); return mx(mx(r - a[0], a[1] - r), fabsf(z) - a[2]); }
    }
}
/* w: 0 height, 1 twist, 2 3 lean, 4 its waves, 5 block size, 6 7 from-to, 8-10 cut plane, 11 its place, 12-14 the shift, 15 ribs apart, 16 deep, 17 18 from-to, 19 skin, 20 its picture, 21 pinch, 22 where, 23 how wide */
static inline void warp(const float *w, float *x, float *y, float *z)
{
    float X = *x, Y = *y, Z = *z;
    if (w[5] > 0 && Z > w[6] && Z < w[7]) { X = (floorf(X / w[5]) + .5f) * w[5]; Y = (floorf(Y / w[5]) + .5f) * w[5]; Z = (floorf(Z / w[5]) + .5f) * w[5]; }
    if (w[10] != 0 && w[8] * X + w[9] * Y + w[10] * Z > w[11]) { X -= w[12]; Y -= w[13]; Z -= w[14]; }
    float t = Z / w[0], f = w[2] == 0 && w[3] == 0 ? 0 : w[4] > 0 ? sinf(t * 6.2831853f * w[4]) : t * t;
    X -= w[2] * f; Y -= w[3] * f;
    if (w[21] != 0) { float e = (Z - w[22]) / w[23], s = 1 / (1 - w[21] * expf(-e * e)); X *= s; Y *= s; }
    if (w[1] != 0) { float a = -w[1] * t, c = cosf(a), s = sinf(a), q = c * X - s * Y; Y = s * X + c * Y; X = q; }
    *x = X; *y = Y; *z = Z;
}
typedef struct { const Plan *P; const Photo *F; Grid *g; volatile int *cancel; } RJob;
static void raster(int K, void *arg)
{
    RJob *J = arg; const Plan *P = J->P; const float *w = P->w; const int S = 8; int nz = J->g->nz; float rb = S * GH * .87f * 1.9f + 1.5f, half = GN * .5f;
    if (*J->cancel) return;
    float pad = (w[5] > 0 ? w[5] * 1.5f : 0) + (w[10] != 0 ? sqrtf(w[12] * w[12] + w[13] * w[13]) : 0); K *= S;
    for (int J_ = 0; J_ < GN; J_ += S) for (int I_ = 0; I_ < GN; I_ += S) {
        int id[256], m = 0; float x = (I_ + S / 2 - half) * GH, y = (J_ + S / 2 - half) * GH, z = (K + S / 2) * GH, rib = w[17] < z + 4 && w[18] > z - 4 ? w[15] : 0;
        warp(w, &x, &y, &z);
        int solid = 0;
        for (int i = 0; i < P->n && m < 256; i++) { const float *p = P->p[i].f; float e = p[0] == SHARD ? shards(P, J->F, x, y, z) : p[0] == FLOW ? flows(P, J->F, x, y, z) : prim(p, J->F, x, y, z); if (e < rb + pad) { id[m++] = i; if (P->p[i].f[1] == 0) solid = 1; } }
        if (!solid) continue;
        for (int k = K; k < K + S && k < nz; k++) for (int j = J_; j < J_ + S; j++) {
            uint8_t *o = J->g->o + ((size_t)k * GN + j) * GN;
            for (int i = I_; i < I_ + S; i++) {
                float d = 9, X = (i + .5f - half) * GH, Y = (j + .5f - half) * GH, Z = k * GH, X0 = X, Y0 = Y, Z0 = Z;
                warp(w, &X, &Y, &Z);
                for (int q = 0; q < m; q++) { const float *p = P->p[id[q]].f; float e = p[0] == SHARD ? shards(P, J->F, X, Y, Z) : p[0] == FLOW ? flows(P, J->F, X, Y, Z) : prim(p, J->F, X, Y, Z); d = p[1] == 0 ? mn(d, e) : mx(d, -e); }
                if (d < 4 && rib > 0 && Z0 > w[17] && Z0 < w[18]) { float f = Z0 / w[15]; f -= floorf(f); d += w[16] * (1 - fabsf(f - .5f) * 2); }
                if (d < 6 && w[19] > 0) { float u = fabsf(X0) > fabsf(Y0) ? Y0 : X0; d -= w[19] * tex(J->F->tex[(int)w[20]], u / 50, (Z0 / w[0] - .5f) * 1.9f); }
                float v = 127.5f - d * (255 / GH);
                o[i] = v <= 0 ? 0 : v >= 255 ? 255 : (uint8_t)v;
            }
        }
    }
}

/* ---------- layers of bits ---------- */

#define WD 4                                            /* 4 x 64 bits; the last 48 stay empty */
typedef uint64_t Lay[GN][WD];
static void bits_of(const uint8_t *o, Lay b) { memset(b, 0, sizeof(Lay)); for (int y = 0; y < GN; y++) for (int x = 0; x < GN; x++) if (o[y * GN + x] >= 128) b[y][x >> 6] |= 1ULL << (x & 63); }
static inline int get(const Lay b, int x, int y) { return b[y][x >> 6] >> (x & 63) & 1; }
static inline void row_or(uint64_t *o, const uint64_t *a, int by)       /* shifted right (+) or left (-), less than 64 */
{
    if (!by) { for (int i = 0; i < WD; i++) o[i] |= a[i]; return; }
    if (by > 0) for (int i = WD - 1; i >= 0; i--) o[i] |= a[i] << by | (i ? a[i - 1] >> (64 - by) : 0);
    else { by = -by; for (int i = 0; i < WD; i++) o[i] |= a[i] >> by | (i < WD - 1 ? a[i + 1] << (64 - by) : 0); }
}
/* grown by a disc: reach[dy] is how far it goes sideways that many rows off */
static void grown(const Lay a, Lay o, const int *reach, int r)
{
    static Lay s[7];                           /* each row spread sideways, for every different reach */
    int have = 0;
    for (int d = 0; d <= r; d++) {
        if (d && reach[d] == reach[d - 1]) continue;
        have |= 1 << d; memset(s[d], 0, sizeof(Lay));
        for (int y = 0; y < GN; y++) { if (!(a[y][0] | a[y][1] | a[y][2] | a[y][3])) continue; for (int k = -reach[d]; k <= reach[d]; k++) row_or(s[d][y], a[y], k); }
    }
    memset(o, 0, sizeof(Lay));
    for (int d = 0, use = 0; d <= r; d++) {
        if (have >> d & 1) use = d;
        for (int y = 0; y < GN; y++) { if (y - d >= 0) for (int i = 0; i < WD; i++) o[y][i] |= s[use][y - d][i]; if (d && y + d < GN) for (int i = 0; i < WD; i++) o[y][i] |= s[use][y + d][i]; }
    }
}
static const int R1[2] = { 1, 0 }, R15[2] = { 1, 1 }, R26[3] = { 2, 2, 1 }, R5[6] = { 5, 4, 4, 4, 3, 0 };
static int count(const Lay a) { int n = 0; for (int y = 0; y < GN; y++) for (int i = 0; i < WD; i++) n += __builtin_popcountll(a[y][i]); return n; }
static int any(const Lay a) { for (int y = 0; y < GN; y++) if (a[y][0] | a[y][1] | a[y][2] | a[y][3]) return 1; return 0; }
#define EACH(o, expr) for (int y_ = 0; y_ < GN; y_++) for (int i_ = 0; i_ < WD; i_++) o[y_][i_] = (expr)
#define AT(a) a[y_][i_]
/* what's left after the thin parts are taken off */
static void opened(const Lay a, Lay o, const int *reach, int r)
{
    static Lay n, e, f;
    EACH(n, ~AT(a)); grown(n, e, reach, r); EACH(f, AT(a) & ~AT(e)); grown(f, o, reach, r); EACH(o, AT(o) & AT(a));
}

/* ---------- pieces that hang together, through all layers ---------- */

typedef struct { int16_t z, y, a, b; int up; } Run;
typedef struct { Run *r; int n; int *first; int64_t *vol; uint8_t *ground; } Parts;
static int root(Run *r, int i) { while (r[i].up != i) { r[i].up = r[r[i].up].up; i = r[i].up; } return i; }
static void parts_free(Parts *P) { free(P->r); free(P->first); free(P->vol); free(P->ground); memset(P, 0, sizeof(*P)); }
static int parts(const Lay *L, int nz, Parts *P)
{
    int cap = 1 << 16; memset(P, 0, sizeof(*P));
    P->r = malloc(cap * sizeof(Run)); P->first = malloc((nz * GN + 1) * sizeof(int));
    if (!P->r || !P->first) goto fail;
    for (int z = 0; z < nz; z++) for (int y = 0; y < GN; y++) {
        P->first[z * GN + y] = P->n;
        const uint64_t *b = L[z][y];
        if (b[0] | b[1] | b[2] | b[3]) for (int x = 0; x < GN; ) {
            uint64_t w = b[x >> 6] >> (x & 63);
            if (!w) { x = (x | 63) + 1; continue; }
            x += __builtin_ctzll(w);
            int s = x;
            while (x < GN) { uint64_t v = ~b[x >> 6] >> (x & 63); if (v) { x += __builtin_ctzll(v); break; } x = (x | 63) + 1; }
            if (x > GN) x = GN;
            if (P->n == cap) { Run *q = realloc(P->r, (cap *= 2) * sizeof(Run)); if (!q) goto fail; P->r = q; }
            P->r[P->n] = (Run){ z, y, s, x, P->n }; P->n++;
        }
        for (int s = 0; s < 2; s++) {
            if (s ? !z : !y) continue;
            int o = s ? (z - 1) * GN + y : z * GN + y - 1, i = P->first[z * GN + y], j = P->first[o], je = o == z * GN + y - 1 ? P->first[z * GN + y] : P->first[o + 1];
            while (i < P->n && j < je) {
                if (P->r[i].a < P->r[j].b && P->r[j].a < P->r[i].b) { int a = root(P->r, i), b2 = root(P->r, j); if (a != b2) P->r[a > b2 ? a : b2].up = a > b2 ? b2 : a; }
                if (P->r[i].b < P->r[j].b) i++; else j++;
            }
        }
    }
    P->first[nz * GN] = P->n;
    P->vol = calloc(P->n + 1, sizeof(int64_t)); P->ground = calloc(P->n + 1, 1);
    if (!P->vol || !P->ground) goto fail;
    for (int i = 0; i < P->n; i++) { int q = root(P->r, i); P->vol[q] += P->r[i].b - P->r[i].a; if (!P->r[i].z) P->ground[q] = 1; }
    return 1;
fail:
    parts_free(P);
    return 0;
}
static void run_set(Lay b, const Run *r, int on) { for (int x = r->a; x < r->b; ) { int e = (x | 63) + 1; if (e > r->b) e = r->b; uint64_t m = (e - x == 64 ? ~0ULL : ((1ULL << (e - x)) - 1)) << (x & 63); if (on) b[r->y][x >> 6] |= m; else b[r->y][x >> 6] &= ~m; x = e; } }

/* ---------- small islands within one layer ---------- */

typedef struct { int n, sx, sy, x, y; } Isle;
/* takes one connected patch out of b (its corners count as touching), and paints it into p if there is one */
static int isle(Lay b, Isle *o, Lay p)
{
    static int st[GN * GN];
    for (int y = 0; y < GN; y++) for (int i = 0; i < WD; i++) if (b[y][i]) {
        int k = 0, x0 = i * 64 + __builtin_ctzll(b[y][i]);
        memset(o, 0, sizeof(*o)); o->x = x0; o->y = y;
        b[y][i] &= b[y][i] - 1; st[k++] = y * GN + x0;
        while (k) {
            int q = st[--k], X = q % GN, Y = q / GN;
            o->n++; o->sx += X; o->sy += Y;
            if (p) p[Y][X >> 6] |= 1ULL << (X & 63);
            for (int v = Y - 1; v <= Y + 1; v++) for (int u = X - 1; u <= X + 1; u++)
                if (u >= 0 && v >= 0 && u < GN && v < GN && get(b, u, v)) { b[v][u >> 6] &= ~(1ULL << (u & 63)); st[k++] = v * GN + u; }
        }
        return 1;
    }
    return 0;
}

/* ---------- carving ---------- */

/* from the bottom up: a layer may only lean a little past the one under it, so ceilings turn into vaults and ledges into slopes.
 * keep: that many big gestures (more than `big` mm3) may break the rule; they are what gets a support. Returns how many did. */
static int carve(const Lay *S, Lay *T, int nz, int keep, float big)
{
    static Lay g; int back = 0; const int64_t BIG_ = (int64_t)(big / (GH * GH * GH));
    memcpy(T[0], S[0], sizeof(Lay));
    for (int k = 1; k < nz; k++) { grown(T[k - 1], g, k & 1 ? R1 : R15, 1); EACH(T[k], AT(S[k]) & AT(g)); }
    Parts P;
    if (keep) {
        Lay *lost = malloc(nz * sizeof(Lay));
        if (lost) {
            for (int k = 0; k < nz; k++) { static Lay a; EACH(a, AT(S[k]) & ~AT(T[k])); opened(a, lost[k], R26, 2); }
            if (parts((const Lay *)lost, nz, &P)) {
                for (; back < keep; back++) {
                    int b = -1;
                    for (int i = 0; i < P.n; i++) if (P.r[i].up == i && P.vol[i] > BIG_ && (b < 0 || P.vol[i] > P.vol[b])) b = i;
                    if (b < 0) break;
                    static Lay m, n;
                    for (int k = 0; k < nz; k++) {
                        if (P.first[k * GN] == P.first[(k + 1) * GN]) continue;
                        memset(m, 0, sizeof(m));
                        for (int i = P.first[k * GN]; i < P.first[(k + 1) * GN]; i++) if (root(P.r, i) == b) run_set(m, P.r + i, 1);
                        grown(m, n, R26, 2);
                        for (int q = k ? k - 1 : 0; q <= k + 1 && q < nz; q++) EACH(T[q], AT(T[q]) | (AT(n) & AT(S[q])));
                    }
                    P.vol[b] = 0;
                }
                parts_free(&P);
            }
            free(lost);
        }
    }
    if (parts((const Lay *)T, nz, &P)) {                 /* what now floats goes, unless it's big: then it gets legs */
        for (int i = 0; i < P.n; i++) { int q = root(P.r, i); if (!P.ground[q] && P.vol[q] < BIG_) run_set(T[P.r[i].z], P.r + i, 0); }
        parts_free(&P);
    }
    return back;
}

/* a leg from a (up) to b (down), straight into the layers */
static void leg(Lay *T, int nz, const float *a, const float *b)
{
    float d[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) + 1e-6f, r0 = 3.2f / GH, r1 = 5.2f / GH;
    int z0 = (int)(b[2] - r1 - 1), z1 = (int)(a[2] + r0 + 2), x0 = (int)(mn(a[0], b[0]) - r1 - 1), x1 = (int)(mx(a[0], b[0]) + r1 + 2), y0 = (int)(mn(a[1], b[1]) - r1 - 1), y1 = (int)(mx(a[1], b[1]) + r1 + 2);
    for (int z = z0 < 0 ? 0 : z0; z < z1 && z < nz; z++) for (int y = y0 < 2 ? 2 : y0; y < y1 && y < GN - 2; y++) for (int x = x0 < 2 ? 2 : x0; x < x1 && x < GN - 2; x++) {
        float p[3] = { x - a[0], y - a[1], z - a[2] }, t = (p[0] * d[0] + p[1] * d[1] + p[2] * d[2]) / l; t = t < 0 ? 0 : t > l ? l : t;
        float u = 0, r = r0 + (r1 - r0) * t / l; for (int k = 0; k < 3; k++) { float q = p[k] - d[k] / l * t; u += q * q; }
        if (u <= r * r) T[z][y][x >> 6] |= 1ULL << (x & 63);
    }
}
/* whatever would begin in mid-air grows a leg down to something solid */
static int hold(Lay *T, int nz)
{
    int legs = 0; static Lay rem, seed, g, p;
    for (int pass = 0; pass < 4; pass++) {
        int todo = 0;
        for (int k = 1; k < nz; k++) {
            EACH(seed, AT(T[k]) & AT(T[k - 1])); EACH(rem, AT(T[k]) & ~AT(T[k - 1]));
            grown(seed, g, R15, 1); static Lay far; EACH(far, AT(rem) & ~AT(g));
            if (!any(far)) continue;
            Isle s;
            for (;;) {
                memset(p, 0, sizeof(p));
                if (!isle(rem, &s, p)) break;
                int touch = 0; for (int y = 0; y < GN && !touch; y++) for (int i = 0; i < WD; i++) if (p[y][i] & g[y][i]) touch = 1;
                if (touch || s.n < 5) continue;
                float cx = (float)s.sx / s.n, cy = (float)s.sy / s.n, a[3] = { cx, cy, k + 3.f }, b[3] = { cx + (GN / 2 - cx) * .15f, cy + (GN / 2 - cy) * .15f, 0 }; int found = 0;
                for (int q = k - 3; q >= 0 && !found; q -= 2) {
                    int R = (int)((k - q) * .75f); float best = 1e9f;
                    for (int y = (int)cy - R < 0 ? 0 : (int)cy - R; y <= (int)cy + R && y < GN; y++) for (int x = (int)cx - R < 0 ? 0 : (int)cx - R; x <= (int)cx + R && x < GN; x++)
                        if (get(T[q], x, y)) { float d = (x - cx) * (x - cx) + (y - cy) * (y - cy); if (d < best) { best = d; b[0] = x; b[1] = y; b[2] = q - 2; found = 1; } }
                }
                leg(T, nz, a, b); legs++; todo++;
                if (legs > 40) return legs;
            }
        }
        if (!todo) break;
    }
    return legs;
}

/* whatever begins in mid-air, in this layer */
static int starts(const Lay *T, int k, Lay o)
{
    static Lay rem, p; Isle s; int n = 0; memset(o, 0, sizeof(Lay)); memcpy(rem, T[k], sizeof(Lay));
    while (memset(p, 0, sizeof(p)), isle(rem, &s, p)) { int on = 0; for (int y = 0; y < GN && !on; y++) for (int i = 0; i < WD; i++) if (p[y][i] & T[k - 1][y][i]) { on = 1; break; } if (!on) { EACH(o, AT(o) | AT(p)); n++; } }
    return n;
}
/* a tip that hangs in the air would need a tiny support under it: it's cut flat where it's 30 mm2 wide, so one plain support carries it well */
static void blunt(Lay *T, int nz)
{
    static Lay o, p; Isle s;
    for (int k = 1; k < nz; k++) if (starts((const Lay *)T, k, o)) while (memset(p, 0, sizeof(p)), isle(o, &s, p)) if (s.n * GH * GH < 30) EACH(T[k], AT(T[k]) & ~AT(p));
}

/* and what stands on the plate on a mere point gets a proper footing: straight down from where it's 40 mm2 wide */
static void footing(Lay *T, int nz)
{
    static Lay l, p, r, w; Isle s, u; memcpy(l, T[0], sizeof(Lay));
    while (memset(p, 0, sizeof(p)), isle(l, &s, p)) {
        if (s.n * GH * GH >= 40) continue;
        for (int q = 2; q <= 14 && q < nz; q += 2) {
            int done = 0; memcpy(r, T[q], sizeof(Lay));
            while (!done && (memset(w, 0, sizeof(w)), isle(r, &u, w))) { int on = 0; for (int y = 0; y < GN && !on; y++) for (int i = 0; i < WD; i++) if (w[y][i] & p[y][i]) { on = 1; break; } if (on && u.n * GH * GH >= 40) { for (int k = 0; k < q; k++) EACH(T[k], AT(T[k]) | AT(w)); done = 1; } }
            if (done) break;
        }
    }
}

/* how far it can be tilted before it falls over, degrees */
static float tip(const Lay *T, int nz)
{
    double n = 0, sx = 0, sy = 0, sz = 0; float far[32]; for (int i = 0; i < 32; i++) far[i] = -1e9f;
    for (int k = 0; k < nz; k++) for (int y = 0; y < GN; y++) for (int i = 0; i < WD; i++) { uint64_t w = T[k][y][i]; if (!w) continue; int c = __builtin_popcountll(w); n += c; sy += (double)c * y; sz += (double)c * k; while (w) { sx += i * 64 + __builtin_ctzll(w); w &= w - 1; } }
    if (n < 10) return 0;
    for (int y = 0; y < GN; y++) for (int x = 0; x < GN; x++) if (get(T[0], x, y)) for (int i = 0; i < 32; i++) { float d = x * cosf(i * .19635f) + y * sinf(i * .19635f); if (d > far[i]) far[i] = d; }
    float least = 1e9f;
    for (int i = 0; i < 32; i++) least = mn(least, far[i] - (float)(sx / n) * cosf(i * .19635f) - (float)(sy / n) * sinf(i * .19635f));
    return atan2f(least, (float)(sz / n)) * 57.29578f;
}
static void foot(Lay *T)
{
    static Lay a, h; memset(a, 0, sizeof(a));
    for (int k = 0; k < 12; k++) EACH(a, AT(a) | AT(T[k]));
    float far[48]; for (int i = 0; i < 48; i++) far[i] = -1e9f;
    for (int y = 0; y < GN; y++) for (int x = 0; x < GN; x++) if (get(a, x, y)) for (int i = 0; i < 48; i++) { float d = x * cosf(i * .1309f) + y * sinf(i * .1309f); if (d > far[i]) far[i] = d; }
    for (int k = 0; k < 7; k++) {
        float in = 8 - (k > 4 ? k - 4 : 0); memset(h, 0, sizeof(h));
        for (int y = 3; y < GN - 3; y++) for (int x = 3; x < GN - 3; x++) { int ok = 1; for (int i = 0; i < 48 && ok; i++) if (x * cosf(i * .1309f) + y * sinf(i * .1309f) > far[i] + in) ok = 0; if (ok) h[y][x >> 6] |= 1ULL << (x & 63); }
        EACH(T[k], AT(T[k]) | AT(h));
    }
}

static int now_way;                                     /* for the one worker: what the judge allows and how much is softened depends on the way */
static void judge(const Lay *T, int nz, Verdict *v)
{
    int legs = v->legs; memset(v, 0, sizeof(*v)); v->legs = legs;
    static int16_t free_[GN * GN], when[GN * GN], who[GN * GN]; static int up[4096]; static Lay g, far, f5, p, o;
    static const int R25[3] = { 2, 2, 2 }, R30[4] = { 3, 2, 2, 0 };
    memset(free_, 0, sizeof(free_)); memset(when, 0x80, sizeof(when));
    double vox = 0, sup = 0, trap = 0, thin = 0, scrag = 0; int ns = 0, wide = 0, tight = 0;
    for (int k = 0; k < nz; k++) {
        int c = count(T[k]); vox += c;
        if (c && k) {
            grown(T[k > 1 ? k - 2 : 0], g, k > 1 ? R30 : R26, k > 1 ? 3 : 2); EACH(far, AT(T[k]) & ~AT(g) & ~AT(T[k - 1]));      /* flatter than about 34 degrees: there Bambu Studio puts a support too */
            static Lay air; if (any(far)) {
                starts(T, k, air); grown(far, f5, R25, 2); EACH(f5, (AT(f5) & AT(T[k])) | AT(air));
                for (int y = 0; y < GN; y++) for (int i = 0; i < WD; i++) { uint64_t w = f5[y][i]; while (w) { int b = __builtin_ctzll(w); w &= w - 1; if (free_[y * GN + i * 64 + b] <= 4) f5[y][i] &= ~(1ULL << b); } }
                Isle s;
                for (;;) {
                    memset(p, 0, sizeof(p)); if (!isle(f5, &s, p)) break;
                    for (int low = 6; low <= 16; low += 10) if (k >= low) {     /* can a hand, or pliers, get at that support? Its place must be 7 mm wide or more */
                        static Lay a, b, open_; grown(T[k - low], a, R5, 5); grown(a, b, R26, 2); EACH(a, ~AT(b)); grown(a, b, R5, 5); grown(b, open_, R26, 2); if (low > 6) EACH(a, AT(p) & ~AT(open_) & ~AT(T[k - low])); else EACH(a, AT(p) & ~AT(open_)); tight += count(a);      /* (a crack 3 mm high is no place for one either) */
                    }
                    int hung = 0; for (int y = 0; y < GN && !hung; y++) for (int i = 0; i < WD; i++) if (p[y][i] & air[y][i]) { hung = 1; break; }
                    if (s.n * GH * GH < 7 && !hung) continue;     /* smaller than about 2.5 x 2.5 mm just bridges */
                    if (s.n * GH * GH > 350) wide = 1;    /* a ceiling this wide isn't "one support", it's a scaffold */
                    int me = -1;
                    for (int y = 3; y < GN - 3; y++) for (int i = 0; i < WD; i++) { uint64_t w = p[y][i]; while (w) {
                        int x = i * 64 + __builtin_ctzll(w), q = y * GN + x; w &= w - 1;
                        sup += free_[q]; if (free_[q] < k - 1) trap += free_[q];
                        if (x < 3 || x >= GN - 3) continue;
                        for (int dy = -3; dy <= 3; dy += 3) for (int dx = -3; dx <= 3; dx += 3) { int e = q + dy * GN + dx; if (when[e] >= k - 8) { int a = who[e]; while (up[a] != a) a = up[a]; if (me < 0) me = a; else if (a != me) up[a > me ? a : me] = a > me ? me : a, me = a > me ? me : a; } }
                    } }
                    if (me < 0) { if (ns >= 4095) break; me = ns; up[ns] = ns; ns++; }
                    for (int y = 0; y < GN; y++) for (int i = 0; i < WD; i++) { uint64_t w = p[y][i]; while (w) { int q = y * GN + i * 64 + __builtin_ctzll(w); w &= w - 1; when[q] = (int16_t)k; who[q] = (int16_t)me; } }
                }
            }
        }
        for (int y = 0; y < GN; y++) for (int i = 0; i < WD; i++) { uint64_t w = T[k][y][i]; int16_t *f = free_ + y * GN + i * 64; int m = i == WD - 1 ? GN - 64 * (WD - 1) : 64; if (!w) for (int b = 0; b < m; b++) f[b]++; else for (int b = 0; b < m; b++) f[b] = w >> b & 1 ? 0 : f[b] + 1; }
        if (c && !(k & 1)) { opened(T[k], o, R1, 1); thin += c - count(o); opened(T[k], o, R5, 5); scrag += c - count(o); }
    }
    if (vox < 1) return;
    for (int i = 0; i < ns; i++) if (up[i] == i) v->spots++;
    v->support = (float)(15 * sup / vox); v->trapped = (float)(15 * trap / vox); v->thin = (float)(200 * thin / vox); v->scrag = (float)(200 * scrag / vox);
    v->base = count(T[0]) * GH * GH / 100; v->cm3 = (float)(vox * GH * GH * GH / 1000); v->tip = tip(T, nz);
    v->good = !wide && tight * GH * GH < 1.5f && v->support < 6 && v->spots <= 2 && v->trapped < 1.8f && v->tip >= 12 && v->thin < 1.5f && v->scrag < (now_way == SLICE ? 101 : 34) && v->legs <= 8 && v->base > 4 && v->cm3 > 34 && v->cm3 < 420;
}

/* ---------- is it strong? ---------- */

/* everything within 2 dots of the outside is taken away (a ball of 2.5 mm fits nowhere else) */
static int thinned(const Lay *T, Lay *e, int nz)
{
    static const int R20[3] = { 2, 1, 0 }, R11[2] = { 1, 1 }; Lay *w = malloc(2 * nz * sizeof(Lay)), *s = w + nz; static Lay n;
    if (!w) return 0;
    for (int k = 0; k < nz; k++) { EACH(n, ~AT(T[k])); grown(n, w[k], R20, 2); grown(n, s[k], R11, 1); }
    for (int k = 0; k < nz; k++) { EACH(e[k], ~AT(w[k])); for (int d = -2; d <= 2; d++) { int q = k + d; if (!d || q < 0) continue; if (q >= nz) memset(e[k], 0, sizeof(Lay)); else if (d == 1 || d == -1) EACH(e[k], AT(e[k]) & ~AT(s[q])); else EACH(e[k], AT(e[k]) & AT(T[q])); } }
    free(w);
    return 1;
}
/* splinters go: only what a ball of 2.5 mm can roll through stays, and a dot or two round it */
static void trim(Lay *T, int nz)
{
    static const int R30[4] = { 3, 3, 2, 1 }, R20[3] = { 2, 2, 1 }; Lay *e = malloc(nz * sizeof(Lay)), *o = calloc(nz, sizeof(Lay)); static Lay g;
    if (e && o && thinned((const Lay *)T, e, nz)) {
        for (int k = 0; k < nz; k++) {
            if (!any(e[k])) continue;
            grown(e[k], g, R30, 3); for (int q = k > 1 ? k - 1 : 0; q <= k + 1 && q < nz; q++) EACH(o[q], AT(o[q]) | AT(g));
            grown(e[k], g, R20, 2); for (int d = -3; d <= 3; d++) if (k + d >= 0 && k + d < nz) EACH(o[k + d], AT(o[k + d]) | AT(g));
        }
        for (int k = 1; k < nz; k++) EACH(T[k], AT(T[k]) & AT(o[k]));
    }
    free(e); free(o);
}
/* does anything hang on by a neck under about 3 mm? Everything thin is taken away: a piece that comes loose then would snap off */
static int hangs(const Lay *T, int nz)
{
    Lay *e = malloc(nz * sizeof(Lay)); Parts P; int bad = 1;
    if (e && thinned(T, e, nz)) for (int again = 0; again < 2; again++) {       /* the second time half a millimetre more, but only for what's heavy */
        if (again) for (int k = 0; k < nz; k++) { static Lay n, g; EACH(n, ~AT(e[k])); grown(n, g, R1, 1); EACH(e[k], ~AT(g)); }
        bad = 1;
        if (!parts((const Lay *)e, nz, &P)) break;
        bad = 0;
        for (int i = 0; i < P.n && !bad; i++) if (P.r[i].up == i && !P.ground[i] && P.vol[i] > (again ? 2400 : 40)) bad = 1;
        parts_free(&P);
        if (bad) break;
    }
    free(e);
    return bad;
}
/* from the top down: whatever stands on a layer must be joined to it well enough for a push of half a kilo at its tip. Printed layers come apart first */
static int snaps(const Lay *T, int nz)
{
    Parts P; int bad = 0;
    if (!parts(T, nz, &P)) return 1;
    int *top_ = malloc((P.n + 1) * sizeof(int)), *area = calloc(P.n + 1, sizeof(int));
    if (!top_ || !area) bad = 1;
    else {
        for (int i = 0; i < P.n; i++) { P.r[i].up = i; top_[i] = P.r[i].z; }
        for (int z = nz - 1; z > 0 && !bad; z--) {
            int i0 = P.first[z * GN], i1 = P.first[(z + 1) * GN];
            for (int y = 0; y < GN; y++) for (int s = 0; s < 2; s++) {          /* joined with the row before, and with the layer above */
                if (s ? z == nz - 1 : !y) continue;
                int o = s ? (z + 1) * GN + y : z * GN + y - 1, i = P.first[z * GN + y], ie = P.first[z * GN + y + 1], j = P.first[o], je = P.first[o + 1];
                while (i < ie && j < je) {
                    if (P.r[i].a < P.r[j].b && P.r[j].a < P.r[i].b) { int a = root(P.r, i), b = root(P.r, j); if (a != b) { if (top_[a] > top_[b]) top_[b] = top_[a]; P.r[a].up = b; } }
                    if (P.r[i].b < P.r[j].b) i++; else j++;
                }
            }
            for (int y = 0; y < GN; y++) {
                int i = P.first[z * GN + y], ie = P.first[z * GN + y + 1], j = P.first[(z - 1) * GN + y], je = P.first[(z - 1) * GN + y + 1];
                while (i < ie && j < je) { int a = P.r[i].a > P.r[j].a ? P.r[i].a : P.r[j].a, b = P.r[i].b < P.r[j].b ? P.r[i].b : P.r[j].b; if (b > a) area[root(P.r, i)] += b - a; if (P.r[i].b < P.r[j].b) i++; else j++; }
            }
            for (int i = i0; i < i1; i++) { int q = root(P.r, i); if (!area[q]) continue; float L = (top_[q] - z + 1) * GH, d = 2 * sqrtf(area[q] * GH * GH / (float)M_PI); area[q] = 0; if (L > 4 && d * d * d < 4.7f * L) bad = 1; }
        }
    }
    free(top_); free(area); parts_free(&P);
    return bad;
}
/* while it's printed: does anything tall and thin sway under the nozzle? From the ground up, every part of a layer is a springy
 * beam on top of what carries it. Pushed with half a newton it may give a quarter of a millimetre */
static int wobbles(const Lay *T, int nz)
{
    enum { M = 120, ST = 2 }; typedef struct { double a, b, c; int kids; } Beam; static Beam was[M], now[M]; static uint8_t id[2][GN * GN]; static Lay l, p; int nw = 0; const float E = 2800, F = .5f;
    for (int k = 0, q = 0; k < nz; k += ST, q ^= 1) {
        uint8_t *me = id[q], *old = id[!q]; memset(me, 0, sizeof(id[0])); memcpy(l, T[k], sizeof(Lay)); int n = 0; Isle s; double z = k * GH;
        while (n < M - 1) {
            memset(p, 0, sizeof(p)); if (!isle(l, &s, p)) break;
            if (s.n < 8 && k) continue;
            double sxx = 0, syy = 0, sxy = 0, cx = (double)s.sx / s.n, cy = (double)s.sy / s.n; static int seen[M]; memset(seen, 0, sizeof(seen));
            for (int y = 0; y < GN; y++) for (int i = 0; i < WD; i++) { uint64_t w = p[y][i]; while (w) { int x = i * 64 + __builtin_ctzll(w), g = y * GN + x; w &= w - 1; sxx += (x - cx) * (x - cx); syy += (y - cy) * (y - cy); sxy += (x - cx) * (y - cy); me[g] = (uint8_t)(n + 1); if (k) seen[old[g]]++; } }
            double half = (sxx + syy) / 2, r = sqrt((sxx - syy) * (sxx - syy) / 4 + sxy * sxy), I = (half - r + s.n / 12.) * GH * GH * GH * GH, soft = 0; Beam b = { 0, 0, 0, 0 };      /* its weakest direction */
            for (int i = 1; i <= nw; i++) if (seen[i]) { const Beam *o = was + i; double give = z * z * o->a - 2 * z * o->b + o->c, f; if (!soft) { b = *o; soft = give + 1e-9; } else { f = give / (give + soft); if (give < soft) b = *o; else f = soft / (give + soft), f = 1 - f; b.a *= f; b.b *= f; b.c *= f; soft *= f; } }       /* carried by two: stiffer */
            double e = ST * GH / (E * I); b.a += e; b.b += e * z; b.c += e * z * z;
            if (F * (z * z * b.a - 2 * z * b.b + b.c) > .25) return 1;
            now[++n] = b;
        }
        nw = n; memcpy(was, now, sizeof(was));
    }
    return 0;
}
/* holes that go right through: dots - pairs + squares - cubes = 1 - holes, for a single piece */
static int holes(const Lay *T, int nz)
{
    static Lay x, y, xy, x2, y2, xy2; static const Lay none; int chi = 0;
    for (int k = nz - 1; k >= 0; k--) {
        const uint64_t (*t)[WD] = T[k], (*u)[WD] = k < nz - 1 ? T[k + 1] : none;
        for (int j = 0; j < GN; j++) for (int i = 0; i < WD; i++) {
#define NEXT(a, j) ((a)[j][i] >> 1 | (i < WD - 1 ? (a)[j][i + 1] << 63 : 0))
            uint64_t a = t[j][i], ax = a & NEXT(t, j), ay = j < GN - 1 ? a & t[j + 1][i] : 0, ay_ = j < GN - 1 ? NEXT(t, j) & NEXT(t, j + 1) : 0;
            x[j][i] = ax; y[j][i] = ay; xy[j][i] = ay & ay_;
            chi += __builtin_popcountll(a) - __builtin_popcountll(ax) - __builtin_popcountll(ay) - __builtin_popcountll(a & u[j][i]) + __builtin_popcountll(xy[j][i]);
            if (k < nz - 1) chi += __builtin_popcountll(ax & x2[j][i]) + __builtin_popcountll(ay & y2[j][i]) - __builtin_popcountll(xy[j][i] & xy2[j][i]);
        }
        memcpy(x2, x, sizeof(x)); memcpy(y2, y, sizeof(y)); memcpy(xy2, xy, sizeof(xy));
    }
    return 1 - chi;
}

/* ---------- softening, so carved edges don't show their dots ---------- */

typedef struct { uint8_t *a; int nz; } SJob;
static void soft_xy(int k, void *arg)
{
    SJob *j = arg; uint8_t *a = j->a + (size_t)k * GN * GN, t[GN], l[GN];
    for (int y = 0; y < GN; y++) { uint8_t *r = a + y * GN; memcpy(t, r, GN); for (int x = 1; x < GN - 1; x++) r[x] = (uint8_t)((t[x - 1] + 2 * t[x] + t[x + 1] + 2) >> 2); }
    memset(l, 0, GN);
    for (int y = 0; y < GN; y++) { uint8_t *r = a + y * GN, *n = y < GN - 1 ? r + GN : l; memcpy(t, r, GN); static const uint8_t zero[GN]; if (y == GN - 1) n = (uint8_t *)zero; for (int x = 0; x < GN; x++) r[x] = (uint8_t)((l[x] + 2 * t[x] + n[x] + 2) >> 2); memcpy(l, t, GN); }
}
static void soft_z(int y, void *arg)
{
    SJob *j = arg; uint8_t l[GN], t[GN]; static const uint8_t zero[GN];
    memcpy(l, j->a + y * GN, GN);                        /* the bottom layer goes on below, so it stays flat */
    for (int k = 0; k < j->nz; k++) { uint8_t *r = j->a + ((size_t)k * GN + y) * GN; const uint8_t *n = k < j->nz - 1 ? r + GN * GN : zero; memcpy(t, r, GN); for (int x = 0; x < GN; x++) r[x] = (uint8_t)((l[x] + 2 * t[x] + n[x] + 2) >> 2); memcpy(l, t, GN); }
}

void grid_soften(Grid *g) { SJob s = { g->o, g->nz }; par(g->nz, soft_xy, &s); par(GN, soft_z, &s); }

int solid_make(const Plan *P, const Photo *F, Grid *g, Verdict *v, volatile int *cancel)
{
    int nz = ((int)(P->H / GH) + 12) / 8 * 8 + 8, ok = 0;
    size_t sl = GN * GN;
    memset(v, 0, sizeof(*v)); g->nz = nz; g->o = calloc(nz, sl);
    Lay *S = malloc(nz * sizeof(Lay)), *T = malloc(nz * sizeof(Lay));
    if (!g->o || !S || !T) goto end;
    RJob J = { P, F, g, cancel };
    par(nz / 8, raster, &J);
    if (*cancel) goto end;
    for (int k = 0; k < nz; k++) for (int y = 0; y < GN; y++) { uint8_t *r = g->o + ((size_t)k * GN + y) * GN; if (k >= nz - 3 || y < 3 || y >= GN - 3) memset(r, 0, GN); else r[0] = r[1] = r[2] = r[GN - 1] = r[GN - 2] = r[GN - 3] = 0; }
    int k0 = 0; for (; k0 < nz - 8; k0++) { bits_of(g->o + k0 * sl, S[0]); if (count(S[0]) > 60) break; }
    if (k0) { memmove(g->o, g->o + k0 * sl, (nz - k0) * sl); memset(g->o + (nz - k0) * sl, 0, k0 * sl); }
    for (int k = 0; k < nz; k++) bits_of(g->o + k * sl, S[k]);
    Parts Q;
    if (!parts((const Lay *)S, nz, &Q)) goto end;        /* crumbs go, big loose parts stay */
    for (int i = 0; i < Q.n; i++) if (Q.vol[root(Q.r, i)] < 900) run_set(S[Q.r[i].z], Q.r + i, 0);
    parts_free(&Q);
    Lay *C = malloc(nz * sizeof(Lay)); if (!C) goto end;
    for (int keep = 1; keep >= 0 && !*cancel; keep--) {
        int back = carve((const Lay *)S, C, nz, keep, 2200), gr = 0;
        trim(C, nz);
        carve((const Lay *)C, T, nz, 4 * keep, 350);     /* the big gestures stay, but every little ledge that would need its own fiddly support becomes a slope */
        v->legs = now_way == PIECES || now_way == SLICE ? 0 : hold(T, nz);      /* (their big gestures get one plain support in the printer instead: legs would show) */
        if (!count(T[0])) { free(C); goto end; }
        if (!parts((const Lay *)T, nz, &Q)) { free(C); goto end; }
        for (int i = 0; i < Q.n; i++) if (Q.r[i].up == i && Q.ground[i] && Q.vol[i] > 200) gr++;
        parts_free(&Q);
        if (gr > 1 || tip((const Lay *)T, nz) < 14) foot(T);
        memcpy(C, T, nz * sizeof(Lay)); carve((const Lay *)C, T, nz, 4 * keep, 350);     /* (once more: also where the legs meet the object) */
        blunt(T, nz); footing(T, nz);
        int hung = 0; if (now_way == SLICE) for (int k = 1; k < nz && !hung; k++) { static Lay o; hung = starts((const Lay *)T, k, o); }     /* (a thin sheet that hangs in the air: no) */
        if (!parts((const Lay *)T, nz, &Q)) { free(C); goto end; }     /* the biggest piece is the object */
        int b = -1; for (int i = 0; i < Q.n; i++) if (Q.r[i].up == i && (b < 0 || Q.vol[i] > Q.vol[b])) b = i;
        for (int i = 0; i < Q.n; i++) if (root(Q.r, i) != b) run_set(T[Q.r[i].z], Q.r + i, 0);
        parts_free(&Q);
        judge((const Lay *)T, nz, v); if (hung) v->good = 0;
        ok = 1;
        if (v->good || !back) break;
    }
    free(C);
    if (ok && v->good) {
        static Lay e, m;
        for (int k = 0; k < nz; k++) {                   /* the object's own soft edge, or a full dot where it was carved or grown */
            grown(T[k], e, R1, 1); EACH(m, AT(e) | (k ? AT(T[k - 1]) : 0) | (k < nz - 1 ? AT(T[k + 1]) : 0));
            uint8_t *o = g->o + k * sl;
            for (int y = 0; y < GN; y++) for (int x = 0; x < GN; x++, o++) if (get(T[k], x, y)) { if (*o < 128) *o = 255; } else if (!get(m, x, y)) *o = 0; else if (*o >= 128) *o = 110;
        }
        SJob s = { g->o, nz };
        for (int r = now_way == PIECES || now_way == SLICE; r < 2; r++) { par(nz, soft_xy, &s); par(GN, soft_z, &s); }
        /* softening can cut a thin neck: once more only the biggest piece */
        for (int k = 0; k < nz; k++) bits_of(g->o + k * sl, T[k]);
        if (parts((const Lay *)T, nz, &Q)) {
            int b = -1; for (int i = 0; i < Q.n; i++) if (Q.r[i].up == i && (b < 0 || Q.vol[i] > Q.vol[b])) b = i;
            for (int i = 0; i < Q.n; i++) if (root(Q.r, i) != b) { uint8_t *o = g->o + ((size_t)Q.r[i].z * GN + Q.r[i].y) * GN; for (int x = Q.r[i].a; x < Q.r[i].b; x++) o[x] = 100; }
            parts_free(&Q);
        }
        for (int k = 0; k < nz; k++) bits_of(g->o + k * sl, T[k]);
        if (holes((const Lay *)T, nz) > (now_way == SLICE ? 18 : 9) || hangs((const Lay *)T, nz) || snaps((const Lay *)T, nz) || wobbles((const Lay *)T, nz)) v->good = 0;
    }
end:
    free(S); free(T);
    if (!ok || !v->good) { free(g->o); g->o = NULL; }
    return ok;
}

/* ---------- the whole thing ---------- */

static float hsv_v(const float *c) { return mx(c[0], mx(c[1], c[2])); }
/* a photo's colour, made into a filament's */
static void lift(const float *c, float *o)
{
    float v = hsv_v(c), lo = mn(c[0], mn(c[1], c[2])), s = v > 0 ? (v - lo) / v : 0, s2 = s, v2;
    if (s > .16f) { s2 = mn(.92f, s * 1.35f + .12f); v2 = mn(.98f, mx(.55f, v * 1.3f + .16f)); }
    else v2 = v > .5f ? .96f : v < .28f ? .24f : .62f;
    for (int i = 0; i < 3; i++) { float t = v - lo > 1e-4f ? (v - c[i]) / (v - lo) : 0; o[i] = v2 * (1 - s2 * t); }
}
static uint32_t rgb_of(const float *c) { uint32_t o = 0xff; for (int i = 0; i < 3; i++) { int v = (int)(c[i] * 255 + .5f); o = o << 8 | (uint32_t)(v < 0 ? 0 : v > 255 ? 255 : v); } return o; }

/* colour only by height, from the photo's own colours, up to four spools */
void paint(Thing *t, const Photo *F, uint32_t seed)
{
    Rnd r; rnd_seed(&r, F->seed ^ 0x51ed270b, seed);
    float c[6][3], q[7][3]; int o[6] = { 0, 1, 2, 3, 4, 5 }, n = 0, k = ri(&r, 2, 5);
    for (int i = 0; i < 6; i++) lift(F->pal[i], c[i]);
    for (int i = 5; i > 0; i--) { int j = ri(&r, 0, i + 1), x = o[i]; o[i] = o[j]; o[j] = x; }
    for (int i = 0; i < 6 && n < k; i++) {
        int far = F->share[o[i]] > .01f, dark = hsv_v(c[o[i]]) < .35f;
        for (int j = 0; j < n; j++) { float d = 0; for (int e = 0; e < 3; e++) d += fabsf(c[o[i]][e] - q[j][e]); if (d < .32f || (dark && hsv_v(q[j]) < .35f)) far = 0; }
        if (far) memcpy(q[n++], c[o[i]], 12);
    }
    if (n && hsv_v(q[0]) < .35f && n > 1) { float x[3]; memcpy(x, q[0], 12); memcpy(q[0], q[n - 1], 12); memcpy(q[n - 1], x, 12); }
    if (n < 2) { static const float pale[3] = { .95f, .93f, .88f }, ink[3] = { .2f, .22f, .26f }; memcpy(q[n], n && hsv_v(q[0]) > .9f && mn(q[0][0], mn(q[0][1], q[0][2])) > .8f ? ink : pale, 12); n++; }
    if (n < 2) { static const float red[3] = { .93f, .36f, .24f }; memcpy(q[n++], red, 12); }
    float d = rf(&r), H = t->top; t->cuts = 0; d = now_way == SLICE ? 0 : now_way == PIECES ? (d < .5f ? 0 : .2f) : now_way == MELT ? .2f : now_way == LIFT ? .9f : d;
#define CUTAT(z, col_) do { float z_ = (z); float b_ = t->cuts ? t->cut[t->cuts - 1] + 1 : 1; t->cut[t->cuts] = floorf(mx(z_, b_) / .2f + .5f) * .2f; t->cuts++; t->col[t->cuts] = rgb_of(q[col_]); } while (0)
    t->col[0] = rgb_of(q[0]);
    if (d < .1f) { }
    else if (d < .3f) CUTAT(H * ru(&r, .2f, .8f), 1);
    else {
        int lines = d < .6f, m = lines ? ri(&r, 3, 7) : ri(&r, 3, 8); float z[8];
        for (int i = 0; i < m; i++) z[i] = ru(&r, .07f, .95f) * H;
        for (int i = 1; i < m; i++) for (int j = i; j > 0 && z[j] < z[j - 1]; j--) { float x = z[j]; z[j] = z[j - 1]; z[j - 1] = x; }
        for (int i = 0; i < m; i++) if (lines) { CUTAT(z[i], 1 + i % (n - 1)); CUTAT(z[i] + ru(&r, 1, 5), 0); } else CUTAT(z[i], (i + 1) % n);
    }
    t->ncol = n;
}

/* FOLD only: a mirrored object has its middle in the middle, at every height. If not, something broke off on one side */
static int even(const Grid *g)
{
    for (int k = 4; k < g->nz; k += 4) {
        const uint8_t *o = g->o + (size_t)k * GN * GN; int n = 0; long sx = 0, sy = 0;
        for (int y = 0; y < GN; y++) for (int x = 0; x < GN; x++, o++) if (*o >= 128) { n++; sx += 2 * x + 1 - GN; sy += 2 * y + 1 - GN; }
        if (n > 40 && hypotf((float)sx / n, (float)sy / n) * .5f * GH > 1.6f) return 0;
    }
    return 1;
}

int engine_make(const Photo *F, int way, uint32_t seed, Work *w, Grid *g, Thing *t)
{
    now_way = way; Plan *P = malloc(sizeof(Plan));
    if (!P) return 0;
    memset(t, 0, sizeof(*t)); g->o = NULL;
    for (int i = 0; i < 40 && !w->cancel; i++) {
        w->tries = i + 1;
        plan_make(P, F, way, seed * 100 + i);
        if (solid_make(P, F, g, &t->v, &w->cancel) && t->v.good) {
            memcpy(t->body, P->body, sizeof(t->body)); memcpy(t->rules, P->rules, sizeof(t->rules)); t->tries = i + 1;
            for (int k = g->nz - 1; k > 0; k--) { static Lay b; bits_of(g->o + (size_t)k * GN * GN, b); if (any(b)) { t->top = (k + .5f) * GH; break; } }
            if (t->top < (way == LIFT ? 30 : 62) || (way == FOLD && !even(g))) { free(g->o); g->o = NULL; continue; }      /* squashed flat: not worth a print */
            paint(t, F, seed);
            free(P);
            return 1;
        }
    }
    free(P);
    return 0;
}

int grid_mesh(const Grid *g, int every, Mesh *m)
{
    Field F; int e = every; memset(m, 0, sizeof(*m));
    F.nx = F.ny = GN / e + 2; F.nz = g->nz / e + 2; F.h = GH * e;
    F.org[0] = F.org[1] = (-GN * .5f + .5f * e - e) * GH; F.org[2] = -.5f * F.h;     /* the bottom surface comes out at exactly 0 */
    size_t sl = (size_t)F.nx * F.ny;
    F.f = malloc(sl * F.nz * sizeof(int16_t));
    if (!F.f) return 0;
    for (size_t i = 0; i < sl * F.nz; i++) F.f[i] = -1020;
    for (int k = 0; k < g->nz / e; k++) for (int y = 0; y < GN / e; y++) {
        int16_t *o = F.f + ((size_t)(k + 1) * F.ny + y + 1) * F.nx + 1;
        const uint8_t *a = g->o + ((size_t)k * e * GN + y * e) * GN;
        for (int x = 0; x < GN / e; x++) {
            int v = 0;
            if (e == 1) v = a[x] * 8; else for (int q = 0; q < 8; q++) v += a[x * 2 + (q & 1) + (q >> 1 & 1) * GN + (size_t)(q >> 2) * GN * GN];
            o[x] = (int16_t)(v - 1020); if (!o[x]) o[x] = -1;
        }
    }
    for (size_t i = 0; i < sl; i++) { int v = F.f[i + sl]; F.f[i] = (int16_t)(v > 0 ? -v : v); }
    int ok = field_one_piece(&F, NULL) && mesh_from(&F, m);
    free(F.f);
    return ok;
}
