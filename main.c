/* FOSSIL - photograph anything with the Brick Pro, and it turns into a weird object you can print.
 *
 *   CAM     the camera; left and right choose the way: LIFT, SLICE, PIECES, FOLD or MELT
 *   FORM    the photo changes into the object
 *   MAKE    the object becomes a file for the printer
 *   OBJ     the object, to turn around. Keep it, or make another
 *   TABLE   everything that was kept
 *           From the table it can be flown around and through, and sent
 *   SEND    one code and address for all of it
 *   WAIT    something is being fetched or stopped */
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <signal.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/stat.h>
#include "gfx.h"
#include "input.h"
#include "cam.h"
#include "show.h"
#include "store.h"
#include "sound.h"
#include "send.h"
#include "qr.h"
#include "code.h"
#include "song.h"
#include "link.h"
#include "log.h"

#define VERSION "0.5.0"
#define ROSE RGB(0xff9ec4)

enum { CAM, FORM, MAKE, OBJ, SEND, TABLE, WAIT };
static int mode = CAM, way = LIFT, cam_way = LIFT;
static volatile sig_atomic_t stop;
static double T, mode_at, leave_at = -100, drop_at = -100, note_at = -100;
static char note[120];
static uint32_t screen[SW * SH], live[SW * SH], shot[SW * SH];
static int have_live, dirty = 1;
static CamInfo ci;
static const char *WAY[WAYS] = { "LIFT", "SLICE", "PIECES", "FOLD", "MELT" };

/* the work, on its own thread. READY: the screen may only see the flag after everything it stands for (the Brick's chip shuffles that otherwise) */
#define READY(f) do { __sync_synchronize(); f = 1; } while (0)
#define IS(f) ((f) && (__sync_synchronize(), 1))
enum { J_NEW, J_OPEN };
static pthread_t work_th; static int working, job; static volatile int photo_ready, obj_ready, file_ready, failed, ended; static volatile float file_part;
static Work work; static Grid grid; static Thing thing; static uint32_t seed; static int open_id, open_way, made_for, coded; static double ready_at, photo_at;

static float part, yaw, spin_from; static double spin_at; static int kept, moved;     /* kept: its number, 0: not yet */
static int voice, voiced;     /* voice: the switch (X at the camera). voiced: this object has a code or a song */
static int send_from;                                    /* the object it was opened from, 0: the table */
static int keeping;                                      /* being saved, the screen says so first */
static float calm;                                       /* a new screen: buttons wait this long, so eager hands don't skip it */
static uint8_t qr[QR_N][QR_N]; static char qr_url[64]; static int qr_ok;

#define COLS 8
#define PAGE 32
static int ids[MOST], nids, sel, page_at = -1; static uint32_t (*thumbs)[THUMB_W * THUMB_H]; static uint8_t thumb_ok[PAGE];

static void on_signal(int s) { (void)s; stop = 1; }
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float easef(float x) { x = clampf(x, 0, 1); return x * x * (3 - 2 * x); }
static void say(const char *s) { snprintf(note, sizeof(note), "%s", s); note_at = T; dirty = 1; }
static void go(int m)
{
    static const char *N[] = { "camera", "form", "make", "object", "send", "table", "wait" };
    mode = m; mode_at = T; drop_at = -100; calm = m == OBJ ? .8f : m == CAM ? .5f : m == TABLE ? .25f : 0; if (T - note_at > .05) note_at = -100; dirty = 1; moved = 1; nlog("-> %s", N[m]);
}

/* ---------- letters and buttons ---------- */

static uint32_t ground;                                  /* what's behind the buttons now */
static int F(int size) { return (way > PIECES ? LIFT : way) * 3 + size; }
static void centre(int cx, int y, int f, uint32_t c, const char *s) { g_text(cx - g_text_w(f, s) / 2, y, f, c, 1, s); }
static void head(const char *big, const char *low)
{
    uint32_t c = SKIN[way].ink;
    if (big) g_text(36, 24, F(BIG), c, 1, big);
    if (low) g_text(37, 24 + g_text_h(F(BIG)) + 2, F(LOW), c, 1, low);
}
static int button_w(const char *what) { return 52 + 13 + g_text_w(F(MID), what); }
static void button(int x, const char *b, const char *what)
{
    int y = SH - BAR / 2; uint32_t c = SKIN[way].ink, on = way == SLICE ? ground : SKIN[way].on;
    if (way == LIFT || way > PIECES) g_disc(x + 26, y, 25.5f, c, 1);
    else { int r = way == SLICE ? 12 : 8; g_rect(x + r, y - 26, 52 - 2 * r, 52, c, 1); g_rect(x, y - 26 + r, 52, 52 - 2 * r, c, 1); for (int k = 0; k < 4; k++) g_disc(x + (k & 1 ? 51 - r : r), y + (k & 2 ? 25 - r : r - 26), r, c, 1); }
    centre(x + 26, y - g_text_h(F(MID)) / 2, F(MID), on, b);
    g_text(x + 65, y - g_text_h(F(MID)) / 2, F(MID), c, 1, what);
}
static void arrow(int x, int y, int dir, uint32_t c) { for (int i = 0; i < 17; i++) g_rect(dir < 0 ? x + i : x + 16 - i, y - i * 10 / 17, 1, 1 + 2 * (i * 10 / 17), c, 1); }
static void choice(int cx, const char *s)               /* < word > */
{
    int w = g_text_w(F(MID), s), y = SH - BAR / 2; uint32_t c = SKIN[way].ink;
    arrow(cx - w / 2 - 34, y, -1, c); arrow(cx + w / 2 + 17, y, 1, c); centre(cx, y - g_text_h(F(MID)) / 2, F(MID), c, s);
}
static void strip(uint32_t c) { ground = c; g_rect(0, SH - BAR, SW, BAR, c, 1); }
static void bar(uint32_t c, const char *a, const char *b)
{
    strip(c);
    if (a) button(36, "A", a);
    if (b) button(SW - 36 - button_w(b), "B", b);
}

/* ---------- the work ---------- */

/* the files to print, the photo and the song, in their own folder and with their number. 0: the card is full */
static int files(Mesh *m)
{
    static char song[SONG_MAX]; Mesh in = { 0, 0, NULL, NULL }; char text[20], p[120]; double t1 = now_s();
    made_for = store_next(); snprintf(text, sizeof(text), "FOSSIL-%03d", made_for);
    voiced = voice; coded = voiced && code_sink(&grid, text, m, &in);      /* switched off: just the sculpture */
    int open = mesh_check(m), hole = coded ? mesh_check(&in) : 0;
    if (coded && (open || hole)) {                       /* it never should. Then without the code */
        nlog("the code left %d and %d open edges: without it", open, hole);
        mesh_free(&in); mesh_free(m); coded = 0;
        if (!grid_mesh(&grid, 1, m)) return 0;
        mesh_smooth(m, 2, .3f); open = mesh_check(m);
    }
    if (open) nlog("the surface has %d open edges", open);
    nlog("%s %s", text, !voiced ? "has no code, as chosen" : coded ? "is in the base" : "doesn't fit in the base");
    file_part = .75f; store_new_clear(); mkdir("STL", 0755); mkdir(NEW_DIR, 0755);
    int ok = 1;
    if (!work.cancel) { store_new(made_for, F_BODY, coded, p, sizeof(p)); ok = mesh_stl(p, m); }
    if (ok && coded && !work.cancel) { store_new(made_for, F_CODE, 1, p, sizeof(p)); ok = mesh_stl(p, &in); }
    mesh_free(&in);
    if (ok && !work.cancel) {
        uint8_t *rgb = malloc(PHOTO_W * PHOTO_H * 3); double t2 = now_s();
        for (int y = 0; rgb && y < PHOTO_H; y++) for (int x = 0; x < PHOTO_W; x++) { uint32_t c = shot[y * 2 * SW + x * 2]; uint8_t *z = rgb + (y * PHOTO_W + x) * 3; z[0] = c >> 16; z[1] = c >> 8; z[2] = c; }
        store_new(made_for, F_PHOTO, coded, p, sizeof(p)); ok = rgb && store_photo_file(p, rgb); free(rgb);
        if (voiced && ok) {
            int n = song_make(&grid, &thing, way, made_for, song, sizeof(song));
            store_new(made_for, F_SONG, coded, p, sizeof(p)); if (n) ok = store_write(p, song, (size_t)n); else nlog("no song this time");
        }
        nlog("the photo%s: %.1f s", voiced ? " and the song" : "", now_s() - t2);
    }
    nlog("the files: %d triangles, %.1f s", m->nt, now_s() - t1);
    return ok;
}
/* with the switch on, an object without a song gets one when it's looked at */
static void old_song(void)
{
    static char song[SONG_MAX]; char p[100]; int n;
    if (voice && !store_file(open_id, F_SONG, p, sizeof(p)) && (n = song_make(&grid, &thing, open_way, open_id, song, sizeof(song)))) { store_put_song(open_id, song, n); link_look(); }
}

static int sides_of(const Thing *t) { const char *s = strrchr(t->rules, ','); int n = 0; return s && sscanf(s, ", %d sides", &n) == 1 ? n : 0; }
static void *run(void *arg)
{
    (void)arg; double t0 = now_s(), t1; static Photo P; Mesh m = { 0, 0, NULL, NULL }; uint8_t *rgb = NULL;
    if (job == J_OPEN) {
        if (!store_load(open_id, &grid, &thing, &open_way, shot) || !show_photo(open_way, shot, sides_of(&thing)) || !show_object(&grid, &thing)) failed = 1;
        nlog("object %d %s, %.1f s", open_id, failed ? "couldn't be opened" : "opened", now_s() - t0);
        if (!failed) { coded = store_coded(open_id); old_song(); { char p[100]; voiced = coded || store_file(open_id, F_SONG, p, sizeof(p)); } READY(obj_ready); }
        READY(ended);
        return NULL;
    }
    if (!show_photo(way, shot, fold_sides(seed))) { failed = 1; goto end; }
    READY(photo_ready);
    if (!(rgb = malloc(SW * SH * 3))) { failed = 1; goto end; }
    for (int i = 0; i < SW * SH; i++) { rgb[i * 3] = shot[i] >> 16; rgb[i * 3 + 1] = shot[i] >> 8; rgb[i * 3 + 2] = shot[i]; }
    photo_read(&P, rgb, SW, SH);
    free(rgb); rgb = NULL; t1 = now_s();
    if (!engine_make(&P, way, seed, &work, &grid, &thing)) { failed = !work.cancel; goto end; }
    nlog("a shape: %s, %s, %.0f mm, %d supports, %d tries, %.1f s", thing.body, thing.rules, thing.top, thing.v.spots, thing.tries, now_s() - t1); t1 = now_s();
    if (work.cancel) goto end;
    if (!show_object(&grid, &thing)) { failed = 1; goto end; }
    if (work.cancel) goto end;
    nlog("its light and shade: %.1f s", now_s() - t1); t1 = now_s();
    READY(obj_ready); file_part = .05f;
    if (!grid_mesh(&grid, 1, &m)) { failed = 1; goto end; }
    file_part = .35f;
    if (work.cancel) goto end;
    mesh_smooth(&m, 2, .3f); file_part = .6f;
    if (work.cancel) goto end;
    nlog("the surface: %.1f s", now_s() - t1);
    if (!files(&m)) { nlog("the files couldn't be written"); failed = 2; goto end; }
    if (work.cancel) goto end;
    file_part = 1; READY(file_ready);
end:
    mesh_free(&m); free(rgb);
    nlog("%s after %.1f s", failed ? "failed" : work.cancel ? "stopped" : "done", now_s() - t0);
    READY(ended);
    return NULL;
}
static void join(void) { if (working) { pthread_join(work_th, NULL); working = 0; } }
static void clear_all(void) { join(); show_clear(); free(grid.o); grid.o = NULL; }
static int begin(int what)
{
    clear_all();
    memset(&work, 0, sizeof(work)); model_stop = &work.cancel; photo_ready = obj_ready = file_ready = failed = ended = 0; file_part = 0; part = 0; ready_at = photo_at = -1; job = what;
    working = !pthread_create(&work_th, NULL, run, NULL);
    if (!working) say("Not enough memory");
    return working;
}
static void new_object(void)
{
    struct { double t; int p; } z = { now_s(), getpid() }; uint32_t h = seed * 31 + 7; for (size_t i = 0; i < sizeof(z); i++) h = (h ^ ((uint8_t *)&z)[i]) * 16777619u;
    seed = h % 40000000; kept = 0;
    if (store_free_mb() < 120) { say("The SD card is nearly full"); go(CAM); return; }
    if (begin(J_NEW)) go(FORM);
}
static void discard(void) { clear_all(); store_new_clear(); way = cam_way; show_way(way); have_live = 0; go(CAM); }

/* ---------- the table ---------- */

static void read_table(void) { nids = store_list(ids, MOST); if (sel >= nids) sel = nids ? nids - 1 : 0; page_at = -1; }
static void read_page(int first)
{
    if (page_at == first) return;
    if (!thumbs) thumbs = malloc(PAGE * sizeof(*thumbs));
    page_at = first;
    for (int i = 0; i < PAGE; i++) thumb_ok[i] = thumbs && first + i < nids && store_thumb(ids[first + i], thumbs[i]);
}
static void put(const uint32_t *p, int w, int h, int x, int y) { for (int j = 0; j < h; j++) if (y + j >= 0 && y + j < SH) memcpy(px + (y + j) * SW + x, p + j * w, w * 4); }
static void draw_table(void)
{
    char b[80]; int first = sel / PAGE * PAGE; const int y0 = 84;
    g_fill(TABLE_BG);
    read_page(first);
    for (int i = 0; i < PAGE && first + i < nids; i++) if (thumb_ok[i]) put(thumbs[i], THUMB_W, THUMB_H, i % COLS * 128, y0 + i / COLS * 148);
    if (nids) {
        int x = sel % COLS * 128, y = y0 + (sel - first) / COLS * 148;
        for (int k = 0; k < 2; k++) { g_rect(x, y + k * 143, 128, 5, SKIN[way].ink, 1); g_rect(x + k * 123, y, 5, 148, SKIN[way].ink, 1); }
        snprintf(b, sizeof(b), "%d on the table", nids); g_text(36, 20, F(BIG), SKIN[way].ink, 1, b);
        if (nids > PAGE) snprintf(b, sizeof(b), "FOSSIL-%03d, page %d of %d", ids[sel], sel / PAGE + 1, (nids - 1) / PAGE + 1); else snprintf(b, sizeof(b), "FOSSIL-%03d", ids[sel]);
        g_text(SW - 36 - g_text_w(F(LOW), b), 32, F(LOW), SKIN[way].ink, 1, b);
        if (T - drop_at < 4) { bar(TABLE_BG, NULL, "Leave it"); button(36, "X", "Delete it for good"); }
        else { bar(TABLE_BG, "Look", "Camera"); /* four buttons, the same space between them */
            int w[4] = { button_w("Look"), button_w("Send"), button_w("Delete"), button_w("Camera") }, gap = (SW - 72 - w[0] - w[1] - w[2] - w[3]) / 3;
            button(36 + w[0] + gap, "Y", "Send"); button(36 + w[0] + w[1] + 2 * gap, "X", "Delete"); }
    } else { head("Nothing on the table yet", "Objects you keep are put here"); bar(TABLE_BG, NULL, "Camera"); }
}

/* ---------- screens ---------- */

static void draw_camera(void)
{
    if (have_live && ci.live) show_live(live);
    else {
        g_fill(SKIN[way].ground);
        head(ci.found ? "Waking up the camera" : ci.drive ? "The camera shows its files" : "Plug in the camera",
             ci.drive ? "Choose PC Camera on it" : ci.no_driver ? "The Brick has no driver for this one" : ci.failed ? "It gives no picture. Unplug it and plug it in again" : ci.bad_format ? "This one can't be read" : ci.found ? "One moment" : "It goes into the USB hub");
    }
    bar(SKIN[way].ground, "Take picture", NULL);
    choice(SW / 2 - 48, WAY[way]);
    button(SW - 36 - button_w("Table"), "Y", "Table");
    const char *v = voice ? "Code on" : "Code off";
    button(SW - 36 - button_w("Table") - 24 - button_w(v), "X", v);
}
static void height(char *b, int n) { snprintf(b, n, "%.1f cm tall", thing.top / 10); }
static void draw_object(void)
{
    double s = T - spin_at; int turning = s < 3.2; char b[60], low[100];
    if (turning) { yaw = spin_from + (float)(2 * M_PI) * easef((float)s / 3.2f); eye_turn(yaw); moved = 1; }
    if (!moved && show_sharp()) return;
    show_view(moved); moved = 0;
    if (!eye_flying()) { height(b, sizeof(b)); supports_say(&thing, low, sizeof(low)); head(b, low);
        if (voiced && !coded) g_text(37, 24 + g_text_h(F(BIG)) + 2 + g_text_h(F(LOW)) + 2, F(LOW), SKIN[way].ink, 1, kept ? "No code in its base: use a sticker" : "No room for a code in its base: use a sticker"); }
    uint32_t c = way == PIECES ? ROSE : SKIN[way].ground;
    if (keeping) { strip(c); centre(SW / 2, SH - BAR / 2 - g_text_h(F(MID)) / 2, F(MID), SKIN[way].ink, "Keeping it"); }
    else if (eye_flying()) { strip(c); g_text(36, SH - BAR / 2 - g_text_h(F(LOW)) / 2, F(LOW), SKIN[way].ink, 1, "Left stick flies, right stick looks"); button(SW - 36 - button_w("Land"), "B", "Land"); }
    else if (kept) { bar(c, "Fly", "Table"); int w = button_w("Send"); button(SW / 2 - w / 2, "Y", "Send"); }
    else { bar(c, "Keep it", "Another"); int w = button_w("New photo"); button(SW / 2 - w / 2 + 6, "X", "New photo"); }
}
static void draw_send(void)
{
    const char *url = send_url(T); SendState st; char b[80]; send_state(&st);
    static SendState was; static char was_url[64]; int pc = st.busy ? (int)(st.part * 100) : -1; static int was_pc;
    if (!dirty && !strcmp(was_url, url) && was_pc == pc && !memcmp(&was.sent, &st.sent, 3 * sizeof(int))) return;
    was = st; was_pc = pc; snprintf(was_url, sizeof(was_url), "%s", url);
    if (url[0] && strcmp(url, qr_url)) { qr_ok = qr_make(url, qr); snprintf(qr_url, sizeof(qr_url), "%s", url); }
    int code = url[0] && qr_ok;
    g_fill(TABLE_BG); read_page(0);                       /* the table, with the code in the middle of it */
    for (int i = 0, k = 0; i < PAGE; i++) { int x = i % COLS; if (code && x >= 2 && x <= 5) continue; if (k < nids && thumb_ok[k]) put(thumbs[k], THUMB_W, THUMB_H, x * 128, 84 + i / COLS * 148); k++; }
    if (code) {
        g_rect(256, 84, 512, 586, RGB(0xffffff), 1);
        show_card(QR_N, &qr[0][0], 256 + 14, 84 + 6, 484, RGB(0x17130f), RGB(0xffffff));
        g_rect(754, 84, 14, 586, RGB(0xffffff), 1); g_rect(256, 574, 512, 96, RGB(0xffffff), 1);      /* one sheet: no shadow inside it */
        int f = g_text_w(F(MID), url + 7) <= 490 ? F(MID) : F(LOW);
        g_text(512 - g_text_w(f, url + 7) / 2, 84 + 534 - g_text_h(f) / 2, f, RGB(0x17130f), 1, url + 7);
    }
    g_text(36, 20, F(BIG), SKIN[way].ink, 1, st.busy ? "On its way" : !code ? "Turn on Wi-Fi to send" : st.sent ? "Look in your downloads" : "Open this on your laptop");
    if (st.busy) snprintf(b, sizeof(b), "%d%%", pc);
    else if (send_from) snprintf(b, sizeof(b), "FOSSIL-%03d comes first", send_from);
    else if (st.fresh) snprintf(b, sizeof(b), "%d new of %d", st.fresh, st.all);
    else snprintf(b, sizeof(b), "All %d collected", st.all);
    g_text(SW - 36 - g_text_w(F(LOW), b), 32, F(LOW), SKIN[way].ink, 1, b);
    bar(TABLE_BG, NULL, "Done");
}

/* ---------- doing things ---------- */

static void keep_it(void)
{
    static uint32_t th[THUMB_W * THUMB_H], big[BIG_W * BIG_H];
    show_thumb(th, THUMB_W, THUMB_H, TABLE_BG);
    show_thumb(big, BIG_W, BIG_H, TABLE_BG);
    kept = store_keep(made_for, &grid, &thing, way, shot, th, big);
    if (!kept) { say("The SD card is full"); return; }
    sel = 0; link_look();
    clear_all(); way = cam_way; show_way(way); have_live = 0; go(CAM); calm = 1;          /* straight back, but A pressed twice doesn't take a picture */
}
static void save_way(void) { FILE *f = fopen("settings.txt", "w"); if (f) { fprintf(f, "way = %d\n", cam_way); if (voice) fprintf(f, "voice = 1\n"); fclose(f); } }

static void buttons(float dt)
{
    int p[B_COUNT];
    for (int b = 0; b < B_COUNT; b++) { p[b] = in_pressed(b); if (p[b]) dirty = 1; if (b != B_MENU && T - mode_at < calm) p[b] = 0; }
    if (mode == CAM || mode == TABLE) {                  /* the stick chooses too, and whatever is held goes on by itself */
        static const int D[4] = { B_UP, B_DOWN, B_LEFT, B_RIGHT }; static int was = -1; static double next; float x, y; int now = -1; in_stick(&x, &y);
        if (fabsf(x) > .4f || fabsf(y) > .4f) now = fabsf(x) > fabsf(y) ? (x < 0 ? 2 : 3) : (y < 0 ? 0 : 1);
        int stick = now >= 0;
        for (int i = 0; i < 4 && !stick; i++) if (in_held(D[i])) now = i;
        if (now != was) { if (stick && T - mode_at >= calm) p[D[now]] = 1; next = T + .42; was = now; if (now >= 0) dirty = 1; }
        else if (now >= 0 && mode == TABLE && T > next) { p[D[now]] = 1; next = T + .11; dirty = 1; }
    }
    if (p[B_MENU]) { if (T - leave_at < 3) stop = 1; leave_at = T; }
    switch (mode) {
    case CAM:
        if (p[B_LEFT] || p[B_L1]) { way = (way + WAYS - 1) % WAYS; }
        if (p[B_RIGHT] || p[B_R1]) { way = (way + 1) % WAYS; }
        if (way != cam_way) { cam_way = way; show_way(way); save_way(); }
        if (p[B_X]) { voice = !voice; save_way(); }
        if (p[B_Y]) { read_table(); go(TABLE); }
        else if (p[B_A]) { if (have_live && ci.live) { memcpy(shot, live, sizeof(shot)); snd_play(S_CLICK); new_object(); } else say("No picture from the camera yet"); }
        break;
    case FORM: case MAKE:
        if (p[B_B]) { work.cancel = 1; go(WAIT); break; }
        if (failed) { say(failed == 2 ? "The SD card is full" : "That didn't work out. Try again"); discard(); break; }
        if (IS(photo_ready) && photo_at < 0) photo_at = T;
        if (IS(obj_ready) && ready_at < 0 && photo_at >= 0 && T - photo_at > (way == SLICE || way > PIECES ? 3.4 : 3.2)) ready_at = T;
        if (mode == MAKE) {
            float to = IS(file_ready) ? 1 : fminf(.9f, file_part), most = dt / 5.5f;
            part += clampf(to - part, 0, most);
            if (part > .9995f) { join(); spin_from = yaw = show_yaw(T - mode_at); eye_start(yaw); spin_at = T; snd_play(S_READY); go(OBJ); }
        }
        break;
    case OBJ: {
        if (keeping) { if (keeping++ > 1) { keeping = 0; keep_it(); moved = 1; } break; }      /* (after the screen has said so) */
        float l[2], r[2], *d = eye_flying() ? r : l; in_stick(l, l + 1); in_stick2(r, r + 1);        /* the cross turns it too; flying it looks round */
        d[0] = clampf(d[0] + in_held(B_RIGHT) - in_held(B_LEFT), -1, 1); d[1] = clampf(d[1] + in_held(B_DOWN) - in_held(B_UP), -1, 1);
        if (l[0] != 0 || l[1] != 0 || r[0] != 0 || r[1] != 0) spin_at = -100;
        if (eye_move(dt, l, r, in_held(B_R1) - in_held(B_L1))) { moved = 1; spin_at = -100; }
        if (eye_flying()) { if (p[B_B] || p[B_A]) { eye_fly(0); moved = 1; } break; }
        if (p[B_A]) { if (!kept) keeping = moved = 1; else { spin_at = -100; eye_fly(1); moved = 1; } }
        else if (p[B_Y] && kept) { send_front(kept); if (send_start()) { send_from = kept; go(SEND); } else say("The page couldn't start"); }
        else if (p[B_B]) { if (kept) { clear_all(); way = cam_way; show_way(way); read_table(); go(TABLE); } else { join(); store_new_clear(); new_object(); } }
        else if (p[B_X] && !kept) discard();
        break; }
    case SEND:
        if (p[B_A] || p[B_B]) { send_stop(); go(send_from ? OBJ : TABLE); send_from = 0; }
        break;
    case TABLE:
        if (T - drop_at < 4) {                           /* really? */
            if (p[B_X]) { store_drop(ids[sel]); nlog("object %d deleted", ids[sel]); read_table(); drop_at = -100; }
            else if (p[B_A] || p[B_B] || p[B_Y]) drop_at = -100;
            if (p[B_X] || p[B_A] || p[B_B] || p[B_Y]) break;
        }
        if (p[B_R1] && sel / PAGE < (nids - 1) / PAGE) { sel = (sel / PAGE + 1) * PAGE; drop_at = -100; }
        if (p[B_L1] && sel >= PAGE) { sel = (sel / PAGE - 1) * PAGE; drop_at = -100; }
        if (p[B_RIGHT] && sel < nids - 1) { sel++; drop_at = -100; }
        if (p[B_LEFT] && sel > 0) { sel--; drop_at = -100; }
        if (p[B_DOWN] && nids) { sel = sel + COLS < nids ? sel + COLS : nids - 1; drop_at = -100; }
        if (p[B_UP] && sel >= COLS) { sel -= COLS; drop_at = -100; }
        if (p[B_B]) { have_live = 0; go(CAM); }
        else if (p[B_A] && nids) { open_id = ids[sel]; if (begin(J_OPEN)) go(WAIT); }
        else if (p[B_Y] && nids) { send_front(0); if (send_start()) go(SEND); else say("The page couldn't start"); }          /* (without Wi-Fi it waits for it) */
        else if (p[B_X] && nids) drop_at = T;
        break;
    case WAIT:
        if (!ended && working) break;
        if (job == J_OPEN) {
            join();
            if (failed) { clear_all(); go(TABLE); say("This one can't be opened"); }
            else { way = open_way; kept = open_id; yaw = .5f; eye_start(yaw); spin_at = -100;
                static uint32_t big[BIG_W * BIG_H];       /* kept before 0.3.0: now it gets its larger picture too */
                if (!store_big(kept, big)) { show_thumb(big, BIG_W, BIG_H, TABLE_BG); store_put_big(kept, big); }
                go(OBJ); }
        } else discard();
        break;
    }
}
static void draw(void)
{
    char b[60];
    switch (mode) {
    case CAM: draw_camera(); break;
    case FORM:
        if (photo_at < 0) { show_live(shot); bar(SKIN[way].ground, NULL, "Stop"); break; }
        if (show_form(T - photo_at, ready_at < 0 ? -1 : T - ready_at)) { go(MAKE); }
        strip(way == PIECES && ready_at > 0 && T - ready_at > .9 ? px[(SH - BAR - 2) * SW + 4] : SKIN[way].ground);
        g_text(36, SH - BAR / 2 - g_text_h(F(MID)) / 2, F(MID), SKIN[way].ink, 1, "Forming");
        button(SW - 36 - button_w("Stop"), "B", "Stop");
        break;
    case MAKE:
        show_make(T - mode_at, part);
        if (way == PIECES) snprintf(b, sizeof(b), "%d%% wrapped in triangles", (int)(part * 100));
        else snprintf(b, sizeof(b), way == SLICE ? "Slice %d of %d" : "Layer %d of %d", (int)(part * thing.top / .2f), (int)(thing.top / .2f));
        head("Making the print file", b);
        bar(way == PIECES ? RGB(0x8fd6f7) : SKIN[way].ground, NULL, "Stop");
        break;
    case OBJ: draw_object(); break;
    case SEND: draw_send(); break;
    case TABLE: draw_table(); break;
    case WAIT:
        if (job == J_OPEN) { draw_table(); strip(TABLE_BG); centre(SW / 2, SH - BAR / 2 - g_text_h(F(MID)) / 2, F(MID), SKIN[way].ink, "One moment"); }
        else { strip(ground); centre(SW / 2, SH - BAR / 2 - g_text_h(F(MID)) / 2, F(MID), SKIN[way].ink, "Stopping"); }
        break;
    }
}

#ifdef FOSSIL_TEST
#include "test/pretend.h"
#endif

int main(void)
{
    signal(SIGINT, on_signal); signal(SIGTERM, on_signal); signal(SIGHUP, on_signal); signal(SIGPIPE, SIG_IGN);
    nlog_open("fossil-log.txt");
    nlog("FOSSIL %s", VERSION);
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK) != 0) { nlog("SDL_Init: %s", SDL_GetError()); return 1; }
    SDL_Window *win = SDL_CreateWindow("FOSSIL", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, SW, SH, SDL_WINDOW_FULLSCREEN_DESKTOP);
    if (!win) win = SDL_CreateWindow("FOSSIL", 0, 0, SW, SH, 0);
    if (!win) { nlog("window: %s", SDL_GetError()); return 1; }
    SDL_ShowCursor(SDL_DISABLE);
    SDL_DisableScreenSaver();
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    SDL_Texture *tex = ren ? SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, SW, SH) : NULL;
    if (!tex) { nlog("screen: %s", SDL_GetError()); return 1; }
    int w, h;
    SDL_GetRendererOutputSize(ren, &w, &h);
    SDL_Rect to = { 0, 0, w, h };
    if (w * 3 > h * 4) to.w = h * 4 / 3; else to.h = w * 3 / 4;
    to.x = (w - to.w) / 2; to.y = (h - to.h) / 2;
    nlog("video driver %s, screen %d x %d, %.0f MB free on the card", SDL_GetCurrentVideoDriver(), w, h, store_free_mb());
    in_start();
    snd_start();
    { FILE *f = fopen("settings.txt", "r"); int k = 0; if (f) { if (fscanf(f, "way = %d", &k) == 1 && k >= 0 && k < WAYS) way = cam_way = k; if (fscanf(f, " voice = %d", &k) == 1) voice = k == 1; fclose(f); } }
    show_way(way);
    store_new_clear();
    link_start();
    px = screen;
    if (!cam_start(SW, SH)) nlog("no memory for the camera");
    double freq = (double)SDL_GetPerformanceFrequency(), last = (double)SDL_GetPerformanceCounter() / freq, stat = last, busy = 0, slow = 0; int frames = 0;
    while (!stop) {
        T = (double)SDL_GetPerformanceCounter() / freq;
        float dt = (float)(T - last);
        last = T;
        if (dt > .1f) dt = .1f;
        SDL_Event e;
        while (SDL_PollEvent(&e)) { if (e.type == SDL_QUIT) stop = 1; else in_event(&e); }
#ifdef FOSSIL_TEST
        pretend_buttons();
#endif
        cam_want(mode == CAM, 0);
        cam_info(&ci);
        const uint8_t *c;
        int fresh = mode == CAM && cam_frame(&c);
        if (fresh) { for (int i = 0; i < SW * SH; i++) live[i] = 0xff000000u | (uint32_t)c[i * 4] << 16 | (uint32_t)c[i * 4 + 1] << 8 | c[i * 4 + 2]; have_live = 1; }
        if (!ci.live) have_live = 0;
        buttons(dt);
        /* nothing moves? Then nothing is drawn, and the Brick stays cool */
        static double sign_at; int sign = T - note_at < 4.2 || T - leave_at < 3.2, still = 0;
        if (sign) sign_at = T;
        if (T - sign_at < .3) { dirty = 1; moved = 1; }
        if (T - drop_at < 4.2) dirty = 1;
        px = screen;
        if (mode == CAM) still = !fresh && !dirty && have_live; else if (mode == TABLE || mode == WAIT) still = !dirty; else if (mode == OBJ) still = !moved && show_sharp() && T - spin_at > 3.3; 
        if (!still) {
            draw();
            if (T - note_at < 4 && note[0] && T - leave_at >= 3) { int l = g_text_w(F(MID), note); g_rect(SW / 2 - l / 2 - 30, 300, l + 60, 84, SKIN[way].ink, 1); centre(SW / 2, 342 - g_text_h(F(MID)) / 2, F(MID), way == SLICE ? SKIN[way].ground : SKIN[way].on, note); }
            if (T - leave_at < 3) { const char *s = mode == OBJ && !kept ? "MENU again to leave without keeping it" : "MENU again to leave"; int l = g_text_w(F(MID), s); g_rect(SW / 2 - l / 2 - 30, 300, l + 60, 84, SKIN[way].ink, 1); centre(SW / 2, 342 - g_text_h(F(MID)) / 2, F(MID), way == SLICE ? SKIN[way].ground : SKIN[way].on, s); }
            dirty = 0;
            SDL_UpdateTexture(tex, NULL, screen, SW * 4);
            SDL_RenderClear(ren);
            SDL_RenderCopy(ren, tex, NULL, &to);
            double t1 = (double)SDL_GetPerformanceCounter() / freq - T;
            busy += t1; if (t1 > slow) slow = t1;
            frames++;
            SDL_RenderPresent(ren);
        }
#ifdef FOSSIL_TEST
        pretend_shots();
#endif
        if (T - stat > 20) { if (frames) nlog("screen: %.0f a second, %.1f ms of work each, slowest %.0f ms", frames / (T - stat), busy * 1000 / frames, slow * 1000); stat = T; busy = slow = 0; frames = 0; }
        double pace = still ? 1 / 20. : 1 / 30., t2 = (double)SDL_GetPerformanceCounter() / freq;
        if (t2 - T < pace) SDL_Delay((Uint32)((pace - (t2 - T)) * 1000));
    }
    work.cancel = 1;
    send_stop();
    clear_all();
    if (!kept) store_new_clear();
    link_stop();
    cam_stop();
    snd_stop();
    in_stop();
    nlog("closed");
    nlog_close();
    SDL_Quit();
    return 0;
}
