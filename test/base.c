/* the code in the base, and the song file, for objects from many's .grid files: ./base out file.grid ...
 * Writes <out>/<name>-body.stl, -code.stl, -plain.stl and -song.txt; test/base.py looks at them. EVERY=n: files of every n-th only. TEXT=...: another text than its number */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../code.h"
#include "../song.h"
int main(int c, char **v)
{
    static const char *N[WAYS] = { "LIFT", "SLICE", "PIECES", "FOLD", "MELT" }; static char song[SONG_MAX]; int all[WAYS] = { 0 }, with[WAYS] = { 0 }, bad = 0, every = getenv("EVERY") ? atoi(getenv("EVERY")) : 1; double tc = 0, ts = 0, wc = 0, ws = 0; long bytes = 0, longest = 0;
    for (int a = 2; a < c; a++) {
        FILE *f = fopen(v[a], "rb"); int h[2], way; Grid g; Thing t; Mesh m, plain, in; char name[60], p[300], text[20]; memset(&t, 0, sizeof(t));
        if (!f || fread(h, 4, 2, f) != 2) return 1;
        fseek(f, 136, 0); if (!fread(&t.top, 4, 1, f)) return 1;
        g.nz = h[0]; g.o = malloc((size_t)GN * GN * g.nz); if (!fread(g.o, GN * GN, g.nz, f)) return 1;
        fclose(f); const char *s = strrchr(v[a], '/'); snprintf(name, sizeof(name), "%s", s ? s + 1 : v[a]); *strrchr(name, '.') = 0; way = name[0] - '0'; all[way]++;
        if (!grid_mesh(&g, 1, &m)) return 1;
        mesh_smooth(&m, 2, .3f);
        plain = m; plain.v = malloc((size_t)m.nv * 12); plain.t = malloc((size_t)m.nt * 12); memcpy(plain.v, m.v, (size_t)m.nv * 12); memcpy(plain.t, m.t, (size_t)m.nt * 12);
        int id = a - 1; if (getenv("TEXT")) snprintf(text, sizeof(text), "%s", getenv("TEXT")); else snprintf(text, sizeof(text), "FOSSIL-%03d", id); double t0 = now_s(), t1; int ok = code_sink(&g, text, &m, &in); t1 = now_s() - t0; tc += t1; if (t1 > wc) wc = t1;
        int open = mesh_check(&m), was = mesh_check(&plain), iopen = ok ? mesh_check(&in) : 0; double lost = ok ? mesh_volume(&plain) - mesh_volume(&m) - mesh_volume(&in) : mesh_volume(&plain) - mesh_volume(&m);
        /* everything above the underside must be exactly as it was */
        int kept = 1, j = 0; for (int i = 0; i < plain.nt && kept; i++) { if (j < m.nt && !memcmp(plain.t + i * 3, m.t + j * 3, 12)) j++; else for (int k = 0; k < 3; k++) if (fabsf(plain.v[plain.t[i * 3 + k] * 3 + 2]) > 1e-4f) kept = 0; }
        kept = kept && !memcmp(plain.v, m.v, (size_t)plain.nv * 12);
        with[way] += ok; if (open || iopen || was || fabs(lost) > 25 || !kept) { bad++; printf("BAD "); }
        if (open || iopen || was || fabs(lost) > 25 || !kept || getenv("LOUD")) printf("%s %s: code %d, open edges %d %d (before %d), volume off %.2f mm3, above it %s\n", N[way], name, ok, open, iopen, was, lost, kept ? "the same" : "CHANGED");
        t0 = now_s(); int n = song_make(&g, &t, way, id, song, sizeof(song)); t1 = now_s() - t0; ts += t1; if (t1 > ws) ws = t1;
        if (!n) { bad++; printf("BAD song %s\n", name); }
        bytes += n; if (n > longest) longest = n;
        if (strcmp(v[1], "-") && a % every == 0) {
            snprintf(p, sizeof(p), "%s/%s-song.txt", v[1], name); f = fopen(p, "wb"); fwrite(song, 1, (size_t)n, f); fclose(f);
            snprintf(p, sizeof(p), "%s/%s-body.stl", v[1], name); mesh_stl(p, &m);
            if (ok) { snprintf(p, sizeof(p), "%s/%s-code.stl", v[1], name); mesh_stl(p, &in); snprintf(p, sizeof(p), "%s/%s-text.txt", v[1], name); f = fopen(p, "w"); fprintf(f, "%s\n", text); fclose(f); }
        }
        mesh_free(&m); mesh_free(&plain); if (ok) mesh_free(&in);
        free(g.o);
    }
    for (int w = 0; w < WAYS; w++) printf("%s: a code in %d of %d\n", N[w], with[w], all[w]);
    int n = c - 2; printf("%d bad. The code takes %.0f ms (most %.0f), the song %.0f ms (most %.0f), a song is %ld bytes (most %ld)\n", bad, tc / n * 1000, wc * 1000, ts / n * 1000, ws * 1000, bytes / n, longest);
    return bad != 0;
}
