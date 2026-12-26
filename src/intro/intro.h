/* intro.h: the intro functions of the intro program, in address order, the intro's audio request and the
 * port's entry point and file helpers. */
#ifndef NW_INTRO_H
#define NW_INTRO_H

#include "intro_globals.h"

/* The audio.device write request of one intro sound (was: struct IOAudio, 0x44 bytes); only the fields the
   intro uses. */
struct IOAudio {
    short channel;                  /* was: io_Unit: the channel OpenDevice allocated (0..3) */
    char *ioa_Data;                 /* the samples of the current chunk */
    unsigned long ioa_Length;       /* bytes in the current chunk */
    unsigned short ioa_Period;
    unsigned short ioa_Volume;
    unsigned short ioa_Cycles;      /* 0 = until stopped */
};

/* port: an open file (was: a dos.library file handle): the whole file, read through a cursor. */
typedef struct IntroFile {
    unsigned char *bytes;
    long size;
    long pos;
} IntroFile;

/* port: runs the intro program; returns when it exits */
void Intro_Run(short argc, char **argv);

/* port: was Open(path, MODE_OLDFILE): the file, or NULL when it does not exist */
IntroFile *IntroFile_Open(const char *path);
/* port: was Read(fh, buf, n): copies up to n bytes; returns the count (a NULL fh reads nothing) */
long IntroFile_Read(IntroFile *fh, void *buf, long n);
/* port: was Seek(fh, offset, OFFSET_CURRENT) */
long IntroFile_Seek(IntroFile *fh, long offset);
/* port: was Close(fh) */
void IntroFile_Close(IntroFile *fh);

/* 0x200016 Intro_CheckMouseSkip — take one IDCMP message; a left-button press sets the skip flag; returns the flag */
short Intro_CheckMouseSkip(void);
/* 0x20007e Intro_SwapBuffers — point the draw planes at the hidden buffer and show the other one */
void Intro_SwapBuffers(void);
/* 0x20025c Intro_FreeZoomBuffers — release the bong/wind samples, zoom sheet, spin buffer and packed spin groups */
void Intro_FreeZoomBuffers(void);
/* 0x200354 Intro_Cleanup — free everything, then run the game (the intro process ends here) */
void Intro_Cleanup(const char *msg);
/* 0x2004a2 Intro_Main — run the intro: zoom/spin, bomber and mushroom scenes, each skippable by a click */
void Intro_Main(short argc, char **argv);
/* 0x200530 Intro_Init — open the screen, allocate and load all zoom/spin data and sounds, fade in the palette */
void Intro_Init(void);
/* 0x2012f0 Intro_InitDrawPlanes — record the screen bitmap's planes (buffer A) for Intro_SwapBuffers */
void Intro_InitDrawPlanes(void);
/* 0x201348 Intro_BlitCopyRect — blitter copy of a width x height rectangle from the zoom sheet (or the sky) to the
   draw planes, all 5 planes, shifted to dstX's pixel within its word */
void Intro_BlitCopyRect(short srcOff, short dstOff, short dstX, short width, short unused, short height,
                        short fromZoomSheet);
/* 0x2016b8 Intro_BlitMasked — blitter cookie-cut of a width x height rectangle of src through its plane maskPlane
   onto the draw planes */
void Intro_BlitMasked(short srcOff, short dstOff, short dstX, short width, short unused, short height, Bitmap *src,
                      short maskPlane);
/* 0x201a8e Intro_VBlankServer — vertical-blank interrupt: count frames */
void Intro_VBlankServer(void);
/* 0x201aa8 Intro_InstallVBlank — install `code` as the VBlank interrupt server ("Nuke War Vblank-1", pri 0) */
void Intro_InstallVBlank(FrameHandler code);
/* 0x201aee Intro_RemoveVBlank — remove the VBlank interrupt server */
void Intro_RemoveVBlank(void);
/* 0x201b06 Intro_ZoomSpinScene — wind sound, 28-step zoom into the planet, then the spinning NWC logo (bong) */
void Intro_ZoomSpinScene(void);
/* 0x2020d4 IntroSound_OpenChannel — create a write request on the first free channel of the left-first (or
   right-first) allocation map; *ioOut = the request */
void IntroSound_OpenChannel(short period, short volume, short cycles, long length, IOAudio **ioOut, short altMap);
/* 0x202220 IntroSound_Play — play length bytes of samples cycles times (0 = until stopped) on a free channel;
   returns the request for IntroSound_Stop */
IOAudio *IntroSound_Play(char *data, long length, short cycles, short period, short volume, short altMap);
/* 0x202340 IntroSound_Stop — abort the request, release its channel and free it */
void IntroSound_Stop(IOAudio *io);
/* 0x20239a IntroSound_SetFirstChunk — point the request at the first (at most 0x1ffb8-byte) chunk of a sample */
void IntroSound_SetFirstChunk(unsigned long *remaining, unsigned long length, char **ptr, IOAudio *io);
/* 0x202406 IntroSound_SetNextChunk — point the request at the next chunk of the sample */
void IntroSound_SetNextChunk(unsigned long *remaining, char **ptr, IOAudio *io);
/* 0x202466 Intro_UnpackByteRun — ByteRun1 decoder: unpack until dstLen bytes are written, advancing *src and *dst;
   returns 1 */
short Intro_UnpackByteRun(unsigned char **src, unsigned char **dst, short srcLen, short dstLen);

#endif
