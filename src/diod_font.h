#pragma once
#include <stdint.h>
/* 7 rows of 5 bits (bit 4 = left column), or NULL. */
const uint8_t *diod_glyph(char ch);
/* 5 rows of 3 bits (bit 2 = left column), or NULL. */
const uint8_t *diod_tiny_glyph(char ch);
