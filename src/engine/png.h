/*
 * png.h: a minimal PNG writer for the test screenshots (truecolour 8-bit, stored deflate blocks).
 */
#ifndef NW_PNG_H
#define NW_PNG_H

#include <stdint.h>

/** Write width x height 0x00RRGGBB pixels as an RGB PNG. Returns 1 on success. */
int pngWrite(const char *path, const uint32_t *rgb, int width, int height);

#endif
