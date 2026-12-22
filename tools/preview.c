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
                              .wpm_hist = hist};
}
static struct diod_view right(void) {
    return (struct diod_view){.central = false, .boot_ms = 100000, .battery = 72, .linked = true};
}

int main(void) {
    diod_init();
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
    return 0;
}
