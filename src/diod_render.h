/* DIOD status screen: pure rendering into a 1 byte per pixel buffer.
 * No Zephyr or LVGL dependency, so it also runs on a host for previews. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define DIOD_W 32  /* portrait width */
#define DIOD_H 128 /* portrait height */
#define DIOD_FRAME_MS 40
#define DIOD_LAYER_SLIDE_MS 160
#define DIOD_WPM_SAMPLES 32

struct diod_view {
    bool central;      /* left half layout (layer, output, wpm); else the logo */
    bool boot_anim;    /* play the roots animation */
    uint32_t boot_ms;  /* since the screen started */
    uint32_t clock_ms; /* free running, for loops and blinking */

    uint8_t battery; /* 0..100 */
    bool charging;   /* USB power present */

    /* central */
    bool usb;              /* USB is the selected output */
    uint8_t profile;       /* BLE profile index */
    bool connected;        /* active profile connected */
    bool bonded;           /* active profile has a bond */
    uint8_t layer, prev_layer;
    const char *layer_name, *prev_layer_name; /* NULL: built-in name */
    uint32_t layer_ms;     /* since the layer changed */
    uint8_t mods;      /* held modifiers, HID bits: 0x11 ctrl, 0x22 shift, 0x44 alt, 0x88 gui */
    bool show_wpm;
    uint8_t wpm;
    const uint8_t *wpm_hist; /* DIOD_WPM_SAMPLES, oldest first */

    /* peripheral */
    bool linked; /* connected to the central half */
};

/* Precompute the roots and the logo. Call once before rendering. */
void diod_init(void);
/* Draw upright on a 32x128 portrait canvas, turned by `rotation` (0, 90 or 270)
 * into a w x h buffer. fb[y * w + x] = 1 for a lit pixel. */
void diod_render(uint8_t *fb, int w, int h, int rotation, const struct diod_view *v);
/* Milliseconds until the picture changes by itself, 0 when it is static. */
int diod_refresh_ms(const struct diod_view *v);
/* Total length of the boot animation. */
uint32_t diod_boot_total_ms(const struct diod_view *v);
