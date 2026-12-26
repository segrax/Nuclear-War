/*
 * draw.c: drawing on chunky Bitmaps (the replacement for the blitter copies, RectFill, WritePixel, ReadPixel and
 * Draw of the original). Only the visible result matters.
 * planeMask limits which bits of the colour index are written: dst = (dst & ~planeMask) | (value & planeMask).
 */
#include <string.h>

#include "draw.h"

static const BlitOpts DEFAULT_OPTS = { .mask = 0, .transparent = -1, .planeMask = ALL_PLANES };

void blit(const Bitmap *src, int sx, int sy, Bitmap *dst, int dx, int dy, int w, int h, const BlitOpts *opts)
{
    const unsigned char *s;
    unsigned char *d;
    const Bitmap *mask;
    int mx0, my0, keep, copyAll, backwards, i, j, x, y, v, old;
    long so, dO, mo, mi, maskSize;

    if (!opts)
        opts = &DEFAULT_OPTS;
    mask = opts->mask;
    /* the mask origin: the mask pixel of src (sx + i, sy + j) is (maskX + i, maskY + j) */
    mx0 = (opts->useMaskOrigin ? opts->maskX : sx) - sx;
    my0 = (opts->useMaskOrigin ? opts->maskY : sy) - sy;
    if (sx < 0) { w += sx; dx -= sx; sx = 0; }
    if (sy < 0) { h += sy; dy -= sy; sy = 0; }
    if (dx < 0) { w += dx; sx -= dx; dx = 0; }
    if (dy < 0) { h += dy; sy -= dy; dy = 0; }
    if (w > src->width - sx) w = src->width - sx;
    if (w > dst->width - dx) w = dst->width - dx;
    if (h > src->height - sy) h = src->height - sy;
    if (h > dst->height - dy) h = dst->height - dy;
    if (w <= 0 || h <= 0)
        return;
    s = src->pixels;
    d = dst->pixels;
    keep = ~opts->planeMask & 0xff;
    copyAll = !mask && opts->transparent < 0 && !opts->xor && opts->planeMask == ALL_PLANES;
    /* overlapping copy inside one bitmap: go bottom-up (and right to left) when moving down (right) */
    backwards = src == dst && (dy > sy || (dy == sy && dx > sx));
    maskSize = mask ? (long)mask->width * mask->height : 0;
    for (j = 0; j < h; j++) {
        y = backwards ? h - 1 - j : j;
        so = (long)(sy + y) * src->width + sx;
        dO = (long)(dy + y) * dst->width + dx;
        if (copyAll) {
            memmove(d + dO, s + so, (size_t)w);
            continue;
        }
        mo = mask ? (long)(sy + y + my0) * mask->width + sx + mx0 : 0;
        for (i = 0; i < w; i++) {
            x = backwards ? w - 1 - i : i;
            if (mask) {
                mi = mo + x;            /* outside the mask's pixels: 0 */
                if (mi < 0 || mi >= maskSize || !mask->pixels[mi])
                    continue;
            }
            v = s[so + x];
            if (v == opts->transparent)
                continue;
            old = d[dO + x];
            d[dO + x] = (unsigned char)((old & keep) | ((opts->xor ? old ^ v : v) & opts->planeMask));
        }
    }
}

void fillRect(Bitmap *bm, int x0, int y0, int x1, int y1, int color)
{
    fillRectPlanes(bm, x0, y0, x1, y1, color, ALL_PLANES);
}

void fillRectPlanes(Bitmap *bm, int x0, int y0, int x1, int y1, int color, int planeMask)
{
    unsigned char *p = bm->pixels;
    int keep = ~planeMask & 0xff, v = color & planeMask, x, y;
    long row;

    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > bm->width - 1) x1 = bm->width - 1;
    if (y1 > bm->height - 1) y1 = bm->height - 1;
    for (y = y0; y <= y1; y++) {
        row = (long)y * bm->width;
        if (planeMask == ALL_PLANES) {
            if (x1 >= x0)
                memset(p + row + x0, color & 0xff, (size_t)(x1 - x0 + 1));
            continue;
        }
        for (x = x0; x <= x1; x++)
            p[row + x] = (unsigned char)((p[row + x] & keep) | v);
    }
}

void clear(Bitmap *bm, int color)
{
    memset(bm->pixels, color & 0xff, (size_t)bm->width * bm->height);
}

void setPixel(Bitmap *bm, int x, int y, int color)
{
    setPixelPlanes(bm, x, y, color, ALL_PLANES);
}

void setPixelPlanes(Bitmap *bm, int x, int y, int color, int planeMask)
{
    long i;

    if (x < 0 || y < 0 || x >= bm->width || y >= bm->height)
        return;
    i = (long)y * bm->width + x;
    bm->pixels[i] = (unsigned char)((bm->pixels[i] & ~planeMask) | (color & planeMask));
}

int getPixel(const Bitmap *bm, int x, int y)
{
    if (x < 0 || y < 0 || x >= bm->width || y >= bm->height)
        return 0;
    return bm->pixels[(long)y * bm->width + x];
}

void line(Bitmap *bm, int x0, int y0, int x1, int y1, int color)
{
    linePlanes(bm, x0, y0, x1, y1, color, ALL_PLANES);
}

void linePlanes(Bitmap *bm, int x0, int y0, int x1, int y1, int color, int planeMask)
{
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y1 - y0 : y0 - y1;
    int stx = x0 < x1 ? 1 : -1, sty = y0 < y1 ? 1 : -1;
    int err = dx - dy, e2;

    for (;;) {
        setPixelPlanes(bm, x0, y0, color, planeMask);
        if (x0 == x1 && y0 == y1)
            break;
        e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x0 += stx; }
        if (e2 < dx) { err += dx; y0 += sty; }
    }
}
