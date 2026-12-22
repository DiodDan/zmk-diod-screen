/*
 * DIOD status screen on a 32x128 portrait canvas.
 *
 * Both halves, top to bottom: thorned battery with diamond cells and the
 * percentage, a thorn rule, the connection row (Bluetooth rune, the BLE
 * profile on the left or an arrow to the left half on the right, a check or
 * a cross), a rule. Then on the left: the layer sigil and name (slides up or
 * down on a layer change), a rule, the typing speed graph, the modifier runes
 * or the forest robot, and the stubs of the boot roots. On the right: the DIOD
 * emblem (a diode in a thorned diamond), the word, the stubs.
 *
 * Boot: roots climb from the bottom edge, the logo shows through them, the
 * roots wither back down, the logo flickers, the status slides in.
 * Extras: screensaver (roots overgrow the screen while idle), low battery
 * crack, the statistics page, the eclipse animation.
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
static void clear_rect(struct canvas *c, int x0, int y0, int x1, int y1) {
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++)
            put(c, x, y, 0);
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

/* Ordered dither: keep a pixel while its threshold is under `level` (0..16). */
static const uint8_t BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
static bool dither_keep(int x, int y, int level) { return BAYER[y & 3][x & 3] < level; }

#define STUBS_TOP_RIGHT 114

/* The thorned letters, 19 rows apart, from just under the connection row to the
 * bottom edge. */
#define RUNES_TOP 51
#define RUNES_STEP 19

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
        line(c, x, y, iround(x + s * nx * 3.0f - ux * 2.0f), iround(y + s * ny * 3.0f - uy * 2.0f), 1);
    }
}

static void letter_d(struct canvas *c, int ox, int oy, uint32_t seed) {
    thorn_line(c, ox + 3, oy - 1, ox + 3, oy + 17, seed, 1);
    thorn_line(c, ox + 4, oy, ox + 21, oy + 8, seed + 1, -1);
    thorn_line(c, ox + 21, oy + 8, ox + 4, oy + 16, seed + 2, -1);
    put(c, ox + 2, oy - 2, 1);
    put(c, ox + 5, oy + 18, 1);
    put(c, ox + 23, oy + 8, 1);
    put(c, ox + 24, oy + 8, 1);
}

static void letter_i(struct canvas *c, int ox, int oy, uint32_t seed) {
    thorn_line(c, ox + 11, oy - 1, ox + 11, oy + 17, seed, 1);
    thorn_line(c, ox + 11, oy - 1, ox + 11, oy + 17, seed + 5, -1);
    static const int8_t tips[][2] = {{-1, -1}, {-2, -2}, {2, -1}, {3, -2}};
    for (unsigned i = 0; i < 4; i++) {
        put(c, ox + 11 + tips[i][0], oy - 1 + tips[i][1], 1);
        put(c, ox + 11 + tips[i][0], oy + 18 - tips[i][1], 1);
    }
}

static void letter_o(struct canvas *c, int ox, int oy, uint32_t seed) {
    int cx = ox + 12, cy = oy + 8;
    int px[4] = {cx, cx + 11, cx, cx - 11}, py[4] = {cy - 8, cy, cy + 8, cy};
    for (int i = 0; i < 4; i++)
        thorn_line(c, px[i], py[i], px[(i + 1) % 4], py[(i + 1) % 4], seed + i, -1);
    put(c, cx, cy - 10, 1);
    put(c, cx, cy + 10, 1);
    put(c, cx + 1, cy - 11, 1);
    put(c, cx - 1, cy + 11, 1);
}

static const char *const WORD_D[] = {"#####.", "##..##", "##..##", "##..##", "##..##",
                                     "##..##", "##..##", "##..##", "##..##", "#####."};
static const char *const WORD_I[] = {"######", "..##..", "..##..", "..##..", "..##..",
                                     "..##..", "..##..", "..##..", "..##..", "######"};
static const char *const WORD_O[] = {".####.", "##..##", "##..##", "##..##", "##..##",
                                     "##..##", "##..##", "##..##", "##..##", ".####."};

static struct canvas logo;
static int logo_style;

static void build_logo(int style) {
    logo_style = style;
    memset(&logo, 0, sizeof logo);
    if (style == DIOD_LOGO_WORD) { /* the word in the digit weight */
        const char *const *word[4] = {WORD_D, WORD_I, WORD_O, WORD_D};
        for (int i = 0; i < 4; i++)
            sprite(&logo, 2 + 7 * i, 80, word[i], 10, 1);
        return;
    }
    if (style == DIOD_LOGO_COLUMN) { /* the same letters stacked, a thorned knot between */
        const char *const *word[4] = {WORD_D, WORD_I, WORD_O, WORD_D};
        for (int i = 0; i < 4; i++) {
            int y = 62 + i * 13;
            for (int j = 0; j < 10; j++)
                for (int k = 0; k < 6; k++)
                    if (word[i][j][k] == '#') {
                        put(&logo, 10 + 2 * k, y + j, 1);
                        put(&logo, 11 + 2 * k, y + j, 1);
                    }
        }
        return;
    }
    letter_d(&logo, 3, RUNES_TOP, 0);
    letter_i(&logo, 3, RUNES_TOP + RUNES_STEP, 10);
    letter_o(&logo, 3, RUNES_TOP + 2 * RUNES_STEP, 20);
    letter_d(&logo, 3, RUNES_TOP + 3 * RUNES_STEP, 30);
}

/* ------------------------------------------------------------------ roots */

#define ROOT_FRAMES 48
#define MAX_TIPS 24
static uint8_t born[W * H];  /* boot roots: frame a pixel appears in, 255 never */
static uint8_t vines[W * H]; /* screensaver roots, the same way */
static int root_last, vine_last;

static void mark(uint8_t *buf, int x, int y, int f) {
    /* mirrored, so the roots grow as a symmetric ornament */
    for (int k = 0; k < 2; k++, x = W - 1 - x)
        if (x >= 0 && y >= 0 && x < W && y < H && buf[y * W + x] == 255)
            buf[y * W + x] = (uint8_t)f;
}

/* Random-walk roots from one edge. Returns the last frame drawn. */
static int grow(uint8_t *buf, uint32_t seed, const int *starts, int n_starts, bool from_top, int up,
                int max_tips) {
    struct rng r = seeded(seed);
    struct tip { int x, y, drift, age; } tips[MAX_TIPS], next[MAX_TIPS];
    int n = 0, last = 0;
    for (int i = 0; i < n_starts; i++)
        tips[n++] = (struct tip){starts[i], from_top ? 0 : H - 1, chance(&r, 50) ? 1 : -1, 0};
    int dir = from_top ? 1 : -1;
    for (int f = 0; f < ROOT_FRAMES && n; f++) {
        int m = 0;
        for (int i = 0; i < n; i++) {
            struct tip t = tips[i];
            for (int s = 0; s < 4; s++) {
                mark(buf, t.x, t.y, f);
                if (chance(&r, up)) t.y += dir;
                if (chance(&r, 45)) t.x += t.drift;
                if (chance(&r, 12)) t.drift = -t.drift;
                if (t.x <= 0 || t.x >= W - 1) {
                    t.drift = -t.drift;
                    t.x = imax(0, imin(W - 1, t.x));
                }
                t.age++;
            }
            mark(buf, t.x, t.y, f);
            last = f;
            if (t.y <= 0 || t.y >= H - 1 || (t.age > 90 && chance(&r, 3)))
                continue;
            if (m < MAX_TIPS)
                next[m++] = t;
            if (chance(&r, 18) && m + n - i - 1 < max_tips && m < MAX_TIPS)
                next[m++] = (struct tip){t.x, t.y, -t.drift, t.age / 2};
        }
        memcpy(tips, next, sizeof(struct tip) * m);
        n = m;
    }
    return last;
}

static void grow_roots(void) {
    static const int starts[] = {3, 11}, up[] = {6}, down[] = {11};
    memset(born, 255, sizeof born);
    root_last = grow(born, 4, starts, 2, false, 80, 9);
    memset(vines, 255, sizeof vines);
    int a = grow(vines, 12, up, 1, false, 70, 3);
    int b = grow(vines, 22, down, 1, true, 70, 3);
    vine_last = imax(a, b);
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

/* Battery level in big digits, then % or a charging bolt. */
static void big_number_row(struct canvas *c, int y, int level, bool charging) {
    int g[4], n = 0;
    if (level >= 100) { g[n++] = 1; g[n++] = 0; g[n++] = 0; }
    else if (level >= 10) { g[n++] = level / 10; g[n++] = level % 10; }
    else g[n++] = level;
    if (charging) g[n++] = BIG_BOLT;
    else if (level < 100) g[n++] = BIG_PCT;
    int x = (W - (n * (BIG_W + 1) - 1) + 1) / 2;
    for (int i = 0; i < n; i++, x += BIG_W + 1)
        big_glyph(c, x, y, g[i]);
}

/* ------------------------------------------------------------------ low battery */

/* A jagged fracture through the battery: it breaks the frame and lights inside. */
static void crack(struct canvas *c, int y) {
    static const int8_t xs[] = {20, 20, 19, 18, 17, 18, 19, 20, 19, 17, 16, 15, 16, 16, 15};
    for (int j = 0; j < (int)sizeof xs; j++) {
        int px = xs[j], py = y - 2 + j;
        if (j == 1 || j == 2 || j == 12 || j == 13) {
            put(c, px - 1, py, 0);
            put(c, px, py, 0);
            put(c, px + 1, py, 0);
        } else {
            put(c, px, py, 1);
        }
    }
    static const int8_t splinters[][2] = {{21, 6}, {22, 5}, {14, 10}, {13, 9}, {16, 4}};
    for (int i = 0; i < 5; i++)
        put(c, splinters[i][0], y - 2 + splinters[i][1], 1);
}

static bool is_low(const struct diod_view *v) {
    return v->low_level && !v->charging && v->battery <= v->low_level;
}

/* Lit pixel and its mirror across the vertical centre line. */
static void putm(struct canvas *c, int x, int y) {
    put(c, x, y, 1);
    put(c, W - 1 - x, y, 1);
}

static void battery(struct canvas *c, int y, int level, bool charging, uint32_t clock, bool low) {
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
            cell(c, cx, cy, low && k == 0 && clock / 500 % 2 ? 0 : 2);
        else if (charging && k == full)
            cell(c, cx, cy, (int)(clock / 300 % 3));
        else
            cell(c, cx, cy, 0);
    }

    big_number_row(c, y + 15, level, charging);
    if (low)
        crack(c, y);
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

/* ------------------------------------------------------------------ connection row */

static const char *const ARROW_L[] = {".....#", "....##", "...###", "..####", ".#####",
                                      ".#####", "..####", "...###", "....##", ".....#"};

/* The right half: the same row as the left, with an arrow to the left half
 * where the left shows its profile. */
static void peer_block(struct canvas *c, int y, const struct diod_view *v) {
    sprite(c, 1, y, BT_ICON, 12, 1);
    sprite(c, 12, y + 1, ARROW_L, 10, 1);
    if (v->linked)
        sprite(c, 21, y + 3, CHECK, 7, 1);
    else if (v->clock_ms / 250 % 2 == 0)
        sprite(c, 22, y + 2, CROSS, 8, 1);
}

/* ------------------------------------------------------------------ statistics */

#define STATS_SLIDE_MS 320

static int fmt_u(char *b, uint32_t n) {
    char t[11];
    int k = 0;
    do {
        t[k++] = (char)('0' + n % 10);
        n /= 10;
    } while (n);
    for (int i = 0; i < k; i++)
        b[i] = t[k - 1 - i];
    b[k] = 0;
    return k;
}

/* 999, 12.3K, 512K, 1.27M */
static void fmt_short(char *b, uint32_t n) {
    if (n < 1000) {
        fmt_u(b, n);
        return;
    }
    uint32_t unit = n < 1000000 ? 1000 : 1000000;
    char suffix = unit == 1000 ? 'K' : 'M';
    uint32_t whole = n / unit;
    int k = fmt_u(b, whole);
    int decimals = whole >= 100 ? 0 : whole >= 10 ? 1 : 2;
    if (unit == 1000 && decimals == 2)
        decimals = 1;
    if (decimals) {
        uint32_t frac = (n % unit) / (unit / (decimals == 1 ? 10 : 100));
        b[k++] = '.';
        if (decimals == 2)
            b[k++] = (char)('0' + frac / 10);
        b[k++] = (char)('0' + frac % 10);
    }
    b[k++] = suffix;
    b[k] = 0;
}

static int stats_level(uint32_t total) {
    static const uint32_t steps[] = {10000, 100000, 500000, 1000000};
    int l = 1;
    for (int i = 0; i < 4; i++)
        if (total >= steps[i])
            l++;
    return l;
}

static void level_runes(struct canvas *c, int y, int level) {
    for (int k = 0; k < 5; k++) {
        int cx = 4 + k * 6;
        for (int d = 0; d < 3; d++)
            for (int sx = -1; sx <= 1; sx += 2)
                for (int sy = -1; sy <= 1; sy += 2)
                    put(c, cx + sx * d, y + sy * (2 - d), 1);
        if (k < level) {
            put(c, cx, y, 1);
            put(c, cx - 1, y, 1);
            put(c, cx + 1, y, 1);
            put(c, cx, y - 1, 1);
            put(c, cx, y + 1, 1);
        }
    }
}

/* Everything below the first rule, as the stats page. */
static void stats_page(struct canvas *c, const struct diod_view *v) {
    char b[12];
    ctext(c, 36, "TYPED", false);
    int n = fmt_u(b, v->session);
    if (n <= 4) {
        int x = (W - (n * (BIG_W + 1) - 1) + 1) / 2;
        for (int i = 0; i < n; i++, x += BIG_W + 1)
            big_glyph(c, x, 44, b[i] - '0');
    } else {
        fmt_short(b, v->session);
        ctext(c, 46, b, true);
    }
    ctext(c, 57, "WAKE", false);
    thorn_rule(c, 66, 1024);
    ctext(c, 72, "TOTAL", false);
    fmt_short(b, v->total);
    ctext(c, 80, b, true);
    thorn_rule(c, 93, 1024);
    int level = stats_level(v->total);
    char lv[6] = "LVL 0";
    lv[4] = (char)('0' + level);
    ctext(c, 98, lv, false);
    level_runes(c, 108, level);
    for (int x = 1; x < W - 1; x += 2)
        put(c, x, 127, 1);
}

/* ------------------------------------------------------------------ forest robot */

#define MASCOT_TOP 95
#define ROBOT_TICK 83 /* one animation step, ms */

enum robot_state { R_IDLE, R_TYPE, R_RAGE, R_SLEEP, R_WAKE, R_LOOK, R_SIGNAL, R_CHARGE, R_LOW };

static const char *const R_HEAD[] = {"..############..", ".#............#.", "#..............#",
                                     "#..............#", "#..............#", "#..............#",
                                     "#..............#", "#..............#", ".#............#.",
                                     "..############.."};
static const char *const R_BODY[] = {".############.", "#............#", "#............#",
                                     "#............#", "#............#", "#............#",
                                     "#............#", "#............#", ".############."};
static const char *const CORE_ON[] = {"..##..", ".####.", "######", ".####.", "..##.."};
static const char *const CORE_HALF[] = {"..##..", ".#..#.", "#.##.#", ".#..#.", "..##.."};
static const char *const CORE_OFF[] = {"..##..", ".#..#.", "#....#", ".#..#.", "..##.."};
static const char *const CORE_BLINK[] = {"..##..", "......", "#....#", "......", "..##.."};
static const char *const CORE_BOLT[] = {"...##.", "..##..", ".####.", "..##..", ".##..."};
static const char *const MUSHROOM[] = {".###.", "#####", "..#.."};
static const char *const BIG_MUSHROOM[] = {"..###..", ".#####.", "#######", "...#..."};
static const char *const FLOWER[] = {".#.", "#.#", ".#."};
static const char *const ZZ_BIG[] = {"###", "..#", ".#.", "###"};
static const char *const ZZ_SMALL[] = {"##", ".#", "##"};
static const char *const LENS[] = {".##.", "####", "####", ".##."};

struct robot_pose {
    enum robot_state s;
    int t;           /* animation step */
    int dx, dy;
    int lookx, looky;
    int arml, armr;  /* 1 claw up at the keys, -1 thrown up, 0 down */
    int moss;        /* 0, 1 thicker, 2 with a big mushroom */
    int bloom;       /* flowers on the moss, 0..2 */
    uint32_t clock;
};

static void robot(struct canvas *c, const struct robot_pose *p) {
    const int hx = 8 + p->dx, hy = 101 + p->dy; /* head 16x10 */
    const int bx = hx + 1, by = hy + 11;        /* body 14x9 */
    const enum robot_state s = p->s;
    /* stubby legs, wide feet, roots into the ground */
    for (int l = 0; l < 2; l++) {
        int lx = bx + (l ? 9 : 2);
        for (int yy = by + 9; yy < 125; yy++)
            for (int k = 0; k < 3; k++)
                put(c, lx + k, yy, 1);
        for (int k = -1; k < 4; k++)
            put(c, lx + k, 125, 1);
        put(c, lx - 2, 126, 1);
        put(c, lx + 4, 126, 1);
        put(c, lx - 3, 127, 1);
        put(c, lx + 5, 127, 1);
        put(c, lx + 1, 126, 1);
        put(c, lx + 1, 127, 1);
    }
    /* body with its core */
    clear_rect(c, bx, by, bx + 14, by + 9);
    sprite(c, bx, by, R_BODY, 9, 1);
    const char *const *core = CORE_ON;
    if (s == R_LOW)
        core = (p->clock / 500) % 2 ? CORE_BLINK : CORE_OFF;
    else if (s == R_CHARGE)
        core = CORE_BOLT;
    else if (s == R_SLEEP)
        core = CORE_HALF;
    else if (s == R_IDLE && (p->clock / 830) % 2)
        core = CORE_HALF;
    sprite(c, bx + 4, by + 2, core, 5, 1);
    static const int8_t rivets[][2] = {{2, 2}, {11, 2}, {2, 6}, {11, 6}};
    for (int i = 0; i < 4; i++)
        put(c, bx + rivets[i][0], by + rivets[i][1], 1);
    /* a vine climbs the left side of the body and the head, with leaves */
    const int8_t vine[][2] = {{-1, 8}, {-1, 7}, {0, 6}, {0, 5}, {-1, 4}, {-1, 3}, {0, 2}, {0, 1},
                              {-2, 6}, {-3, 5}, {-2, 1}, {-3, 0}};
    for (unsigned i = 0; i < sizeof vine / sizeof vine[0]; i++)
        put(c, bx + vine[i][0], by + vine[i][1], 1);
    put(c, hx, hy + 9, 1);
    put(c, hx - 1, hy + 8, 1);
    put(c, hx - 1, hy + 7, 1);
    put(c, hx - 2, hy + 9, 1);
    /* arms */
    for (int side = -1; side <= 1; side += 2) {
        int a = side < 0 ? p->arml : p->armr;
        int sx = side < 0 ? bx - 3 : bx + 15, top = by + 1;
        if (a >= 1) {
            put(c, sx - side, top, 1);
            put(c, sx, top - 1, 1);
            put(c, sx, top - 2, 1);
            put(c, sx - side, top - 3, 1);
            put(c, sx + side, top - 3, 1);
        } else if (a <= -1) {
            for (int k = 0; k < 4; k++)
                put(c, sx + side * (k / 2), top - k, 1);
            put(c, sx + side * 2, top - 4, 1);
            put(c, sx, top - 4, 1);
        } else {
            put(c, sx - side, top, 1);
            for (int k = 1; k < 5; k++)
                put(c, sx, top + k, 1);
            put(c, sx - side, top + 5, 1);
            put(c, sx + side, top + 5, 1);
        }
    }
    /* head, ear bolts */
    clear_rect(c, hx, hy, hx + 16, hy + 10);
    sprite(c, hx, hy, R_HEAD, 10, 1);
    put(c, hx - 1, hy + 4, 1);
    put(c, hx - 1, hy + 5, 1);
    put(c, hx + 16, hy + 4, 1);
    put(c, hx + 16, hy + 5, 1);
    /* moss on top, thicker while asleep, a mushroom on the corner */
    static const int8_t tufts[] = {2, 3, 5, 6, 9, 10}, more[] = {4, 7, 8, 11};
    for (int i = 0; i < 6; i++)
        put(c, hx + tufts[i], hy - 1, 1);
    put(c, hx + 3, hy - 2, 1);
    put(c, hx + 9, hy - 2, 1);
    if (p->moss) {
        for (int i = 0; i < 4; i++)
            put(c, hx + more[i], hy - 1, 1);
        put(c, hx + 6, hy - 2, 1);
        put(c, hx + 10, hy - 2, 1);
    }
    if (p->moss >= 2)
        sprite(c, hx - 1, hy - 4, BIG_MUSHROOM, 4, 1);
    else
        sprite(c, hx, hy - 3, MUSHROOM, 3, 1);
    /* antenna with a sprout */
    const int ax = hx + 13;
    put(c, ax, hy - 1, 1);
    put(c, ax, hy - 2, 1);
    int sway = 0;
    if (s == R_IDLE || s == R_TYPE || s == R_CHARGE) {
        static const int8_t sw[] = {0, 1, 0, -1};
        sway = sw[(p->clock / 333) % 4];
    } else if (s == R_RAGE) {
        sway = p->t % 2 ? -1 : 1;
    }
    if (s == R_SLEEP || s == R_LOW) {
        put(c, ax + 1, hy - 3, 1);
        put(c, ax + 2, hy - 3, 1);
        put(c, ax + 2, hy - 2, 1);
    } else {
        put(c, ax + sway, hy - 3, 1);
        put(c, ax + 1 + sway, hy - 4, 1);
        put(c, ax + 2 + sway, hy - 4, 1);
        put(c, ax - 1 + sway, hy - 4, 1);
        put(c, ax - 2 + sway, hy - 5, 1);
        put(c, ax + 2 + sway, hy - 5, 1);
    }
    for (int i = 0; i < p->bloom && i < 2; i++)
        sprite(c, hx + (i ? 9 : 5) - 1, hy - 4, FLOWER, 3, 1);
    /* face */
    const int ey = hy + 2 + p->looky;
    const bool blink = s == R_IDLE && p->clock % 3000 < 250;
    for (int i = 0; i < 2; i++) {
        int x = hx + (i ? 9 : 3) + p->lookx;
        if (s == R_SLEEP || blink) {
            line(c, x, ey + 2, x + 3, ey + 2, 1);
        } else if (s == R_LOW) {
            line(c, x, ey + 2, x + 3, ey + 2, 1);
            line(c, x, ey + 3, x + 3, ey + 3, 1);
            if ((p->clock / 500) % 2) {
                put(c, x + 1, ey + 2, 0);
                put(c, x + 2, ey + 2, 0);
            }
        } else if (s == R_RAGE) { /* > < */
            static const int8_t gt[5][2] = {{0, 0}, {1, 1}, {2, 2}, {1, 3}, {0, 4}};
            for (int k = 0; k < 5; k++)
                put(c, x + (i ? 3 - gt[k][0] : gt[k][0]), ey + gt[k][1], 1);
        } else if (s == R_TYPE) { /* ^ ^ */
            put(c, x, ey + 2, 1);
            put(c, x + 1, ey + 1, 1);
            put(c, x + 2, ey + 1, 1);
            put(c, x + 3, ey + 2, 1);
        } else {
            sprite(c, x, ey, LENS, 4, 1);
            put(c, x + 1 + (p->lookx > 0 ? 1 : 0), ey + 1, 0);
        }
    }
    const int my = hy + 7;
    if (s == R_RAGE) {
        for (int x = hx + 5; x < hx + 11; x++)
            put(c, x, my + (x & 1), 1);
    } else if (s == R_WAKE) {
        for (int k = 0; k < 4; k++)
            put(c, hx + 7 + (k & 1), my - 1 + k / 2, 1);
    } else if (s != R_SLEEP && s != R_LOW) {
        put(c, hx + 6, my, 1);
        put(c, hx + 8, my, 1);
    }
}

static enum robot_state robot_state(const struct diod_view *v) {
    if (is_low(v))
        return R_LOW;
    if (v->idle_ms < 10 * ROBOT_TICK && v->gap_ms >= 30000)
        return R_WAKE;
    if (v->idle_ms < 700)
        return v->rate >= 6 ? R_RAGE : R_TYPE;
    if (v->idle_ms >= 30000)
        return R_SLEEP;
    if (v->layer_ms < 1500 && v->layer != v->prev_layer)
        return R_LOOK;
    if (v->conn_ms < 2000)
        return R_SIGNAL;
    if (v->charging)
        return R_CHARGE;
    return R_IDLE;
}

static void robot_scene(struct canvas *c, const struct diod_view *v) {
    struct robot_pose p = {.s = robot_state(v), .clock = v->clock_ms};
    p.t = (int)(v->clock_ms / ROBOT_TICK);
    switch (p.s) {
    case R_IDLE: {
        int k = p.t % 40;
        p.lookx = k < 14 ? 0 : k < 24 ? -1 : k < 34 ? 1 : 0;
        break;
    }
    case R_TYPE:
        p.arml = p.t % 4 < 2;
        p.armr = !p.arml;
        p.dy = -(p.t % 2);
        break;
    case R_RAGE: {
        static const int8_t shake[] = {-1, 1, 0, 1, -1};
        p.arml = p.armr = p.t % 6 < 3 ? -1 : 1;
        p.dx = shake[p.t % 5];
        break;
    }
    case R_SLEEP:
        p.moss = v->idle_ms >= 60000 ? 2 : 1;
        p.dy = (v->clock_ms / 1250) % 2;
        break;
    case R_WAKE: {
        static const int8_t jump[] = {0, 2, 3, 3, 2, 1, 0, 0, 0, 0};
        p.t = (int)(v->idle_ms / ROBOT_TICK);
        p.dy = -jump[p.t % 10];
        break;
    }
    case R_LOOK:
        p.looky = layer_height(v->layer) > layer_height(v->prev_layer) ? -1 : 1;
        break;
    case R_CHARGE:
        p.moss = 1;
        p.bloom = v->battery >= 90 ? 2 : v->battery >= 50 ? 1 : 0;
        break;
    case R_LOW:
        p.dy = 1;
        break;
    default:
        break;
    }
    robot(c, &p);
    /* effects around it */
    if (p.s == R_RAGE) { /* steam from the ear bolts, a leaf flying off */
        for (int k = 0; k < 3; k++) {
            int yy = 104 - ((p.t + k * 3) % 8);
            put(c, 6 - (p.t + k) % 2, yy, 1);
            put(c, 25 + (p.t + k) % 2, yy, 1);
        }
        int lt = p.t % 30, lx = 23 + lt / 3, ly = 96 + lt / 2;
        if (ly < 126) {
            put(c, lx, ly, 1);
            put(c, lx + 1, ly - 1, 1);
        }
    } else if (p.s == R_SLEEP) { /* Zz drifting up */
        int q = p.t % 30;
        if (q < 24) {
            int y = 103 - q / 4;
            if (q < 12)
                sprite(c, 26, y, ZZ_BIG, 4, 1);
            else
                sprite(c, 27, y - 2, ZZ_SMALL, 3, 1);
        }
    } else if (p.s == R_WAKE) { /* moss falling off */
        static const int8_t bits[3][2] = {{8, 96}, {12, 98}, {18, 98}};
        for (int i = 0; i < 3; i++) {
            int y = bits[i][1] + p.t * 3, x = bits[i][0] - p.t / 3;
            if (y < 126) {
                put(c, x, y, 1);
                put(c, x + 1, y, 1);
            }
        }
    } else if (p.s == R_SIGNAL) { /* radio arcs from the sprout */
        int r = 2 + (int)(v->conn_ms / ROBOT_TICK) % 8;
        for (int a = -r; a <= r; a++)
            put(c, 21 + r, 97 + a, 1);
    }
}

static int robot_refresh_ms(const struct diod_view *v) {
    switch (robot_state(v)) {
    case R_TYPE:
    case R_RAGE:
    case R_WAKE:
    case R_SIGNAL:
        return ROBOT_TICK;
    case R_LOW:
        return 500;
    default:
        return 250;
    }
}
/* ------------------------------------------------------------------ main screen */

static int stubs_top(const struct diod_view *v) {
    if (!v->central)
        return logo_style == DIOD_LOGO_RUNES ? H : STUBS_TOP_RIGHT; /* the runes reach the edge */
    return v->show_wpm ? STUBS_TOP : STUBS_TOP_NO_WPM;
}

/* Everything below the first rule, on the normal screen. */
static void body(struct canvas *c, const struct diod_view *v) {
    if (v->central) {
        output_block(c, CONN_Y, v);
        thorn_rule(c, RULE2, 1024);
        layer_area(c, v);
        thorn_rule(c, RULE3, 1024);
        if (v->mascot) {
            robot_scene(c, v);
            return;
        }
        if (v->show_wpm)
            wpm_block(c, WPM_Y, v);
        else
            mods_block(c, MODS_Y, v->mods);
    } else {
        peer_block(c, CONN_Y, v);
        if (logo_style != DIOD_LOGO_RUNES)
            thorn_rule(c, RULE2, 1024);
        for (int i = 0; i < W * H; i++)
            if (logo.px[i])
                c->px[i] = 1;
    }
    draw_roots(c, 255, stubs_top(v));
}

static void top(struct canvas *c, const struct diod_view *v) {
    battery(c, BAT_Y, v->battery, v->charging, v->clock_ms, is_low(v));
}

/* Body or stats page, sliding: the page drops in from above the old body dithering away. */
static void lower_part(struct canvas *c, const struct diod_view *v) {
    if (!v->central || (!v->stats && v->stats_ms >= STATS_SLIDE_MS)) {
        body(c, v);
        return;
    }
    if (v->stats && v->stats_ms >= STATS_SLIDE_MS) {
        stats_page(c, v);
        return;
    }
    static struct canvas a, b;
    memset(&a, 0, sizeof a);
    memset(&b, 0, sizeof b);
    body(&a, v);
    stats_page(&b, v);
    int e = ease((int)(v->stats_ms * 1024 / STATS_SLIDE_MS));
    int shown = v->stats ? e : 1024 - e; /* how far the page is in */
    int off = 96 * (1024 - shown) / 1024;
    int level = 16 * off / 96;
    for (int y = RULE1 + 2; y < H; y++)
        for (int x = 0; x < W; x++) {
            if (a.px[y * W + x] && dither_keep(x, y, level))
                put(c, x, y, 1);
            int sy = y - off;
            if (sy > RULE1 + 2 && b.px[sy * W + x])
                put(c, x, y, 1);
        }
}

static void main_screen(struct canvas *c, const struct diod_view *v) {
    top(c, v);
    thorn_rule(c, RULE1, 1024);
    lower_part(c, v);
}

/* ------------------------------------------------------------------ screensaver */

#define SAVER_GROW_MS 30000
#define SAVER_CRUMBLE_MS 400

/* 0..1024: how far the roots have overgrown the screen. */
static int saver_amount(const struct diod_view *v) {
    if (!v->saver_ms || v->idle_ms < v->saver_ms)
        return 0;
    uint32_t t = v->idle_ms - v->saver_ms;
    return t >= SAVER_GROW_MS ? 1024 : (int)(t * 1024 / SAVER_GROW_MS);
}

/* Thin roots from the bottom edge and hanging from the top. */
static bool saver_root(int x, int y, int upto) {
    uint8_t b = vines[y * W + x];
    return b != 255 && b <= upto;
}

/* Overgrow `ui` by `g`/1024: the UI dithers away, the roots grow in. */
static void saver_over(struct canvas *c, const struct canvas *ui, int g) {
    int keep = 16 - 16 * ease(g) / 1024;
    int upto = vine_last * g / 1024;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
            put(c, x, y, (ui->px[y * W + x] && dither_keep(x, y, keep)) || saver_root(x, y, upto));
}

/* After a key press: the roots crumble away over the UI. */
static void saver_crumble(struct canvas *c, const struct diod_view *v) {
    int left = (int)v->saver_left * (int)(SAVER_CRUMBLE_MS - v->idle_ms) / SAVER_CRUMBLE_MS;
    int upto = vine_last * (int)v->saver_left / 1024;
    int level = 16 * left / 1024;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
            if (saver_root(x, y, upto) && dither_keep(x, y, level))
                put(c, x, y, 1);
}

/* ------------------------------------------------------------------ eclipse */

#define EC_DRAIN 8
#define EC_RISE 24
#define EC_BURST 30
#define EC_FLASH 4
#define EC_RETURN 10
#define EC_FRAMES (EC_DRAIN + EC_RISE + EC_BURST + EC_FLASH + EC_RETURN)

/* sin over a 256-step circle, scaled by 1024 */
static int isin(int a) {
    static const int16_t q[65] = {
        0,   25,  50,  75,  100, 125, 150, 175, 200, 224, 249, 273, 297, 321, 345, 369, 392,
        415, 438, 460, 483, 505, 526, 548, 569, 590, 610, 630, 650, 669, 688, 706, 724, 742,
        759, 775, 792, 807, 822, 837, 851, 865, 878, 891, 903, 915, 926, 936, 946, 955, 964,
        972, 980, 987, 993, 999, 1004, 1009, 1013, 1016, 1019, 1021, 1023, 1024, 1024};
    a &= 255;
    if (a < 64) return q[a];
    if (a < 128) return q[128 - a];
    if (a < 192) return -q[a - 128];
    return -q[256 - a];
}
static int icos(int a) { return isin(a + 64); }
static int rdiv(int n) { return n >= 0 ? (n + 512) / 1024 : -((-n + 512) / 1024); }

static void disc(struct canvas *c, int cx, int cy, int r, uint8_t v) {
    for (int y = cy - r; y <= cy + r; y++)
        for (int x = cx - r; x <= cx + r; x++)
            if ((x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r + r)
                put(c, x, y, v);
}

/* A disc with an uneven corona: eleven straight rays of different lengths at uneven angles. */
static void eclipse_disc(struct canvas *c, int cx, int cy, int r, int phase) {
    static const uint8_t angle[11] = {0, 28, 42, 70, 98, 112, 140, 167, 181, 210, 237};
    static const uint8_t length[11] = {6, 3, 5, 2, 7, 4, 3, 6, 2, 5, 4};
    disc(c, cx, cy, r, 1);
    for (int k = 0; k < 11; k++) {
        int a = angle[k] + phase, s = isin(a), co = icos(a);
        int r0 = r + 2, r1 = r + 1 + length[k];
        line(c, cx + rdiv(r0 * s), cy - rdiv(r0 * co), cx + rdiv(r1 * s), cy - rdiv(r1 * co), 1);
    }
}

/* The eclipse at frame f, from its peak: roots burst outwards, the core is dark. */
static void eclipse_peak(struct canvas *c, int f) {
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            uint8_t b = born[y * W + x];
            if (b != 255 && b * 5 <= f * 8 && iabs(y - 64) <= f * 3)
                put(c, x, y, 1);
        }
    disc(c, 16, 64, 15, 0);
    eclipse_disc(c, 16, 64, 6 + (f % 6 < 3 ? 1 : 0), 25 + f * 4);
    disc(c, 16, 64, 3, 0);
}

static bool eclipse(struct canvas *c, const struct canvas *ui, const struct diod_view *v) {
    int f = (int)(v->eclipse_ms / DIOD_FRAME_MS);
    if (f >= EC_FRAMES)
        return false;
    if (f < EC_DRAIN) { /* the screen drains through the dither */
        int lvl = 16 - 16 * (f + 1) / EC_DRAIN;
        for (int i = 0; i < W * H; i++)
            c->px[i] = ui->px[i] && dither_keep(i % W, i / W, lvl);
        return true;
    }
    f -= EC_DRAIN;
    if (f < EC_RISE) { /* rises from below, the rays turning */
        int p = ease((f + 1) * 1024 / EC_RISE);
        eclipse_disc(c, 16, 140 - 76 * p / 1024, 6, f * 3);
        return true;
    }
    f -= EC_RISE;
    if (f < EC_BURST) {
        eclipse_peak(c, f);
        return true;
    }
    f -= EC_BURST;
    static struct canvas peak;
    memset(&peak, 0, sizeof peak);
    eclipse_peak(&peak, EC_BURST - 1);
    if (f < EC_FLASH) { /* inverted, inverted, plain, inverted */
        bool inv = f != 2;
        for (int i = 0; i < W * H; i++)
            c->px[i] = inv ? !peak.px[i] : peak.px[i];
        return true;
    }
    f -= EC_FLASH;
    int lvl = 16 * (f + 1) / EC_RETURN; /* the UI comes back through the dither */
    for (int i = 0; i < W * H; i++) {
        bool k = dither_keep(i % W, i / W, lvl);
        c->px[i] = k ? ui->px[i] : peak.px[i];
    }
    return true;
}

uint32_t diod_eclipse_total_ms(void) { return (uint32_t)EC_FRAMES * DIOD_FRAME_MS; }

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
            draw_roots(c, 255, stubs_top(v));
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
        static struct canvas head, rest;
        memset(&head, 0, sizeof head);
        memset(&rest, 0, sizeof rest);
        top(&head, v);
        blit(c, &head, 0, -24 * (1024 - e) / 1024, 0, H);
        thorn_rule(c, RULE1, e);
        body(&rest, v);
        int mid = logo_on ? 45 : 70, reach = (logo_on ? 20 : 70) * e / 1024;
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++)
                if (rest.px[y * W + x] &&
                    (iabs(y - mid) <= reach || y >= stubs_top(v) || (logo_on && logo.px[y * W + x])))
                    put(c, x, y, 1);
        return true;
    }
    return false;
}

/* ------------------------------------------------------------------ api */

void diod_init(int logo_style) {
    build_logo(logo_style);
    grow_roots();
}

void diod_render(uint8_t *fb, int w, int h, int rotation, const struct diod_view *v) {
    static struct canvas c, ui;
    memset(&c, 0, sizeof c);
    if (!boot(&c, v)) {
        int g = saver_amount(v);
        bool ec = v->eclipse_ms < diod_eclipse_total_ms();
        if (g || ec) {
            memset(&ui, 0, sizeof ui);
            main_screen(&ui, v);
            if (!ec || !eclipse(&c, &ui, v))
                saver_over(&c, &ui, g);
        } else {
            main_screen(&c, v);
            if (v->saver_left && v->idle_ms < SAVER_CRUMBLE_MS)
                saver_crumble(&c, v);
        }
    }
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
    if (v->boot_anim && v->boot_ms < diod_boot_total_ms(v)) {
        WANT(DIOD_FRAME_MS);
        return next;
    }
    if (v->eclipse_ms < diod_eclipse_total_ms())
        WANT(DIOD_FRAME_MS);
    int g = saver_amount(v);
    if (v->saver_ms) {
        if (v->idle_ms < v->saver_ms)
            WANT((int)(v->saver_ms - v->idle_ms));
        else if (g < 1024)
            WANT(500);
    }
    if (g >= 1024 && v->eclipse_ms >= diod_eclipse_total_ms())
        return next; /* fully overgrown: nothing else shows */
    if (v->saver_left && v->idle_ms < SAVER_CRUMBLE_MS)
        WANT(DIOD_FRAME_MS);
    if (v->central && v->stats_ms < STATS_SLIDE_MS)
        WANT(DIOD_FRAME_MS);
    if (v->central && v->layer_ms < DIOD_LAYER_SLIDE_MS && v->layer != v->prev_layer)
        WANT(DIOD_FRAME_MS);
    if (v->charging && v->battery < 100)
        WANT(until_tick(v->clock_ms, 300));
    if (is_low(v))
        WANT(until_tick(v->clock_ms, 500));
    if (v->central && !v->usb && !v->connected)
        WANT(until_tick(v->clock_ms, 250));
    if (!v->central && !v->linked)
        WANT(until_tick(v->clock_ms, 250));
    if (v->central && v->mascot && !v->stats)
        WANT(robot_refresh_ms(v));
#undef WANT
    return next;
}
