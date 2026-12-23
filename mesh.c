/* FOSSIL - the surface (see mesh.h) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
#include "mesh.h"

void mesh_free(Mesh *m) { free(m->v); free(m->t); memset(m, 0, sizeof(*m)); }

/* ---------- one piece ---------- */

typedef struct { int x0, x1, up; } Run;
static int root(Run *r, int i) { while (r[i].up != i) { r[i].up = r[r[i].up].up; i = r[i].up; } return i; }

/* rows of neighbours on the same side of the surface, joined with the rows beside and below */
static int pieces(Field *F, int inside, int *dropped)
{
    int nx = F->nx, ny = F->ny, nz = F->nz, cap = 1 << 18, n = 0, *first = malloc((size_t)(ny * nz + 1) * sizeof(int));
    Run *r = malloc(cap * sizeof(Run));
    if (!first || !r) goto fail;
    for (int z = 0; z < nz; z++) for (int y = 0; y < ny; y++) {
        const int16_t *f = F->f + ((size_t)z * ny + y) * nx;
        first[z * ny + y] = n;
        for (int x = 0; x < nx; ) {
            if ((f[x] > 0) != inside) { x++; continue; }
            int a = x;
            while (x < nx && (f[x] > 0) == inside) x++;
            if (n == cap) { Run *q = realloc(r, (cap *= 2) * sizeof(Run)); if (!q) goto fail; r = q; }
            r[n] = (Run){ a, x, n }; n++;
        }
        for (int s = 0; s < 2; s++) {
            if (s ? !z : !y) continue;
            int row = s ? (z - 1) * ny + y : z * ny + y - 1, i = first[z * ny + y], j = first[row], je = first[row + 1];
            while (i < n && j < je) {
                if (r[i].x0 < r[j].x1 && r[j].x0 < r[i].x1) { int a = root(r, i), b = root(r, j); if (a != b) r[a > b ? a : b].up = a > b ? b : a; }
                if (r[i].x1 < r[j].x1) i++; else j++;
            }
        }
        first[z * ny + y + 1] = n;
    }
    double *vol = calloc(n + 1, sizeof(double));
    if (!vol) goto fail;
    int best = -1, cnt = 0;
    if (inside) {
        for (int i = 0; i < n; i++) vol[root(r, i)] += r[i].x1 - r[i].x0;
        for (int i = 0; i < n; i++) if (r[i].up == i) { if (vol[i] > 30) cnt++; if (best < 0 || vol[i] > vol[best]) best = i; }
    } else                                               /* outside is everything joined to the rim of the box */
        for (int z = 0; z < nz; z++) for (int y = 0; y < ny; y++) for (int i = first[z * ny + y]; i < first[z * ny + y + 1]; i++)
            if (!z || !y || z == nz - 1 || y == ny - 1 || !r[i].x0 || r[i].x1 == nx) vol[root(r, i)] = 1;
    for (int z = 0; z < nz; z++) for (int y = 0; y < ny; y++) {
        int16_t *f = F->f + ((size_t)z * ny + y) * nx;
        for (int i = first[z * ny + y]; i < first[z * ny + y + 1]; i++) {
            int q = root(r, i);
            if (inside ? q != best : vol[q] == 0) for (int x = r[i].x0; x < r[i].x1; x++) f[x] = inside ? (f[x] ? -f[x] : -1) : (f[x] ? -f[x] : 1);
        }
    }
    free(vol); free(first); free(r);
    if (dropped) *dropped = cnt > 0 ? cnt - 1 : 0;
    return inside ? best >= 0 : 1;
fail:
    free(first); free(r);
    return 0;
}

int field_one_piece(Field *F, int *dropped)
{
    /* the rim of the box is always outside, or the surface would have a hole there */
    for (int z = 0; z < F->nz; z++) for (int y = 0; y < F->ny; y++) {
        int16_t *f = F->f + ((size_t)z * F->ny + y) * F->nx;
        if (!z || !y || z == F->nz - 1 || y == F->ny - 1) { for (int x = 0; x < F->nx; x++) if (f[x] >= 0) f[x] = -1; }
        else { if (f[0] >= 0) f[0] = -1; if (f[F->nx - 1] >= 0) f[F->nx - 1] = -1; }
    }
    return pieces(F, 1, dropped) && pieces(F, 0, NULL);
}

/* ---------- marching cubes; the table is worked out here instead of typed in ---------- */

/* corner i of a cell: x = i&1, y = i>>1&1, z = i>>2&1. Edges: 0-3 along x, 4-7 along y, 8-11 along z */
static const uint8_t EC[12][2] = { {0,1},{2,3},{4,5},{6,7}, {0,2},{1,3},{4,6},{5,7}, {0,4},{1,5},{2,6},{3,7} };
/* the six faces, corners counter-clockwise seen from outside */
static const uint8_t FC[6][4] = { {0,4,6,2},{1,3,7,5}, {0,1,5,4},{2,6,7,3}, {0,2,3,1},{4,5,7,6} };
static uint8_t TRI[256][36], NTRI[256];             /* 12, 13, 14, 15: an extra corner in the middle of a loop */
static uint8_t MID[256][4][13], NMID[256];              /* those loops: how many edges, and which */

static int edge_of(int a, int b) { for (int e = 0; e < 12; e++) if ((EC[e][0] == a && EC[e][1] == b) || (EC[e][0] == b && EC[e][1] == a)) return e; return -1; }
static int same_face(int e, int g)
{
    for (int f = 0; f < 6; f++) {
        int m = 0;
        for (int k = 0; k < 4; k++) m |= 1 << FC[f][k];
        if ((m >> EC[e][0] & 1) && (m >> EC[e][1] & 1) && (m >> EC[g][0] & 1) && (m >> EC[g][1] & 1)) return 1;
    }
    return 0;
}
/* cuts a loop into triangles, keeping the cuts off the cell's faces if there's a way */
static int cut_loop(const uint8_t *l, int n, uint8_t *out)
{
    if (n == 3) { memcpy(out, l, 3); return 0; }
    int best = 99;
    uint8_t tmp[16];
    for (int k = 2; k < n; k++) {                        /* (corners go so that outside faces out) the triangle on the edge l0-l1, with l[k] */
        int bad = 0, m = 3;
        tmp[0] = l[0]; tmp[1] = l[1]; tmp[2] = l[k];
        if (k > 2) { bad += same_face(l[1], l[k]); bad += cut_loop(l + 1, k, tmp + m); m += (k - 2) * 3; }
        if (k < n - 1) { uint8_t q[12]; q[0] = l[0]; memcpy(q + 1, l + k, n - k); bad += same_face(l[0], l[k]); bad += cut_loop(q, n - k + 1, tmp + m); m += (n - k - 1) * 3; }
        if (bad < best) { best = bad; memcpy(out, tmp, m); }
    }
    return best;
}
static void make_table(void)
{
    if (NTRI[1]) return;
    for (int c = 1; c < 255; c++) {
        int next[12];
        for (int e = 0; e < 12; e++) next[e] = -1;
        for (int f = 0; f < 6; f++) for (int k = 0; k < 4; k++) {   /* every run of inside corners is fenced off by itself */
            int a = FC[f][k], b = FC[f][(k + 1) & 3];
            if (!(c >> a & 1) || (c >> b & 1)) continue;            /* going out here; where did it come in? */
            int j = k;
            while (c >> FC[f][(j + 3) & 3] & 1) j = (j + 3) & 3;
            next[edge_of(a, b)] = edge_of(FC[f][(j + 3) & 3], FC[f][j]);
        }
        int n = 0;
        for (int e = 0; e < 12; e++) {
            if (next[e] < 0) continue;
            uint8_t l[12]; int m = 0;
            for (int q = e; next[q] >= 0; ) { l[m++] = q; int t = next[q]; next[q] = -1; q = t; }
            uint8_t t[36];
            if (!cut_loop(l, m, t)) { memcpy(TRI[c] + n * 3, t, (m - 2) * 3); n += m - 2; continue; }
            /* every way of cutting it runs along a face, where the next cell may cut the same way: that would join four
             * triangles in one edge. A corner in the middle avoids it */
            int k = NMID[c]++;
            MID[c][k][0] = m; memcpy(MID[c][k] + 1, l, m);
            for (int q = 0; q < m; q++) { TRI[c][n * 3] = l[q]; TRI[c][n * 3 + 1] = l[(q + 1) % m]; TRI[c][n * 3 + 2] = 12 + k; n++; }
        }
        NTRI[c] = n;
    }
}

int mesh_from(const Field *F, Mesh *m)
{
    make_table();
    memset(m, 0, sizeof(*m));
    int nx = F->nx, ny = F->ny, nz = F->nz, sl = nx * ny, cv = 1 << 16, ct = 1 << 17;
    int *id[5];                                          /* corner numbers on the x and y edges of two layers, and the z edges between */
    for (int i = 0; i < 5; i++) id[i] = malloc(sl * sizeof(int));
    m->v = malloc(cv * 3 * sizeof(float)); m->t = malloc(ct * 3 * sizeof(uint32_t));
    if (!id[0] || !id[1] || !id[2] || !id[3] || !id[4] || !m->v || !m->t) goto fail;
#define V(a, b, X, Y, Z, d) do { float t_ = (float)(a) / ((a) - (b)); t_ = t_ < .03f ? .03f : t_ > .97f ? .97f : t_; \
        if (m->nv == cv) { float *q_ = realloc(m->v, (size_t)(cv *= 2) * 3 * sizeof(float)); if (!q_) goto fail; m->v = q_; } \
        float *o_ = m->v + m->nv * 3; o_[0] = F->org[0] + F->h * (X); o_[1] = F->org[1] + F->h * (Y); o_[2] = F->org[2] + F->h * (Z); o_[d] += F->h * t_; } while (0)
    for (int z = 0; z < nz; z++) {
        const int16_t *f = F->f + (size_t)z * sl;
        for (int y = 0; y < ny; y++) for (int x = 0; x < nx; x++) {
            int i = y * nx + x, a = f[i];
            if (x + 1 < nx && (a > 0) != (f[i + 1] > 0)) { V(a, f[i + 1], x, y, z, 0); id[2][i] = m->nv++; }
            if (y + 1 < ny && (a > 0) != (f[i + nx] > 0)) { V(a, f[i + nx], x, y, z, 1); id[3][i] = m->nv++; }
            if (z && (f[i - sl] > 0) != (a > 0)) { V(f[i - sl], a, x, y, z - 1, 2); id[4][i] = m->nv++; }
        }
        if (z) {
            const int16_t *g = f - sl;
            for (int y = 0; y + 1 < ny; y++) for (int x = 0; x + 1 < nx; x++) {
                int i = y * nx + x;
                int c = (g[i] > 0) | (g[i + 1] > 0) << 1 | (g[i + nx] > 0) << 2 | (g[i + nx + 1] > 0) << 3 | (f[i] > 0) << 4 | (f[i + 1] > 0) << 5 | (f[i + nx] > 0) << 6 | (f[i + nx + 1] > 0) << 7;
                int n = NTRI[c];
                if (!n) continue;
                if (m->nt + n > ct) { uint32_t *q = realloc(m->t, (size_t)(ct *= 2) * 3 * sizeof(uint32_t)); if (!q) goto fail; m->t = q; }
                uint32_t mid[4];
#define CORNER(e) (e < 4 ? id[EC[e][0] >> 2 ? 2 : 0][AT(e)] : e < 8 ? id[EC[e][0] >> 2 ? 3 : 1][AT(e)] : id[4][AT(e)])
#define AT(e) (i + (EC[e][0] & 1) + (EC[e][0] >> 1 & 1) * nx)
                for (int k = 0; k < NMID[c]; k++) {
                    if (m->nv == cv) { float *q = realloc(m->v, (size_t)(cv *= 2) * 3 * sizeof(float)); if (!q) goto fail; m->v = q; }
                    float *o = m->v + m->nv * 3;
                    o[0] = o[1] = o[2] = 0;
                    for (int q = 1; q <= MID[c][k][0]; q++) { int e = MID[c][k][q]; const float *p = m->v + (size_t)CORNER(e) * 3; for (int d = 0; d < 3; d++) o[d] += p[d] / MID[c][k][0]; }
                    mid[k] = m->nv++;
                }
                for (int k = 0; k < n * 3; k++) {
                    int e = TRI[c][k - k % 3 + 2 - k % 3];
                    m->t[m->nt * 3 + k] = e >= 12 ? mid[e - 12] : (uint32_t)CORNER(e);
                }
                m->nt += n;
            }
        }
        int *q = id[0]; id[0] = id[2]; id[2] = q;
        q = id[1]; id[1] = id[3]; id[3] = q;
    }
#undef V
#undef AT
#undef CORNER
    for (int i = 0; i < 5; i++) free(id[i]);
    if (m->nt) return 1;
    mesh_free(m);
    return 0;
fail:
    for (int i = 0; i < 5; i++) free(id[i]);
    mesh_free(m);
    return 0;
}

/* ---------- smoothing: a step in, then a slightly bigger step out (Taubin), so it doesn't shrink ---------- */

void mesh_smooth(Mesh *m, int rounds, float most)
{
    float *s = malloc((size_t)m->nv * 4 * sizeof(float)), *v0 = malloc((size_t)m->nv * 3 * sizeof(float));
    if (!s || !v0) { free(s); free(v0); return; }
    memcpy(v0, m->v, (size_t)m->nv * 3 * sizeof(float));
    for (int r = 0; r < rounds * 2; r++) {
        memset(s, 0, (size_t)m->nv * 4 * sizeof(float));
        for (int i = 0; i < m->nt; i++) for (int k = 0; k < 3; k++) {
            const float *b = m->v + m->t[i * 3 + (k + 1) % 3] * 3;
            float *a = s + m->t[i * 3 + k] * 4;
            a[0] += b[0]; a[1] += b[1]; a[2] += b[2]; a[3]++;
        }
        float k = r & 1 ? -.526f : .5f;
        for (int i = 0; i < m->nv; i++) {
            float *v = m->v + i * 3, *a = s + i * 4, *o = v0 + i * 3, w = a[3] > 0 ? 1 / a[3] : 0;
            if (w == 0) continue;
            for (int d = 0; d < 3; d++) {
                if (d == 2 && fabsf(o[2]) < 1e-3f) continue;          /* the bottom stays flat */
                v[d] += k * (a[d] * w - v[d]);
                if (v[d] > o[d] + most) v[d] = o[d] + most;
                if (v[d] < o[d] - most) v[d] = o[d] - most;
            }
            if (v[2] < 0) v[2] = 0;
        }
    }
    free(s); free(v0);
}

/* ---------- checking, saving ---------- */

static int cmp64(const void *a, const void *b) { uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b; return x < y ? -1 : x > y; }
int mesh_check(const Mesh *m)
{
    size_t n = (size_t)m->nt * 3;
    uint64_t *e = malloc(n * 8);
    int bad = 0;
    if (!e) return -1;
    for (int i = 0; i < m->nt; i++) for (int k = 0; k < 3; k++) {
        uint64_t a = m->t[i * 3 + k], b = m->t[i * 3 + (k + 1) % 3];
        e[(size_t)i * 3 + k] = a < b ? a << 33 | b << 1 : b << 33 | a << 1 | 1;
    }
    qsort(e, n, 8, cmp64);
    for (size_t i = 0; i < n; ) {
        size_t j = i;
        while (j < n && e[j] >> 1 == e[i] >> 1) j++;
        if (j - i != 2 || e[i] == e[i + 1]) bad++;
        i = j;
    }
    free(e);
    return bad;
}

double mesh_volume(const Mesh *m)
{
    double s = 0;
    for (int i = 0; i < m->nt; i++) {
        const float *a = m->v + m->t[i * 3] * 3, *b = m->v + m->t[i * 3 + 1] * 3, *c = m->v + m->t[i * 3 + 2] * 3;
        s += a[0] * ((double)b[1] * c[2] - (double)b[2] * c[1]) + a[1] * ((double)b[2] * c[0] - (double)b[0] * c[2]) + a[2] * ((double)b[0] * c[1] - (double)b[1] * c[0]);
    }
    return s / 6;
}

int mesh_stl(const char *path, const Mesh *m)
{
    char tmp[300];
    snprintf(tmp, sizeof(tmp), "%s.new", path);
    FILE *f = fopen(tmp, "wb");
    if (!f) return 0;
    char head[80] = "made with FOSSIL, in mm";
    uint32_t n = m->nt;
    int ok = fwrite(head, 1, 80, f) == 80 && fwrite(&n, 4, 1, f) == 1, at = 0;
    static uint8_t buf[50 * 1000];
    for (int i = 0; i < m->nt && ok; i++) {
        float q[12];
        const float *p[3];
        for (int k = 0; k < 3; k++) { p[k] = m->v + m->t[i * 3 + k] * 3; memcpy(q + 3 + k * 3, p[k], 12); }
        float a[3], b[3];
        for (int d = 0; d < 3; d++) { a[d] = p[1][d] - p[0][d]; b[d] = p[2][d] - p[0][d]; }
        q[0] = a[1] * b[2] - a[2] * b[1]; q[1] = a[2] * b[0] - a[0] * b[2]; q[2] = a[0] * b[1] - a[1] * b[0];
        float l = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]);
        for (int d = 0; d < 3; d++) q[d] = l > 0 ? q[d] / l : 0;
        memcpy(buf + at, q, 48); buf[at + 48] = buf[at + 49] = 0; at += 50;
        if (at == sizeof(buf) || i == m->nt - 1) { ok = fwrite(buf, 1, at, f) == (size_t)at; at = 0; }
    }
    fflush(f); fsync(fileno(f));
    if (fclose(f)) ok = 0;
    if (ok && rename(tmp, path) == 0) return 1;
    remove(tmp);
    return 0;
}

int mesh_load_stl(const char *path, Mesh *m)
{
    memset(m, 0, sizeof(*m));
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    char head[80];
    uint32_t n = 0;
    if (fread(head, 1, 80, f) != 80 || fread(&n, 4, 1, f) != 1 || n == 0 || n > 4000000) { fclose(f); return 0; }
    uint32_t size = 1; while (size < n * 2) size *= 2;
    int32_t *hash = malloc(size * 4);
    m->v = malloc((size_t)n * 3 * 12 / 2 + 1024); m->t = malloc((size_t)n * 12);
    size_t cap = ((size_t)n * 18 + 1024) / 12;
    int ok = hash && m->v && m->t;
    if (ok) memset(hash, 255, size * 4);
    for (uint32_t i = 0; i < n && ok; i++) {
        uint8_t r[50];
        if (fread(r, 1, 50, f) != 50) { ok = 0; break; }
        for (int k = 0; k < 3; k++) {
            uint32_t q[3];
            memcpy(q, r + 12 + k * 12, 12);
            uint32_t h = (q[0] * 73856093u ^ q[1] * 19349663u ^ q[2] * 83492791u); h ^= h >> 15; h &= size - 1;
            while (hash[h] >= 0 && memcmp(m->v + hash[h] * 3, q, 12)) h = (h + 1) & (size - 1);
            if (hash[h] < 0) { if ((size_t)m->nv >= cap) { ok = 0; break; } memcpy(m->v + m->nv * 3, q, 12); hash[h] = m->nv++; }
            m->t[i * 3 + k] = hash[h];
        }
    }
    m->nt = n;
    fclose(f);
    free(hash);
    if (!ok) mesh_free(m);
    return ok;
}
