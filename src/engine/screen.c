/*
 * screen.c: chunky bitmaps, the 32 colour registers and presenting the shown bitmap (the replacement for the
 * BitMaps, the ViewPort ColorMap and the display of the original).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "screen.h"
#include "../platform/platform.h"

#define MAX_OVERLAYS 8

unsigned short palette[32];

static Bitmap *shown;                           /* the Bitmap on screen */
static OverlayFn overlays[MAX_OVERLAYS];        /* draw over the presented copy (menu bar) */
static int overlayCount;
static unsigned char framePixels[SCREEN_WIDTH * SCREEN_HEIGHT];
static Bitmap frame = { SCREEN_WIDTH, SCREEN_HEIGHT, framePixels };
static uint32_t rgb[SCREEN_WIDTH * SCREEN_HEIGHT];

Bitmap *newBitmap(int width, int height)
{
    Bitmap *bm = malloc(sizeof *bm);

    if (!bm || !(bm->pixels = calloc((size_t)(width > 0 ? width : 1) * (height > 0 ? height : 1), 1))) {
        fprintf(stderr, "newBitmap: out of memory\n");
        abort();
    }
    bm->width = (short)width;
    bm->height = (short)height;
    return bm;
}

void freeBitmap(Bitmap *bm)
{
    if (!bm)
        return;
    if (bm == shown)
        shown = NULL;
    free(bm->pixels);
    free(bm);
}

Bitmap *planesToBitmap(const unsigned char *const *planes, int nPlanes, int width, int height, int bytesPerRow,
                       Bitmap *target)
{
    unsigned char *out;
    int x, y, p, v, bit, w, h;
    long byte;

    if (!target)
        target = newBitmap(width, height);
    w = width < target->width ? width : target->width;
    h = height < target->height ? height : target->height;
    out = target->pixels;
    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            byte = (long)y * bytesPerRow + (x >> 3);
            bit = 7 - (x & 7);
            v = 0;
            for (p = 0; p < nPlanes; p++)
                if (planes[p] && (planes[p][byte] >> bit) & 1)
                    v |= 1 << p;
            out[(long)y * target->width + x] = (unsigned char)v;
        }
    }
    return target;
}

Bitmap *planeToMask(const unsigned char *plane, int width, int height, int bytesPerRow)
{
    const unsigned char *planes[1];

    planes[0] = plane;
    return planesToBitmap(planes, 1, width, height, bytesPerRow, NULL);
}

void setPalette(const unsigned short *colors, int count)
{
    int i;

    for (i = 0; i < count && i < 32; i++)
        palette[i] = colors[i] & 0xfff;
}

void setColor(int index, unsigned short rgb4)
{
    palette[index & 31] = rgb4 & 0xfff;
}

unsigned short getColor(int index)
{
    return palette[index & 31];
}

void showBitmap(Bitmap *bm)
{
    shown = bm;
}

Bitmap *shownBitmap(void)
{
    return shown;
}

void addOverlay(OverlayFn fn)
{
    int i;

    for (i = 0; i < overlayCount; i++)
        if (overlays[i] == fn)
            return;
    if (overlayCount < MAX_OVERLAYS)
        overlays[overlayCount++] = fn;
}

void present(void)
{
    uint32_t lut[32];
    unsigned short c;
    int i, x, y, w, h;

    if (!shown)
        return;
    /* the copy of the shown picture the overlays draw on */
    w = shown->width < SCREEN_WIDTH ? shown->width : SCREEN_WIDTH;
    h = shown->height < SCREEN_HEIGHT ? shown->height : SCREEN_HEIGHT;
    if (w < SCREEN_WIDTH || h < SCREEN_HEIGHT)
        memset(framePixels, 0, sizeof framePixels);
    for (y = 0; y < h; y++)
        memcpy(framePixels + y * SCREEN_WIDTH, shown->pixels + (long)y * shown->width, (size_t)(w > 0 ? w : 0));
    for (i = 0; i < overlayCount; i++)
        overlays[i](&frame);
    /* 12-bit colours: each 4-bit component x 17 */
    for (i = 0; i < 32; i++) {
        c = palette[i];
        lut[i] = (uint32_t)(((c >> 8) & 15) * 17) << 16 | (uint32_t)(((c >> 4) & 15) * 17) << 8
               | (uint32_t)((c & 15) * 17);
    }
    for (y = 0; y < SCREEN_HEIGHT; y++)
        for (x = 0; x < SCREEN_WIDTH; x++)
            rgb[y * SCREEN_WIDTH + x] = lut[framePixels[y * SCREEN_WIDTH + x] & 31];
    platformPresent(rgb, SCREEN_WIDTH, SCREEN_HEIGHT);
}
