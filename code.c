/* FOSSIL - the number in the base (see code.h) */
#include <stdlib.h>
#include <string.h>
#include "code.h"

/* ---------- the code itself ---------- */

#define ALL 26                                           /* bytes in a version 1 code, with the ones that repair it */
static uint8_t mul(uint8_t a, uint8_t b) { int r = 0; for (int i = 7; i >= 0; i--) { r = r << 1 ^ (r >> 7) * 0x11d; r ^= (b >> i & 1) * a; } return (uint8_t)r; }
static int letter(char c) { static const char L[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ $%*+-./:"; const char *p = c ? strchr(L, c) : NULL; return p ? (int)(p - L) : -1; }
static int masked(int k, int r, int c)
{
    switch (k) {
    case 0: return (r + c) % 2 == 0;
    case 1: return r % 2 == 0;
    case 2: return c % 3 == 0;
    case 3: return (r + c) % 3 == 0;
    case 4: return (r / 2 + c / 3) % 2 == 0;
    case 5: return r * c % 2 + r * c % 3 == 0;
    case 6: return (r * c % 2 + r * c % 3) % 2 == 0;
    default: return ((r + c) % 2 + r * c % 3) % 2 == 0;
    }
}
#define N CODE_N
static int hard(uint8_t m[N][N])                         /* how hard it'd be to read */
{
    int p = 0, dark = 0;
    for (int way = 0; way < 2; way++) for (int a = 0; a < N; a++) {
        int run = 0, was = -1; unsigned last = 0;
        for (int b = 0; b < N; b++) {
            int v = way ? m[b][a] : m[a][b];
            if (v == was) { if (++run == 5) p += 3; else if (run > 5) p++; } else { was = v; run = 1; }
            last = (last << 1 | (unsigned)v) & 0x7ff; if (b >= 10 && (last == 0x5d0 || last == 0x05d)) p += 40;
            if (!way) dark += v;
        }
    }
    for (int r = 0; r + 1 < N; r++) for (int c = 0; c + 1 < N; c++) if (m[r][c] == m[r][c + 1] && m[r][c] == m[r + 1][c] && m[r][c] == m[r + 1][c + 1]) p += 3;
    return p + abs(dark * 20 - N * N * 10) / (N * N) * 10;
}
int code_make(const char *text, uint8_t out[N][N])
{
    int n = (int)strlen(text), strong = n <= 10, data = strong ? 9 : 13, bit = 0;         /* level H, or Q for the longer ones */
    uint8_t cw[ALL] = { 0 }, gen[ALL] = { 0 };
    if (n < 1 || n > 16) return 0;
#define PUT(v, k) do { int v_ = (v); for (int i_ = (k) - 1; i_ >= 0; i_--, bit++) if (v_ >> i_ & 1) cw[bit >> 3] |= (uint8_t)(128 >> (bit & 7)); } while (0)
    PUT(2, 4); PUT(n, 9);
    for (int i = 0; i < n; i += 2) {
        int a = letter(text[i]), b = i + 1 < n ? letter(text[i + 1]) : 0;
        if (a < 0 || b < 0) return 0;
        if (i + 1 < n) PUT(a * 45 + b, 11); else PUT(a, 6);
    }
    for (int i = 0; i < 4 && bit < data * 8; i++) bit++;
    for (int i = (bit + 7) >> 3, k = 0; i < data; i++, k++) cw[i] = k & 1 ? 0x11 : 0xec;
    int e = ALL - data; uint8_t *rem = cw + data; gen[e - 1] = 1;                          /* Reed-Solomon */
    for (int i = 0, root = 1; i < e; i++, root = mul((uint8_t)root, 2)) for (int j = 0; j < e; j++) { gen[j] = mul(gen[j], (uint8_t)root); if (j + 1 < e) gen[j] ^= gen[j + 1]; }
    for (int i = 0; i < data; i++) { uint8_t f = cw[i] ^ rem[0]; memmove(rem, rem + 1, (size_t)e - 1); rem[e - 1] = 0; for (int j = 0; j < e; j++) rem[j] ^= mul(gen[j], f); }

    uint8_t m[N][N] = { { 0 } }, fixed[N][N] = { { 0 } };
    for (int i = 0; i < N; i++) { m[6][i] = m[i][6] = i % 2 == 0; fixed[6][i] = fixed[i][6] = 1; }
    static const int corner[3][2] = { { 3, 3 }, { 3, N - 4 }, { N - 4, 3 } };
    for (int k = 0; k < 3; k++) for (int y = -4; y <= 4; y++) for (int x = -4; x <= 4; x++) {
        int r = corner[k][0] + y, c = corner[k][1] + x, d = abs(x) > abs(y) ? abs(x) : abs(y);
        if (r >= 0 && c >= 0 && r < N && c < N) { m[r][c] = d != 2 && d != 4; fixed[r][c] = 1; }
    }
    for (int i = 0; i < 9; i++) fixed[8][i] = fixed[i][8] = 1;
    for (int i = 0; i < 8; i++) fixed[8][N - 1 - i] = fixed[N - 1 - i][8] = 1;
    bit = 0;
    for (int right = N - 1; right >= 1; right -= 2) {
        if (right == 6) right = 5;
        for (int v = 0; v < N; v++) for (int j = 0; j < 2; j++) {
            int c = right - j, r = ((right + 1) & 2) == 0 ? N - 1 - v : v;
            if (!fixed[r][c]) { if (bit < ALL * 8) m[r][c] = cw[bit >> 3] >> (7 - (bit & 7)) & 1; bit++; }
        }
    }
    int best = -1;
    for (int k = 0; k < 8; k++) {
        uint8_t t[N][N]; int d = (strong ? 2 : 3) << 3 | k, rem_ = d;
        for (int r = 0; r < N; r++) for (int c = 0; c < N; c++) t[r][c] = m[r][c] ^ (!fixed[r][c] && masked(k, r, c));
        for (int i = 0; i < 10; i++) rem_ = rem_ << 1 ^ (rem_ >> 9) * 0x537;
        int f = (d << 10 | rem_) ^ 0x5412;
#define BIT(i) (f >> (i) & 1)
        for (int i = 0; i <= 5; i++) t[i][8] = BIT(i);
        t[7][8] = BIT(6); t[8][8] = BIT(7); t[8][7] = BIT(8);
        for (int i = 9; i < 15; i++) t[8][14 - i] = BIT(i);
        for (int i = 0; i < 8; i++) t[8][N - 1 - i] = BIT(i);
        for (int i = 8; i < 15; i++) t[N - 15 + i][8] = BIT(i);
        t[N - 8][8] = 1;
        int p = hard(t);
        if (best < 0 || p < best) { best = p; memcpy(out, t, sizeof(t)); }
    }
    return 1;
}
#undef N

/* ---------- into the base ---------- */

#define D (CODE_N * 3 + 2)                               /* every square is 3 x 3 cells, .1 + 1.5 + .1 mm, and there's one light cell around it all */
#define CELLS 76                                         /* the piece of the underside that's replaced: 38 mm, on the grid of dots */
#define EPS .1f

/* the middle of the best place: solid for 2.5 mm up, with plain base around the code. As dots; 0: there's none */
static int place(const Grid *g, int *cx, int *cy)
{
    static int16_t d[GN][GN]; int need = (int)ceilf((CODE_N * CODE_MOD / 2 + CODE_CLEAR) / GH), best = 0; float near_ = 1e9f;
    if (g->nz < 6) return 0;
    for (int y = 0; y < GN; y++) for (int x = 0; x < GN; x++) {
        int s = 1; for (int k = 0; k < 5 && s; k++) s = g->o[((size_t)k * GN + y) * GN + x] >= 128;
        d[y][x] = (int16_t)(s ? 999 : 0);
    }
#define LOW(Y, X) do { int q_ = (Y) < 0 || (X) < 0 || (Y) >= GN || (X) >= GN ? 1 : d[Y][X] + 1; if (q_ < v) v = q_; } while (0)
    for (int y = 0; y < GN; y++) for (int x = 0; x < GN; x++) if (d[y][x]) { int v = 999; LOW(y - 1, x - 1); LOW(y - 1, x); LOW(y - 1, x + 1); LOW(y, x - 1); d[y][x] = (int16_t)v; }
    for (int y = GN - 1; y >= 0; y--) for (int x = GN - 1; x >= 0; x--) if (d[y][x]) {
        int v = d[y][x]; LOW(y + 1, x - 1); LOW(y + 1, x); LOW(y + 1, x + 1); LOW(y, x + 1); d[y][x] = (int16_t)v;
        float far = (x - GN * .5f) * (x - GN * .5f) + (y - GN * .5f) * (y - GN * .5f);
        if (v > best || (v == best && far < near_)) { best = v; near_ = far; *cx = x; *cy = y; }
    }
    return best > need;
}

typedef struct { float *v; uint32_t *t; int nv, nt; } Out;
static uint32_t corner(Out *o, float x, float y, float z) { float *p = o->v + o->nv * 3; p[0] = x; p[1] = y; p[2] = z; return (uint32_t)o->nv++; }
static void tri(Out *o, uint32_t a, uint32_t b, uint32_t c) { uint32_t *p = o->t + o->nt++ * 3; p[0] = a; p[1] = b; p[2] = c; }
static void quad(Out *o, uint32_t a, uint32_t b, uint32_t c, uint32_t d) { tri(o, a, b, c); tri(o, a, c, d); }

int code_sink(const Grid *g, const char *text, Mesh *b, Mesh *in)
{
    uint8_t m[CODE_N][CODE_N]; static uint8_t d[D][D]; static uint32_t low[D + 1][D + 1], up[D + 1][D + 1], ilow[D + 1][D + 1], iup[D + 1][D + 1]; float c[D + 1];
    int cx = 0, cy = 0, ok = 0, gone = 0; memset(in, 0, sizeof(*in));
    if (!code_make(text, m) || !place(g, &cx, &cy)) return 0;
    const float X = (cx + .5f - GN * .5f) * GH, Y = (cy + .5f - GN * .5f) * GH, h = CODE_N * CODE_MOD / 2;
    int extra = (D + 1) * (D + 1) * 2, more = D * D * 6 + 2 * 4 * (D + CELLS);
    static int at[CELLS + 1][CELLS + 1]; memset(at, 255, sizeof(at));
    int32_t *who = malloc((size_t)b->nv * 4); Out o = { malloc((size_t)(b->nv + extra) * 12), malloc((size_t)(b->nt + more) * 12), b->nv, 0 }, q = { malloc((size_t)extra * 12), malloc((size_t)D * D * 12 * 12), 0, 0 };
    if (!who || !o.v || !o.t || !q.v || !q.t) goto end;

    /* the flat triangles there go. Far from the edge the smoothing moves nothing, so their corners are still on the dots */
    for (int i = 0; i < b->nv; i++) {
        const float *p = b->v + i * 3; who[i] = -1;
        if (fabsf(p[2]) > 1e-4f) continue;
        float u = (p[0] - X) / GH + CELLS / 2, v = (p[1] - Y) / GH + CELLS / 2; int x = (int)floorf(u + .5f), y = (int)floorf(v + .5f);
        if (x < 0 || y < 0 || x > CELLS || y > CELLS || fabsf(u - x) > .1f || fabsf(v - y) > .1f) continue;
        if (at[y][x] >= 0) goto end;
        at[y][x] = i; who[i] = y * (CELLS + 1) + x;
    }
    for (int i = 0; i < b->nt; i++) { const uint32_t *t = b->t + i * 3; if (who[t[0]] >= 0 && who[t[1]] >= 0 && who[t[2]] >= 0) gone++; else tri(&o, t[0], t[1], t[2]); }
    if (gone != 2 * CELLS * CELLS) goto end;
    memcpy(o.v, b->v, (size_t)b->nv * 12);

    /* seen from below left and right change places: the code's right side goes to the low x, its bottom to the low y.
     * Where dark squares touch only at a corner, that corner is shaved off by .1 mm, or it wouldn't be a clean solid */
    memset(d, 0, sizeof(d));
#define DARK(j, i) (m[CODE_N - 1 - (j)][CODE_N - 1 - (i)])
    for (int j = 0; j < CODE_N; j++) for (int i = 0; i < CODE_N; i++) if (DARK(j, i)) for (int v = 0; v < 3; v++) for (int u = 0; u < 3; u++) d[1 + j * 3 + v][1 + i * 3 + u] = 1;
    for (int j = 0; j + 1 < CODE_N; j++) for (int i = 0; i + 1 < CODE_N; i++)
        if (DARK(j, i) == DARK(j + 1, i + 1) && DARK(j, i + 1) == DARK(j + 1, i) && DARK(j, i) != DARK(j, i + 1)) for (int v = 3; v < 5; v++) for (int u = 3; u < 5; u++) d[j * 3 + v][i * 3 + u] = 0;
    c[0] = -h - .4f; c[D] = h + .4f; c[D - 1] = h;
    for (int i = 0; i < CODE_N; i++) { c[1 + i * 3] = -h + i * CODE_MOD; c[2 + i * 3] = c[1 + i * 3] + EPS; c[3 + i * 3] = -h + (i + 1) * CODE_MOD - EPS; }
    for (int j = 0; j <= D; j++) for (int i = 0; i <= D; i++) {
        low[j][i] = corner(&o, X + c[i], Y + c[j], 0); up[j][i] = corner(&o, X + c[i], Y + c[j], CODE_DEEP);
        ilow[j][i] = corner(&q, X + c[i], Y + c[j], 0); iup[j][i] = corner(&q, X + c[i], Y + c[j], CODE_DEEP);
    }
    for (int j = 0; j < D; j++) for (int i = 0; i < D; i++) {
        uint32_t (*l)[D + 1] = d[j][i] ? up : low;
        quad(&o, l[j][i], l[j + 1][i], l[j + 1][i + 1], l[j][i + 1]);
        if (!d[j][i]) continue;
        quad(&q, ilow[j][i], ilow[j + 1][i], ilow[j + 1][i + 1], ilow[j][i + 1]); quad(&q, iup[j][i], iup[j][i + 1], iup[j + 1][i + 1], iup[j + 1][i]);
        const int s[4][6] = { { 0, 1, j, i + 1, j + 1, i + 1 }, { 0, -1, j + 1, i, j, i }, { 1, 0, j + 1, i + 1, j + 1, i }, { -1, 0, j, i, j, i + 1 } };       /* the four sides: to where, and from corner to corner */
        for (int k = 0; k < 4; k++) if (!d[j + s[k][0]][i + s[k][1]]) {
            int a = s[k][2], e = s[k][3], f = s[k][4], w = s[k][5];
            quad(&q, ilow[a][e], ilow[f][w], iup[f][w], iup[a][e]); quad(&o, low[f][w], low[a][e], up[a][e], up[f][w]);
        }
    }
    /* the rim between it and the rest of the underside: two squares, one in the other, walked round together */
    { const int ni = 4 * D, no = 4 * CELLS; int i = 0, k = 0;
#define IN(n, U, V) int U, V; { int s_ = (n) % ni / D, e_ = (n) % ni % D; U = s_ == 0 ? e_ : s_ == 1 ? D : s_ == 2 ? D - e_ : 0; V = s_ == 0 ? 0 : s_ == 1 ? e_ : s_ == 2 ? D : D - e_; }
#define OUT(n, U, V) int U, V; { int s_ = (n) % no / CELLS, e_ = (n) % no % CELLS; U = s_ == 0 ? e_ : s_ == 1 ? CELLS : s_ == 2 ? CELLS - e_ : 0; V = s_ == 0 ? 0 : s_ == 1 ? e_ : s_ == 2 ? CELLS : CELLS - e_; }
      while (i < ni || k < no) {
        int si = (i + 1) / D, ei = (i + 1) % D; float fi = si + (ei ? ((si & 2 ? -c[D - ei] : c[ei]) / c[D] + 1) / 2 : 0), fk = (float)(k + 1) / CELLS;       /* how far round, 0 to 4 */
        IN(i, a, e) OUT(k, u, v) uint32_t I = low[e][a], K = (uint32_t)at[v][u], J; const float *p, *r, *s;
        if (k >= no || (i < ni && fi <= fk)) { IN(i + 1, a2, e2) J = low[e2][a2]; i++; } else { OUT(k + 1, u2, v2) J = (uint32_t)at[v2][u2]; k++; tri(&o, K, I, J); goto look; }
        tri(&o, I, J, K);
look:   p = o.v + o.t[o.nt * 3 - 3] * 3; r = o.v + o.t[o.nt * 3 - 2] * 3; s = o.v + o.t[o.nt * 3 - 1] * 3;
        if ((r[0] - p[0]) * (s[1] - p[1]) - (r[1] - p[1]) * (s[0] - p[0]) > -1e-4f) goto end;                                                                    /* it must face down */
      } }
    ok = 1;
end:
    free(who);
    if (!ok) { free(o.v); free(o.t); free(q.v); free(q.t); return 0; }
    free(b->v); free(b->t); b->v = o.v; b->t = o.t; b->nv = o.nv; b->nt = o.nt;
    in->v = q.v; in->t = q.t; in->nv = q.nv; in->nt = q.nt;
    return 1;
}
