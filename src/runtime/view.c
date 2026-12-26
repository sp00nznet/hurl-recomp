/*
 * The 3D view, drawn by the host from what the game holds in memory: its maps, bitmaps, doors and objects. The
 * game's own drawing (0x40F44C and what it calls) runs every turn all the same, since it also moves the doors;
 * this repeats its arithmetic with fractions, so there can be more columns and rows than 320 x 159 and the player
 * can stand between two of its steps. docs/bringup.md has the addresses.
 *
 * The engine casts one ray per column, a fifth of a degree apart (so the columns are even in angle, not on a flat
 * screen), and draws a wall 64 units high as 64 * 256 / d rows, d its distance along the middle ray. It can also
 * shade by distance; every level of the game switches that off, so it is not done here.
 */
#include "view.h"
#include "dos32.h"
#include <math.h>
#include <string.h>

#define P(va)   ((uint8_t*)dos32_mem((uint32_t)(va)))
#define G32(va) (*(int32_t*)P(va))
#define G16(va) (*(int16_t*)P(va))
#define U16(va) (*(uint16_t*)P(va))
#define DEG(a)  ((a) * 3.14159265f / 900)
enum { DOORS = 0xE860, OBJECTS = 0xE464, SPRITES = 0xD030 };

void view_note(view_turn* v) {
    uint32_t ae = (uint32_t)G32(0x430EB4);
    memset(v, 0, sizeof *v);
    v->x = G16(ae + 0xD43C); v->y = G16(ae + 0xD43E); v->ang = G16(ae + 0xD440);
    v->slide_x = G16(0x4324EC); v->slide_y = G16(0x4324F0);
    for (int k = 0; k < 10; k++) {
        v->door_cell[k] = G16(ae + DOORS + 12 * k);
        v->door[k] = *P(ae + DOORS + 12 * k + 8);
    }
    for (int k = 0; k < 255; k++) {
        uint32_t o = (uint32_t)G32(ae + OBJECTS + 4 * k);
        if (!o || !*P(o)) continue;
        v->obj[k].rec = o; v->obj[k].x = G16(o + 5); v->obj[k].y = G16(o + 7);
    }
}

/* Between two turns; what jumped (a level's start, a warp) is not drawn on its way. */
static float mix(float a, float b, float f, float most) { return fabsf(b - a) > most ? b : a + (b - a) * f; }
static float mix_angle(float a, float b, float f) {
    float d = b - a;
    if (d > 900) d -= 1800;
    if (d < -900) d += 1800;
    return a + d * f;
}

typedef struct { float d; int u; uint32_t bits; int word; uint32_t above; int masked; } slice;
enum { SLICES = 24 };
typedef struct { float d, first, last, step; uint32_t bits; } sprite;      /* screen columns, and bitmap columns to one */

static view_turn now;
static uint32_t WX, WY, BITS, HX, HY;

static int door_at(int cell) {
    for (int k = 0; k < 10; k++) if (G16(G32(0x430EB4) + DOORS + 12 * k) == cell || G16(G32(0x430EB4) + DOORS + 12 * k + 2) == cell) return k;
    return -1;
}

/* One side of the grid's lines met by a ray: axis 0 the lines of equal x, 1 of equal y. *n counts lines already
 * passed. Returns the length along the ray, or a huge one, and what was hit. */
static float cast(int axis, float px, float py, float dx, float dy, int* n, slice* s) {
    float p = axis ? py : px, q = axis ? px : py, dp = axis ? dy : dx, dq = axis ? dx : dy;
    if (fabsf(dp) < 1e-5f) return 1e9f;
    int first = ((int)p >> 6) + (dp > 0), way = dp > 0 ? 1 : -1;
    for (;; ++*n) {
        int k = first + *n * way;
        float at = (float)(k * 64), len = (at - p) / dp, side = q + len * dq;
        if (k < 0 || k > 63 || side < 0 || side >= 4096) return 1e9f;
        int c = axis ? k * 64 + ((int)side >> 6) : ((int)side & ~63) + k, word = U16((axis ? WY : WX) + 2 * c);
        if (!word) continue;
        float off = word & 0x3000 ? 32.f * way : word & 0x8000 ? (axis ? now.slide_y : now.slide_x) : 0;
        if (off) {               /* set back in its cell: still in it there? */
            int cell = (int)side >> 6;
            len += off / dp; side += off / dp * dq;
            if ((int)floorf(side / 64) != cell) continue;
        }
        int u = (int)side & 63, flip = axis ? at + off > py : at + off < px;
        if (flip) u = 63 - u;
        int door = word & 0x3000 ? door_at(c) : -1;
        if (door >= 0) {
            float open = now.door[door];
            if (word & 0x2000) {
                u += (int)((axis ? at < py : at > px) ? -open : open);
                if (u < 0 || u > 63) continue;
            } else if (u < 32) { u += (int)open; if (u > 31) continue; }
            else { u -= (int)open; if (u < 32) continue; }
        }
        s->u = u; s->word = word; s->above = word & 0x400 ? (uint32_t)G32((axis ? HY : HX) + 4 * c) : 0;
        s->bits = (uint32_t)G32(BITS + 4 * (word & 255));
        s->masked = word & 0x800;
        ++*n;
        return len;
    }
}

static int find_sprites(sprite* out, float px, float py, float ang, float half, uint32_t ae) {
    int n = 0;
    for (int k = 0; k < 255; k++) {
        uint32_t o = now.obj[k].rec;
        if (!o) continue;
        float dx = now.obj[k].x - px, dy = now.obj[k].y - py, dist = sqrtf(dx * dx + dy * dy);
        if (dist < 1 || dist > 2037) continue;
        float bear = atan2f(dy, dx) * 900 / 3.14159265f, col = mix_angle(ang, bear, 1) - ang + 10;     /* the engine's: 170 columns from the left, not 160 */
        float wide = (float)G16(0x4314C2 + 2 * (int)dist);
        if (wide > 300) continue;
        if (wide > 6) wide = wide + ((float)G16(0x4314C2 + 2 * ((int)dist + 1)) - wide) * (dist - (int)dist);
        if (wide < 6) wide = 6;
        if (col + wide < -half || col - wide > half) continue;
        int frame = *P(o + 0x18);
        if (*P(o + 1) & 0x10 && G16(o + 0x14)) {           /* it has sides */
            int views = G16(o + 0x12), one = G16(o + 0x14);
            int v = ((int)(bear < 0 ? bear + 1800 : bear)) / one - G16(o + 3) / one + views / 2;
            if (v >= views) v -= views;
            if (v < 0) v += views;
            frame += v * G16(o + 0x16);
        }
        uint32_t bits = (uint32_t)G32(ae + SPRITES + 4 * *P(G32(o + 0xE) + frame));
        if (!bits) continue;
        sprite s = { dist, col - wide, col + wide, (float)G32(G32(0x430DC4) + 4 * (int)dist) / 65536, bits };
        int at = n++;
        while (at && out[at - 1].d < s.d) { out[at] = out[at - 1]; at--; }      /* the far ones first */
        out[at] = s;
    }
    return n;
}

void view_draw(uint8_t* out, int w, int h, int scale, int top, const view_turn* a, const view_turn* b, float f) {
    uint32_t ae = (uint32_t)G32(0x430EB4);
    WX = (uint32_t)G32(0x430EBC); WY = (uint32_t)G32(0x430E70); BITS = (uint32_t)G32(0x430D84);
    HX = (uint32_t)G32(0x474ED8); HY = (uint32_t)G32(0x474EDC);
    now = *b;
    now.x = mix(a->x, b->x, f, 100); now.y = mix(a->y, b->y, f, 100); now.ang = mix_angle(a->ang, b->ang, f);
    now.slide_x = mix(a->slide_x, b->slide_x, f, 40); now.slide_y = mix(a->slide_y, b->slide_y, f, 40);
    for (int k = 0; k < 10; k++) if (a->door_cell[k] == b->door_cell[k]) now.door[k] = mix(a->door[k], b->door[k], f, 40);
    for (int k = 0; k < 255; k++) if (a->obj[k].rec == b->obj[k].rec && b->obj[k].rec) {
        now.obj[k].x = mix(a->obj[k].x, b->obj[k].x, f, 100); now.obj[k].y = mix(a->obj[k].y, b->obj[k].y, f, 100);
    }
    float px = now.x + 0.5f, py = now.y + 0.5f, half = w * 0.5f / scale;
    static sprite sp[255];
    int nsp = find_sprites(sp, px, py, now.ang, half, ae);
    int eye = G16(0x4214F2), flags = U16(ae + 0xE45F);
    int middle = (U16(0x474F24) >> 1);                          /* the horizon's row in the view */
    float y0 = (float)((top + middle + 1) * scale);
    float sky0 = now.ang - 160;                                 /* the sky goes on from the view's left column */
    if (sky0 < 0) sky0 += 1800;
    if (sky0 >= 1800) sky0 -= 1800;
    sky0 = fmodf(sky0, 640) + 160;
    for (int x = 0; x < w; x++) {
        float col = (x + 0.5f) / scale - half - 0.5f, ang = now.ang + col, dx = cosf(DEG(ang)), dy = sinf(DEG(ang)), flat = cosf(DEG(col));
        slice s[SLICES];
        int n = 0, nx = 0, ny = 0;
        slice sx = { 0 }, sy = { 0 };
        float lx = cast(0, px, py, dx, dy, &nx, &sx), ly = cast(1, px, py, dx, dy, &ny, &sy), limit = 1e9f;
        int tall = -1;                                          /* the last wall's number, once one hides the rest */
        while (n < SLICES && (lx < 1e9f || ly < 1e9f)) {
            int ax = ly < lx;
            slice c = ax ? sy : sx;
            c.d = (ax ? ly : lx) * flat;
            if (ax) ly = cast(1, px, py, dx, dy, &ny, &sy); else lx = cast(0, px, py, dx, dy, &nx, &sx);
            if (tall >= 0) {                                    /* only what stands higher */
                if (!(c.word & 0x600) || (c.word & 255) <= tall) continue;
                tall = c.word & 255;
                s[n++] = c;
                continue;
            }
            s[n++] = c;
            if (c.word & 0xA00) continue;                       /* seen through */
            limit = c.d;
            tall = 0;
            if (!U16(0x474F0E) || c.d <= 0x60) break;
        }
        uint8_t* o = out + x;
        uint32_t sky = (uint32_t)G32(0x428F6C + 4 * (((int)floorf(sky0 + col) + 1280) % 640));
        for (int y = 0; y < h; y++) {
            float r = (y + 0.5f - y0) / scale;
            int up = r < 0, plain = *P(ae + (up ? 0xD446 : 0xD447));
            if (up) r = -r;
            float d = (up ? eye + 1 : 63 - eye) * 256 / r;      /* along the middle ray: where a wall would stand */
            int row = (int)(y0 / scale) - 1 - (int)((y0 - y - 1) / scale) - top, v = plain;
            int textured = up ? !(flags & 0x2000) : !(flags & 0x4000);
            if (up && textured) v = *P(sky + (row < -6 ? 0 : row + 6));
            if (textured && d < limit && d < 4096) {
                float along = d / flat, gx = px + dx * along, gy = py + dy * along;
                if (gx >= 0 && gy >= 0 && gx < 4096 && gy < 4096) {
                    int c = ((int)gy & ~63) + ((int)gx >> 6), tile = U16((up ? 0x424B6C : 0x426F6C) + 2 * c);
                    if (tile || !up) v = *P(G32(BITS + 4 * tile) + ((int)gx & 63) * 64 + ((int)gy & 63));
                }
            }
            o[y * w] = (uint8_t)v;
        }
        /* walls and sprites, the far ones first */
        for (int k = n - 1, i = 0; k >= 0 || i < nsp;) {
            uint32_t bits, above = 0; float d; int u, masked;
            if (i < nsp && (k < 0 || sp[i].d * flat > s[k].d)) {
                sprite* q = &sp[i++];
                if (col < q->first || col >= q->last) continue;
                u = (int)((col - q->first) * q->step);
                if (u < 0 || u > 63) continue;
                bits = q->bits; d = q->d; masked = 1;
            } else { bits = s[k].bits; d = s[k].d; u = s[k].u; masked = s[k].masked; above = s[k].above; k--; }
            if (d < 10) d = 10;
            uint8_t* t = P(bits + 64 * u);
            float step = d / 256 / scale, texel = (float)(eye + 1);
            int levels = above ? *P(above) : 0;
            int from = (int)ceilf(y0 - (texel + 64 * levels) / step - 0.5f), to = (int)ceilf(y0 + (64 - texel) / step - 0.5f);
            if (from < 0) from = 0;
            if (to > h) to = h;
            for (int y = from; y < to; y++) {
                float v = texel + (y + 0.5f - y0) * step;
                int tv = (int)floorf(v);
                if (tv > 63) tv = 63;
                uint8_t c;
                if (tv >= 0) c = t[tv];
                else {
                    int l = (-tv - 1) >> 6;
                    if (l >= levels) continue;
                    c = *P(G32(BITS + 4 * *P(above + 1 + l)) + 64 * u + (tv & 63));
                }
                if (c || !masked) o[y * w] = c;
            }
        }
    }
}
