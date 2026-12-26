/* intro_data.h: constant tables of the intro program.
 * Verbatim from the DATA hunk of the original executable (addresses in the comments).
 */
#ifndef NW_INTRO_DATA_H
#define NW_INTRO_DATA_H

#include <stddef.h>

/* 0x2052c4 unsigned char[4] */
extern const unsigned char AUDIO_MAP_LEFT_FIRST[4];

/* 0x2052c8 unsigned char[4] */
extern const unsigned char AUDIO_MAP_RIGHT_FIRST[4];

/* 0x2053cc short[85] */
extern const short BIGB_CHUNK_SIZES[85];

/* 0x20548a short[5] */
extern const short BOMTILES_CHUNK_SIZES[5];

/* 0x2050a2 unsigned short[16] */
extern const unsigned short FWM_TABLE[16];

/* 0x2050c2 unsigned short[16] */
extern const unsigned short LWM_TABLE[16];

/* 0x205494 unsigned short[32] */
extern const unsigned short PALETTE_BOMBER[32];

/* 0x20530c unsigned short[32] */
extern const unsigned short PALETTE_CLOUD[32];

/* 0x20534c unsigned short[32] */
extern const unsigned short PALETTE_FLASH_A[32];

/* 0x20538c unsigned short[32] */
extern const unsigned short PALETTE_FLASH_B[32];

/* 0x204f90 unsigned short[32] */
extern const unsigned short PALETTE_SPACEMAP[32];

/* 0x2052cc unsigned short[32] */
extern const unsigned short PALETTE_UNUSED_ZERO[32];

/* 0x205476 short[5] */
extern const short SKYNCLDS_CHUNK_SIZES[5];

/* 0x204fda short[5] */
extern const short intro_SPACEMAP_CHUNK_SIZES[5];

/* 0x204fd0 short[5] */
extern const short SPIN2_CHUNK_SIZES[5];

/* 0x204fee short[4][5] — packed plane sizes of the 4 spin groups: spin3, spin4, sword, nwc */
extern const short SPIN_PACKED_CHUNK_SIZES[4][5];

/* 0x2050e2 long[25] */
extern const long SPIN_SRCOFS[25];

/* 0x200520 */
extern const char STR_AllIsWell[15];

/* 0x20045c */
extern const char STR_AssignFontsCmd[36];

/* 0x202212 */
extern const char intro_STR_AudioDevice[13];

/* 0x2045de */
extern const char intro_STR_DosLibrary[12];

/* 0x20317b */
extern const char STR_ErrBcloudBuf[27];

/* 0x2010b6 */
extern const char STR_ErrBitmapMem[34];

/* 0x203104 */
extern const char STR_ErrBomberSnd[22];

/* 0x201088 */
extern const char STR_ErrGraphicsLib[26];

/* 0x20105d */
extern const char STR_ErrIntuitionLib[26];

/* 0x2031b1 */
extern const char STR_ErrLcloudBuf[27];

/* 0x203196 */
extern const char STR_ErrMcloudBuf[27];

/* 0x2025fa */
extern const char STR_ErrMushroomChipBuf[30];

/* 0x202649 */
extern const char STR_ErrMushroomFastBuf[29];

/* 0x20446e */
extern const char STR_ErrOpenBcloud[21];

/* 0x204354 */
extern const char STR_ErrOpenBomberSnd[24];

/* 0x204404 */
extern const char STR_ErrOpenBomtiles[22];

/* 0x20443a */
extern const char STR_ErrOpenBomtilesMask[26];

/* 0x204501 */
extern const char STR_ErrOpenBomtilesMask2[26];

/* 0x2012dd */
extern const char STR_ErrOpenBong[18];

/* 0x2044cc */
extern const char STR_ErrOpenLcloud[21];

/* 0x20449d */
extern const char STR_ErrOpenMcloud[21];

/* 0x202d69 */
extern const char STR_ErrOpenNuke[18];

/* 0x201284 */
extern const char STR_ErrOpenNwc[19];

/* 0x2010a2 */
extern const char STR_ErrOpenScreen[20];

/* 0x202d27 */
extern const char STR_ErrOpenSiren[18];

/* 0x2043a2 */
extern const char STR_ErrOpenSkynclds[24];

/* 0x201169 */
extern const char STR_ErrOpenSpaceMap[19];

/* 0x2011ce */
extern const char STR_ErrOpenSpin2[19];

/* 0x2011fc */
extern const char STR_ErrOpenSpin3[19];

/* 0x20122a */
extern const char STR_ErrOpenSpin4[19];

/* 0x201258 */
extern const char STR_ErrOpenSword[19];

/* 0x2043d3 */
extern const char STR_ErrOpenVil[19];

/* 0x2012b3 */
extern const char STR_ErrOpenWind[18];

/* 0x2010d8 */
extern const char STR_ErrOpenWindow[21];

/* 0x20119b */
extern const char STR_ErrOpenZoom1[24];

/* 0x20112e */
extern const char STR_ErrPackedDataMem[28];

/* 0x20262f */
extern const char STR_ErrPackedFrameBuf[26];

/* 0x203148 */
extern const char STR_ErrSkyBuf[24];

/* 0x202618 */
extern const char STR_ErrSoundBuf[23];

/* 0x201113 */
extern const char STR_ErrSpinBufferMem[27];

/* 0x203160 */
extern const char STR_ErrTilesBuf[27];

/* 0x203130 */
extern const char STR_ErrVillageBuf[24];

/* 0x2010ed */
extern const char STR_ErrWindBuffer[10];

/* 0x20311a */
extern const char STR_ErrYehaBuf[22];

/* 0x2010f7 */
extern const char STR_ErrZoomSheetMem[28];

/* 0x201077 */
extern const char intro_STR_GraphicsLibrary[17];

/* 0x204a00 */
extern const char intro_STR_IconLibrary[13];

/* 0x20104b */
extern const char intro_STR_IntuitionLibrary[18];

/* 0x201038 */
extern const char STR_NotEnoughMemory[19];

/* 0x204454 */
extern const char STR_PathBcloud[26];

/* 0x202d39 */
extern const char STR_PathBigb[24];

/* 0x204336 */
extern const char STR_PathBomberSnd[30];

/* 0x2043e6 */
extern const char STR_PathBomtiles[30];

/* 0x20441a */
extern const char STR_PathBomtilesMask[32];

/* 0x2044e1 */
extern const char STR_PathBomtilesMask2[32];

/* 0x2012c5 */
extern const char STR_PathBong[24];

/* 0x2044b2 */
extern const char STR_PathLcloud[26];

/* 0x204483 */
extern const char STR_PathMcloud[26];

/* 0x202d51 */
extern const char STR_PathNuke[24];

/* 0x20126b */
extern const char STR_PathNwc[25];

/* 0x202d0e */
extern const char STR_PathSiren[25];

/* 0x204384 */
extern const char STR_PathSkynclds[30];

/* 0x20114a */
extern const char STR_PathSpaceMap[31];

/* 0x2011b3 */
extern const char STR_PathSpin2[27];

/* 0x2011e1 */
extern const char STR_PathSpin3[27];

/* 0x20120f */
extern const char STR_PathSpin4[27];

/* 0x20123d */
extern const char STR_PathSword[27];

/* 0x2043ba */
extern const char STR_PathVil[25];

/* 0x201297 */
extern const char STR_PathWindSnd[28];

/* 0x20436c */
extern const char STR_PathYeha[24];

/* 0x20117c */
extern const char STR_PathZoom1[31];

/* 0x200004 */
extern const char intro_STR_ProgramName[18];

/* 0x200480 */
extern const char STR_RunGameCmd[34];

/* 0x202204 */
extern const char intro_STR_SoundChannel[14];

/* 0x204728 */
extern const char intro_STR_StarConsole[2];

/* 0x204a14 */
extern const char STR_StarConsole2[2];

/* 0x201adc */
extern const char STR_VBlankName[18];

/* 0x204a0d */
extern const char intro_STR_Window[7];

/* 0x205480 short[5] */
extern const short VIL_CHUNK_SIZES[5];

/* 0x204fe4 short[5] */
extern const short ZOOM1_CHUNK_SIZES[5];

/* 0x20528a short[29] */
extern const short ZOOM_H[29];

/* 0x2051a2 short[29] */
extern const short ZOOM_TILE[29];

/* 0x205250 short[29] */
extern const short ZOOM_W[29];

/* 0x2051dc short[29] */
extern const short ZOOM_X[29];

/* 0x205216 short[29] */
extern const short ZOOM_Y[29];

#endif
