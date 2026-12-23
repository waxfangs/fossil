/* FOSSIL - hands the STLs over (see send.h). One small thread per connection, nothing kept open. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdarg.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <dirent.h>
#include <pthread.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <net/if.h>
#include <ifaddrs.h>
#include "send.h"
#include "log.h"
#include "store.h"

#define MAX_CONN 32                        /* a phone opens six at a time for the pictures */
#define CHUNK (64 * 1024)
#define MOST 2000

static char code[6], about[120];
static int lfd = -1, port, first, running;
static volatile int quit;
static pthread_t listener;
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static int fds[MAX_CONN], nconn;           /* open connections, so stopping can cut them off */
static SendState st;

static int put(int fd, const void *p, size_t n)
{
    const char *s = p;
    while (n) {
        ssize_t w = send(fd, s, n, MSG_NOSIGNAL);
        if (w < 0 && errno == EINTR) continue;
        if (w <= 0 || quit) return 0;
        s += w; n -= (size_t)w;
    }
    return 1;
}
static void reply(int fd, int status, const char *body, size_t n)
{
    char h[300];
    int k = snprintf(h, sizeof(h), "HTTP/1.1 %d %s\r\nContent-Type: text/html; charset=utf-8\r\nContent-Length: %zu\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n",
                     status, status == 200 ? "OK" : status == 403 ? "Forbidden" : "Not Found", n);
    if (put(fd, h, (size_t)k)) put(fd, body, n);
}
static void say_no(int fd, int status, const char *s) { reply(fd, status, s, strlen(s)); }

static void file_of(int id, char *o, int n) { snprintf(o, (size_t)n, "STL/object-%03d.stl", id); }

static int newest(const void *a, const void *b) { return *(const int *)b - *(const int *)a; }

static const char HEAD[] =
"<!doctype html><html lang=en><head><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'><title>Your object</title><style>"
"body{margin:0;background:#e9eef2;color:#0b1b26;font:18px/1.45 system-ui,sans-serif}main{max-width:760px;margin:0 auto;padding:28px 20px 60px}"
"h1{font-size:34px;line-height:1.1;margin:0 0 18px}h2{font-size:20px;margin:48px 0 14px}a{color:inherit;text-decoration:none}a:focus-visible{outline:3px solid #0b1b26;outline-offset:3px}"
".me{display:flex;flex-wrap:wrap;gap:22px;align-items:center}.me img{width:230px;height:266px;border-radius:14px;image-rendering:auto}.go{display:inline-block;background:#0b1b26;color:#fff;font-weight:700;border-radius:12px;padding:18px 26px;font-size:20px}"
".all{display:grid;grid-template-columns:repeat(auto-fill,minmax(112px,1fr));gap:12px}.all a{text-align:center;font-size:15px}.all img{display:block;width:100%;height:auto;border-radius:10px;margin-bottom:4px}p{margin:10px 0}</style></head><body><main>";

static void page(int fd)
{
    int id[MOST], n = 0;
    size_t cap = sizeof(HEAD) + 2000 + MOST * 200, k = 0;
    char *o = malloc(cap), p[64];
    struct stat sb;
    if (!o) return;
    DIR *d = opendir("STL");
    struct dirent *e;
    while (d && (e = readdir(d)) && n < MOST) { int i, at = 0; if (sscanf(e->d_name, "object-%d.stl%n", &i, &at) == 1 && at && !e->d_name[at] && i > 0) id[n++] = i; }
    if (d) closedir(d);
    qsort(id, n, sizeof(int), newest);
#define ADD(...) do { if (k < cap) k += (size_t)snprintf(o + k, cap - k, __VA_ARGS__); } while (0)
    ADD("%s", HEAD);
    file_of(first, p, sizeof(p));
    if (stat(p, &sb) == 0) ADD("<h1>Object %d</h1><div class=me><img src='object-%03d.bmp' alt='Object %d'><div><p>%s</p><p>Print it in mm, just as it is.</p><a class=go href='object-%03d.stl'>Get the file</a><p>STL, %.0f MB</p></div></div>", first, first, first, about, first, sb.st_size / 1e6);
    int others = 0;
    for (int i = 0; i < n; i++) {
        if (id[i] == first) continue;
        if (!others++) ADD("<h2>All the others</h2><div class=all>");
        ADD("<a href='object-%03d.stl'><img loading=lazy width=128 height=148 src='object-%03d.bmp' alt=''>%d</a>", id[i], id[i], id[i]);
    }
    if (others) ADD("</div>");
    ADD("</main></body></html>");
    reply(fd, 200, o, k < cap ? k : cap - 1);
    free(o);
}

/* the object's small picture, as the plainest kind of picture file there is */
static void picture(int fd, int id)
{
    enum { W = THUMB_W, H = THUMB_H, N = W * H * 4 };
    char p[64], h[200]; uint8_t *b = calloc(1, N + 54);
    snprintf(p, sizeof(p), "things/%03d/thumb.raw", id);
    FILE *f = b ? fopen(p, "rb") : NULL;
    int ok = f && fread(b + 54, 1, N, f) == N;
    if (f) fclose(f);
    if (!ok) { free(b); say_no(fd, 404, "No picture."); return; }
    uint32_t v[13] = { N + 54, 0, 54, 40, W, (uint32_t)-H, 1 | 32 << 16, 0, N, 2835, 2835, 0, 0 };
    b[0] = 'B'; b[1] = 'M'; memcpy(b + 2, v, 52);
    int k = snprintf(h, sizeof(h), "HTTP/1.1 200 OK\r\nContent-Type: image/bmp\r\nContent-Length: %d\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n", N + 54);
    if (put(fd, h, (size_t)k)) put(fd, b, N + 54);
    free(b);
}

static void give(int fd, int id)
{
    char p[64], h[400];
    struct stat sb;
    file_of(id, p, sizeof(p));
    int f = open(p, O_RDONLY | O_CLOEXEC);
    if (f < 0 || fstat(f, &sb)) { if (f >= 0) close(f); say_no(fd, 404, "That object isn't there."); return; }
    int k = snprintf(h, sizeof(h), "HTTP/1.1 200 OK\r\nContent-Type: model/stl\r\nContent-Length: %lld\r\nContent-Disposition: attachment; filename=\"object-%03d.stl\"\r\n"
                     "Cache-Control: no-store\r\nConnection: close\r\n\r\n", (long long)sb.st_size, id);
    int ok = put(fd, h, (size_t)k);
    char *buf = malloc(CHUNK);
    long long sent = 0;
    while (ok && buf) {
        ssize_t r = read(f, buf, CHUNK);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) break;
        ok = put(fd, buf, (size_t)r);
        sent += r;
        pthread_mutex_lock(&mu); st.busy = 1; st.part = (float)((double)sent / (double)sb.st_size); pthread_mutex_unlock(&mu);
    }
    free(buf); close(f);
    ok = ok && sent == sb.st_size;
    pthread_mutex_lock(&mu);
    st.busy = 0;
    if (ok) { st.sent++; snprintf(st.last, sizeof(st.last), "object-%03d.stl", id); }
    pthread_mutex_unlock(&mu);
    nlog("object-%03d.stl %s", id, ok ? "sent" : "didn't get there whole");
}

static void *serve(void *arg)
{
    int fd = (int)(long)arg, n = 0;
    struct timeval tv = { 20, 0 };         /* a phone that walks away doesn't hold things forever */
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    char h[8192], *end = NULL;
    while (n < (int)sizeof(h) - 1 && !end) {
        ssize_t r = recv(fd, h + n, sizeof(h) - 1 - (size_t)n, 0);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) break;
        n += (int)r; h[n] = 0;
        end = strstr(h, "\r\n\r\n");
    }
    char way[8] = "", what[200] = "";
    if (end && sscanf(h, "%7s %199s", way, what) == 2 && !strcmp(way, "GET")) {
        int id, at = 0;
        char *q = strchr(what, '?');
        if (q) *q = 0;
        if (what[0] != '/' || strncasecmp(what + 1, code, 5) || (what[6] && what[6] != '/')) say_no(fd, 403, "Look at the address on the Brick again.");
        else if (!what[6]) {               /* so the links on the page work */
            char r[120]; int k = snprintf(r, sizeof(r), "HTTP/1.1 302 Found\r\nLocation: /%s/\r\nContent-Length: 0\r\nConnection: close\r\n\r\n", code);
            put(fd, r, (size_t)k);
        } else if (!what[7]) { pthread_mutex_lock(&mu); st.seen = 1; pthread_mutex_unlock(&mu); page(fd); }
        else if (sscanf(what + 7, "object-%d.stl%n", &id, &at) == 1 && at && !what[7 + at] && id > 0) give(fd, id);
        else if (sscanf(what + 7, "object-%d.bmp%n", &id, &at) == 1 && at && !what[7 + at] && id > 0) picture(fd, id);
        else say_no(fd, 404, "Nothing here.");
    } else if (end) say_no(fd, 404, "Nothing here.");
    pthread_mutex_lock(&mu);
    for (int i = 0; i < MAX_CONN; i++) if (fds[i] == fd) { fds[i] = -1; nconn--; break; }
    pthread_mutex_unlock(&mu);
    close(fd);
    return NULL;
}

static void *listen_loop(void *arg)
{
    (void)arg;
    while (!quit) {
        struct pollfd p = { lfd, POLLIN, 0 };
        if (poll(&p, 1, 200) <= 0) continue;
        int fd = accept(lfd, NULL, NULL), slot = -1;
        if (fd < 0) continue;
        fcntl(fd, F_SETFD, FD_CLOEXEC);
        pthread_mutex_lock(&mu);
        for (int i = 0; i < MAX_CONN && slot < 0; i++) if (fds[i] < 0) slot = i;
        if (slot >= 0) { fds[slot] = fd; nconn++; }
        pthread_mutex_unlock(&mu);
        if (slot < 0) { close(fd); continue; }
        pthread_t t; pthread_attr_t a;
        pthread_attr_init(&a);
        pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
        pthread_attr_setstacksize(&a, 1024 * 1024);
        if (pthread_create(&t, &a, serve, (void *)(long)fd)) { nlog("send: no thread for a visitor"); pthread_mutex_lock(&mu); fds[slot] = -1; nconn--; pthread_mutex_unlock(&mu); close(fd); }
        pthread_attr_destroy(&a);
    }
    return NULL;
}

/* the five letters are made once and kept, so the address can be saved as a bookmark */
static void letters(void)
{
    static const char abc[] = "abcdefghjkmnpqrstuvwxyz";    /* no i, l, o: easy to read off the screen */
    FILE *f = fopen("send-code.txt", "r");
    char t[8] = "";
    int ok = f && fscanf(f, "%7s", t) == 1 && strlen(t) == 5 && strspn(t, abc) == 5;
    if (f) fclose(f);
    if (ok) { memcpy(code, t, 6); return; }
    unsigned char r[5] = { 0 };
    int u = open("/dev/urandom", O_RDONLY | O_CLOEXEC);
    if (u < 0 || read(u, r, 5) != 5) { struct timeval tv; gettimeofday(&tv, NULL); srand((unsigned)(tv.tv_usec ^ getpid())); for (int i = 0; i < 5; i++) r[i] = (unsigned char)rand(); }
    if (u >= 0) close(u);
    for (int i = 0; i < 5; i++) code[i] = abc[r[i] % 23];
    code[5] = 0;
    if ((f = fopen("send-code.txt", "w"))) { fprintf(f, "%s\n", code); fclose(f); }
}

int send_start(int id, const char *line)
{
    if (running) return 1;
    first = id; snprintf(about, sizeof(about), "%s", line);
    memset(&st, 0, sizeof(st));
    for (int i = 0; i < MAX_CONN; i++) fds[i] = -1;
    nconn = 0;
    if (!code[0]) letters();
    lfd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (lfd < 0) { nlog("send: no network"); return 0; }
    int one = 1;
    setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    for (port = 8080; port < 8090; port++) {
        struct sockaddr_in a = { 0 };
        a.sin_family = AF_INET; a.sin_port = htons((unsigned short)port); a.sin_addr.s_addr = htonl(INADDR_ANY);
        if (bind(lfd, (struct sockaddr *)&a, sizeof(a)) == 0) break;
    }
    quit = 0;
    if (port == 8090 || listen(lfd, 16) || pthread_create(&listener, NULL, listen_loop, NULL)) { close(lfd); lfd = -1; nlog("send: the page couldn't start"); return 0; }
    running = 1;
    nlog("send: page on port %d", port);
    return 1;
}

void send_stop(void)
{
    if (!running) return;
    quit = 1;
    pthread_join(listener, NULL);
    close(lfd); lfd = -1;
    pthread_mutex_lock(&mu);
    for (int i = 0; i < MAX_CONN; i++) if (fds[i] >= 0) shutdown(fds[i], SHUT_RDWR);
    pthread_mutex_unlock(&mu);
    for (int i = 0; i < 200; i++) {
        pthread_mutex_lock(&mu); int n = nconn; pthread_mutex_unlock(&mu);
        if (!n) break;
        usleep(10000);
    }
    running = 0;
}

const char *send_url(double now)
{
    static char url[64];
    static double at = -10;
    if (now - at < 2) return url;
    at = now;
    struct ifaddrs *all, *i;
    char ip[INET_ADDRSTRLEN] = "", wifi[INET_ADDRSTRLEN] = "";
    if (getifaddrs(&all) == 0) {
        for (i = all; i; i = i->ifa_next) {
            if (!i->ifa_addr || i->ifa_addr->sa_family != AF_INET) continue;
            if (!(i->ifa_flags & IFF_UP) || !(i->ifa_flags & IFF_RUNNING) || (i->ifa_flags & IFF_LOOPBACK)) continue;
            struct in_addr in = ((struct sockaddr_in *)i->ifa_addr)->sin_addr;
            if (ntohl(in.s_addr) >> 16 == 0xa9fe) continue;          /* 169.254: no real address yet */
            inet_ntop(AF_INET, &in, !strncmp(i->ifa_name, "wl", 2) ? wifi : ip, INET_ADDRSTRLEN);
        }
        freeifaddrs(all);
    }
    const char *use = wifi[0] ? wifi : ip;
    if (use[0]) snprintf(url, sizeof(url), "http://%s:%d/%s", use, port, code);
    else url[0] = 0;
    return url;
}

void send_state(SendState *s) { pthread_mutex_lock(&mu); *s = st; pthread_mutex_unlock(&mu); }
