/*
 * &diod <command>: screen commands from the keymap. Global locality: the
 * central runs it and forwards it to the peripheral, so the eclipse plays on
 * both halves. The robot and the statistics live on the left half only.
 */
#define DT_DRV_COMPAT zmk_behavior_diod

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <drivers/behavior.h>
#include <zmk/behavior.h>

#if IS_ENABLED(CONFIG_DIOD_UI)
#include "diod_ui.h"
#endif

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

static int diod_pressed(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event) {
#if IS_ENABLED(CONFIG_DIOD_UI)
    diod_ui_command((uint8_t)binding->param1);
#endif
    return ZMK_BEHAVIOR_OPAQUE;
}

static int diod_released(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event) {
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api diod_api = {
    .binding_pressed = diod_pressed,
    .binding_released = diod_released,
    .locality = BEHAVIOR_LOCALITY_GLOBAL,
#if IS_ENABLED(CONFIG_ZMK_BEHAVIOR_METADATA)
    .get_parameter_metadata = zmk_behavior_get_empty_param_metadata,
#endif
};

#define DIOD_INST(n)                                                                               \
    BEHAVIOR_DT_INST_DEFINE(n, NULL, NULL, NULL, NULL, POST_KERNEL,                                \
                            CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &diod_api);

DT_INST_FOREACH_STATUS_OKAY(DIOD_INST)

#endif
