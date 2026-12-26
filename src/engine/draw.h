/*
 * draw.h: drawing on chunky Bitmaps.
 * Only the visible result matters (no blitter emulation).
 * planeMask limits which bits of the colour index are written, like the original plane select:
 *     dst = (dst & ~planeMask) | (value & planeMask)
 */
#ifndef NW_DRAW_H
#define NW_DRAW_H

#include "screen.h"

#define ALL_PLANES 0xff

typedef struct BlitOpts {
    const Bitmap *mask;     /* 0/1 bitmap; only pixels with mask 1 are copied (NULL = none) */
    char useMaskOrigin;     /* 0: the mask has the same coordinates as src; 1: mask (maskX, maskY) = src (sx, sy) */
    short maskX, maskY;
    short transparent;      /* src colour index that is not copied, -1 = none */
    char xor;               /* XOR the source into the destination */
    unsigned char planeMask;/* bits of the colour index written */
} BlitOpts;

/**
 * Options literal with the defaults (no mask, no transparency, all planes), e.g.
 *     blit(src, sx, sy, dst, dx, dy, w, h, BLIT_OPTS(.mask = m, .planeMask = 0x1f));
 * Pass NULL for a plain copy.
 */
#define BLIT_OPTS(...) (&(const BlitOpts){ .mask = 0, .transparent = -1, .planeMask = ALL_PLANES, __VA_ARGS__ })

/** Copy a w x h rectangle from src (sx,sy) to dst (dx,dy), clipped to both; overlapping copies in one bitmap are safe. */
void blit(const Bitmap *src, int sx, int sy, Bitmap *dst, int dx, int dy, int w, int h, const BlitOpts *opts);

/** Fill x0..x1, y0..y1 inclusive (like RectFill). */
void fillRect(Bitmap *bm, int x0, int y0, int x1, int y1, int color);
void fillRectPlanes(Bitmap *bm, int x0, int y0, int x1, int y1, int color, int planeMask);
void clear(Bitmap *bm, int color);
void setPixel(Bitmap *bm, int x, int y, int color);                 /* clipped */
void setPixelPlanes(Bitmap *bm, int x, int y, int color, int planeMask);
int getPixel(const Bitmap *bm, int x, int y);                       /* 0 outside */
/** Bresenham line including both end points (like Move + Draw). */
void line(Bitmap *bm, int x0, int y0, int x1, int y1, int color);
void linePlanes(Bitmap *bm, int x0, int y0, int x1, int y1, int color, int planeMask);

#endif
