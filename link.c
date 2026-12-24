/* FOSSIL - the songs' way to the norns (see link.h)
 *   Brick to norns   /fossil/hello 1                             is a norns there?
 *                    /fossil/song number check part parts text   a piece of a song file
 *   norns to Brick   /fossil/here 1
 *                    /fossil/got "number" "check"                it has the whole song, now or already (as words: the norns sends every
 *                                                                number as a float, too rough for the check) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include "link.h"
#include "store.h"
#include "song.h"
#include "par.h"
#include "log.h"

#define PORT 10111
#define PIECE 900                                        /* fits into one network packet */
#define TRIES 10
static pthread_t th; static int running, fd = -1, fixed; static volatile int quit, look;
static struct sockaddr_in norns; static int found; static double heard;
static struct { uint32_t ip, mask; int ok; } me;

static uint32_t check_of(const char *b, int n) { uint32_t c = ~0u; for (int i = 0; i < n; i++) { c ^= (uint8_t)b[i]; for (int k = 0; k < 8; k++) c = c & 1 ? 0xedb88320u ^ c >> 1 : c >> 1; } return ~c & 0x7fffffff; }

/* ---------- what still has to go ---------- */

typedef struct { int id; uint32_t check; } Sent;
static Sent *sent; static int nsent;
static void read_sent(void)
{
    nsent = 0; FILE *f = fopen("songs-sent.txt", "r"); int id; unsigned c;
    while (f && fscanf(f, "%d %u", &id, &c) == 2) { if (nsent % 256 == 0) { Sent *s = realloc(sent, (size_t)(nsent + 256) * sizeof(Sent)); if (!s) break; sent = s; } sent[nsent++] = (Sent){ id, c }; }
    if (f) fclose(f);
}
static int was_sent(int id, uint32_t c) { for (int i = 0; i < nsent; i++) if (sent[i].id == id && sent[i].check == c) return 1; return 0; }
static void mark_sent(int id, uint32_t c) { FILE *f = fopen("songs-sent.txt", "a"); if (f) { fprintf(f, "%d %u\n", id, c); fflush(f); fsync(fileno(f)); fclose(f); } read_sent(); if (!was_sent(id, c)) { quit = 1; nlog("songs-sent.txt can't be written: no more songs to the norns this time"); } }
static int read_song(int id, char *b)
{
    char p[100]; FILE *f; int n = 0;
    if (store_file(id, F_SONG, p, sizeof(p)) && (f = fopen(p, "rb"))) { n = (int)fread(b, 1, SONG_MAX - 1, f); fclose(f); }
    b[n] = 0; return n;
}

/* ---------- messages ---------- */

typedef struct { uint8_t b[1400]; int n; } Msg;
static void word(Msg *m, const char *s, int l) { memcpy(m->b + m->n, s, (size_t)l); m->n = (m->n + l + 4) & ~3; }
static void num(Msg *m, uint32_t v) { v = htonl(v); memcpy(m->b + m->n, &v, 4); m->n += 4; }
static void begin(Msg *m, const char *path, const char *types) { memset(m, 0, sizeof(*m)); word(m, path, (int)strlen(path)); word(m, types, (int)strlen(types)); }
static void send_to(const Msg *m, uint32_t ip) { struct sockaddr_in a; memset(&a, 0, sizeof(a)); a.sin_family = AF_INET; a.sin_port = htons(PORT); a.sin_addr.s_addr = htonl(ip); sendto(fd, m->b, (size_t)m->n, MSG_DONTWAIT, (struct sockaddr *)&a, sizeof(a)); }
static void hello(uint32_t ip) { Msg m; begin(&m, "/fossil/hello", ",i"); num(&m, 1); send_to(&m, ip); }
/* waits a little for an answer. 1: "got" with these numbers has come */
static int hear(int ms, int id, uint32_t check)
{
    double end = now_s() + ms / 1000.;
    for (;;) {
        uint8_t b[301]; struct sockaddr_in from; socklen_t l = sizeof(from); ssize_t n = recvfrom(fd, b, sizeof(b) - 1, MSG_DONTWAIT, (struct sockaddr *)&from, &l);
        if (n < 0) { if (quit || now_s() >= end) return 0; usleep(10000); continue; }
        b[n] = 0;
        if (n >= 20 && !memcmp(b, "/fossil/here\0\0\0\0,", 17) && (!found || now_s() - heard > 5)) {
            char ip[20]; inet_ntop(AF_INET, &from.sin_addr, ip, sizeof(ip)); if (!found) nlog("the norns is at %s", ip);
            norns = from; found = 1; heard = now_s();
        } else if (n >= 20 && !memcmp(b, "/fossil/got\0,ss", 15) && found && from.sin_addr.s_addr == norns.sin_addr.s_addr) {
            const char *one = (char *)b + 16, *two = one + ((strlen(one) + 4) & ~3u); heard = now_s();
            if (two < (char *)b + n && atoi(one) == id && strtoul(two, NULL, 10) == check) return 1;
        } else if (found && from.sin_addr.s_addr == norns.sin_addr.s_addr) heard = now_s();
    }
}

/* ---------- finding it ---------- */

static void find_me(void)
{
    struct ifaddrs *all, *i; me.ok = 0;
    if (getifaddrs(&all)) return;
    for (i = all; i; i = i->ifa_next) {
        if (!i->ifa_addr || i->ifa_addr->sa_family != AF_INET || !i->ifa_netmask || !(i->ifa_flags & IFF_UP) || !(i->ifa_flags & IFF_RUNNING)) continue;
        if ((i->ifa_flags & IFF_LOOPBACK) && !getenv("FOSSIL_LOOPBACK")) continue;
        uint32_t ip = ntohl(((struct sockaddr_in *)i->ifa_addr)->sin_addr.s_addr);
        if (ip >> 16 == 0xa9fe) continue;                    /* no real address yet */
        me.ip = ip; me.mask = ntohl(((struct sockaddr_in *)i->ifa_netmask)->sin_addr.s_addr); me.ok = 1;
        if (!strncmp(i->ifa_name, "wl", 2)) break;
    }
    freeifaddrs(all);
}
static void seek(int thorough)
{
    if (fixed) { hello(ntohl(norns.sin_addr.s_addr)); hear(400, 0, 0); return; }
    hello(0xffffffffu); hello(me.ip | ~me.mask); if (getenv("FOSSIL_LOOPBACK")) hello(0x7f000001);
    hear(400, 0, 0);
    /* nobody answers the call to everyone: some networks don't pass it on. Then it knocks at each address, gently */
    for (uint32_t k = 1; thorough && k < 255 && !found && !quit; k++) { uint32_t ip = (me.ip & 0xffffff00u) | k; if (ip != me.ip) hello(ip); hear(8, 0, 0); }
    if (thorough && !found) hear(400, 0, 0);
}

static int bring(int id, const char *b, int n, uint32_t check)
{
    int parts = (n + PIECE - 1) / PIECE;
    for (int t = 0; t < TRIES && !quit; t++) {
        for (int p = 0; p < parts && !quit; p++) {
            Msg m; begin(&m, "/fossil/song", ",iiiis"); num(&m, (uint32_t)id); num(&m, check); num(&m, (uint32_t)p + 1); num(&m, (uint32_t)parts);
            word(&m, b + p * PIECE, p + 1 < parts ? PIECE : n - p * PIECE); send_to(&m, ntohl(norns.sin_addr.s_addr));
            if (hear(6, id, check)) return 1;                 /* it may have it already */
        }
        if (hear(500, id, check)) return 1;
    }
    return 0;
}
static void *loop(void *arg)
{
    (void)arg; char *b = malloc(SONG_MAX); int id[MOST], n = 0, tried = 0; double next = 0;
    if (!b) return NULL;
    read_sent();
    while (!quit) {
        if (look) { look = 0; next = 0; tried = 0; }
        if (now_s() < next) { usleep(200000); continue; }
        int left = 0; n = store_list(id, MOST); found = 0;
        for (int i = n - 1; i >= 0 && !quit; i--) {              /* oldest first */
            int l = read_song(id[i], b); uint32_t c = check_of(b, l);
            if (!l || was_sent(id[i], c)) continue;
            left++;
            if (!found) {
                find_me();
                if (!me.ok) break;
                seek(tried % 8 == 0);
                if (!found) break;
            }
            if (!bring(id[i], b, l, c)) { nlog("the norns didn't take the song of FOSSIL-%03d", id[i]); break; }
            mark_sent(id[i], c); left--; nlog("the norns has the song of FOSSIL-%03d", id[i]);
        }
        tried++; next = now_s() + (left ? 8 : 1e9);              /* all there? Then it sleeps until there's a new one */
    }
    free(b); return NULL;
}

void link_start(void)
{
    if (running) return;
    quit = 0; fd = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (fd < 0) { nlog("no network for the norns"); return; }
    int one = 1; setsockopt(fd, SOL_SOCKET, SO_BROADCAST, &one, sizeof(one));
    struct sockaddr_in a; memset(&a, 0, sizeof(a)); a.sin_family = AF_INET; if (bind(fd, (struct sockaddr *)&a, sizeof(a))) nlog("no port for the norns");
    FILE *f = fopen("norns.cfg", "r"); char line[100], ip[40]; struct in_addr in;
    while (f && fgets(line, sizeof(line), f)) if (line[0] != '#' && sscanf(line, " address = %39s", ip) == 1 && inet_pton(AF_INET, ip, &in) == 1) { norns.sin_addr = in; fixed = 1; }
    if (f) fclose(f);
    pthread_attr_t t; pthread_attr_init(&t); pthread_attr_setstacksize(&t, 512 * 1024);
    running = !pthread_create(&th, &t, loop, NULL); pthread_attr_destroy(&t);
    if (!running) { close(fd); fd = -1; }
}
void link_look(void) { look = 1; }
void link_stop(void) { if (!running) return; quit = 1; pthread_join(th, NULL); close(fd); fd = -1; running = 0; }
