/* Host preview of the DIOD status screen: frames as text PBM on stdout. */
#include "diod_render.h"
#include <stdio.h>
#include <string.h>

static uint8_t fb[DIOD_W * DIOD_H];
static uint8_t hist[DIOD_WPM_SAMPLES];

static void frame(const char *name, const struct diod_view *v) {
    diod_render(fb, DIOD_W, DIOD_H, 0, v);
    printf("P1 %s %d %d\n", name, DIOD_W, DIOD_H);
    for (int y = 0; y < DIOD_H; y++) {
        for (int x = 0; x < DIOD_W; x++) putchar(fb[y * DIOD_W + x] ? '1' : '0');
        putchar('\n');
    }
}

static struct diod_view left(void) {
    return (struct diod_view){.central = true, .boot_ms = 100000, .clock_ms = 0, .battery = 87,
                              .connected = true, .bonded = true, .layer_ms = 100000,
                              .wpm_hist = hist, .stats_ms = 100000, .eclipse_ms = 1000000,
                              .idle_ms = 5000, .conn_ms = 100000};
}
static struct diod_view right(void) {
    return (struct diod_view){.central = false, .boot_ms = 100000, .battery = 72, .linked = true, .layer_ms = 100000, .stats_ms = 100000, .eclipse_ms = 1000000, .idle_ms = 5000, .conn_ms = 100000};
}

int main(void) {
    diod_init(DIOD_LOGO_RUNES);
    for (int i = 0; i < DIOD_WPM_SAMPLES; i++) hist[i] = (uint8_t)(50 + 35 * ((i * 7) % 11) / 10 - (i % 5) * 6);
    struct diod_view v;
    v = left(); frame("left-base", &v);
    v = left(); v.show_wpm = true; v.wpm = 64; frame("left-base-wpm", &v);
    v = left(); v.layer = v.prev_layer = 1; v.profile = 2; v.mods = 0x02 | 0x08; frame("left-lower-shift-cmd", &v);
    v = left(); v.layer = v.prev_layer = 2; v.battery = 34; v.charging = true; v.clock_ms = 300; frame("left-raise-charging", &v);
    v = left(); v.usb = true; frame("left-usb", &v);
    v = left(); v.profile = 1; v.connected = false; frame("left-searching", &v);
    v = left(); v.profile = 3; v.connected = false; v.bonded = false; frame("left-open", &v);
    v = right(); frame("right-main", &v);
    v = right(); v.battery = 41; v.charging = true; v.clock_ms = 600; frame("right-charging", &v);
    v = right(); v.linked = false; frame("right-unlinked", &v);
    v = left(); v.battery = 12; v.low_level = 15; frame("left-low", &v);
    v = right(); v.battery = 9; v.low_level = 15; frame("right-low", &v);
    v = left(); v.mascot = true; frame("left-robot", &v);
    v = left(); v.mascot = true; v.idle_ms = 100; v.clock_ms = 166; frame("left-robot-typing", &v);
    v = left(); v.mascot = true; v.idle_ms = 90000; frame("left-robot-sleep", &v);
    v = left(); v.stats = true; v.session = 4821; v.total = 1270000; frame("left-stats", &v);
    v = left(); v.saver_ms = 60000; v.idle_ms = 75000; frame("left-saver", &v);
    v = right(); v.saver_ms = 60000; v.idle_ms = 100000; frame("right-saver", &v);

    char name[48];
    /* boot, both halves */
    for (int side = 0; side < 2; side++) {
        v = side ? right() : left();
        v.boot_anim = true;
        uint32_t total = diod_boot_total_ms(&v) + 1200;
        for (uint32_t t = 0, n = 0; t < total; t += DIOD_FRAME_MS, n++) {
            v.boot_ms = t; v.clock_ms = t;
            snprintf(name, sizeof name, "seq-boot%s-%03u", side ? "R" : "L", n);
            frame(name, &v);
        }
    }
    /* layers: base -> lower -> base -> raise -> base, charging loop */
    v = left(); v.charging = true; v.battery = 63;
    const uint8_t seq[] = {0, 1, 0, 2, 0};
    uint32_t t = 0, n = 0;
    for (int i = 1; i < 5; i++) {
        v.prev_layer = seq[i - 1]; v.layer = seq[i];
        for (uint32_t k = 0; k < 1000; k += DIOD_FRAME_MS, t += DIOD_FRAME_MS, n++) {
            v.layer_ms = k; v.clock_ms = t;
            snprintf(name, sizeof name, "seq-layers-%03u", n);
            frame(name, &v);
        }
    }
    /* modifiers: ctrl, then shift+cmd, then option */
    static const uint8_t mods[] = {0, 0x01, 0x01, 0, 0x0a, 0x0a, 0x0a, 0, 0x04, 0x04, 0};
    v = left(); v.clock_ms = 0;
    for (unsigned i = 0, n = 0; i < sizeof mods; i++)
        for (int k = 0; k < 10; k++, n++) {
            v.mods = mods[i];
            snprintf(name, sizeof name, "seq-mods-%03u", n);
            frame(name, &v);
        }
    /* robot: a day in its life */
    {
        struct { uint32_t idle, gap; uint8_t rate, layer, prev; uint32_t layer_ms, conn_ms; bool chg; uint8_t bat; int n; } act[] = {
            {5000, 0, 0, 0, 0, 100000, 100000, false, 87, 40},   /* idle */
            {100, 0, 3, 0, 0, 100000, 100000, false, 87, 36},    /* typing */
            {100, 0, 9, 0, 0, 100000, 100000, false, 87, 30},    /* frenzy */
            {35000, 0, 0, 0, 0, 100000, 100000, false, 87, 30},  /* asleep */
            {70000, 0, 0, 0, 0, 100000, 100000, false, 87, 30},  /* deeper */
            {0, 70000, 1, 0, 0, 100000, 100000, false, 87, 10},  /* wakes */
            {5000, 0, 0, 2, 0, 0, 100000, false, 87, 12},        /* raise */
            {5000, 0, 0, 1, 0, 0, 100000, false, 87, 12},        /* lower */
            {5000, 0, 0, 0, 0, 100000, 0, false, 87, 24},        /* connected */
            {5000, 0, 0, 0, 0, 100000, 100000, true, 95, 30},    /* charging */
            {5000, 0, 0, 0, 0, 100000, 100000, false, 11, 36},   /* low */
        };
        uint32_t t = 0, n = 0;
        for (unsigned a = 0; a < sizeof act / sizeof act[0]; a++)
            for (int k = 0; k < act[a].n; k++, t += 83, n++) {
                v = left(); v.mascot = true; v.low_level = 15;
                v.clock_ms = t; v.gap_ms = act[a].gap; v.rate = act[a].rate;
                v.idle_ms = act[a].idle + (act[a].idle < 1000 && act[a].gap ? (uint32_t)k * 83 : act[a].idle >= 1000 ? (uint32_t)k * 83 : 0);
                v.layer = act[a].layer; v.prev_layer = act[a].prev; v.layer_ms = act[a].layer_ms + (uint32_t)k * 83;
                v.conn_ms = act[a].conn_ms + (uint32_t)k * 83; v.charging = act[a].chg; v.battery = act[a].bat;
                snprintf(name, sizeof name, "seq-robot-%03u", n);
                frame(name, &v);
            }
    }
    /* stats page in and out */
    v = left(); v.session = 4821; v.total = 1270000;
    n = 0;
    for (int i = 0; i < 70; i++, n++) {
        v.stats = i >= 10 && i < 50;
        v.stats_ms = (uint32_t)(i < 10 ? 100000 : i < 50 ? (i - 10) * 40 : (i - 50) * 40);
        v.session = 4821 + (uint32_t)(i > 18 && i < 50 ? (i - 18) / 3 : i >= 50 ? 10 : 0);
        snprintf(name, sizeof name, "seq-stats-%03u", n);
        frame(name, &v);
    }
    /* screensaver: grows over (sped up), a key ends it */
    for (int side = 0; side < 2; side++) {
        n = 0;
        for (int i = 0; i < 70; i++, n++) {
            v = side ? right() : left(); v.saver_ms = 60000;
            if (i < 60) v.idle_ms = 59000 + (uint32_t)i * 600;
            else { v.idle_ms = (uint32_t)(i - 60) * 40; v.saver_left = 1024; }
            snprintf(name, sizeof name, "seq-saver%s-%03u", side ? "R" : "L", n);
            frame(name, &v);
        }
    }
    /* eclipse, both halves */
    for (int side = 0; side < 2; side++) {
        n = 0;
        for (uint32_t e = 0; e < diod_eclipse_total_ms() + 600; e += DIOD_FRAME_MS, n++) {
            v = side ? right() : left(); v.eclipse_ms = e;
            snprintf(name, sizeof name, "seq-eclipse%s-%03u", side ? "R" : "L", n);
            frame(name, &v);
        }
    }
    return 0;
}
