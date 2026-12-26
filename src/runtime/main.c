/*
 * H.U.R.L. recomp - the host.
 *
 * The game's lifted code runs on pcrecomp's DOS/4GW host (runtime/dos32),
 * which answers DOS, DPMI, the BIOS, the VGA, the timer, the keyboard and the
 * mouse. This file is the window around it (pcrecomp's presenter,
 * runtime/present: F12 scaling, F11 fullscreen, F10 settings, the pad), the
 * frame dos32 composes, the keys and the mouse into it, the pace of the
 * game's loop, and the switches test runs use. sound.c is its music and effects.
 *
 * The game's drive C: is a data folder (default `data`) with HURL in it: the
 * disc's files, copied from `game\\HURL` (tools/unpack.py) the first time, and its saves.
 *
 *   hurl [--game DIR] [--data DIR] [--args A] [--headless]
 *          [--seconds S] [--watchdog S] [--shot S FILE]... [--keys "S:key,..."]
 *          [--mailbox FILE] [--log] [--mute] [--wav FILE] [--watch FILE] [--route FILE] [--fast] [--no-pace]
 *          [--scale MODE] [--look natural|vivid] [--fullscreen] [--windowed] [--classic] [--gdi] [--no-pad]
 *          [--sharp 1..4] [--wide] [--smooth]
 *
 * --keys presses a key (or does what a line of the mailbox does, "40:peek 421CD0 1") at S seconds: enter
 * space esc up down left right ctrl alt shift rshift tab f1..f10, 0..9, a..z; key+S holds it S seconds, +key
 * presses it and leaves it down, -key lets it up. --watchdog ends the process S seconds after its start,
 * whatever the game is doing. --fast runs on a clock of its own as fast as the machine can, headless and
 * silent: the same options give the same run.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "recomp_types.h"
#include "dos32.h"
#include "audio.h"
#include "sound.h"
#include "view.h"
#include "present/present.h"

extern const uint32_t recomp_image_base, recomp_image_size, recomp_image_stack, recomp_entry_va;
extern const uint8_t recomp_image[];

static dos32_config cfg;
static int headless, mute, no_pace;
static const char* wav;
static double seconds;
static volatile LONG exit_code;

/* ---- test runs ------------------------------------------------------------ */

typedef struct { double at; char what[MAX_PATH]; } due_t;
#define NSHOTS 2048
static due_t shots[NSHOTS], keys[1024];
static int nshots, nkeys, ishot, ikey, held_key;
static double release_at;
static double now_s(void);

/* The picture, taken on the game's thread when it is whole: a level's once a turn (hurl_turn), a menu's
 * or a film's 70 times a second (on_poll). */
#define PIC_W (426 * 4)
#define PIC_H (200 * 4)
static void watch(void);
static int command(const char* line, double t);
static void script_step(void);
static CRITICAL_SECTION pic_lock;
static uint32_t pic[PIC_W * PIC_H];
static int pic_w = 320, pic_h = 200, pic_ok;
static double pic_mouse = 1;       /* the game's pixels to one of the picture's */

static void take_picture(void) {
    int w, h;
    EnterCriticalSection(&pic_lock);
    if (dos32_frame(pic, PIC_W, PIC_H, &w, &h)) {
        pic_w = w; pic_h = h; pic_ok = 1; pic_mouse = 1;
    }
    LeaveCriticalSection(&pic_lock);
}

/* ---- the view with more pixels, wider, and between two steps (view.c) ------ */

/* Settings, all off at first; the F10 menu, hurl.ini or the command line. They change what is shown, never what the
 * game does: its own drawing runs every turn, and ours only reads its memory. */
static int sharp = 1, wide, smooth;
enum { VIEW_H = 159 };             /* the view's rows; under it are the gauges */
static view_turn step_a, step_b;   /* the last two turns */
static uint8_t raw_a[320 * VIEW_H], raw_b[320 * VIEW_H];     /* the game's own drawing of them, before it draws over it */
static int steps;                  /* turns in a row */
static uint32_t screen[320 * 240], colors[256];      /* the last turn's screen */
static uint8_t over[320 * 200];    /* 1: not the view: the gauges, a message, the hand */
static int over_ok;

/* A turn began: what of the last one's screen isn't the view. */
static void view_over(void) {
    int w, h, n = 0;
    over_ok = 0;
    if ((sharp == 1 && !wide && !smooth) || steps < 2 || !dos32_frame(screen, 320, 240, &w, &h) || w != 320 || h != 200) return;
    dos32_palette(colors);
    memset(over, 1, sizeof over);
    for (int i = 0; i < 320 * VIEW_H; i++) n += over[i] = screen[i] != colors[raw_a[i]];
    if (n > 320 * VIEW_H / 2) return;                /* the map, or a picture: as it is */
    for (int i = 321; i < 320 * (VIEW_H - 1) - 1; i++)       /* a pixel in there that matched by chance */
        if (!over[i] && over[i - 1] && over[i + 1] && over[i - 320] && over[i + 320]) over[i] = 1;
    over_ok = 1;
}

/* The picture `f` of the way from the last turn to this one. */
static void view_picture(float f) {
    static uint8_t view[PIC_W * PIC_H];
    int k = sharp, w = (wide ? 426 : 320) * k, h = 200 * k, left = (w - 320 * k) / 2;
    if (!over_ok) return;
    view_draw(view, w, h, k, 0, &step_a, &step_b, smooth ? f : 0);
    EnterCriticalSection(&pic_lock);
    for (int y = 0; y < h; y++) {
        uint32_t* to = pic + y * w;
        const uint8_t* v = view + y * w;
        for (int x = 0; x < w; x++) to[x] = colors[v[x]];
        for (int x = 0, i = y / k * 320; x < 320; x++, i++)
            if (over[i]) for (int c = 0; c < k; c++) to[left + x * k + c] = screen[i];
    }
    pic_w = w; pic_h = h; pic_ok = 1; pic_mouse = 1.0 / k;
    LeaveCriticalSection(&pic_lock);
}

static int key_code(const char* k) {
    static const struct { const char* n; int sc; } t[] = {
        {"enter",0x1C},{"space",0x39},{"esc",0x01},{"up",0xE048},{"down",0xE050},
        {"left",0xE04B},{"right",0xE04D},{"ctrl",0x1D},{"alt",0x38},{"shift",0x2A},{"rshift",0x36},
        {"tab",0x0F},{"y",0x15},{"n",0x31},{"f1",0x3B},{"f2",0x3C},{"f3",0x3D},{"f4",0x3E},
        {"f5",0x3F},{"f6",0x40},{"f7",0x41},{"f8",0x42},{"f9",0x43},{"f10",0x44}};
    for (unsigned i = 0; i < sizeof t / sizeof t[0]; i++) if (!_stricmp(k, t[i].n)) return t[i].sc;
    if (k[0] == '0' && k[1] == 'x') return (int)strtol(k, NULL, 16);   /* a raw scancode */
    if (k[0] >= '1' && k[0] <= '9' && !k[1]) return 0x02 + (k[0] - '1');
    if (k[0] == '0' && !k[1]) return 0x0B;
    if (k[0] && !k[1]) {
        static const char row[] = "qwertyuiop\0\0\0\0asdfghjkl\0\0\0\0\0zxcvbnm";
        const char* p = memchr(row, k[0] | 0x20, sizeof row);
        if (p) return 0x10 + (int)(p - row);
    }
    return 0;
}

static void write_bmp(const char* path) {
    int w, h;
    static uint32_t frame[PIC_W * PIC_H];
    if (!pic_ok) { printf("[shot] no graphics mode yet (mode %02X)\n", dos32_video_mode()); return; }
    EnterCriticalSection(&pic_lock);
    memcpy(frame, pic, sizeof frame); w = pic_w; h = pic_h;
    LeaveCriticalSection(&pic_lock);
    FILE* f = fopen(path, "wb");
    if (!f) return;
    uint32_t stride = ((uint32_t)w * 3 + 3) & ~3u, size = stride * h;
    BITMAPINFOHEADER bh = { sizeof bh, w, h, 1, 24, BI_RGB };
    BITMAPFILEHEADER fh = { 0x4D42, sizeof fh + sizeof bh + size, 0, 0, sizeof fh + sizeof bh };
    fwrite(&fh, sizeof fh, 1, f);
    fwrite(&bh, sizeof bh, 1, f);
    uint8_t* row = calloc(1, stride);
    for (int y = h - 1; y >= 0; y--) {
        for (int x = 0; x < w; x++) {
            uint32_t p = frame[y * w + x];
            row[x * 3] = (uint8_t)p; row[x * 3 + 1] = (uint8_t)(p >> 8); row[x * 3 + 2] = (uint8_t)(p >> 16);
        }
        fwrite(row, stride, 1, f);
    }
    free(row);
    fclose(f);
    printf("[shot] %dx%d mode %02X -> %s\n", w, h, dos32_video_mode(), path);
}

/* Test runs: what is due, on a thread of its own (the game waits for long stretches without
 * touching the retrace, so nothing it does can be the clock). */
static LARGE_INTEGER qpf, qp0;
static double now_s(void) {
    LARGE_INTEGER t;
    if (dos32_virtual_clock) return dos32_time();
    QueryPerformanceCounter(&t);
    return (double)(t.QuadPart - qp0.QuadPart) / qpf.QuadPart;
}

/* --mailbox FILE: lines dropped into FILE while the game runs are done as they
 * arrive, 0.4 s apart: a key as in --keys, or a command (command(), below). The
 * file is deleted when read. Drives a headless run step by step. */
static char mailbox[MAX_PATH];

#define G32(va) (*(int32_t*)dos32_mem(va))

/* --watch FILE: a line per turn of the game's loop: seconds, its 54.6 Hz tick count, then the player's
 * x, y and angle, the level, his dirt and his money; with --fast, every 64th turn, a sum of all the
 * game's memory: two runs that did the same have the same file. */
static FILE* watching;
static void watch(void) {
    if (!watching) return;
    uint32_t ae = (uint32_t)G32(0x421CFC);
    fprintf(watching, "%.4f %d %d %d %d %d %d %d", now_s(), G32(0x421CD0), G32(ae + 0xD43A) >> 16, G32(ae + 0xD43C) >> 16,
            G32(ae + 0xD43E) >> 16, *(int16_t*)dos32_mem(0x421D10), *(int16_t*)dos32_mem(0x421E7A), *(int16_t*)dos32_mem(0x421D28));
    static int turns;
    if (dos32_virtual_clock && ++turns % 64 == 0) {      /* all of the machine's memory in one number */
        uint64_t h = 14695981039346656037u;
        for (uint32_t a = 0; a < 0x05000000; a += 8) h = (h ^ *(uint64_t*)dos32_mem(a)) * 1099511628211u;
        fprintf(watching, " %016llx", (unsigned long long)h);
    }
    fputc('\n', watching);
}

/* --route FILE: walks a level for a test run, one line at a time: "go X Y" (a map cell of 64 units, or as near as
 * it gets), "to X Y" (there by the shortest way through the level's own map, doors and all, round what stands in it
 * and wide of the animals, throwing at one in front, and by way of a raincoat, an umbrella or a towel when dirty),
 * "into X Y" (until a machine's menu or the exit's pictures take over), "look X Y" (turn to it), "clean N"
 * (face object N and throw until it is clean), "key NAME S" (held S seconds), "wait S" and "cmd LINE" (as in --keys).
 * The routes are in tests/. */
static struct { char op[8]; int a, b; char arg[MAX_PATH]; } route[128];
static int nroute, iroute;
static double turned = -1;         /* when the game's loop last came round */
static double route_wait;
static int32_t near_angle(double dx, double dy, int32_t face) {      /* how far to turn, -900..900: a circle is 1800 */
    int32_t d = (int32_t)(atan2(dy, dx) * 900 / 3.14159265358979) - face;
    while (d > 900) d -= 1800;
    while (d < -900) d += 1800;
    return d;
}
/* The next step of the shortest way to cell tx,ty: the cell a straight walk from here ends in, and whether a closed
 * door is on the first edge. Its length, two to a cell and more for what is in the way; 0 when there is none. A locked door only when there is no other, or never. */
static uint8_t in_the_way[4096];       /* where it got stuck */
static int way(int x, int y, int tx, int ty, int locked, int* ex, int* ey, int* door) {
    static const int8_t DX[4] = { 1, -1, 0, 0 }, DY[4] = { 0, 0, 1, -1 };
    static int32_t cost[4096]; static int8_t to[4096]; static uint8_t add[4096], done[4096];
    uint32_t ae = (uint32_t)G32(0x421CFC), wx = (uint32_t)G32(0x430EBC), wy = (uint32_t)G32(0x430E70);
    memcpy(add, in_the_way, sizeof add);
    for (int k = 1; k < 255; k++) {
        uint32_t o = (uint32_t)G32(ae + 0xE464 + 4 * k);
        if (!o || !*dos32_mem(o)) continue;
        int kind = *dos32_mem(o + 0xB), c = (G32(o + 5) >> 22) * 64 + (G32(o + 3) >> 22), solid = !(*dos32_mem(o + 2) & 0x80);
        if (c < 65 || c > 4030) continue;
        if ((kind >= 1 && kind <= 4) || kind == 14) for (int d = -1; d <= 1; d++) for (int e = -1; e <= 1; e++) { int q = c + d * 64 + e; if (add[q] < 40) add[q] += d || e ? 2 : 8; }
        else if (solid) add[c] = 200;
    }
    for (int k = 0; k < 4096; k++) cost[k] = 1 << 30;
    memset(done, 0, sizeof done);
    cost[ty * 64 + tx] = 0;                          /* from the end, so every cell knows its next */
    for (;;) {
        int c = -1;
        for (int k = 0; k < 4096; k++) if (!done[k] && cost[k] < 1 << 30 && (c < 0 || cost[k] < cost[c])) c = k;     /* ponytail: no heap, 4096 cells once a cell */
        if (c < 0) return 0;
        if (c == y * 64 + x) break;
        done[c] = 1;
        for (int k = 0; k < 4; k++) {                /* the cell n, from which DX,DY leads to c */
            int cx = c & 63, cy = c >> 6, nx = cx - DX[k], ny = cy - DY[k];
            if (nx < 0 || ny < 0 || nx > 63 || ny > 63) continue;
            int word = DX[k] ? *(uint16_t*)dos32_mem(wx + 2 * (cy * 64 + (DX[k] > 0 ? cx : nx))) : *(uint16_t*)dos32_mem(wy + 2 * ((DY[k] > 0 ? cy : ny) * 64 + cx));
            if (word && (!(word & 0x3300) || (word & 0x4000 && !locked))) continue;
            int n = ny * 64 + nx, more = cost[c] + 2 + add[c] + (word & 0x4000 ? 60 : word & 0x3000 ? 3 : 0) + (to[c] != k && cost[c]);
            if (more < cost[n]) { cost[n] = more; to[n] = (int8_t)k; }
        }
    }
    int k = to[y * 64 + x], cx = x, cy = y;
    *door = -1;
    while ((cx != tx || cy != ty) && to[cy * 64 + cx] == k) {
        int nx = cx + DX[k], ny = cy + DY[k];
        int word = DX[k] ? *(uint16_t*)dos32_mem(wx + 2 * (cy * 64 + (DX[k] > 0 ? nx : cx))) : *(uint16_t*)dos32_mem(wy + 2 * ((DY[k] > 0 ? ny : cy) * 64 + cx));
        if (word & 0x3000) { if (cx == x && cy == y) { *door = k; cx = nx; cy = ny; } break; }
        cx = nx; cy = ny;
    }
    *ex = cx; *ey = cy;
    return 1 + cost[y * 64 + x];
}
static void route_step(void) {
    static const int KEY[6] = { 0xE04B, 0xE04D, 0xE048, 0x38, 0xE050, 0x39 };      /* left, right, up, Alt: throw, down, Space: open */
    static int held[6], been, stuck, still, lx, ly, lface, side;
    int want[6] = { 0 };
    double t = now_s();
    uint32_t ae = (uint32_t)G32(0x421CFC);
    int x = G32(ae + 0xD43A) >> 16, y = G32(ae + 0xD43C) >> 16, face = G32(ae + 0xD43E) >> 16;
    int speed = abs(x - lx) + abs(y - ly);
    if (iroute < nroute && t >= route_wait) {
        int done = 0;
        if (!strcmp(route[iroute].op, "wait")) { route_wait = t + atof(route[iroute].arg); done = 1; }
        else if (!strcmp(route[iroute].op, "cmd")) { command(route[iroute].arg, t); done = 1; }
        else if (!strcmp(route[iroute].op, "key")) {
            char name[16] = ""; double hold = 0.15;
            sscanf(route[iroute].arg, "%15s %lf", name, &hold);
            int sc = key_code(name);
            dos32_key(sc, 1); held_key = sc; release_at = t + hold; route_wait = release_at + 0.4; done = 1;
        } else if (t > turned + 0.2) done = !strcmp(route[iroute].op, "into");
        else if (!strcmp(route[iroute].op, "to")) {
            static int cell, near_it, throwing, beat, ex, ey, door, ok, aim, aside, knock, least, loose, line = -1;
            int cx = x >> 6, cy = y >> 6, tx = route[iroute].a, ty = route[iroute].b, dirt = *(int16_t*)dos32_mem(0x421E7A), foe = 0, px, py, ax = 0, ay = 0, a, b, c, d;
            static double again, since;
            double best = 1e9;
            if (dirt >= 40) for (int k = 16; k < 22; k++) {          /* what cleans: 16 to 21 in every level's list */
                uint32_t o = (uint32_t)G32(ae + 0xE464 + 4 * k);
                if (!o || !*dos32_mem(o)) continue;
                int qx = G32(o + 3) >> 22, qy = G32(o + 5) >> 22;
                d = way(cx, cy, qx, qy, 0, &a, &b, &c);
                if (d && d < (*dos32_mem(o + 0xB) == 10 ? 30 : best)) { best = d; tx = qx; ty = qy; }      /* a towel is not much */
            }
            if (cell != cy * 64 + cx || ++beat % 16 == 0) { cell = cy * 64 + cx; ok = way(cx, cy, tx, ty, 1, &ex, &ey, &door); }
            if (ok < least || t > since + 5 || line != iroute) {        /* no nearer in five seconds: the other way of going */
                loose = line == iroute && ok >= least && !loose;
                least = ok; since = t; line = iroute;
            }
            if (cx == route[iroute].a && cy == route[iroute].b) done = 1;
            else if (!ok) { printf("[route] %.1fs line %d: no way from %d,%d to %d,%d\n", t, iroute + 1, cx, cy, tx, ty); done = 1; }
            else {
                px = ex * 64 + 32; py = ey * 64 + 32; aside = 0;
                if (door >= 0) {                                     /* one tap of a key is a cell and more: straight on, near its middle */
                    int off = ex != cx ? y - cy * 64 - 32 : x - cx * 64 - 32;
                    off = off > 16 ? 16 : off < -16 ? -16 : off;
                    if (ex != cx) py += off; else px += off;
                } else if (loose) ;
                else if (ex != cx && abs(y - cy * 64 - 32) > 14) { aside = 1; px = cx * 64 + 32 + (ex > cx ? 12 : -12); py = cy * 64 + 32; }       /* to the middle of the way first */
                else if (ey != cy && abs(x - cx * 64 - 32) > 14) { aside = 1; py = cy * 64 + 32 + (ey > cy ? 12 : -12); px = cx * 64 + 32; }
                best = 260; aim = 0;
                for (int k = 1; k < 255; k++) {                      /* an animal, close */
                    uint32_t o = (uint32_t)G32(ae + 0xE464 + 4 * k);
                    if (!o || !*dos32_mem(o)) continue;
                    int kind = *dos32_mem(o + 0xB), fx = G32(o + 3) >> 16, fy = G32(o + 5) >> 16;
                    double off = hypot(fx - x, fy - y);
                    if (kind != 1 && *(int16_t*)dos32_mem(0x421F9F + 5 * k) <= 0) continue;     /* washed; a pig never is */
                    if (((kind >= 1 && kind <= 4) || kind == 14) && off < best) { best = off; ax = fx >> 6; ay = fy >> 6; aim = near_angle(fx - x, fy - y, face); foe = 1; }
                }
                int turn = near_angle(px - x, py - y, face), dist = abs(px - x) + abs(py - y);
                if (near_it > 0) near_it--;
                else if (foe && best < 200 && t > again && !knock && *dos32_mem(0x4235D0) + *dos32_mem(0x4235D1) &&
                         (d = way(cx, cy, ax, ay, 0, &a, &b, &c)) && d < 40) near_it = 14, again = t + 2.5;
                if (!foe) near_it = 0;
                if (near_it) turn = aim;                             /* it comes too close: at it */
                want[0] = turn < -24; want[1] = turn > 24;
                want[2] = !near_it && abs(turn) < (dist < 100 ? 50 : 100) && dist > speed * 2;
                if (door >= 0 && !aside && dist < 80 && abs(turn) < 60) { want[2] = dist > 66 || knock > 14; want[5] = knock < 3; knock = (knock + 1) % 44; }     /* it takes its time to open */
                else knock = 0;
                want[3] = foe && abs(aim) < 40 && best < 240 && ++throwing % 6 < 2;
                still = x == lx && y == ly && want[2] && (!knock || knock > 26) ? still + 1 : near_it ? still : 0;
                if (still > 8) {
                    still = 0; side = 10; ++stuck;
                    if (in_the_way[ey * 64 + ex] < 100) in_the_way[(cy + (ey > cy) - (ey < cy)) * 64 + cx + (ex > cx) - (ex < cx)] += 8;
                    printf("[route] %.1fs stuck at %d,%d on line %d%s\n", t, x, y, iroute + 1, foe ? ", an animal" : "");
                }
                if (side) { want[4] = side > 5; want[2] = 0; want[stuck & 1] = side < 7; want[!(stuck & 1)] = 0; side--; }
            }
        }
        else {
            int go = *route[iroute].op == 'g' || *route[iroute].op == 'i', tx = route[iroute].a * 64 + 32, ty = route[iroute].b * 64 + 32;
            uint32_t o = 0;
            if (!strcmp(route[iroute].op, "clean")) {
                o = (uint32_t)G32(ae + 0xE464 + 4 * route[iroute].a);
                tx = G32(o + 3) >> 16; ty = G32(o + 5) >> 16;
                done = *(int16_t*)dos32_mem(0x421F9F + 5 * route[iroute].a) <= 0;      /* its dirt; a pig has none, and only runs */
            } else {
                been |= x >> 6 == tx >> 6 && y >> 6 == ty >> 6;         /* what lies there is picked up */
                done = *route[iroute].op == 'g' && been && abs(tx - x) < 48 && abs(ty - y) < 48 && speed < 16;
            }
            int turn = near_angle(tx - x, ty - y, face), dist = abs(tx - x) + abs(ty - y);
            static int said = -1;
            if (said != iroute) { said = iroute; printf("[route] %.1fs line %d: from %d,%d to %d,%d, turn %d\n", t, iroute + 1, x, y, tx, ty, turn); }
            if (!go && !o) done = abs(turn) < 24 && face == lface;
            if (!done) {
                want[0] = turn < -24; want[1] = turn > 24;
                want[2] = go ? abs(turn) < (dist < 150 ? 60 : 120) && (*route[iroute].op == 'i' || dist > speed * 2) :     /* it slides on */
                          o && abs(turn) < 60 && dist > 200;
                want[3] = o && abs(turn) < 40 && dist < 400 && !held[3];
                want[4] = o && dist < 130;
                if (*route[iroute].op == 'g' && dist < 150 && abs(turn) > 780) { want[0] = want[1] = 0; want[4] = 1; }    /* past it: back */
                still = x == lx && y == ly && (want[2] || want[4]) ? still + 1 : 0;
                if (still > 15) { side = 12; still = 0; if (route[iroute].op[0] == 'g' && ++stuck > 5) done = 1; printf("[route] %.1fs stuck at %d,%d on line %d\n", t, x, y, iroute + 1); }
                if (side) { want[stuck & 1] = side > 6; want[!(stuck & 1)] = 0; want[2] = side <= 9; want[4] = 0; want[5] = side == 11; want[3] = side == 12; side--; }     /* a door, an animal, or round it */
            }
        }
        if (done) { printf("[route] %.1fs line %d done: %s %s at %d,%d\n", t, iroute + 1, route[iroute].op, route[iroute].arg, x, y); iroute++; been = stuck = still = side = 0; }
    }
    lx = x; ly = y; lface = face;
    for (int k = 0; k < 6; k++) if (want[k] != held[k]) dos32_key(KEY[k], held[k] = want[k]);
}
static void read_route(const char* path) {
    char line[MAX_PATH];
    FILE* f = fopen(path, "r");
    if (!f) { printf("[route] no %s\n", path); return; }
    while (nroute < 128 && fgets(line, sizeof line, f)) {
        if (sscanf(line, "%7s %259[^\r\n]", route[nroute].op, route[nroute].arg) != 2 || line[0] == '#') continue;
        sscanf(route[nroute].arg, "%d %d", &route[nroute].a, &route[nroute].b);
        nroute++;
    }
    fclose(f);
}

/* The game's loop, once a turn (run_lift.py, OVERRIDES). It moves things on every third tick of its
 * 54.6 Hz timer but reads the keys at every turn, so how fast you turn depends on how fast the machine
 * draws. The PCs it names (a 386SX to a 25 MHz 486) drew less than one picture a step; here it is one. */
void hurl_turn(void (*lifted)(void)) {
    static int last;
    static double began, next, cost;                 /* this turn, as the timer has it; the next picture; what one takes */
    lifted();
    view_over();
    if (over_ok) { if (!smooth) view_picture(0); }
    else take_picture();           /* the last turn's, whole */
    turned = now_s();
    watch();
    if (nroute) route_step();
    while (!no_pace && (uint32_t)(G32(0x421CD0) - last) < 3 && !dos32_quit) {
        double t = now_s(), f = (t - began) / (3 / 54.6);
        if (over_ok && smooth && t >= next && (f < 0.05 || t + cost < began + 3 / 54.6)) {
            next = t + 1 / 60.0;
            view_picture(f < 0 ? 0 : f > 1 ? 1 : (float)f);
            cost = now_s() - t;
        } else if (!dos32_virtual_clock) Sleep(1);
        dos32_idle(dos32_virtual_clock ? 0.001 : 0);
    }
    last = G32(0x421CD0);
    began = now_s();
}

/* The engine's drawing of the view (0x40F44C), into a buffer the game draws over and then shows. */
static int same;
void hurl_view(void (*lifted)(void)) {
    static double last;
    double t = now_s();
    lifted();
    if (*(int16_t*)dos32_mem(0x474F2C) || *(int16_t*)dos32_mem(0x474F26) != 319 || t > last + 0.5) steps = 0;
    last = t;
    step_a = step_b;
    view_note(&step_b);
    if (!steps++) step_a = step_b;
    memcpy(raw_a, raw_b, sizeof raw_a);
    memcpy(raw_b, dos32_mem((uint32_t)G32(0x474ED0)), sizeof raw_b);
    if (same) {                 /* same: how much of the engine's view ours has, pixel for pixel, at its own size */
        static uint8_t ours[320 * 200];
        int n = 0;
        view_draw(ours, 320, 200, 1, 0, &step_b, &step_b, 0);
        for (int i = 0; i < 320 * VIEW_H; i++) n += ours[i] == raw_b[i];
        printf("[view] %.3fs the same as the engine's: %.1f%%\n", t, n * 100.0 / (320 * VIEW_H));
        same = 0;
    }
}

/* A line that is not a key. 0 when it is one. */
static int command(const char* line, double t) {
    if (!strncmp(line, "shot ", 5)) write_bmp(line + 5);
    else if (!strncmp(line, "burst ", 6)) {   /* burst N DT PREFIX: N shots DT s apart, PREFIX000.bmp.. */
        int n; double dt; char pre[MAX_PATH];
        if (sscanf(line + 6, "%d %lf %259s", &n, &dt, pre) == 3)
            for (int k = 0; k < n && nshots < NSHOTS; k++, nshots++) {
                shots[nshots].at = t + k * dt;
                snprintf(shots[nshots].what, MAX_PATH, "%s%03d.bmp", pre, k);
            }
    }
    else if (!strcmp(line, "quit")) dos32_quit = 1;
    else if (headless && !strncmp(line, "ptest ", 6)) present_test(line + 6);   /* the picture now, drawn at every scaling, into DIR; with a window its thread owns the device */
    else if (!strcmp(line, "vga")) dos32_vga_dump();
    else if (!strncmp(line, "dump ", 5)) {   /* dump FILE: the program's image and data as they are now */
        FILE* d = fopen(line + 5, "wb");
        if (d) { fwrite(dos32_mem(recomp_image_base), 1, recomp_image_size, d); fclose(d); printf("[dump] %.3fs %s\n", now_s(), line + 5); }
    }
    else if (!strcmp(line, "same")) same = 1;
    else if (!strncmp(line, "peek ", 5)) {   /* peek ADDR N: N guest dwords */
        unsigned a = 0, n = 1;
        sscanf(line + 5, "%x %u", &a, &n);
        printf("[peek] %.3fs %08X:", now_s(), a);
        for (unsigned k = 0; k < n && k < 64; k++) printf(" %08X", G32(a + 4 * k));
        printf("\n");
    }
    else if (!strncmp(line, "obj ", 4) && turned >= 0) {   /* obj N: an object of the level, as the game keeps it */
        uint32_t o = (uint32_t)G32(G32(0x421CFC) + 0xE464 + 4 * (atoi(line + 4) & 255));
        printf("[obj] %.3fs %s:", now_s(), line + 4);
        for (int k = 0; k < 48; k++) printf(" %02X", *(uint8_t*)dos32_mem(o + k));
        printf("\n");
    }
    else if (!strncmp(line, "poke ", 5)) {   /* poke ADDR V: one guest dword, to reach a level in a test */
        unsigned a, v;
        if (sscanf(line + 5, "%x %x", &a, &v) == 2) { G32(a) = (int32_t)v; printf("[poke] %.3fs %08X = %08X\n", now_s(), a, v); }
    }
    else if (!strcmp(line, "where")) {   /* the lifted function running, and code addresses on the stack */
        extern uint32_t g_cur_func, g_esp;
        printf("[where] in 0x%08X, esp 0x%08X:", g_cur_func, g_esp);
        for (int k = 0; k < 64; k++) {
            uint32_t v = *(uint32_t*)dos32_mem(g_esp + 4 * k);
            if (v >= recomp_image_base && v < recomp_image_base + 0x1E843) printf(" %08X", v);
        }
        printf("\n");
    }
    else return 0;
    return 1;
}
static void read_mailbox(double t) {
    char line[MAX_PATH], mine[MAX_PATH + 4];
    snprintf(mine, sizeof mine, "%s.in", mailbox);   /* taken by renaming it: the next one can't be lost */
    if (!MoveFileExA(mailbox, mine, MOVEFILE_REPLACE_EXISTING)) return;
    FILE* f = fopen(mine, "r");
    if (!f) return;
    double at = t;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (command(line, t)) {}
        else if (line[0] && nkeys < 1024) {
            keys[nkeys].at = at;
            strcpy(keys[nkeys++].what, line);
            at += 0.4;
        }
    }
    fclose(f);
    remove(mine);
}

static void script_step(void) {
    double t = now_s();
    static int tick;
    if (mailbox[0] && ++tick % 40 == 0) read_mailbox(t);
    for (int i = ishot; i < nshots; i++)             /* in any order: a burst and --shot overlap */
        if (shots[i].at >= 0 && t >= shots[i].at) { shots[i].at = -1; write_bmp(shots[i].what); }
    while (ishot < nshots && shots[ishot].at < 0) ishot++;
    if (held_key && t >= release_at) {
        dos32_key(held_key, 0);
        held_key = 0;
    }
    while (!held_key && ikey < nkeys && t >= keys[ikey].at) {
        if (keys[ikey].what[0] == '+' || keys[ikey].what[0] == '-') {   /* +key goes down and stays, -key comes up */
            int sc = key_code(keys[ikey].what + 1);
            printf("[keys] %.1fs %s\n", t, keys[ikey].what);
            if (sc) dos32_key(sc, keys[ikey].what[0] == '+');
            ikey++;
            continue;
        }
        if (command(keys[ikey].what, t)) { ikey++; continue; }
        char* hold = strchr(keys[ikey].what, '+');   /* key+S: hold it S seconds */
        double dur = hold ? (*hold = 0, atof(hold + 1)) : 0.15;
        int sc = key_code(keys[ikey].what);
        printf("[keys] %.1fs %s\n", t, keys[ikey].what);
        ikey++;
        if (sc) { dos32_key(sc, 1); held_key = sc; release_at = t + dur; }
    }
    if (seconds > 0 && t >= seconds && !dos32_quit) { printf("[hurl] %.0f s: done\n", seconds); dos32_quit = 1; }
}

static DWORD WINAPI script_thread(LPVOID p) {
    (void)p;
    for (;;) {
        script_step();
        double t = now_s();
        Sleep(5);
        /* This thread shares nothing with the game while it sleeps: the machine stood still, not the game. */
        if (now_s() - t > 0.25) printf("[host] %.3fs the machine stalled for %.2f s\n", t, now_s() - t);
    }
}

static int parse_due(const char* s, due_t* d, int n, int max) {
    while (s && *s && n < max) {
        char* end;
        d[n].at = strtod(s, &end);
        if (*end != ':') break;
        s = end + 1;
        int k = 0;
        while (*s && *s != ',' && k < MAX_PATH - 1) d[n].what[k++] = *s++;
        d[n].what[k] = 0;
        n++;
        if (*s == ',') s++;
    }
    return n;
}

/* The program's entry. */
void hurl_entry(void (*lifted)(void)) { sound_resident(); lifted(); }

static void hurl_mute(int on) { audio_master(on ? 0 : 127); }

/* What the host does as the program runs, on the program's thread: a picture 70 times a second for the
 * menus and films (which draw straight to the screen), the sound and the script on the test clock, and
 * rest for the PC's CPU in the loops that wait for a key. */
static void on_poll(void) {
    static double next;
    static int in;
    if (in) return;
    in = 1;
    if (dos32_virtual_clock) dos32_advance(1e-5);      /* the loop's turns since the last time, on a PC of the day */
    double t = now_s();
    if (t >= next) {
        next = t + 1 / 70.0;
        if (t > turned + 0.2) {       /* a level's pictures are taken when done, in hurl_turn */
            take_picture();
            if (iroute < nroute && turned >= 0) route_step();       /* a machine's menu, or the pause */
            if (!dos32_virtual_clock) Sleep(8);      /* the menus spin until a key comes */
        }
        if (dos32_virtual_clock) { sound_advance(t); script_step(); }
    }
    in = 0;
}

/* ---- the window: pcrecomp's presenter --------------------------------------- */

static int hurl_frame(present_frame* f) {
    static uint32_t shown[PIC_W * PIC_H];   /* the presenter draws from it after we return */
    EnterCriticalSection(&pic_lock);
    int w = pic_w, h = pic_h, ok = pic_ok;
    memcpy(shown, pic, (size_t)w * h * 4);
    LeaveCriticalSection(&pic_lock);
    memset(f, 0, sizeof *f);
    f->px = shown; f->w = w; f->h = h; f->bpp = 32;
    f->aspect_w = w * 5; f->aspect_h = h * 6;    /* 320x200 filled a 4:3 monitor; the wider view is as much wider */
    return ok;
}

static void hurl_mouse(double dx, double dy, int buttons) { dos32_mouse_move(dx * pic_mouse, dy * pic_mouse, buttons); }

/* The F10 menu's lines, kept in hurl.ini. */
enum { M_SHARP = 100, M_WIDE = 110, M_SMOOTH };
static void hurl_menu(void* m) {
    static const char* const NAMES[] = { "The game's own &pixels", "&2 x 2", "&3 x 3", "&4 x 4" };
    HMENU sub = CreatePopupMenu();
    for (int k = 1; k <= 4; k++) AppendMenuA(sub, MF_STRING | (sharp == k ? MF_CHECKED : 0), M_SHARP + k, NAMES[k - 1]);
    AppendMenuA(m, MF_POPUP, (UINT_PTR)sub, "S&harper view");
    AppendMenuA(m, MF_STRING | (wide ? MF_CHECKED : 0), M_WIDE, "&Wider view (16:9)");
    AppendMenuA(m, MF_STRING | (smooth ? MF_CHECKED : 0), M_SMOOTH, "S&mooth motion");
}
static void hurl_command(int id) {
    if (id == M_WIDE) wide = !wide;
    else if (id == M_SMOOTH) smooth = !smooth;
    else if (id > M_SHARP && id <= M_SHARP + 4) sharp = id - M_SHARP;
    present_ini_set_int(present_title.section, "sharp", sharp);
    present_ini_set_int(present_title.section, "wide", wide);
    present_ini_set_int(present_title.section, "smooth", smooth);
    if (id == M_WIDE && !g_present.fullscreen) {     /* the window follows the picture */
        int w, h;
        present_client(&w, &h);
        present_resize(h * (wide ? 16 : 12) / 9, h);
    }
}

#define PAD_KEYS "; H.U.R.L.'s Xbox controller (pcrecomp's mapper): each input presses a key.\r\n" \
    "stick_up = UPARROW\r\nstick_down = DOWNARROW\r\nstick_left = LEFTARROW\r\nstick_right = RIGHTARROW\r\n" \
    "dpad_up = UPARROW\r\ndpad_down = DOWNARROW\r\ndpad_left = LEFTARROW\r\ndpad_right = RIGHTARROW\r\n" \
    "rt = ALT\r\nlt = CTRL\r\na = ENTER\r\nx = SPACE\r\nb = SPACE\r\nlb = 1\r\nrb = 2\r\ny = 3\r\nstart = ESCAPE\r\nback = TAB\r\n"

present_hooks present_title = {
    .name = "H.U.R.L.",
    .ini = "hurl.ini",
    .section = "display",
    .frame = hurl_frame,
    .key = dos32_key,
    .mouse_move = hurl_mouse,
    .menu = hurl_menu,
    .command = hurl_command,
    .mute = hurl_mute,
};

static DWORD WINAPI watchdog(LPVOID s) {
    Sleep((DWORD)(uintptr_t)s * 1000);
    printf("[hurl] watchdog\n");
    TerminateProcess(GetCurrentProcess(), 124);
    return 0;
}

static DWORD WINAPI game_thread(LPVOID p) {
    (void)p;
    exit_code = dos32_run(&cfg);
    printf("[hurl] exited (%ld)\n", exit_code);
    if (!headless) present_close();
    return 0;
}

int main(int argc, char** argv) {
    const char* game = "game";
    const char* data = "data";
    const char* args = "";
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);   /* the presenter's lines, in order, in a redirected log */
    present_load_settings();             /* hurl.ini; the options below override it */
    sharp = present_ini_int("display", "sharp", 1);
    wide = present_ini_int("display", "wide", 0) != 0;
    smooth = present_ini_int("display", "smooth", 0) != 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--headless")) headless = 1;
        else if (!strcmp(argv[i], "--classic")) {      /* the monitor's plain pixels, whatever the ini says */
            present_title.section = "classic";     /* what is changed here is saved there: the player's settings stay */
            char* v[] = { argv[0], "--scale", "nearest", "--look", "natural" };
            for (int k = 1; k < 5; k++) present_arg(5, v, &k);
            sharp = 1; wide = smooth = 0;
        }
        else if (!strcmp(argv[i], "--sharp") && i + 1 < argc) sharp = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--wide")) wide = 1;
        else if (!strcmp(argv[i], "--smooth")) smooth = 1;
        else if (present_arg(argc, argv, &i)) {}   /* --scale, --fullscreen, --gdi... */
        else if (!strcmp(argv[i], "--log")) cfg.log = 1;
        else if (!strcmp(argv[i], "--mute")) mute = 1;
        else if (!strcmp(argv[i], "--no-pace")) no_pace = 1;
        else if (!strcmp(argv[i], "--fast")) dos32_virtual_clock = headless = 1;
        else if (!strcmp(argv[i], "--watch") && i + 1 < argc) watching = fopen(argv[++i], "w");
        else if (!strcmp(argv[i], "--route") && i + 1 < argc) read_route(argv[++i]);
        else if (!strcmp(argv[i], "--wav") && i + 1 < argc) wav = argv[++i];
        else if (!strcmp(argv[i], "--game") && i + 1 < argc) game = argv[++i];
        else if (!strcmp(argv[i], "--data") && i + 1 < argc) data = argv[++i];
        else if (!strcmp(argv[i], "--args") && i + 1 < argc) args = argv[++i];
        else if (!strcmp(argv[i], "--watchdog") && i + 1 < argc)
            CloseHandle(CreateThread(NULL, 0, watchdog, (LPVOID)(uintptr_t)atoi(argv[++i]), 0, NULL));
        else if (!strcmp(argv[i], "--seconds") && i + 1 < argc) seconds = atof(argv[++i]);
        else if (!strcmp(argv[i], "--shot") && i + 2 < argc && nshots < NSHOTS) {
            shots[nshots].at = atof(argv[++i]);
            GetFullPathNameA(argv[++i], MAX_PATH, shots[nshots++].what, NULL);
        } else if (!strcmp(argv[i], "--keys") && i + 1 < argc) nkeys = parse_due(argv[++i], keys, nkeys, 1024);
        else if (!strcmp(argv[i], "--mailbox") && i + 1 < argc) GetFullPathNameA(argv[++i], MAX_PATH, mailbox, NULL);
        else {
            printf("usage: hurl [--game DIR] [--data DIR] [--args A] [--headless] [--seconds S] [--watchdog S]\n"
                   "       [--shot S FILE] [--keys \"S:key,...\"] [--mailbox FILE] [--log] [--mute] [--wav FILE] [--watch FILE] [--route FILE] [--fast] [--no-pace]\n"
                   "       [--scale MODE] [--look natural|vivid] [--fullscreen] [--windowed] [--classic] [--gdi] [--no-pad]\n"
                   "       [--sharp 1..4] [--wide] [--smooth]\n");
            return 1;
        }
    }
    if (sharp < 1 || sharp > 4) sharp = 1;
    if (wide) { present_title.shape_w = 16; present_title.shape_h = 9; }
    static char root[MAX_PATH], src[MAX_PATH], path[MAX_PATH + 20], from[MAX_PATH + 280], to[MAX_PATH + 280], tail[120];
    WIN32_FIND_DATAA fd;
    GetFullPathNameA(data, MAX_PATH, root, NULL);
    GetFullPathNameA(game, MAX_PATH, src, NULL);
    snprintf(path, sizeof path, "%s\\HURL\\H.EXE", src);
    if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) {
        printf("H.U.R.L. recomp: no %s. Run Setup.cmd, or tools\\unpack.py with your CD.\n", path);
        return 1;
    }
    CreateDirectoryA(root, NULL);
    snprintf(path, sizeof path, "%s\\HURL", root);
    CreateDirectoryA(path, NULL);
    snprintf(from, sizeof from, "%s\\HURL\\*", src);
    HANDLE dir = FindFirstFileA(from, &fd);
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        snprintf(from, sizeof from, "%s\\HURL\\%s", src, fd.cFileName);
        snprintf(to, sizeof to, "%s\\%s", path, fd.cFileName);
        if (CopyFileA(from, to, TRUE)) SetFileAttributesA(to, FILE_ATTRIBUTE_NORMAL);
    } while (FindNextFileA(dir, &fd));
    FindClose(dir);
    snprintf(tail, sizeof tail, "-d C:\\HURL\\ %s", args);   /* HURL.BAT's: where INSTALL put the game's folder */
    cfg.root = root;
    cfg.cwd = "\\HURL";
    cfg.args = tail;
    cfg.progname = "C:\\HURL\\H.EXE";
    cfg.image = recomp_image;
    cfg.image_base = recomp_image_base;
    cfg.image_size = recomp_image_size;
    cfg.entry = recomp_entry_va;
    cfg.stack = recomp_image_stack;
    InitializeCriticalSection(&pic_lock);
    dos32_on_poll = on_poll;
    dos32_code_at = sound_code_at;
    QueryPerformanceFrequency(&qpf);
    QueryPerformanceCounter(&qp0);
    printf("H.U.R.L. recomp: %s as C:\\\n", root);

    if (getenv("PCRECOMP_MUTE") && atoi(getenv("PCRECOMP_MUTE"))) mute = 1;
    audio_init(headless || mute);        /* a sound device unless headless or muted */
    if (!dos32_virtual_clock) audio_pump(wav);                     /* without one, the mix at the clock's pace (and --wav) */

    if (!dos32_virtual_clock && (mailbox[0] || nkeys || nshots || seconds > 0)) CloseHandle(CreateThread(NULL, 0, script_thread, NULL, 0, NULL));
    HANDLE t = CreateThread(NULL, 256u << 20, game_thread, NULL, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
    if (headless) { WaitForSingleObject(t, INFINITE); return (int)exit_code; }
    present_pad_keys(PAD_KEYS);
    present_run();                       /* until the window closes, or the game ends */
    dos32_quit = 1;
    WaitForSingleObject(t, 5000);
    return (int)exit_code;
}
