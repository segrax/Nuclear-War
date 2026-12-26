/*
 * png.c: a minimal PNG writer (IHDR, one IDAT with a zlib stream of stored deflate blocks, IEND).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "png.h"

static uint32_t crcTable[256];

static void makeCrcTable(void)
{
    uint32_t c;
    int n, k;

    for (n = 0; n < 256; n++) {
        c = (uint32_t)n;
        for (k = 0; k < 8; k++) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1;
        crcTable[n] = c;
    }
}

static uint32_t crc32(uint32_t crc, const unsigned char *p, size_t n)
{
    crc = ~crc;
    while (n--) crc = crcTable[(crc ^ *p++) & 0xff] ^ (crc >> 8);
    return ~crc;
}

static void put32(unsigned char *p, uint32_t v)
{
    p[0] = (unsigned char)(v >> 24);
    p[1] = (unsigned char)(v >> 16);
    p[2] = (unsigned char)(v >> 8);
    p[3] = (unsigned char)v;
}

static int writeChunk(FILE *f, const char *type, const unsigned char *data, size_t length)
{
    unsigned char head[8], tail[4];
    uint32_t crc;

    put32(head, (uint32_t)length);
    memcpy(head + 4, type, 4);
    crc = crc32(0, head + 4, 4);
    crc = crc32(crc, data, length);
    put32(tail, crc);
    return fwrite(head, 1, 8, f) == 8 && (length == 0 || fwrite(data, 1, length, f) == length)
           && fwrite(tail, 1, 4, f) == 4;
}

int pngWrite(const char *path, const uint32_t *rgb, int width, int height)
{
    static const unsigned char SIGNATURE[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n' };
    unsigned char ihdr[13];
    size_t rowBytes = (size_t)width * 3 + 1, rawSize = rowBytes * (size_t)height;
    size_t blocks = rawSize / 65535 + 1, zSize = 2 + rawSize + blocks * 5 + 4, pos, done, n;
    unsigned char *raw, *z, *p;
    uint32_t a = 1, b = 0, c;
    int x, y, ok;
    FILE *f;

    if (!crcTable[1]) makeCrcTable();
    raw = malloc(rawSize);
    z = malloc(zSize);
    if (!raw || !z) {
        free(raw);
        free(z);
        return 0;
    }
    for (y = 0, p = raw; y < height; y++) {
        *p++ = 0;                                       /* filter: none */
        for (x = 0; x < width; x++) {
            c = rgb[(size_t)y * width + x];
            *p++ = (unsigned char)(c >> 16);
            *p++ = (unsigned char)(c >> 8);
            *p++ = (unsigned char)c;
        }
    }
    /* zlib: CMF/FLG, stored blocks, adler32 */
    pos = 0;
    z[pos++] = 0x78;
    z[pos++] = 0x01;
    for (done = 0; done < rawSize; done += n) {
        n = rawSize - done > 65535 ? 65535 : rawSize - done;
        z[pos++] = (unsigned char)(done + n >= rawSize);  /* BFINAL, BTYPE 00 */
        z[pos++] = (unsigned char)n;
        z[pos++] = (unsigned char)(n >> 8);
        z[pos++] = (unsigned char)~n;
        z[pos++] = (unsigned char)(~n >> 8);
        memcpy(z + pos, raw + done, n);
        pos += n;
    }
    for (done = 0; done < rawSize; done++) {
        a = (a + raw[done]) % 65521;
        b = (b + a) % 65521;
    }
    put32(z + pos, b << 16 | a);
    pos += 4;

    put32(ihdr, (uint32_t)width);
    put32(ihdr + 4, (uint32_t)height);
    ihdr[8] = 8;                                        /* bit depth */
    ihdr[9] = 2;                                        /* truecolour */
    ihdr[10] = ihdr[11] = ihdr[12] = 0;
    f = fopen(path, "wb");
    ok = f != NULL;
    if (ok) {
        ok = fwrite(SIGNATURE, 1, 8, f) == 8 && writeChunk(f, "IHDR", ihdr, 13) && writeChunk(f, "IDAT", z, pos)
             && writeChunk(f, "IEND", NULL, 0);
        if (fclose(f) != 0) ok = 0;
    }
    free(raw);
    free(z);
    return ok;
}
