/* makes many objects from picture files, in every way (or one: WAY=3), and says how they did: ./many out n picture.ppm ... */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../shape.h"
static int run(int way, int c, char **v)
{
    static const char *N[WAYS] = { "LIFT", "SLICE", "PIECES", "FOLD", "MELT" };
    int n = atoi(v[2]), all = 0, good = 0, none = 0, most = 0, holes = 0; double t0 = now_s(), worst = 0; long tries = 0;
    for (int a = 3; a < c; a++) {
        FILE *f = fopen(v[a], "rb"); int w, h; if (!f || fscanf(f, "P6 %d %d 255", &w, &h) != 2) return 1;
        fgetc(f); uint8_t *p = malloc(w * h * 3); if (fread(p, w * 3, h, f) != (size_t)h) return 1;
        fclose(f);
        static Photo F; photo_read(&F, p, w, h); free(p);
        for (int s = 0; s < n; s++) {
            Work W = { 0 }; Grid g; Thing t; double t1 = now_s(); all++;
            int ok = engine_make(&F, way, s, &W, &g, &t); double dt = now_s() - t1; if (dt > worst) worst = dt;
            if (!ok) { printf("%s %d NONE\n", v[a], s); continue; }
            good++; none += !t.v.spots; tries += t.tries; if (t.tries > most) most = t.tries;
            Mesh m; int bad = -1; char q[200];
            if (grid_mesh(&g, 2, &m)) { bad = mesh_check(&m); if (bad) holes++; }
            printf("%s %d %-18s %-22s %5.1f mm, spots %d, support %.1f trapped %.1f tip %.0f thin %.1f scrag %.0f cm3 %.0f legs %d, try %d, %d tris, open edges %d, %.2f s\n", strrchr(v[a], '/') + 1, s, t.body, t.rules, t.top, t.v.spots, t.v.support, t.v.trapped, t.v.tip, t.v.thin, t.v.scrag, t.v.cm3, t.v.legs, t.tries, m.nt, bad, dt);
            if (strcmp(v[1], "-")) {
                snprintf(q, sizeof(q), "%s/%d-%d-%d.grid", v[1], way, a - 3, s); f = fopen(q, "wb"); int hd[2] = { g.nz, t.cuts }; fwrite(hd, 4, 2, f); fwrite(t.col, 4, 16, f); fwrite(t.cut, 4, 16, f); fwrite(&t.top, 4, 1, f); fwrite(g.o, GN * GN, g.nz, f); fclose(f);
            }
            mesh_free(&m); free(g.o);
        }
    }
    printf("%s: %d objects, %d good, %d without supports, %.2f tries each (most %d), %d not closed, %.2f s each, slowest %.1f s\n", N[way], all, good, none, (double)tries / (good ? good : 1), most, holes, (now_s() - t0) / all, worst);
    return good != all || holes;
}
int main(int c, char **v)
{
    int bad = 0, only = getenv("WAY") ? atoi(getenv("WAY")) : -1;
    for (int w = 0; w < WAYS; w++) if (only < 0 || w == only) bad |= run(w, c, v);
    return bad;
}
