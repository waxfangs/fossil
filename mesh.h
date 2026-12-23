/* FOSSIL - the surface: triangles, smoothing that doesn't shrink, and the STL */
#ifndef MESH_H
#define MESH_H
#include <stdint.h>
typedef struct { int nv, nt; float *v; uint32_t *t; } Mesh;          /* v: x y z of each corner, mm; t: three corners each */

/* a box of numbers, nx*ny*nz: inside the thing above 0, one step every h mm, the first at org */
typedef struct { int nx, ny, nz; float h, org[3]; int16_t *f; } Field;
#define F_ONE 1024                                                    /* field numbers per mm */

int  field_one_piece(Field *F, int *dropped);        /* keeps the biggest piece, fills closed hollows. 0: there's nothing */
int  mesh_from(const Field *F, Mesh *m);             /* 0: not enough memory, or nothing there */
void mesh_smooth(Mesh *m, int rounds, float most);   /* moves no corner further than `most` mm */
void mesh_free(Mesh *m);
int  mesh_check(const Mesh *m);                      /* how many edges don't join exactly two triangles the right way (0: solid) */
double mesh_volume(const Mesh *m);                   /* mm3 */
int  mesh_stl(const char *path, const Mesh *m);
int  mesh_load_stl(const char *path, Mesh *m);       /* one of its own, joined up again */
#endif
