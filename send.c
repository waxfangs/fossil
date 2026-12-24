/* FOSSIL - the catalogue, and the STLs (see send.h). One small thread per connection, nothing kept open. */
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
#include <sys/ioctl.h>
#include <linux/sockios.h>
#include <time.h>
#include <ifaddrs.h>
#include "send.h"
#include "log.h"
#include "store.h"
#include "code.h"

#define MAX_CONN 32                        /* a phone opens six at a time for the pictures */
#define CHUNK (64 * 1024)

static char code[6];
static int lfd = -1, port, running;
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

/* an object's files, and their names in a zip. From 0.5.0 on up to four, in a folder with its number; before it was one STL */
typedef struct { int id; char path[80], name[64]; long long size; } Item;
static int items(int id, Item *o)
{
    int n = 0; struct stat sb;
    for (int f = 0; f < FILES; f++) {
        if (!store_file(id, f, o[n].path, sizeof(o[n].path)) || strncmp(o[n].path, "STL/", 4) || stat(o[n].path, &sb) || sb.st_size <= 0) { if (f == F_BODY) return 0; continue; }
        snprintf(o[n].name, sizeof(o[n].name), "%.63s", o[n].path + 4); o[n].id = id; o[n].size = sb.st_size; n++;
    }
    return n;
}

/* ---------- what there is ---------- */

typedef struct { int id, fresh; long long size; } One;      /* fresh: not collected yet. size 0: its file isn't on the card any more */
static int newest(const void *a, const void *b) { return ((const One *)b)->id - ((const One *)a)->id; }
static int everything(One *o)                               /* MOST of them, newest first */
{
    int n = 0, id[MOST], at, k; uint8_t got[MOST_ID];
    store_collected(got);
    DIR *d = opendir("STL"); struct dirent *e;
    while (d && (e = readdir(d)) && n < MOST) {
        Item f[FILES]; at = 0;
        if ((sscanf(e->d_name, "object-%d.stl%n", &k, &at) != 1 || !at || e->d_name[at]) && (sscanf(e->d_name, "FOSSIL-%d%n", &k, &at) != 1 || !at || e->d_name[at])) continue;
        if (k <= 0) continue;
        int m = items(k, f); long long size = 0; for (int i = 0; i < m; i++) size += f[i].size;
        if (m) o[n++] = (One){ k, k >= MOST_ID || !got[k], size };
    }
    if (d) closedir(d);
    int files = n, m = store_list(id, MOST);
    for (int i = 0; i < m && n < MOST; i++) {
        int have = 0;
        for (int j = 0; j < files && !have; j++) have = o[j].id == id[i];
        if (!have) o[n++] = (One){ id[i], 0, 0 };
    }
    qsort(o, (size_t)n, sizeof(One), newest);
    return n;
}
static void recount(void)
{
    One o[MOST]; int n = everything(o), f = 0;
    for (int i = 0; i < n; i++) f += o[i].fresh;
    pthread_mutex_lock(&mu); st.all = n; st.fresh = f; pthread_mutex_unlock(&mu);
}

/* ---------- the page ---------- */

static volatile int front;
void send_front(int id) { front = id; }

static const char HEAD[] =
"<!doctype html><html lang=en><head><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'><title>FOSSIL</title><style>"
"*{box-sizing:border-box}body{margin:0;background:#e9eef2;color:#0b1b26;font:17px/1.45 system-ui,sans-serif}main{max-width:1240px;margin:0 auto;padding:0 24px 64px}"
"header{position:sticky;top:0;background:#e9eef2;display:flex;flex-wrap:wrap;gap:12px 28px;align-items:center;justify-content:space-between;padding:22px 0 18px;z-index:1}"
"h1{font-size:34px;line-height:1.1;margin:0}h2{font-size:24px;line-height:1.2;margin:0}p{margin:0}a{color:inherit}a:focus-visible{outline:3px solid #0b1b26;outline-offset:3px}"
".get{display:flex;flex-wrap:wrap;gap:8px 18px;align-items:center}.go{display:inline-block;background:#0b1b26;color:#fff;font-weight:700;text-decoration:none;border-radius:12px;padding:14px 24px;font-size:19px}"
".all{display:grid;grid-template-columns:repeat(auto-fill,minmax(min(100%,500px),1fr));gap:20px}"
"article{background:#fff;border-radius:16px;overflow:hidden}.two{display:grid;grid-template-columns:248fr 384fr;aspect-ratio:632/288;background:#f3f3ef}.two img{display:block;width:100%;height:100%;object-fit:cover;min-height:0}"
".say{display:flex;gap:4px 16px;flex-wrap:wrap;justify-content:space-between;align-items:end;padding:14px 18px 16px}mark{background:#ffd43b;color:#17130f;font-size:14px;font-weight:700;border-radius:6px;padding:3px 8px;margin-left:10px;vertical-align:4px}"
".front{display:flex;flex-wrap:wrap;background:#f3f3ef;border-radius:16px;overflow:hidden;margin-bottom:28px}.front>img{width:min(100%,330px);display:block}.front>div{background:#fff;flex:1 1 280px;padding:28px;display:flex;flex-direction:column;gap:10px;justify-content:center;align-items:flex-start}.front h2{font-size:34px}.front .go{margin-top:10px}"
"</style></head><body><main>";

static void link_of(int id, char *o, int n) { char p[80]; snprintf(o, (size_t)n, store_file(id, F_BODY, p, sizeof(p)) && !strncmp(p, "STL/FOSSIL", 10) ? "FOSSIL-%03d.zip" : "object-%03d.stl", id); }
static void page(int fd)
{
    One o[MOST]; int n = everything(o), fresh = 0, files = 0; double mb = 0;
    size_t cap = sizeof(HEAD) + 3000 + (size_t)n * 1000, k = 0;
    char *b = malloc(cap), s[80];
    if (!b) return;
    for (int i = 0; i < n; i++) { files += o[i].size > 0; if (o[i].fresh) { fresh++; mb += o[i].size / 1e6; } }
#define ADD(...) do { if (k < cap) k += (size_t)snprintf(b + k, cap - k, __VA_ARGS__); } while (0)
    ADD("%s<header><h1>%d object%s</h1><div class=get>", HEAD, n, n == 1 ? "" : "s");
    if (fresh) ADD("<p>%d new, %.0f MB, in one zip</p><a class=go href=new.zip>Get the new ones</a>", fresh, mb < 1 ? 1 : mb);
    else if (files) ADD("<p>You have them all. <a href=all.zip>Get all of them again</a></p>");
    ADD("</div></header>");
    int top = front; for (int i = 0; i < n; i++) if (o[i].id == top && o[i].size) {      /* the one that's on the Brick's screen */
        Thing t; ADD("<section class=front><img src='object-%03d.bmp' alt='Object %d'><div><p>On your Brick now</p><h2>FOSSIL-%03d</h2>", top, top, top);
        if (store_about(top, &t)) { supports_say(&t, s, sizeof(s)); ADD("<p>%.1f cm tall. %s.</p>", t.top / 10, s); }
        char l[40]; link_of(top, l, sizeof(l)); ADD("<a class=go href='%s'>Get this one</a></div></section>", l);
    }
    ADD("<div class=all>");
    for (int i = 0; i < n; i++) {
        Thing t; int id = o[i].id, know = store_about(id, &t);
        ADD("<article><div class=two><img loading=lazy src='object-%03d.bmp' alt='Object %d'><img loading=lazy src='photo-%03d.bmp' alt='The photo it came from'></div><div class=say><div><h2>FOSSIL-%03d%s</h2>", id, id, id, id, o[i].fresh ? "<mark>New</mark>" : "");
        if (know) { supports_say(&t, s, sizeof(s)); ADD("<p>%.1f cm tall. %s.</p>", t.top / 10, s); }
        char sp[100];
        if (!store_coded(id) && store_file(id, F_SONG, sp, sizeof(sp))) ADD("<p>No code in its base. <a href='code-%03d.svg'>Get it for a sticker</a></p>", id);
        ADD("</div>");
        char l[40]; link_of(id, l, sizeof(l));
        if (o[i].size) ADD("<a href='%s'>Get only this one</a>", l); else ADD("<p>Its file isn't on the card any more</p>");
        ADD("</div></article>");
    }
    ADD("</div>%s", n ? "<p style='margin-top:28px'>Print them in mm, just as they are. Two files? Open both at once in Bambu Studio, as one object with two parts, and give the code a dark colour.</p>"
        "<p style='margin-top:10px'>The norns gets its songs by itself. <a href=songs.zip>Or take all the songs</a> and put them into its folder dust/data/fossil-voices/songs</p>" : "<p>Objects you keep on the Brick are shown here.</p>");
    /* it notices by itself when something was collected or kept, also after the Brick's screen was closed and opened again */
    ADD("<script>setInterval(function(){if(!document.hidden)fetch('state',{cache:'no-store'}).then(function(r){return r.ok?r.text():''}).then(function(t){if(t&&t!='%s')location.reload()}).catch(function(){})},3000)</script></main></body></html>", (snprintf(s, sizeof(s), front ? "%d %d %d" : "%d %d", n, fresh, front), s));
    reply(fd, 200, b, k < cap ? k : cap - 1);
    free(b);
}
static void state(int fd)
{
    One o[MOST]; int n = everything(o), f = 0; char b[40];
    for (int i = 0; i < n; i++) f += o[i].fresh;
    snprintf(b, sizeof(b), front ? "%d %d %d" : "%d %d", n, f, front); say_no(fd, 200, b);
}

/* pictures, as the plainest kind of picture file there is. d has 54 free bytes in front */
static void bmp(int fd, uint8_t *d, int w, int h, int bits)
{
    char s[200]; uint32_t n = (uint32_t)(w * h * bits / 8), v[13] = { n + 54, 0, 54, 40, (uint32_t)w, (uint32_t)-h, 1 | (uint32_t)bits << 16, 0, n, 2835, 2835, 0, 0 };
    d[0] = 'B'; d[1] = 'M'; memcpy(d + 2, v, 52);
    int k = snprintf(s, sizeof(s), "HTTP/1.1 200 OK\r\nContent-Type: image/bmp\r\nContent-Length: %u\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n", n + 54);
    if (put(fd, s, (size_t)k)) put(fd, d, n + 54);
}
static void picture(int fd, int id)
{
    uint32_t *a = malloc(BIG_W * BIG_H * 4 + 56);          /* (two bytes in, so the dots are where a uint32_t may be) */
    int big = a && store_big(id, a + 14);
    if (big || (a && store_thumb(id, a + 14))) bmp(fd, (uint8_t *)a + 2, big ? BIG_W : THUMB_W, big ? BIG_H : THUMB_H, 32);
    else say_no(fd, 404, "No picture.");
    free(a);
}
static void photo(int fd, int id)
{
    uint8_t *b = malloc(PHOTO_W * PHOTO_H * 3 + 54);
    if (b && store_photo(id, b + 54)) {
        for (uint8_t *p = b + 54, *e = p + PHOTO_W * PHOTO_H * 3; p < e; p += 3) { uint8_t r = p[0]; p[0] = p[2]; p[2] = r; }
        bmp(fd, b, PHOTO_W, PHOTO_H, 24);
    } else say_no(fd, 404, "No picture.");
    free(b);
}

/* ---------- the files ---------- */

/* 1: everything sent has really arrived. Only then it counts as collected */
static int landed(int fd)
{
    char b[64]; int left = 1;
    shutdown(fd, SHUT_WR);
    for (;;) {                                               /* until the other side hangs up; SO_RCVTIMEO is the longest it waits */
        ssize_t r = recv(fd, b, sizeof(b), 0);
        if (r > 0 || (r < 0 && errno == EINTR)) continue;
        if (r < 0 && errno != EAGAIN && errno != EWOULDBLOCK) return 0;
        break;
    }
    return !quit && ioctl(fd, SIOCOUTQ, &left) == 0 && left == 0;
}
static void busy(double part) { pthread_mutex_lock(&mu); st.busy = 1; st.part = (float)part; pthread_mutex_unlock(&mu); }
static void done(const int *id, int n, int ok)
{
    ok = ok && store_collect(id, n);
    if (ok) recount();
    pthread_mutex_lock(&mu); st.busy = 0; if (ok) st.sent += n; pthread_mutex_unlock(&mu);
    if (n == 1) nlog("object-%03d.stl %s", id[0], ok ? "sent" : "didn't get there whole");
    else nlog("%d objects %s", n, ok ? "sent" : "didn't get there whole");
}
/* a file, straight through. all: how much is sent in total, *sent: how much is */
static int pour(int fd, int f, long long size, long long all, long long *sent)
{
    char *buf = malloc(CHUNK); long long left = size; int ok = buf != NULL;
    while (ok && left) {
        ssize_t r = read(f, buf, left < CHUNK ? (size_t)left : CHUNK);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) { ok = 0; break; }
        ok = put(fd, buf, (size_t)r); left -= r; *sent += r;
        busy((double)*sent / (double)all);
    }
    free(buf);
    return ok;
}
static void give(int fd, int id)
{
    char p[64], h[400]; struct stat sb; long long sent = 0;
    snprintf(p, sizeof(p), "STL/object-%03d.stl", id);
    int f = open(p, O_RDONLY | O_CLOEXEC);
    if (f < 0 || fstat(f, &sb)) { if (f >= 0) close(f); say_no(fd, 404, "That object isn't there."); return; }
    int k = snprintf(h, sizeof(h), "HTTP/1.1 200 OK\r\nContent-Type: model/stl\r\nContent-Length: %lld\r\nContent-Disposition: attachment; filename=\"object-%03d.stl\"\r\n"
                     "Cache-Control: no-store\r\nConnection: close\r\n\r\n", (long long)sb.st_size, id);
    int ok = put(fd, h, (size_t)k) && pour(fd, f, sb.st_size, sb.st_size, &sent);
    close(f);
    done(&id, 1, ok && landed(fd));
}

/* ---------- the zip: made while it's sent, nothing extra on the card. Not squeezed: that would only slow the Brick down ---------- */

static uint32_t crc_t[256];
static pthread_once_t crc_once = PTHREAD_ONCE_INIT;
static void crc_make(void) { for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xedb88320u ^ c >> 1 : c >> 1; crc_t[i] = c; } }
static int crc_file(int f, long long size, uint32_t *out)
{
    uint8_t *b = malloc(CHUNK); uint32_t c = ~0u; long long n = 0; ssize_t r = 0;
    while (b && !quit && ((r = read(f, b, CHUNK)) > 0 || (r < 0 && errno == EINTR))) for (ssize_t i = 0; i < r; i++, n++) c = crc_t[(c ^ b[i]) & 255] ^ c >> 8;
    free(b); *out = ~c;
    return b && n == size && lseek(f, 0, SEEK_SET) == 0;
}
static uint8_t *le(uint8_t *p, int n, uint64_t v) { while (n--) { *p++ = (uint8_t)v; v >>= 8; } return p; }
enum { LOCAL = 30, ENTRY = 46, Z64 = 12, END64 = 56 + 20, END = 22 };
#define FULL 0xffffffffLL                                   /* from here on numbers go into the zip's longer fields */
enum { NEW = -1, ALL = -2, SONGS = -3 };                    /* or the number of one */
static void zip(int fd, int which)
{
    One o[MOST]; int n = everything(o), m = 0, id[MOST], nid = 0; long long at = 0, dir = 0, all, sent = 0; char h[400], name[64];
    Item *it = malloc((size_t)(n + 1) * FILES * sizeof(Item)); if (!it) { say_no(fd, 404, "Not enough memory."); return; }
    pthread_once(&crc_once, crc_make);
    for (int i = n - 1; i >= 0; i--) {                       /* oldest first */
        if (which == SONGS) {
            Item *x = it + m; struct stat sb;
            if (store_file(o[i].id, F_SONG, x->path, sizeof(x->path)) && stat(x->path, &sb) == 0 && sb.st_size > 0) { x->id = o[i].id; x->size = sb.st_size; snprintf(x->name, sizeof(x->name), "FOSSIL-%03d-song.txt", x->id); m++; }
        } else if (o[i].size && (which == ALL || (which == NEW && o[i].fresh) || which == o[i].id)) { int k = items(o[i].id, it + m); if (k) id[nid++] = o[i].id; m += k; }
    }
    if (m > 65000) m = 65000;
    if (!m && which > 0) { free(it); say_no(fd, 404, "That object isn't there."); return; }
    if (!m) { free(it); put(fd, h, (size_t)snprintf(h, sizeof(h), "HTTP/1.1 302 Found\r\nLocation: /%s/\r\nContent-Length: 0\r\nConnection: close\r\n\r\n", code)); return; }
    for (int i = 0; i < m; i++) {
        int l = (int)strlen(it[i].name);
        dir += ENTRY + l + (at >= FULL ? Z64 : 0); at += LOCAL + l + it[i].size;
    }
    all = at + dir + (at >= FULL ? END64 : 0) + END;
    if (which == SONGS) snprintf(name, sizeof(name), "fossil-songs"); else if (nid == 1) snprintf(name, sizeof(name), "FOSSIL-%03d", id[0]); else snprintf(name, sizeof(name), "fossil-%03d-to-%03d", id[0], id[nid - 1]);
    int k = snprintf(h, sizeof(h), "HTTP/1.1 200 OK\r\nContent-Type: application/zip\r\nContent-Length: %lld\r\nContent-Disposition: attachment; filename=\"%s.zip\"\r\n"
                     "Cache-Control: no-store\r\nConnection: close\r\n\r\n", all, name);
    uint8_t *list = malloc((size_t)dir + END64 + END), *e = list, b[100];
    int ok = list && put(fd, h, (size_t)k);
    busy(0); at = 0;
    for (int i = 0; ok && i < m; i++) {
        Item *x = it + i; const char *p = x->path; uint32_t crc = 0; struct stat sb; struct tm tm;
        int l = snprintf(name, sizeof(name), "%s", x->name), far = at >= FULL;
        int f = open(p, O_RDONLY | O_CLOEXEC);
        if (f < 0 || fstat(f, &sb) || !crc_file(f, x->size, &crc)) { if (f >= 0) close(f); nlog("%s can't be read", p); ok = 0; break; }
        uint32_t when = 1 << 21 | 1 << 16;                  /* 1980, if the Brick doesn't know the day */
        if (localtime_r(&sb.st_mtime, &tm) && tm.tm_year >= 80 && tm.tm_year < 207) when = (uint32_t)(tm.tm_year - 80) << 25 | (uint32_t)(tm.tm_mon + 1) << 21 | (uint32_t)tm.tm_mday << 16 | (uint32_t)tm.tm_hour << 11 | (uint32_t)tm.tm_min << 5 | (uint32_t)tm.tm_sec / 2;
        uint8_t *q = le(le(le(b, 4, 0x04034b50), 2, 10), 4, 0);
        q = le(le(le(le(q, 4, when), 4, crc), 4, (uint64_t)x->size), 4, (uint64_t)x->size); q = le(le(q, 2, (uint64_t)l), 2, 0); memcpy(q, name, (size_t)l);
        e = le(le(le(le(e, 4, 0x02014b50), 2, far ? 45 : 20), 2, far ? 45 : 10), 4, 0);
        e = le(le(le(le(e, 4, when), 4, crc), 4, (uint64_t)x->size), 4, (uint64_t)x->size); e = le(le(le(e, 2, (uint64_t)l), 2, far ? Z64 : 0), 10, 0);
        e = le(e, 4, (uint64_t)(far ? FULL : at)); memcpy(e, name, (size_t)l); e += l;
        if (far) e = le(le(le(e, 2, 1), 2, 8), 8, (uint64_t)at);
        ok = put(fd, b, (size_t)(LOCAL + l)) && pour(fd, f, x->size, all, &sent);
        close(f); at += LOCAL + l + x->size;
    }
    if (ok) {
        int far = at >= FULL;
        if (far) {
            e = le(le(le(le(e, 4, 0x06064b50), 8, 44), 2, 45), 2, 45); e = le(le(le(le(e, 8, 0), 8, (uint64_t)m), 8, (uint64_t)m), 8, (uint64_t)dir); e = le(e, 8, (uint64_t)at);
            e = le(le(le(le(e, 4, 0x07064b50), 4, 0), 8, (uint64_t)(at + dir)), 4, 1);
        }
        e = le(le(le(le(e, 4, 0x06054b50), 4, 0), 2, (uint64_t)m), 2, (uint64_t)m); e = le(le(le(e, 4, (uint64_t)dir), 4, (uint64_t)(far ? FULL : at)), 2, 0);
        ok = put(fd, list, (size_t)(e - list)) && landed(fd);
    }
    free(list); free(it);
    if (which == SONGS) { pthread_mutex_lock(&mu); st.busy = 0; pthread_mutex_unlock(&mu); nlog("the songs %s", ok ? "sent" : "didn't get there whole"); }
    else done(id, nid, ok);
}
/* the code of an object that has none in its base, for a sticker: 2 mm squares, black on white, with the space around it that it needs */
static void sticker(int fd, int id)
{
    uint8_t m[CODE_N][CODE_N]; char t[20], h[300], *b = malloc(24000); int k = 0;
    snprintf(t, sizeof(t), "FOSSIL-%03d", id);
    if (b && code_make(t, m)) {
        k = sprintf(b, "<svg xmlns='http://www.w3.org/2000/svg' width='58mm' height='66mm' viewBox='0 0 29 33'><path fill='#fff' d='M0 0h29v33H0z'/><path d='");
        for (int r = 0; r < CODE_N; r++) for (int c = 0; c < CODE_N; c++) if (m[r][c]) { int e = c; while (e < CODE_N && m[r][e]) e++; k += sprintf(b + k, "M%d %dh%dv1h-%dz", c + 4, r + 4, e - c, e - c); c = e; }
        k += sprintf(b + k, "'/><text x='14.5' y='29.6' font-family='sans-serif' font-size='3' text-anchor='middle'>%s</text></svg>", t);
        int l = snprintf(h, sizeof(h), "HTTP/1.1 200 OK\r\nContent-Type: image/svg+xml\r\nContent-Length: %d\r\nContent-Disposition: attachment; filename=\"%s-sticker.svg\"\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n", k, t);
        if (put(fd, h, (size_t)l)) put(fd, b, (size_t)k);
    } else say_no(fd, 404, "Nothing here.");
    free(b);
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
        else if (!strcmp(what + 7, "state")) state(fd);
        else if (!strcmp(what + 7, "new.zip")) zip(fd, NEW);
        else if (!strcmp(what + 7, "songs.zip")) zip(fd, SONGS);
        else if (sscanf(what + 7, "FOSSIL-%d.zip%n", &id, &at) == 1 && at && !what[7 + at] && id > 0) zip(fd, id);
        else if (sscanf(what + 7, "code-%d.svg%n", &id, &at) == 1 && at && !what[7 + at] && id > 0 && id < 1000000) sticker(fd, id);
        else if (!strcmp(what + 7, "all.zip")) zip(fd, ALL);
        else if (sscanf(what + 7, "object-%d.stl%n", &id, &at) == 1 && at && !what[7 + at] && id > 0) give(fd, id);
        else if (sscanf(what + 7, "object-%d.bmp%n", &id, &at) == 1 && at && !what[7 + at] && id > 0) picture(fd, id);
        else if (sscanf(what + 7, "photo-%d.bmp%n", &id, &at) == 1 && at && !what[7 + at] && id > 0) photo(fd, id);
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

int send_start(void)
{
    if (running) return 1;
    memset(&st, 0, sizeof(st)); recount();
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
