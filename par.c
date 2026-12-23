/* FOSSIL - see par.h */
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#include "par.h"
int par_cores;
typedef struct { int n; volatile int next; void (*fn)(int, void *); void *arg; } Job;
static void *worker(void *p) { Job *j = p; int i; while ((i = __sync_fetch_and_add(&j->next, 1)) < j->n) j->fn(i, j->arg); return NULL; }
void par(int n, void (*fn)(int, void *), void *arg)
{
    if (!par_cores) { long c = sysconf(_SC_NPROCESSORS_ONLN); par_cores = c < 1 ? 1 : c > 8 ? 8 : (int)c; }
    Job j = { n, 0, fn, arg };
    pthread_t th[8];
    int k = 0;
    for (; k < par_cores - 1 && k < n - 1; k++) if (pthread_create(&th[k], NULL, worker, &j)) break;
    worker(&j);
    while (k--) pthread_join(th[k], NULL);
}
double now_s(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
