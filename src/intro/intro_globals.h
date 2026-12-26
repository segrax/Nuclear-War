/* intro_globals.h: the intro program's global variables. The intro was a separate executable, so where a name
 * also exists in the game it carries the prefix intro_ here.
 * Names, addresses and types from the IDA database of the original executable; maintained by hand from here on
 * (keep the address comments). Initial values are the original DATA hunk; BSS starts at zero.
 * Original int is 16-bit: those globals are short here.
 *
 * Representation: the two screen buffers, the zoom sheet, the sky, the village, the bomber tiles and the clouds
 * are chunky Bitmaps (one colour index per pixel; bitplane p of the original is bit p of the index). Memory the
 * original only filled and copied as raw bitplanes (the spin buffer, the packed spin groups, the mushroom frames)
 * stays raw plane memory, exactly as allocated.
 */
#ifndef NW_INTRO_GLOBALS_H
#define NW_INTRO_GLOBALS_H

#include "../engine/engine.h"

/* The audio request of a playing intro sound (defined in intro.h). */
typedef struct IOAudio IOAudio;

/* The plane table. The original held one pair per bitplane (the screen bitmap's plane, the plane drawn into);
   with chunky Bitmaps one pair of Bitmaps stands for all 5. */
typedef struct PlanePair { Bitmap *screenPlane; Bitmap *drawPlane; } PlanePair;

/* 0x2054e6 short */
extern short skipFlag;
/* 0x2054ec short — 0: draw into buffer A and show buffer B; 1: draw into B and show A */
extern short bufferFlag;
/* 0x2054ee PlanePair[5] -> one PlanePair: screenPlane = buffer A (screenBitMap), drawPlane = the hidden buffer
   drawn into */
extern PlanePair planeTable;
/* 0x20553e BitMap * -> Bitmap 320x200: buffer A, the screen's own bitmap (made by Intro_Init) */
extern Bitmap *screenBitMap;
/* 0x20554e BitMap -> Bitmap 320x200: buffer B (made by Intro_Init) */
extern Bitmap *bitmapB;
/* 0x20557a char * -> signed char[0x7ff8]: siren, then nuke samples */
extern char *mushroomSoundBuffer;
/* 0x20557e unsigned char * -> unsigned char[0x1b53]: one packed bigb plane */
extern unsigned char *mushroomPackedBuffer;
/* 0x205582 unsigned char *[40] — [frame * 5 + plane]: the 0x1ba8-byte planes (320x177) of the chip-memory
   mushroom frames */
extern unsigned char *mushroomChipFrames[40];
/* 0x205622 short */
extern short lowMemFlag;
/* 0x205624 unsigned char *[5] — five 0x11490-byte blocks of 10 plane slots each, sliced into mushroomFastFrames */
extern unsigned char *mushroomFastBuffers[5];
/* 0x205638 char * -> signed char[0x2a94] (Intro_Init) */
extern char *bongSound;
/* 0x20563c char * -> signed char[0x8f38] (Intro_Init) */
extern char *windSound;
/* 0x205640 unsigned char *[5] — the 5 zoom sheet planes, 0x24c0 apart in one 0xb7c0 block (42-byte rows) */
extern unsigned char *zoomSheetPlanes[5];
/* 0x205654 unsigned char *[5] — the 5 spin buffer planes, 0x20d0 apart in one 42000-byte block (42-byte rows,
   336x200): the decoded next spin group */
extern unsigned char *spinBufferBitMap[5];
/* 0x205668 unsigned char *[20] — [group * 5 + plane]: the still-packed spin3/spin4/sword/nwc planes (one block
   per group) */
extern unsigned char *spinPackedPlanes[20];
/* 0x205740 unsigned short[32] */
extern unsigned short intro_currentPalette[32];
/* 0x205784 BitMap (5 planes over zoomSheetPlanes, 42-byte rows) -> Bitmap 336x224, converted from
   zoomSheetPlanes after each change of them */
extern Bitmap *zoomSheetBitMap;
/* 0x2057ac short[360] */
extern short zoomTileOffsets[360];
/* 0x205ba2 BitMap -> Bitmap 320x200: skynclds */
extern Bitmap *skyBitMap;
/* 0x205bca Interrupt -> the frame handler installed by Intro_InstallVBlank (was: the Interrupt node of the
   VBlank server) */
extern FrameHandler vblankInterrupt;
/* 0x205be0 short */
extern short vblankCount;
/* 0x205bf6 unsigned char *[45] — [(frame - 8) * 5 + plane]: the planes of the fast-memory mushroom frames 8..16 */
extern unsigned char *mushroomFastFrames[45];
/* 0x205cbe unsigned short[32] */
extern unsigned short blackPalette[32];
/* 0x205cfe BitMap 4 planes 640x50 -> Bitmap 640x50, colour bit 3 = mask plane */
extern Bitmap *bcloudBitMap;
/* 0x205d26 BitMap 4 planes 640x39 -> Bitmap 640x39, colour bit 3 = mask plane */
extern Bitmap *mcloudBitMap;
/* 0x205d4e BitMap 4 planes 640x41 -> Bitmap 640x41, colour bit 3 = mask plane */
extern Bitmap *lcloudBitMap;
/* 0x205d76 BitMap 6 planes 320x200 -> Bitmap 320x200, colour bit 5 = bomtilesmask plane */
extern Bitmap *bomberTilesBitMap;
/* 0x205d9e BitMap -> Bitmap 320x200: vil */
extern Bitmap *villageBitMap;
/* 0x205dc6 char * -> signed char[0x3392] */
extern char *bomberSound;
/* 0x205dca char * -> signed char[0x3863] */
extern char *yehaSound;

#endif
