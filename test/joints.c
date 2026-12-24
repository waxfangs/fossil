/* is anything about to snap off? Looks only at the finished dots (many's .grid files), and shares nothing with solid.c's own judge.
 *   ./joints file.grid ...
 * neck:  everything thinner than 2.5 mm is taken away in all directions; does a piece come loose?
 * snap:  from the top down: what stands on this layer, how tall is it, and is the place where it's joined strong enough for a push of
 *        half a kilo at its tip? (layers hold about 25 MPa; it may use half of that)
 * flat:  the largest ceiling, mm2, that starts more than 2.5 mm from anything under it
 * holes: how many holes go right through (handles, arches, windows) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define N 208
static unsigned char *g, *e; static int Z; static int *up, *stk;
#define A(p, x, y, z) p[((size_t)(z) * N + (y)) * N + (x)]
static int root(int i) { while (up[i] != i) i = up[i] = up[up[i]]; return i; }
int main(int c, char **v)
{
    int bad[4] = { 0 }, n = 0, mosth = 0; double mostf = 0; long hsum = 0;
    for (int a = 1; a < c; a++) {
        FILE *f = fopen(v[a], "rb"); int h[2]; if (!f || fread(h, 4, 2, f) != 2) return 1;
        fseek(f, 140, 0); Z = h[0]; size_t S = (size_t)N * N * Z; g = malloc(S); e = malloc(S); up = malloc(S * 4); stk = malloc(S * 4); if (!stk || !fread(g, N * N, Z, f)) return 1;
        fclose(f); n++;
        for (size_t i = 0; i < S; i++) g[i] = g[i] >= 128;
        /* neck */
        for (int z = 0; z < Z; z++) for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
            int ok = A(g, x, y, z);
            for (int k = -2; ok && k <= 2; k++) for (int j = -2; ok && j <= 2; j++) for (int i = -2; i <= 2; i++) { if (i * i + j * j + k * k > 4 || z + k < 0) continue; int X = x + i, Y = y + j, W = z + k; if (X < 0 || Y < 0 || X >= N || Y >= N || W >= Z || !A(g, X, Y, W)) { ok = 0; break; } }
            A(e, x, y, z) = (unsigned char)ok;
        }
        double loose = 0;
        for (int pass = 0; pass < 2; pass++) for (size_t s = 0; s < (pass ? S : (size_t)N * N); s++) {
            if (e[s] != 1) continue;
            size_t k = 0, cnt = 0; stk[k++] = (int)s; e[s] = 2;
            while (k) { size_t q = (size_t)stk[--k]; cnt++; int x = q % N, y = q / N % N, z = (int)(q / (N * N));
#define T_(X, Y, W) if ((X) >= 0 && (Y) >= 0 && (W) >= 0 && (X) < N && (Y) < N && (W) < Z && A(e, X, Y, W) == 1) { A(e, X, Y, W) = 2; stk[k++] = ((W) * N + (Y)) * N + (X); }
                T_(x - 1, y, z) T_(x + 1, y, z) T_(x, y - 1, z) T_(x, y + 1, z) T_(x, y, z - 1) T_(x, y, z + 1) }
            if (pass && cnt > 60 && cnt / 8000. > loose) loose = cnt / 8000.;
        }
        /* snap: components of everything at or above z, joined from the top */
        int *topz = malloc(S * 4), *area = calloc(S, 4); float worst = 1e9f; int wz = 0, wl = 0;
        for (size_t i = 0; i < S; i++) { up[i] = (int)i; topz[i] = (int)(i / (N * N)); }
        for (int z = Z - 1; z > 0; z--) {
            for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) if (A(g, x, y, z)) {
                int i = (z * N + y) * N + x, q[3] = { x && A(g, x - 1, y, z) ? i - 1 : -1, y && A(g, x, y - 1, z) ? i - N : -1, z < Z - 1 && A(g, x, y, z + 1) ? i + N * N : -1 };
                for (int k = 0; k < 3; k++) if (q[k] >= 0) { int r = root(q[k]), s = root(i); if (r != s) { if (topz[r] > topz[s]) topz[s] = topz[r]; up[r] = s; } }
            }
            for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) if (A(g, x, y, z) && A(g, x, y, z - 1)) area[root((z * N + y) * N + x)]++;
            for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) if (A(g, x, y, z)) {
                int r = root((z * N + y) * N + x); if (!area[r]) continue;
                float L = (topz[r] - z + 1) * .5f, d = 2 * sqrtf(area[r] * .25f / 3.14159f), k = .098f * d * d * d * 12.5f / (5 * L); area[r] = 0;
                if (L > 5 && k < worst) { worst = k; wz = z; wl = (int)L; }
            }
        }
        free(topz); free(area);
        /* flat */
        int flat = 0;
        for (int z = 1; z < Z; z++) {
            unsigned char *u = e; memset(u, 0, N * N); int any = 0;
            for (int y = 5; y < N - 5; y++) for (int x = 5; x < N - 5; x++) if (A(g, x, y, z) && !A(g, x, y, z - 1)) { int free_ = 1; for (int j = -5; free_ && j <= 5; j++) for (int i = -5; i <= 5; i++) if (i * i + j * j <= 25 && A(g, x + i, y + j, z - 1)) { free_ = 0; break; } if (free_) u[y * N + x] = 1, any = 1; }
            if (any) for (int s = 0; s < N * N; s++) if (u[s] == 1) { int k = 0, cnt = 0; stk[k++] = s; u[s] = 2; while (k) { int q = stk[--k]; cnt++; int o[4] = { q - 1, q + 1, q - N, q + N }; for (int i = 0; i < 4; i++) if (o[i] >= 0 && o[i] < N * N && u[o[i]] == 1) { u[o[i]] = 2; stk[k++] = o[i]; } } if (cnt / 4 > flat) flat = cnt / 4; }
        }
        /* holes: dots - pairs + squares - cubes = pieces - holes + hollows */
        long chi = 0;
#define G(x, y, z) ((x) < N && (y) < N && (z) < Z && A(g, x, y, z))
        for (int z = 0; z < Z; z++) for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) if (A(g, x, y, z)) {
            int X = G(x + 1, y, z), Y = G(x, y + 1, z), W = G(x, y, z + 1), XY = X && Y && G(x + 1, y + 1, z), XW = X && W && G(x + 1, y, z + 1), YW = Y && W && G(x, y + 1, z + 1);
            chi += 1 - X - Y - W + XY + XW + YW - (XY && XW && YW && G(x + 1, y + 1, z + 1));
        }
        int holes = (int)(1 - chi); hsum += holes; if (holes > mosth) mosth = holes;
        if (flat > mostf) mostf = flat;
        int b0 = loose > 0, b1 = worst < 1, b2 = flat > 350, b3 = holes > 12; bad[0] += b0; bad[1] += b1; bad[2] += b2; bad[3] += b3;
        if (b0 || b1 || b2 || b3) printf("%s: %s%s%s%s loose %.2f cm3, snap %.2f at %.0f mm (%d mm above it), ceiling %d mm2, holes %d\n", strrchr(v[a], '/') ? strrchr(v[a], '/') + 1 : v[a], b0 ? "NECK " : "", b1 ? "SNAP " : "", b2 ? "FLAT " : "", b3 ? "HOLES " : "", loose, worst, wz * .5, wl, flat, holes);
        free(g); free(e); free(up); free(stk);
    }
    printf("%d objects: %d with a weak neck, %d could snap, %d with a wide ceiling (most %.0f mm2), %d with many holes (most %d, %.1f on average)\n", n, bad[0], bad[1], bad[2], mostf, bad[3], mosth, (double)hsum / (n ? n : 1));
    return bad[0] || bad[1] || bad[2] || bad[3];
}
