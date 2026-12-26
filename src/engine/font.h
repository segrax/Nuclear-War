/*
 * font.h: the Amiga bitmap font (fonts/ld/8, a hunk file with a TextFont) and text drawing.
 */
#ifndef NW_FONT_H
#define NW_FONT_H

#include "screen.h"

#define JAM1       0
#define JAM2       1
#define COMPLEMENT 2
#define INVERSVID  4

typedef struct Glyph {
    short width;                /* bitmap width */
    short space;                /* advance */
    unsigned char *bits;        /* ySize rows of width 0/1 bytes */
} Glyph;

typedef struct Font {
    short ySize, xSize, baseline;
    unsigned char loChar, hiChar;
    short glyphCount;           /* hiChar - loChar + 2: the last one is the default glyph */
    Glyph *glyphs;
} Font;

/** Parse the font file bytes (TextFont at hunk data + 0x3a). Returns NULL on bad data. */
Font *loadFont(const unsigned char *fileBytes, long size);
const Glyph *fontGlyph(const Font *f, int ch);
/** Pixel width of the first len characters (was: TextLength(rp, str, len)). */
short textWidth(const Font *f, const char *str, int len);

/** Pen state for text (the parts of a RastPort the game uses): bitmap, colours, draw mode, position (y = baseline). */
typedef struct TextPen {
    Bitmap *bitmap;
    Font *font;
    short fgPen, bgPen, drawMode;   /* was: SetAPen / SetBPen / SetDrMd */
    short x, y;                     /* was: rp->cp_x / cp_y */
} TextPen;

/** A pen with fgPen 1, bgPen 0, JAM2, at 0,0 (was: InitRastPort + SetFont). */
TextPen *newTextPen(Bitmap *bitmap, Font *font);
/** was: Move(rp, x, y) */
void penMoveTo(TextPen *pen, short x, short y);
/** Draw len characters at the pen position and advance the pen (was: Text(rp, str, len)). */
void drawText(TextPen *pen, const char *str, int len);

#endif
