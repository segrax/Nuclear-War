/*
 * screen.h: chunky 8-bit bitmaps, the 32-colour palette and the shown screen.
 *
 * The original drew into 5-bitplane Amiga BitMaps. Here every BitMap is a chunky Bitmap: one byte (the
 * colour index 0..31) per pixel. Loaders convert the planar file data with planesToBitmap().
 */
#ifndef NW_SCREEN_H
#define NW_SCREEN_H

#define SCREEN_WIDTH  320
#define SCREEN_HEIGHT 200

typedef struct Bitmap {
    short width, height;
    unsigned char *pixels;          /* width * height colour indexes, row-major */
} Bitmap;

/** A zeroed width x height bitmap (was: AllocMem/InitBitMap/AllocRaster). Never fails (aborts on OOM). */
Bitmap *newBitmap(int width, int height);
void freeBitmap(Bitmap *bm);

/**
 * Convert planar data (nPlanes planes of height rows of bytesPerRow bytes) into target's pixels; plane i is
 * bit i of the colour index. Converts min(width, target->width) x min(height, target->height) pixels.
 * If target is NULL a new width x height bitmap is allocated. Returns target.
 */
Bitmap *planesToBitmap(const unsigned char *const *planes, int nPlanes, int width, int height, int bytesPerRow,
                       Bitmap *target);
/** One plane as a 0/1 mask bitmap (blit's BlitOpts.mask). */
Bitmap *planeToMask(const unsigned char *plane, int width, int height, int bytesPerRow);

/** The 32 colour registers, 12-bit 0x0RGB (was: the screen ViewPort ColorMap). */
extern unsigned short palette[32];
/** was: LoadRGB4(vp, colors, count) */
void setPalette(const unsigned short *colors, int count);
/** was: SetRGB4(vp, index, r, g, b) with rgb4 = r << 8 | g << 4 | b */
void setColor(int index, unsigned short rgb4);
/** was: GetRGB4(cm, index) */
unsigned short getColor(int index);

/** Show this bitmap on the display (was: the screen's BitMap / ScreenToFront / view switch). */
void showBitmap(Bitmap *bm);
Bitmap *shownBitmap(void);

/** Draw extra things (the menu bar) on the copy of the shown bitmap that is presented; never touches game bitmaps. */
typedef void (*OverlayFn)(Bitmap *frame);
void addOverlay(OverlayFn fn);

/** Engine internal: build the RGB frame of the shown bitmap + palette + overlays and hand it to the platform. */
void present(void);

#endif
