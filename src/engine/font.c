/*
 * font.c: the Amiga bitmap font (a disk font hunk file with a DiskFontHeader and its TextFont) and text drawing
 * (the replacement for OpenDiskFont, Text and TextLength).
 */
#include <stdlib.h>

#include "font.h"
#include "draw.h"
#include "runtime.h"

#define HUNK_HEADER 0x3f3
#define HUNK_CODE   0x3e9
#define HUNK_DATA   0x3ea

/* The TextFont of the DiskFontHeader: 4 bytes code (moveq/rts) + Node(14) + FileID(2) + Revision(2) + Segment(4)
 * + Name(32). Offsets of its fields: */
#define DFH_TEXTFONT   0x3a
#define TF_YSIZE       20
#define TF_XSIZE       24
#define TF_BASELINE    26
#define TF_LOCHAR      32
#define TF_HICHAR      33
#define TF_CHARDATA    34
#define TF_MODULO      38
#define TF_CHARLOC     40
#define TF_CHARSPACE   44

Font *loadFont(const unsigned char *fileBytes, long size)
{
    long p, base, tf, charData, charLoc, charSpace, at;
    unsigned long first, last, type;
    unsigned short modulo, bitOffset, width;
    Font *f;
    Glyph *g;
    int i, x, y, n, b;

    if (!fileBytes || size < 8 || peekU32(fileBytes, 0) != HUNK_HEADER)
        return NULL;
    /* hunk header: 0x3f3, resident library names (0), table size, first, last, sizes[], then the first hunk */
    p = 4;
    for (;;) {
        if (p + 4 > size)
            return NULL;
        n = (int)peekU32(fileBytes, p);
        if (!n)
            break;
        p += 4 + 4L * n;
    }
    p += 4;
    if (p + 12 > size)
        return NULL;
    first = peekU32(fileBytes, p + 4);
    last = peekU32(fileBytes, p + 8);
    if (last < first || last - first > 1000)
        return NULL;
    p += 12 + 4L * (long)(last - first + 1);
    if (p + 8 > size)
        return NULL;
    type = peekU32(fileBytes, p) & 0x3fffffff;
    if (type != HUNK_CODE && type != HUNK_DATA)
        return NULL;
    base = p + 8;                               /* hunk data; pointers in it are hunk-relative */
    tf = base + DFH_TEXTFONT;
    if (tf + TF_CHARSPACE + 4 > size)
        return NULL;

    f = calloc(1, sizeof *f);
    if (!f)
        return NULL;
    f->ySize = (short)peekU16(fileBytes, tf + TF_YSIZE);
    f->xSize = (short)peekU16(fileBytes, tf + TF_XSIZE);
    f->baseline = (short)peekU16(fileBytes, tf + TF_BASELINE);
    f->loChar = peekU8(fileBytes, tf + TF_LOCHAR);
    f->hiChar = peekU8(fileBytes, tf + TF_HICHAR);
    charData = base + (long)peekU32(fileBytes, tf + TF_CHARDATA);
    modulo = peekU16(fileBytes, tf + TF_MODULO);
    charLoc = base + (long)peekU32(fileBytes, tf + TF_CHARLOC);
    charSpace = (long)peekU32(fileBytes, tf + TF_CHARSPACE);
    f->glyphCount = (short)(f->hiChar - f->loChar + 2);    /* + the default glyph */
    if (f->glyphCount <= 0 || f->ySize < 0)
        goto bad;
    f->glyphs = calloc((size_t)f->glyphCount, sizeof *f->glyphs);
    if (!f->glyphs)
        goto bad;
    for (i = 0; i < f->glyphCount; i++) {
        g = &f->glyphs[i];
        if (charLoc + 4L * i + 4 > size)
            goto bad;
        bitOffset = peekU16(fileBytes, charLoc + 4L * i);
        width = peekU16(fileBytes, charLoc + 4L * i + 2);
        g->width = (short)width;
        g->bits = calloc((size_t)f->ySize * width + 1, 1);
        if (!g->bits)
            goto bad;
        for (y = 0; y < f->ySize; y++) {
            for (x = 0; x < width; x++) {
                b = bitOffset + x;
                at = charData + (long)y * modulo + (b >> 3);
                if (at < 0 || at >= size)
                    goto bad;
                g->bits[y * width + x] = (unsigned char)((fileBytes[at] >> (7 - (b & 7))) & 1);
            }
        }
        if (charSpace) {
            if (base + charSpace + 2L * i + 2 > size)
                goto bad;
            g->space = peekS16(fileBytes, base + charSpace + 2L * i);
        } else
            g->space = f->xSize;
    }
    return f;

bad:
    if (f->glyphs) {
        for (i = 0; i < f->glyphCount; i++)
            free(f->glyphs[i].bits);
        free(f->glyphs);
    }
    free(f);
    return NULL;
}

const Glyph *fontGlyph(const Font *f, int ch)
{
    int c = ch & 0xff;

    return &f->glyphs[c >= f->loChar && c <= f->hiChar ? c - f->loChar : f->glyphCount - 1];
}

short textWidth(const Font *f, const char *str, int len)
{
    int i, w = 0;

    for (i = 0; i < len; i++)
        w += fontGlyph(f, (unsigned char)str[i])->space;
    return (short)w;
}

TextPen *newTextPen(Bitmap *bitmap, Font *font)
{
    TextPen *pen = calloc(1, sizeof *pen);

    if (!pen)
        abort();
    pen->bitmap = bitmap;
    pen->font = font;
    pen->fgPen = 1;
    pen->bgPen = 0;
    pen->drawMode = JAM2;
    pen->x = 0;
    pen->y = 0;
    return pen;
}

void penMoveTo(TextPen *pen, short x, short y)
{
    pen->x = x;
    pen->y = y;
}

void drawText(TextPen *pen, const char *str, int len)
{
    const Font *f = pen->font;
    Bitmap *bm = pen->bitmap;
    const Glyph *g;
    int top = pen->y - f->baseline;
    int inv = (pen->drawMode & INVERSVID) != 0, mode = pen->drawMode & 3;
    int i, x, y, on, px, py;

    for (i = 0; i < len; i++) {
        g = fontGlyph(f, (unsigned char)str[i]);
        for (y = 0; y < f->ySize; y++) {
            for (x = 0; x < g->space; x++) {
                on = x < g->width ? g->bits[y * g->width + x] : 0;
                if (inv)
                    on ^= 1;
                px = pen->x + x;
                py = top + y;
                if (mode == COMPLEMENT) {
                    if (on && px >= 0 && py >= 0 && px < bm->width && py < bm->height)
                        bm->pixels[(long)py * bm->width + px] ^= 31;     /* all 5 planes */
                } else if (on)
                    setPixel(bm, px, py, pen->fgPen);
                else if (mode == JAM2)
                    setPixel(bm, px, py, pen->bgPen);
            }
        }
        pen->x = (short)(pen->x + g->space);
    }
}
