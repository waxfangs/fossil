/* FOSSIL - the sculpture's number as a square code, sunk into its underside: FOSSIL-001, read from below.
 * The body gets a pocket, and a second mesh fills it exactly: light body, dark code. Nothing else of the body changes. */
#ifndef CODE_H
#define CODE_H
#include "shape.h"
#define CODE_N 21                        /* squares along each side (a "version 1" code) */
#define CODE_MOD 1.7f                    /* one square, mm */
#define CODE_DEEP .6f                    /* mm: three layers of 0.2 */
#define CODE_CLEAR 3.4f                  /* at least this much plain, flat base all around it, mm */
/* letters A-Z, numbers, space and $%*+-./: up to 10 of them survive the most damage, up to 16 a little less.
 * m[row][column] is 1 for a dark square, as you read it. 0: this can't be written */
int code_make(const char *text, uint8_t m[CODE_N][CODE_N]);
/* sinks it. 0: the base is too small, open or not flat there; then the body is as it was */
int code_sink(const Grid *g, const char *text, Mesh *body, Mesh *inlay);
#endif
