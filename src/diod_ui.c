/*
 * DIOD status screen for ZMK: one full-screen LVGL canvas, drawn by
 * diod_render.c. Events only record state and kick a redraw on the display
 * work queue; animations reschedule themselves while the display is awake.
 * The lamp guide of zmk-oowolf-lamp (right half) still draws on the LVGL top
 * layer above this screen.
 */
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <lvgl.h>

#include <zmk/display.h>
#include <zmk/display/status_screen.h>
#include <zmk/event_manager.h>
#include <zmk/activity.h>
#include <zmk/events/activity_state_changed.h>

#if IS_ENABLED(CONFIG_ZMK_BATTERY_REPORTING)
#include <zmk/battery.h>
#include <zmk/events/battery_state_changed.h>
#endif
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
#include <zmk/usb.h>
#include <zmk/events/usb_conn_state_changed.h>
#endif

#define CENTRAL (!IS_ENABLED(CONFIG_ZMK_SPLIT) || IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL))

#if CENTRAL
#include <zmk/keymap.h>
#include <zmk/endpoints.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk/events/endpoint_changed.h>
#if IS_ENABLED(CONFIG_ZMK_BLE)
#include <zmk/ble.h>
#include <zmk/events/ble_active_profile_changed.h>
#endif
#if IS_ENABLED(CONFIG_DIOD_UI_WPM)
#include <zmk/wpm.h>
#include <zmk/events/wpm_state_changed.h>
#else
#include <zmk/hid.h>
#include <zmk/events/keycode_state_changed.h>
#endif
#else
#include <zmk/split/bluetooth/peripheral.h>
#include <zmk/events/split_peripheral_status_changed.h>
#endif

#include "diod_render.h"

LOG_MODULE_REGISTER(diod_ui, CONFIG_ZMK_LOG_LEVEL);

#if IS_ENABLED(CONFIG_DIOD_UI_ROTATE_270)
#define ROTATION 270
#else
#define ROTATION 90
#endif

#define MAX_PIXELS (DIOD_W * DIOD_H)

static struct k_spinlock lock;
static struct {
    uint8_t battery;
    bool charging;
    bool usb, connected, bonded;
    uint8_t profile;
    uint8_t layer, prev_layer;
    int64_t layer_at;
    uint8_t wpm;
    uint8_t hist[DIOD_WPM_SAMPLES];
    bool linked;
    bool awake;
} st = {.battery = 100, .layer_at = -1000000, .awake = true};

static int64_t started_at;
static lv_obj_t *screen, *canvas;
static lv_color_t pixels[MAX_PIXELS];
static uint8_t fb[MAX_PIXELS], shown[MAX_PIXELS];
static bool drawn_once;
static int width, height;

static void refresh(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(refresh_work, refresh);

static void kick(void) {
    k_work_reschedule_for_queue(zmk_display_work_q(), &refresh_work, K_NO_WAIT);
}

static const char *layer_name(uint8_t index) {
#if CENTRAL
    const char *n = zmk_keymap_layer_name(zmk_keymap_layer_index_to_id(index));
    return n && *n ? n : NULL;
#else
    return NULL;
#endif
}

static struct diod_view snapshot(bool *awake) {
    int64_t now = k_uptime_get();
    struct diod_view v = {0};
    static uint8_t hist[DIOD_WPM_SAMPLES];
    k_spinlock_key_t key = k_spin_lock(&lock);
    v.central = CENTRAL;
    v.boot_anim = IS_ENABLED(CONFIG_DIOD_UI_BOOT_ANIMATION);
    v.boot_ms = (uint32_t)MIN(now - started_at, 1000000);
    v.clock_ms = (uint32_t)now;
    v.battery = st.battery;
    v.charging = st.charging;
    v.usb = st.usb;
    v.connected = st.connected;
    v.bonded = st.bonded;
    v.profile = st.profile;
    v.layer = st.layer;
    v.prev_layer = st.prev_layer;
    v.layer_ms = (uint32_t)MIN(now - st.layer_at, 1000000);
    v.show_wpm = IS_ENABLED(CONFIG_DIOD_UI_WPM);
    v.wpm = st.wpm;
    memcpy(hist, st.hist, sizeof hist);
    v.wpm_hist = hist;
    v.linked = st.linked;
    *awake = st.awake;
    k_spin_unlock(&lock, key);
#if CENTRAL && !IS_ENABLED(CONFIG_DIOD_UI_WPM)
    v.mods = zmk_hid_get_explicit_mods();
#endif
    v.layer_name = layer_name(v.layer);
    v.prev_layer_name = layer_name(v.prev_layer);
    return v;
}

static bool ensure_canvas(void) {
    if (canvas)
        return true;
    width = lv_disp_get_hor_res(NULL);
    height = lv_disp_get_ver_res(NULL);
    bool portrait = ROTATION == 0;
    if (width * height > MAX_PIXELS || (portrait ? width < DIOD_W : height < DIOD_W)) {
        LOG_WRN("diod ui: unsupported display %dx%d", width, height);
        return false;
    }
    canvas = lv_canvas_create(screen);
    lv_canvas_set_buffer(canvas, pixels, width, height, LV_IMG_CF_TRUE_COLOR);
    lv_obj_set_pos(canvas, 0, 0);
    return true;
}

static void refresh(struct k_work *work) {
    if (!screen || !ensure_canvas())
        return;
    bool awake;
    struct diod_view v = snapshot(&awake);
    /* Follow the theme colours, so ZMK_DISPLAY_INVERT is honoured. */
    lv_color_t ink = lv_obj_get_style_text_color(screen, LV_PART_MAIN);
    lv_color_t paper = lv_obj_get_style_bg_color(screen, LV_PART_MAIN);
    if (lv_color_to32(ink) == lv_color_to32(paper)) {
        ink = lv_color_white();
        paper = lv_color_black();
    }
    diod_render(fb, width, height, ROTATION, &v);
    /* Push only the rectangle that changed: every flush is a blocking I2C transfer. */
    int x1 = width, y1 = height, x2 = -1, y2 = -1;
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++) {
            int i = y * width + x;
            if (drawn_once && fb[i] == shown[i])
                continue;
            shown[i] = fb[i];
            pixels[i] = fb[i] ? ink : paper;
            x1 = MIN(x1, x);
            y1 = MIN(y1, y);
            x2 = MAX(x2, x);
            y2 = MAX(y2, y);
        }
    drawn_once = true;
    if (x2 >= 0) {
        lv_area_t area = {.x1 = x1, .y1 = y1, .x2 = x2, .y2 = y2};
        lv_obj_invalidate_area(canvas, &area);
    }
    int next = diod_refresh_ms(&v);
    if (next && awake)
        k_work_reschedule_for_queue(zmk_display_work_q(), &refresh_work, K_MSEC(next));
}

lv_obj_t *zmk_display_status_screen(void) {
    diod_init();
    started_at = k_uptime_get();
    screen = lv_obj_create(NULL);
    lv_obj_set_style_pad_all(screen, 0, LV_PART_MAIN);
    lv_obj_set_style_border_width(screen, 0, LV_PART_MAIN);
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    kick();
    return screen;
}

/* ------------------------------------------------------------------ events */

static void read_battery(const zmk_event_t *eh) {
#if IS_ENABLED(CONFIG_ZMK_BATTERY_REPORTING)
    const struct zmk_battery_state_changed *ev = eh ? as_zmk_battery_state_changed(eh) : NULL;
    uint8_t level = ev ? ev->state_of_charge : zmk_battery_state_of_charge();
#endif
    k_spinlock_key_t key = k_spin_lock(&lock);
#if IS_ENABLED(CONFIG_ZMK_BATTERY_REPORTING)
    st.battery = level;
#endif
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
    st.charging = zmk_usb_is_powered();
#endif
    k_spin_unlock(&lock, key);
}

#if CENTRAL
static void read_output(void) {
    struct zmk_endpoint_instance ep = zmk_endpoints_selected();
    bool usb = ep.transport == ZMK_TRANSPORT_USB;
    uint8_t profile = 0;
    bool connected = false, bonded = false;
#if IS_ENABLED(CONFIG_ZMK_BLE)
    profile = (uint8_t)zmk_ble_active_profile_index();
    connected = zmk_ble_active_profile_is_connected();
    bonded = !zmk_ble_active_profile_is_open();
#endif
    k_spinlock_key_t key = k_spin_lock(&lock);
    st.usb = usb;
    st.profile = profile;
    st.connected = connected;
    st.bonded = bonded;
    k_spin_unlock(&lock, key);
}

static void read_layer(void) {
    uint8_t layer = (uint8_t)zmk_keymap_highest_layer_active();
    k_spinlock_key_t key = k_spin_lock(&lock);
    if (layer != st.layer) {
        st.prev_layer = st.layer;
        st.layer = layer;
        st.layer_at = k_uptime_get();
    }
    k_spin_unlock(&lock, key);
}
#endif

static int diod_ui_listener(const zmk_event_t *eh) {
    const struct zmk_activity_state_changed *act = as_zmk_activity_state_changed(eh);
    if (act) {
        k_spinlock_key_t key = k_spin_lock(&lock);
        st.awake = act->state == ZMK_ACTIVITY_ACTIVE;
        k_spin_unlock(&lock, key);
        if (act->state == ZMK_ACTIVITY_ACTIVE)
            kick();
        return ZMK_EV_EVENT_BUBBLE;
    }
#if CENTRAL
#if IS_ENABLED(CONFIG_DIOD_UI_WPM)
    const struct zmk_wpm_state_changed *wpm = as_zmk_wpm_state_changed(eh);
    if (wpm) {
        k_spinlock_key_t key = k_spin_lock(&lock);
        st.wpm = (uint8_t)MIN(wpm->state, 255);
        memmove(st.hist, st.hist + 1, DIOD_WPM_SAMPLES - 1);
        st.hist[DIOD_WPM_SAMPLES - 1] = st.wpm;
        k_spin_unlock(&lock, key);
        kick();
        return ZMK_EV_EVENT_BUBBLE;
    }
#endif
#if !IS_ENABLED(CONFIG_DIOD_UI_WPM)
    const struct zmk_keycode_state_changed *kc = as_zmk_keycode_state_changed(eh);
    if (kc) {
        /* Redraw for modifier keys only; the redraw runs later on the display queue,
         * after the HID report has been updated. */
        if (kc->usage_page == 0x07 && kc->keycode >= 0xE0 && kc->keycode <= 0xE7)
            kick();
        return ZMK_EV_EVENT_BUBBLE;
    }
#endif
    if (as_zmk_layer_state_changed(eh)) {
        read_layer();
        kick();
        return ZMK_EV_EVENT_BUBBLE;
    }
    read_output();
#else
    bool linked = zmk_split_bt_peripheral_is_connected();
    k_spinlock_key_t key = k_spin_lock(&lock);
    st.linked = linked;
    k_spin_unlock(&lock, key);
#endif
    read_battery(eh);
    kick();
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(diod_ui, diod_ui_listener);
ZMK_SUBSCRIPTION(diod_ui, zmk_activity_state_changed);
#if IS_ENABLED(CONFIG_ZMK_BATTERY_REPORTING)
ZMK_SUBSCRIPTION(diod_ui, zmk_battery_state_changed);
#endif
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
ZMK_SUBSCRIPTION(diod_ui, zmk_usb_conn_state_changed);
#endif
#if CENTRAL
ZMK_SUBSCRIPTION(diod_ui, zmk_layer_state_changed);
ZMK_SUBSCRIPTION(diod_ui, zmk_endpoint_changed);
#if IS_ENABLED(CONFIG_ZMK_BLE)
ZMK_SUBSCRIPTION(diod_ui, zmk_ble_active_profile_changed);
#endif
#if IS_ENABLED(CONFIG_DIOD_UI_WPM)
ZMK_SUBSCRIPTION(diod_ui, zmk_wpm_state_changed);
#else
ZMK_SUBSCRIPTION(diod_ui, zmk_keycode_state_changed);
#endif
#else
ZMK_SUBSCRIPTION(diod_ui, zmk_split_peripheral_status_changed);
#endif

/* Read the starting state once the system is up. */
static void initial_state(struct k_work *work) {
#if CENTRAL
    read_output();
    read_layer();
    k_spinlock_key_t key = k_spin_lock(&lock);
    st.prev_layer = st.layer;
    st.layer_at = -1000000;
    k_spin_unlock(&lock, key);
#else
    bool linked = zmk_split_bt_peripheral_is_connected();
    k_spinlock_key_t key = k_spin_lock(&lock);
    st.linked = linked;
    k_spin_unlock(&lock, key);
#endif
    read_battery(NULL);
    kick();
}
static K_WORK_DELAYABLE_DEFINE(initial_work, initial_state);

static int diod_ui_init(void) {
    k_work_schedule(&initial_work, K_MSEC(500));
    return 0;
}
SYS_INIT(diod_ui_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
