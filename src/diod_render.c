/*
 * DIOD status screen on a 32x128 portrait canvas.
 *
 * Left (central), top to bottom: thorned battery with diamond cells and the
 * percentage, a thorn rule, the output (BLE profile and its state, or USB)
 * with five profile pips, a rule, the layer sigil and name (slides up or down
 * on a layer change), a rule, the typing speed graph (optional) and the stubs
 * of the boot roots along the bottom edge.
 * Right (peripheral): the same battery, then the DIOD logo stacked vertically.
 *
 * Boot: roots climb from the bottom edge, the logo shows through them, the
 * roots wither back down, the logo flickers, the status slides in.
 * Everything is a pure function of the view, so the frame rate does not
 * change the motion.
 */
#include "diod_render.h"
#include "diod_font.h"
#include <string.h>

#define W DIOD_W
#define H DIOD_H

struct canvas {
    uint8_t px[W * H];
};

static void put(struct canvas *c, int x, int y, uint8_t v) {
    if (x >= 0 && y >= 0 && x < W && y < H)
        c->px[y * W + x] = v;
}
static int iabs(int a) { return a < 0 ? -a : a; }
static int imax(int a, int b) { return a > b ? a : b; }
static int imin(int a, int b) { return a < b ? a : b; }
static int iround(float v) { return v >= 0 ? (int)(v + 0.5f) : -(int)(-v + 0.5f); }

static void line(struct canvas *c, int x0, int y0, int x1, int y1, uint8_t v) {
    int dx = iabs(x1 - x0), dy = -iabs(y1 - y0);
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (;;) {
        put(c, x0, y0, v);
        if (x0 == x1 && y0 == y1)
            break;
        int e2 = 2 * e;
        if (e2 >= dy) { e += dy; x0 += sx; }
        if (e2 <= dx) { e += dx; y0 += sy; }
    }
}

static void sprite(struct canvas *c, int x, int y, const char *const *rows, int n, int k) {
    for (int j = 0; j < n; j++)
        for (int i = 0; rows[j][i]; i++)
            if (rows[j][i] == '#')
                for (int b = 0; b < k; b++)
                    for (int a = 0; a < k; a++)
                        put(c, x + i * k + a, y + j * k + b, 1);
}

static int text_w(const char *t, bool big) {
    int n = (int)strlen(t);
    return n ? n * (big ? 6 : 4) - 1 : 0;
}

static void text(struct canvas *c, int x, int y, const char *t, bool big) {
    for (; *t; t++) {
        const uint8_t *g = big ? diod_glyph(*t) : diod_tiny_glyph(*t);
        int bits = big ? 5 : 3, rows = big ? 7 : 5;
        if (g)
            for (int j = 0; j < rows; j++)
                for (int i = 0; i < bits; i++)
                    if (g[j] >> (bits - 1 - i) & 1)
                        put(c, x + i, y + j, 1);
        x += bits + 1;
    }
}

static void ctext(struct canvas *c, int y, const char *t, bool big) {
    text(c, (W - text_w(t, big)) / 2, y, t, big);
}

static void blit(struct canvas *dst, const struct canvas *src, int dx, int dy, int y_min, int y_max) {
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
            if (src->px[y * W + x] && y + dy >= y_min && y + dy < y_max)
                put(dst, x + dx, y + dy, 1);
}

/* xorshift32 */
struct rng { uint32_t s; };
static uint32_t rnext(struct rng *r) {
    uint32_t x = r->s;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return r->s = x;
}
static bool chance(struct rng *r, int percent) { return (int)(rnext(r) % 100) < percent; }
static int rint_(struct rng *r, int lo, int hi) { return lo + (int)(rnext(r) % (uint32_t)(hi - lo + 1)); }
static struct rng seeded(uint32_t seed) {
    struct rng r = {seed * 2654435761u + 0x9e3779b9u};
    for (int i = 0; i < 4; i++) rnext(&r);
    return r;
}

/* 0..1024 -> 0..1024 smoothstep */
static int ease(int p) {
    p = imax(0, imin(1024, p));
    return (int)((int64_t)p * p * (3 * 1024 - 2 * p) / (1024LL * 1024));
}

/* ------------------------------------------------------------------ logo */

/* A double stroke with thorns on one side, pointing back along the stroke. */
static void thorn_line(struct canvas *c, int x0, int y0, int x1, int y1, uint32_t seed, int side) {
    struct rng r = seeded(seed);
    bool horiz = iabs(x1 - x0) > iabs(y1 - y0);
    line(c, x0, y0, x1, y1, 1);
    line(c, x0 + (horiz ? 0 : 1), y0 + (horiz ? 1 : 0), x1 + (horiz ? 0 : 1), y1 + (horiz ? 1 : 0), 1);
    int n = imax(iabs(x1 - x0), iabs(y1 - y0));
    float ux = (float)(x1 - x0) / n, uy = (float)(y1 - y0) / n, nx = -uy, ny = ux;
    for (int k = 3 + rint_(&r, 0, 1); k < n - 2; k += rint_(&r, 4, 6)) {
        int x = iround(x0 + (x1 - x0) * (float)k / n), y = iround(y0 + (y1 - y0) * (float)k / n);
        int s = chance(&r, 70) ? side : -side;
        line(c, x, y, iround(x + s * nx * 3.4f - ux * 2.2f), iround(y + s * ny * 3.4f - uy * 2.2f), 1);
    }
}

static void letter_d(struct canvas *c, int ox, int oy, uint32_t seed) {
    thorn_line(c, ox + 3, oy - 2, ox + 3, oy + 19, seed, 1);
    thorn_line(c, ox + 4, oy, ox + 20, oy + 8, seed + 1, -1);
    thorn_line(c, ox + 20, oy + 9, ox + 4, oy + 17, seed + 2, -1);
    put(c, ox + 2, oy - 3, 1);
    put(c, ox + 5, oy + 20, 1);
    put(c, ox + 6, oy + 21, 1);
    put(c, ox + 22, oy + 8, 1);
}

static void letter_i(struct canvas *c, int ox, int oy, uint32_t seed) {
    thorn_line(c, ox + 10, oy - 2, ox + 10, oy + 19, seed, 1);
    thorn_line(c, ox + 10, oy - 2, ox + 10, oy + 19, seed + 5, -1);
    static const int8_t tips[][2] = {{-1, -3}, {-2, -4}, {2, -3}, {3, -4},
                                     {-1, 20}, {-2, 21}, {2, 20}, {3, 21}};
    for (unsigned i = 0; i < sizeof(tips) / sizeof(tips[0]); i++)
        put(c, ox + 10 + tips[i][0], oy + tips[i][1], 1);
}

static void letter_o(struct canvas *c, int ox, int oy, uint32_t seed) {
    int cx = ox + 11, cy = oy + 8;
    int px[4] = {cx, cx + 10, cx, cx - 10}, py[4] = {cy - 10, cy, cy + 10, cy};
    for (int i = 0; i < 4; i++)
        thorn_line(c, px[i], py[i], px[(i + 1) % 4], py[(i + 1) % 4], seed + i, -1);
    put(c, cx, cy - 12, 1);
    put(c, cx, cy + 12, 1);
    put(c, cx + 1, cy - 13, 1);
    put(c, cx - 1, cy + 13, 1);
}

#define LOGO_Y 36
static struct canvas logo;

static void build_logo(void) {
    memset(&logo, 0, sizeof logo);
    letter_d(&logo, 4, LOGO_Y, 0);
    letter_i(&logo, 4, LOGO_Y + 23, 10);
    letter_o(&logo, 4, LOGO_Y + 47, 20);
    letter_d(&logo, 4, LOGO_Y + 69, 30);
}

/* ------------------------------------------------------------------ roots */

#define ROOT_FRAMES 48
#define MAX_TIPS 24
static uint8_t born[W * H]; /* frame a root pixel appears in, 255 never */
static int root_last;

static void mark(int x, int y, int f) {
    /* mirrored, so the roots grow as a symmetric ornament */
    for (int k = 0; k < 2; k++, x = W - 1 - x)
        if (x >= 0 && y >= 0 && x < W && y < H && born[y * W + x] == 255)
            born[y * W + x] = (uint8_t)f;
}

static void grow_roots(void) {
    struct rng r = seeded(4);
    struct tip { int x, y, drift, age; } tips[MAX_TIPS], next[MAX_TIPS];
    int n = 0;
    static const int starts[] = {3, 11};
    for (int i = 0; i < 2; i++)
        tips[n++] = (struct tip){starts[i], H - 1, chance(&r, 50) ? 1 : -1, 0};
    memset(born, 255, sizeof born);
    root_last = 0;
    for (int f = 0; f < ROOT_FRAMES && n; f++) {
        int m = 0;
        for (int i = 0; i < n; i++) {
            struct tip t = tips[i];
            for (int s = 0; s < 4; s++) {
                mark(t.x, t.y, f);
                if (chance(&r, 80)) t.y--;
                if (chance(&r, 45)) t.x += t.drift;
                if (chance(&r, 12)) t.drift = -t.drift;
                if (t.x <= 0 || t.x >= W - 1) {
                    t.drift = -t.drift;
                    t.x = imax(0, imin(W - 1, t.x));
                }
                t.age++;
            }
            mark(t.x, t.y, f);
            root_last = f;
            if (t.y <= 0 || (t.age > 90 && chance(&r, 3)))
                continue;
            if (m < MAX_TIPS)
                next[m++] = t;
            if (chance(&r, 18) && m + n - i - 1 < 9 && m < MAX_TIPS)
                next[m++] = (struct tip){t.x, t.y, -t.drift, t.age / 2};
        }
        memcpy(tips, next, sizeof(struct tip) * m);
        n = m;
    }
}

/* Root pixels born up to frame `upto`, from row `top` down. */
static void draw_roots(struct canvas *c, int upto, int top) {
    for (int y = imax(0, top); y < H; y++)
        for (int x = 0; x < W; x++)
            if (born[y * W + x] != 255 && born[y * W + x] <= upto)
                put(c, x, y, 1);
}

static int roots_front(int upto) {
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
            if (born[y * W + x] != 255 && born[y * W + x] <= upto)
                return y;
    return H;
}

/* Logo over roots, with a dark halo so the letters read. Rows above `from` stay hidden. */
static void draw_logo_over(struct canvas *c, int from) {
    for (int y = imax(0, from); y < H; y++)
        for (int x = 0; x < W; x++)
            if (logo.px[y * W + x])
                for (int b = -1; b <= 1; b++)
                    for (int a = -1; a <= 1; a++)
                        put(c, x + a, y + b, 0);
    for (int y = imax(0, from); y < H; y++)
        for (int x = 0; x < W; x++)
            if (logo.px[y * W + x])
                put(c, x, y, 1);
}

/* ------------------------------------------------------------------ pieces */

#define BAT_Y 2
#define RULE1 30
#define CONN_Y 34
#define RULE2 56
#define LAYER_Y 61
#define RULE3 93
#define WPM_Y 98
#define STUBS_TOP 121
#define STUBS_TOP_NO_WPM 113
#define MODS_Y 99

/* A rule with thorns and a rune diamond in the middle, grown to `g`/1024 of its width. */
static void thorn_rule(struct canvas *c, int y, int g) {
    int half = 15 * g / 1024;
    for (int x = 16 - half; x < 16 + half; x++)
        put(c, x, y, 1);
    static const int ticks[] = {4, 9, 22, 27};
    for (int i = 0; i < 4; i++) {
        int x = ticks[i];
        if (iabs(x - 16) >= half)
            continue;
        int d = x < 16 ? -1 : 1;
        put(c, x, y - 1, 1);
        put(c, x + d, y - 2, 1);
        put(c, x - 2 * d, y + 1, 1);
    }
    if (g > 200) {
        static const int8_t dia[][2] = {{0, -2}, {-1, -1}, {1, -1}, {-2, 0},
                                        {2, 0},  {-1, 1},  {1, 1},  {0, 2}};
        for (int i = 0; i < 8; i++)
            put(c, 16 + dia[i][0], y + dia[i][1], 1);
        put(c, 16, y, 0);
    }
}

/* Diamond cell, 5 wide and 7 tall, centred on (cx, cy). size 0 seed, 1 small, 2 full. */
static void cell(struct canvas *c, int cx, int cy, int size) {
    if (size == 0) {
        put(c, cx, cy, 1);
        return;
    }
    int r = size == 1 ? 1 : 3;
    for (int dy = -r; dy <= r; dy++) {
        int span = size == 1 ? 1 - iabs(dy) : (dy == 0 ? 2 : (iabs(dy) <= 1 ? 2 : (iabs(dy) == 2 ? 1 : 0)));
        for (int dx = -span; dx <= span; dx++)
            put(c, cx + dx, cy + dy, 1);
    }
}

/* ------------------------------------------------------------------ big glyphs */

#define BIG_W 6
#define BIG_H 10
static const char *const BIG[13][BIG_H] = {
    {".####.", "##..##", "##..##", "##..##", "##..##", "##..##", "##..##", "##..##", "##..##", ".####."},
    {"..##..", ".###..", "####..", "..##..", "..##..", "..##..", "..##..", "..##..", "..##..", "######"},
    {".####.", "##..##", "....##", "....##", "...##.", "..##..", ".##...", "##....", "##....", "######"},
    {".####.", "##..##", "....##", "....##", "..###.", "....##", "....##", "....##", "##..##", ".####."},
    {"...##.", "..###.", ".####.", "##.##.", "##.##.", "######", "...##.", "...##.", "...##.", "...##."},
    {"######", "##....", "##....", "#####.", "....##", "....##", "....##", "....##", "##..##", ".####."},
    {"..###.", ".##...", "##....", "#####.", "##..##", "##..##", "##..##", "##..##", "##..##", ".####."},
    {"######", "....##", "....##", "...##.", "...##.", "..##..", "..##..", "..##..", "..##..", "..##.."},
    {".####.", "##..##", "##..##", "##..##", ".####.", "##..##", "##..##", "##..##", "##..##", ".####."},
    {".####.", "##..##", "##..##", "##..##", "##..##", ".#####", "....##", "....##", "...##.", ".###.."},
    {"##...#", "##..##", "...##.", "...##.", "..##..", "..##..", ".##...", ".##...", "##..##", "#...##"}, /* % */
    {"....##", "...##.", "..##..", ".##...", "######", "######", "...##.", "..##..", ".##...", "##...."}, /* bolt */
    {".####.", "##..##", "....##", "...##.", "..##..", "..##..", "..##..", "......", "..##..", "..##.."}, /* ? */
};
#define BIG_PCT 10
#define BIG_BOLT 11
#define BIG_QUESTION 12

static void big_glyph(struct canvas *c, int x, int y, int g) { sprite(c, x, y, BIG[g], BIG_H, 1); }

/* Link to the other half: a rune diamond, 11x11, with a stem down the middle.
 * When the link is lost the stem goes and the diamond splits in two. */
#define LINK_W 11
static void link_icon(struct canvas *c, int x, int y, bool linked) {
    for (int dy = -5; dy <= 5; dy++)
        for (int dx = -5; dx <= 5; dx++) {
            int r = iabs(dx) + iabs(dy);
            bool ring = r == 4 || r == 5;
            bool stem = dx == 0 && iabs(dy) <= 2;
            if (linked ? (ring || stem) : (ring && dx != 0))
                put(c, x + 5 + dx, y + 5 + dy, 1);
        }
}

/* Battery level in big digits, then % or a charging bolt. link: -1 none (left half),
 * else the right half's link to the left, drawn after the number. */
static void big_number_row(struct canvas *c, int y, int level, bool charging, int link, uint32_t clock) {
    int g[5], n = 0;
    if (level >= 100) { g[n++] = 1; g[n++] = 0; g[n++] = 0; }
    else if (level >= 10) { g[n++] = level / 10; g[n++] = level % 10; }
    else g[n++] = level;
    if (link < 0) {
        if (charging) g[n++] = BIG_BOLT;
        else if (level < 100) g[n++] = BIG_PCT;
    } else if (charging && n < 3) {
        g[n++] = BIG_BOLT; /* the right half drops %, its link rune sits there */
    }
    int digits_w = n * (BIG_W + 1) - 1;
    int gap = link < 0 ? 0 : (n >= 3 ? 1 : 4);
    int w = digits_w + (link >= 0 ? gap + LINK_W : 0);
    int x = (W - w + 1) / 2;
    for (int i = 0; i < n; i++, x += BIG_W + 1)
        big_glyph(c, x, y, g[i]);
    if (link > 0 || (link == 0 && clock / 250 % 2 == 0))
        link_icon(c, x - 1 + gap, y - 1, link > 0);
}

/* Lit pixel and its mirror across the vertical centre line. */
static void putm(struct canvas *c, int x, int y) {
    put(c, x, y, 1);
    put(c, W - 1 - x, y, 1);
}

static void battery(struct canvas *c, int y, int level, bool charging, uint32_t clock, int link) {
    /* body, mirror symmetric: knotted corners, thorns, a rune cap at both ends */
    for (int x = 4; x < W / 2; x++) {
        putm(c, x, y);
        putm(c, x, y + 10);
    }
    for (int j = 2; j <= 8; j++)
        putm(c, 2, y + j);
    static const int8_t knots[][2] = {{3, 1}, {3, 9}, {2, 0}, {1, -1}, {2, 10}, {1, 11},
                                      {1, 4}, {0, 5}, {1, 6}};
    for (unsigned i = 0; i < sizeof(knots) / sizeof(knots[0]); i++)
        putm(c, knots[i][0], y + knots[i][1]);
    static const int top[] = {8, 15}, bottom[] = {11};
    for (int i = 0; i < 2; i++) {
        putm(c, top[i], y - 1);
        putm(c, top[i] - 1, y - 2);
    }
    putm(c, bottom[0], y + 11);
    putm(c, bottom[0] - 1, y + 12);

    int full = charging ? level / 25 : (level + 24) / 25;
    full = imin(4, full);
    for (int k = 0; k < 4; k++) {
        static const int cxs[] = {6, 12, 19, 25};
        int cx = cxs[k], cy = y + 5;
        if (k < full)
            cell(c, cx, cy, 2);
        else if (charging && k == full)
            cell(c, cx, cy, (int)(clock / 300 % 3));
        else
            cell(c, cx, cy, 0);
    }

    big_number_row(c, y + 15, level, charging, link, clock);
}

static const char *const BT_ICON[] = {"...##...", "...###..", "...##.#.", "#..##..#", ".#.##.#.", "..####..",
                                      "..####..", ".#.##.#.", "#..##..#", "...##.#.", "...###..", "...##..."};
static const char *const USB_ICON[] = {"...#...", "..###..", "...#..#", "#..#.##", "##.#..#",
                                       "#..#.#.", ".#.##..", "..##...", "...#...", "..###.."};
static const char *const CHECK[] = {"........#", ".......##", "......##.", "##...##..", ".##.##...", "..###....",
                                     "...#....."};
static const char *const CROSS[] = {"##....##", "###..###", ".######.", "..####..", "..####..", ".######.",
                                     "###..###", "##....##"};

static void output_block(struct canvas *c, int y, const struct diod_view *v) {
    if (v->usb) {
        sprite(c, 3, y, USB_ICON, 10, 1);
        text(c, 13, y + 2, "USB", true);
        return;
    }
    sprite(c, 1, y, BT_ICON, 12, 1);
    big_glyph(c, 12, y + 1, (v->profile + 1) % 10);
    bool blink = v->clock_ms / 250 % 2 == 0;
    if (v->connected)
        sprite(c, 21, y + 3, CHECK, 7, 1);
    else if (v->bonded && blink)
        sprite(c, 22, y + 2, CROSS, 8, 1);
    else if (!v->bonded && blink)
        big_glyph(c, 23, y + 1, BIG_QUESTION);
    for (int k = 0; k < 5; k++) {
        int x = 3 + k * 6, yy = y + 15;
        put(c, x + 1, yy, 1);
        put(c, x, yy + 1, 1);
        put(c, x + 2, yy + 1, 1);
        put(c, x + 1, yy + 2, 1);
        if (k == v->profile) {
            put(c, x + 1, yy + 1, 1);
            put(c, x + 1, yy - 1, 1);
            put(c, x + 1, yy + 3, 1);
        }
    }
}

static const char *const SIGIL_BASE[] = {"....#....", "...#.#...", "..#...#..", ".#..#..#.", "#..#.#..#",
                                         ".#..#..#.", "..#...#..", "...#.#...", "....#...."};
static const char *const SIGIL_LOWER[] = {"....#....", "....#....", "..#.#.#..", "....#....", "#...#...#",
                                          ".#..#..#.", "..#.#.#..", "...###...", "....#...."};
static const char *const SIGIL_RAISE[] = {"....#....", "...###...", "..#.#.#..", ".#..#..#.", "#...#...#",
                                          "....#....", "..#.#.#..", "....#....", "....#...."};

static void layer_block(struct canvas *c, int y, uint8_t layer, const char *name) {
    const char *const *sigil = layer == 1 ? SIGIL_LOWER : layer == 2 ? SIGIL_RAISE : SIGIL_BASE;
    sprite(c, (W - 18) / 2, y, sigil, 9, 2);
    static const char *const names[] = {"BASE", "LOWER", "RAISE"};
    char buf[6];
    if (name && *name) {
        int i = 0;
        for (; i < 5 && name[i]; i++)
            buf[i] = name[i] >= 'a' && name[i] <= 'z' ? (char)(name[i] - 32) : name[i];
        buf[i] = 0;
    } else if (layer < 3) {
        strcpy(buf, names[layer]);
    } else {
        buf[0] = 'L';
        buf[1] = (char)('0' + layer % 10);
        buf[2] = 0;
    }
    ctext(c, y + 21, buf, true);
}

/* Lower sits below base, raise above: the column moves the way the layer goes. */
static int layer_height(uint8_t layer) { return layer == 0 ? 0 : layer == 1 ? -1 : layer - 1; }

static void layer_area(struct canvas *c, const struct diod_view *v) {
    if (v->layer_ms >= DIOD_LAYER_SLIDE_MS || v->layer == v->prev_layer) {
        layer_block(c, LAYER_Y, v->layer, v->layer_name);
        return;
    }
    static struct canvas a, b;
    memset(&a, 0, sizeof a);
    memset(&b, 0, sizeof b);
    layer_block(&a, LAYER_Y, v->prev_layer, v->prev_layer_name);
    layer_block(&b, LAYER_Y, v->layer, v->layer_name);
    int d = layer_height(v->layer) > layer_height(v->prev_layer) ? 1 : -1;
    int off = 36 * ease((int)(v->layer_ms * 1024 / DIOD_LAYER_SLIDE_MS)) / 1024;
    blit(c, &a, 0, -d * off, RULE2 + 3, RULE3 - 3);
    blit(c, &b, 0, d * (36 - off), RULE2 + 3, RULE3 - 3);
}

static void wpm_block(struct canvas *c, int y, const struct diod_view *v) {
    text(c, 1, y, "WPM", false);
    char t[4];
    int w = v->wpm, n = w >= 100 ? 3 : w >= 10 ? 2 : 1;
    for (int i = n - 1; i >= 0; i--, w /= 10)
        t[i] = (char)('0' + w % 10);
    t[n] = 0;
    text(c, W - text_w(t, false) - 1, y, t, false);
    int gy = y + 7, gh = 14;
    for (int x = 0; x < W; x += 2)
        put(c, x, gy + gh, 1);
    if (!v->wpm_hist)
        return;
    int prev = -1;
    for (int x = 0; x < DIOD_WPM_SAMPLES && x < W; x++) {
        int s = imin(v->wpm_hist[x], 120);
        int yy = gy + gh - 1 - s * (gh - 1) / 120;
        if (prev >= 0)
            line(c, x - 1, prev, x, yy, 1);
        prev = yy;
    }
}

/* Held modifiers in Mac order, each a rune in a 7x9 box: the box lights while held. */
static void mods_block(struct canvas *c, int y, uint8_t mods) {
    static const char *const icons[4][5] = {
        {".....", "..#..", ".#.#.", "#...#", "....."}, /* control */
        {"##.##", "..#..", "..#..", "...#.", "...##"}, /* option */
        {"..#..", ".#.#.", "##.##", ".#.#.", ".###."}, /* shift */
        {"##.##", "#####", ".#.#.", "#####", "##.##"}, /* command */
    };
    static const uint8_t bits[4] = {0x11, 0x44, 0x22, 0x88};
    static const int xs[4] = {1, 9, 16, 24};
    for (int k = 0; k < 4; k++) {
        bool on = mods & bits[k];
        for (int j = 0; j < 9; j++)
            for (int i = 0; i < 7; i++) {
                bool corner = (i == 0 || i == 6) && (j == 0 || j == 8);
                bool edge = i == 0 || i == 6 || j == 0 || j == 8;
                if (!corner && (on || edge))
                    put(c, xs[k] + i, y + j, 1);
            }
        for (int j = 0; j < 5; j++)
            for (int i = 0; i < 5; i++)
                if (icons[k][j][i] == '#')
                    put(c, xs[k] + 1 + i, y + 2 + j, on ? 0 : 1);
    }
}

static int stubs_top(const struct diod_view *v) {
    if (!v->central)
        return H; /* the logo reaches the bottom edge */
    return v->show_wpm ? STUBS_TOP : STUBS_TOP_NO_WPM;
}

/* Everything below the first rule. */
static void body(struct canvas *c, const struct diod_view *v) {
    if (v->central) {
        output_block(c, CONN_Y, v);
        thorn_rule(c, RULE2, 1024);
        layer_area(c, v);
        thorn_rule(c, RULE3, 1024);
        if (v->show_wpm)
            wpm_block(c, WPM_Y, v);
        else
            mods_block(c, MODS_Y, v->mods);
    } else {
        for (int i = 0; i < W * H; i++)
            if (logo.px[i])
                c->px[i] = 1;
    }
    draw_roots(c, 255, stubs_top(v));
}

static void main_screen(struct canvas *c, const struct diod_view *v) {
    battery(c, BAT_Y, v->battery, v->charging, v->clock_ms, v->central ? -1 : v->linked);
    if (v->central)
        thorn_rule(c, RULE1, 1024); /* on the right the logo follows straight on */
    body(c, v);
}

/* ------------------------------------------------------------------ boot */

#define HOLD 6
#define WITHER 14
#define LOGO_HOLD 8
#define SPARK 4
#define ARRIVE 12

static int boot_frames(const struct diod_view *v) {
    return root_last + 1 + HOLD + WITHER + (v->central ? 0 : LOGO_HOLD + SPARK) + ARRIVE;
}

uint32_t diod_boot_total_ms(const struct diod_view *v) {
    return v->boot_anim ? (uint32_t)boot_frames(v) * DIOD_FRAME_MS : 0;
}

/* Returns false once the boot animation is over. */
static bool boot(struct canvas *c, const struct diod_view *v) {
    if (!v->boot_anim)
        return false;
    int f = (int)(v->boot_ms / DIOD_FRAME_MS);
    bool logo_on = !v->central;
    int grow = root_last + 1;
    if (f < grow + HOLD) {
        int upto = imin(f, root_last);
        draw_roots(c, upto, 0);
        if (logo_on)
            draw_logo_over(c, roots_front(upto) + 3);
        return true;
    }
    f -= grow + HOLD;
    if (f < WITHER) {
        int cut = root_last - (f + 1) * (root_last + 1) / WITHER;
        draw_roots(c, cut, 0);
        draw_roots(c, 255, stubs_top(v)); /* the stubs stay */
        if (logo_on)
            draw_logo_over(c, 0);
        return true;
    }
    f -= WITHER;
    if (logo_on) {
        if (f < LOGO_HOLD + SPARK) {
            draw_logo_over(c, 0);
            if (f >= LOGO_HOLD && (f - LOGO_HOLD) % 2 == 0)
                for (int y = 0; y < H; y++)
                    for (int x = 0; x < W; x++)
                        if (logo.px[y * W + x]) {
                            put(c, x - 1, y, 1);
                            put(c, x + 1, y, 1);
                        }
            return true;
        }
        f -= LOGO_HOLD + SPARK;
    }
    if (f < ARRIVE) {
        int e = ease((f + 1) * 1024 / ARRIVE);
        static struct canvas top, rest;
        memset(&top, 0, sizeof top);
        memset(&rest, 0, sizeof rest);
        battery(&top, BAT_Y, v->battery, v->charging, v->clock_ms, v->central ? -1 : v->linked);
        blit(c, &top, 0, -24 * (1024 - e) / 1024, 0, H);
        if (!logo_on)
            thorn_rule(c, RULE1, e);
        body(&rest, v);
        if (logo_on) {
            blit(c, &rest, 0, 0, 0, H);
        } else {
            int mid = 70, reach = 70 * e / 1024;
            for (int y = 0; y < H; y++)
                for (int x = 0; x < W; x++)
                    if (rest.px[y * W + x] && (iabs(y - mid) <= reach || y >= stubs_top(v)))
                        put(c, x, y, 1);
        }
        return true;
    }
    return false;
}

/* ------------------------------------------------------------------ api */

void diod_init(void) {
    build_logo();
    grow_roots();
}

void diod_render(uint8_t *fb, int w, int h, int rotation, const struct diod_view *v) {
    static struct canvas c;
    memset(&c, 0, sizeof c);
    if (!boot(&c, v))
        main_screen(&c, v);
    if (rotation == 0) {
        for (int y = 0; y < H && y < h; y++)
            for (int x = 0; x < W && x < w; x++)
                fb[y * w + x] = c.px[y * W + x];
        return;
    }
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            uint8_t p = c.px[y * W + x];
            if (y >= w || x >= h)
                continue;
            if (rotation == 270)
                fb[x * w + (w - 1 - y)] = p;
            else
                fb[(h - 1 - x) * w + y] = p;
        }
}

static int until_tick(uint32_t clock, int period) { return period - (int)(clock % (uint32_t)period); }

int diod_refresh_ms(const struct diod_view *v) {
    int next = 0;
#define WANT(ms) do { int m_ = (ms); if (m_ > 0 && (!next || m_ < next)) next = m_; } while (0)
    if (v->boot_anim && v->boot_ms < diod_boot_total_ms(v))
        WANT(DIOD_FRAME_MS);
    if (v->central && v->layer_ms < DIOD_LAYER_SLIDE_MS && v->layer != v->prev_layer)
        WANT(DIOD_FRAME_MS);
    if (v->charging && v->battery < 100)
        WANT(until_tick(v->clock_ms, 300));
    if (v->central && !v->usb && !v->connected)
        WANT(until_tick(v->clock_ms, 250));
    if (!v->central && !v->linked)
        WANT(until_tick(v->clock_ms, 250));
#undef WANT
    return next;
}
