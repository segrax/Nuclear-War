/* intro_globals.c: definitions of the globals declared in intro_globals.h (see there). */
#include "intro_globals.h"

short skipFlag;
short bufferFlag;
PlanePair planeTable;
Bitmap *screenBitMap;
Bitmap *bitmapB;
char *mushroomSoundBuffer;
unsigned char *mushroomPackedBuffer;
unsigned char *mushroomChipFrames[40];
short lowMemFlag;
unsigned char *mushroomFastBuffers[5];
char *bongSound;
char *windSound;
unsigned char *zoomSheetPlanes[5];
unsigned char *spinBufferBitMap[5];
unsigned char *spinPackedPlanes[20];
unsigned short intro_currentPalette[32];
Bitmap *zoomSheetBitMap;
short zoomTileOffsets[360];
Bitmap *skyBitMap;
FrameHandler vblankInterrupt;
short vblankCount;
unsigned char *mushroomFastFrames[45];
unsigned short blackPalette[32];
Bitmap *bcloudBitMap;
Bitmap *mcloudBitMap;
Bitmap *lcloudBitMap;
Bitmap *bomberTilesBitMap;
Bitmap *villageBitMap;
char *bomberSound;
char *yehaSound;
