#pragma once
#include <stdint.h>

/* Run a DIOD_* command from dt-bindings/zmk/diod.h on this half. */
void diod_ui_command(uint8_t command);
