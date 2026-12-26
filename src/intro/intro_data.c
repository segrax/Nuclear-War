/* intro_data.c: the constant tables declared in intro_data.h (verbatim from the DATA hunk). */
#include "intro_data.h"

const unsigned char AUDIO_MAP_LEFT_FIRST[4] = { 1, 8, 2, 4 };

const unsigned char AUDIO_MAP_RIGHT_FIRST[4] = { 2, 4, 1, 8 };

const short BIGB_CHUNK_SIZES[85] = {
    475, 462, 464, 449, 464, 722, 613, 675, 544, 675, 1531, 1232, 1063, 1027, 1462, 2436, 2103, 1907, 1664, 1766,
    3772, 3403, 2947, 2466, 2738, 5611, 5044, 4360, 2796, 3072, 6695, 6036, 4614, 3548, 3876, 6843, 6687, 6111,
    5359, 2764, 6995, 6846, 5794, 2738, 2209, 6917, 6141, 4122, 2581, 2158, 6926, 6220, 2293, 2508, 1993, 6816,
    5249, 2049, 2261, 1710, 6757, 5388, 2482, 2620, 1951, 6502, 5133, 2801, 3042, 1472, 6630, 4974, 3106, 2913,
    1951, 6913, 5204, 3254, 2909, 1547, 6944, 5370, 3886, 2971, 1503,
};

const short BOMTILES_CHUNK_SIZES[5] = { 4612, 4114, 2971, 2764, 2572 };

const unsigned short FWM_TABLE[16] = { 0xffff, 0x7fff, 0x3fff, 0x1fff, 0xfff, 0x7ff, 0x3ff, 0x1ff, 0xff, 0x7f, 0x3f, 0x1f, 0xf, 0x7, 0x3, 0x1 };

const unsigned short LWM_TABLE[16] = {
    0xffff, 0x8000, 0xc000, 0xe000, 0xf000, 0xf800, 0xfc00, 0xfe00, 0xff00, 0xff80, 0xffc0, 0xffe0, 0xfff0, 0xfff8,
    0xfffc, 0xfffe,
};

const unsigned short PALETTE_BOMBER[32] = {
    0x0, 0x500, 0x800, 0xa00, 0xd00, 0xe30, 0xe60, 0xf90, 0xfa3, 0xfc5, 0xfd8, 0xfea, 0x22, 0x22, 0x102, 0x203,
    0x214, 0x325, 0x427, 0x538, 0x64a, 0x86b, 0xb9d, 0xecf, 0x111, 0x222, 0x444, 0x555, 0x888, 0xaaa, 0xccc, 0xfff,
};

const unsigned short PALETTE_CLOUD[32] = {
    0x0, 0x500, 0x800, 0xa00, 0xd00, 0xe30, 0xe60, 0xf90, 0xfa3, 0xfc5, 0xfd8, 0xfea, 0x32, 0x153, 0x102, 0x203,
    0x214, 0x325, 0x427, 0x538, 0x64a, 0x86b, 0xb9d, 0xecf, 0x111, 0x222, 0x444, 0x666, 0x888, 0xaaa, 0xccc, 0xfff,
};

const unsigned short PALETTE_FLASH_A[32] = {
    0xfff, 0xfc5, 0xfd8, 0xfff, 0xfff, 0xe30, 0xfff, 0xfff, 0xfa3, 0xfc5, 0xfd8, 0xfea, 0xfff, 0xfff, 0xfff, 0xfff,
    0xfff, 0xfff, 0xfff, 0xfff, 0xfff, 0xecf, 0xfff, 0xfff, 0xfff, 0xfff, 0xfff, 0xfff, 0xecf, 0xaaa, 0xccc, 0xfff,
};

const unsigned short PALETTE_FLASH_B[32] = {
    0xfff, 0xfc5, 0xfc5, 0xfa3, 0xfd8, 0xfc5, 0xe60, 0xf90, 0xfa3, 0xfc5, 0xfd8, 0xfea, 0xfea, 0xfd8, 0xfff, 0xfea,
    0xfd8, 0xfc5, 0xfa3, 0xf90, 0xfea, 0xfd8, 0xfc5, 0xfa3, 0xfea, 0xfd8, 0xfc5, 0xfa3, 0xf90, 0xaaa, 0xccc, 0xfff,
};

const unsigned short PALETTE_SPACEMAP[32] = {
    0x0, 0xc00, 0x400, 0x721, 0xb32, 0xf42, 0xf85, 0xfb7, 0x12, 0x35, 0x48, 0x5c, 0x6f, 0x38f, 0x7af, 0xacf, 0x520,
    0x730, 0x950, 0xb60, 0xd81, 0xfa1, 0xfb6, 0xfda, 0x322, 0x433, 0x644, 0x766, 0x977, 0xa99, 0xcbb, 0xfff,
};

const unsigned short PALETTE_UNUSED_ZERO[32] = {
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
};

const short SKYNCLDS_CHUNK_SIZES[5] = { 1994, 7925, 7889, 7918, 871 };

const short intro_SPACEMAP_CHUNK_SIZES[5] = { 2064, 681, 608, 5431, 613 };

const short SPIN2_CHUNK_SIZES[5] = { 7616, 7317, 6143, 6906, 4334 };

const short SPIN_PACKED_CHUNK_SIZES[4][5] = {
    { 7532, 7232, 5842, 6921, 3690 },   /* spin3 */
    { 7513, 7259, 5348, 6502, 3097 },   /* spin4 */
    { 5556, 4430, 3840, 5720, 2698 },   /* sword */
    { 5527, 4462, 4256, 5804, 3518 },   /* nwc */
};

const long SPIN_SRCOFS[25] = { 0, 14, 28, 4200, 4214, 4228, 0, 14, 28, 4200, 4214, 4228, 0, 14, 28, 4200, 4214, 4228, 0, 0, 14, 14, 28, 28, 0 };

const char STR_AllIsWell[15] = " All is well \n";

const char STR_AssignFontsCmd[36] = "Assign fonts: \"Nuclear war 1:fonts\"";

const char intro_STR_AudioDevice[13] = "audio.device";

const char intro_STR_DosLibrary[12] = "dos.library";

const char STR_ErrBcloudBuf[27] = "Can't alloc bcloud buf 8K\n";

const char STR_ErrBitmapMem[34] = "Can't Allocate Memory for Bitmap\n";

const char STR_ErrBomberSnd[22] = "Can't allocat bomber\n";

const char STR_ErrGraphicsLib[26] = "Can't Open Graphics Lib!\n";

const char STR_ErrIntuitionLib[26] = "Can't Open Intution Lib!\n";

const char STR_ErrLcloudBuf[27] = "Can't alloc lcloud buf 8K\n";

const char STR_ErrMcloudBuf[27] = "Can't alloc mcloud buf 8K\n";

const char STR_ErrMushroomChipBuf[30] = "Can't Allocate chip buf 7080\n";

const char STR_ErrMushroomFastBuf[29] = "Can't Allocate fast buf 49K\n";

const char STR_ErrOpenBcloud[21] = "Can't Open bckloud!\n";

const char STR_ErrOpenBomberSnd[24] = "Can't Open skynclds.z!\n";

const char STR_ErrOpenBomtiles[22] = "Can't Open bomtiles!\n";

const char STR_ErrOpenBomtilesMask[26] = "Can't Open bomtilesmask!\n";

const char STR_ErrOpenBomtilesMask2[26] = "Can't Open bomtilesmask!\n";

const char STR_ErrOpenBong[18] = "Can't Open wind!\n";

const char STR_ErrOpenLcloud[21] = "Can't Open bckloud!\n";

const char STR_ErrOpenMcloud[21] = "Can't Open bckloud!\n";

const char STR_ErrOpenNuke[18] = "Can't Open nuke!\n";

const char STR_ErrOpenNwc[19] = "Can't Open sword!\n";

const char STR_ErrOpenScreen[20] = "Can't Open Screen!\n";

const char STR_ErrOpenSiren[18] = "Can't Open nuke!\n";

const char STR_ErrOpenSkynclds[24] = "Can't Open skynclds.z!\n";

const char STR_ErrOpenSpaceMap[19] = "Can't Open space!\n";

const char STR_ErrOpenSpin2[19] = "Can't Open spin2!\n";

const char STR_ErrOpenSpin3[19] = "Can't Open spin4!\n";

const char STR_ErrOpenSpin4[19] = "Can't Open spin4!\n";

const char STR_ErrOpenSword[19] = "Can't Open sword!\n";

const char STR_ErrOpenVil[19] = "Can't Open vil.z!\n";

const char STR_ErrOpenWind[18] = "Can't Open wind!\n";

const char STR_ErrOpenWindow[21] = "Can't Open Window!1\n";

const char STR_ErrOpenZoom1[24] = "Can't Open smalltiles!\n";

const char STR_ErrPackedDataMem[28] = "Can't Allocate pakceddata \n";

const char STR_ErrPackedFrameBuf[26] = "Can't Unpackbuf buf 6.9K\n";

const char STR_ErrSkyBuf[24] = "Can't alloc sky buf 8K\n";

const char STR_ErrSoundBuf[23] = "Can't allocate sound.\n";

const char STR_ErrSpinBufferMem[27] = "Can't Allocate ondeck 42K\n";

const char STR_ErrTilesBuf[27] = "Can't alloc bcloud buf 8K\n";

const char STR_ErrVillageBuf[24] = "Can't alloc sky buf 8K\n";

const char STR_ErrWindBuffer[10] = "No door!\n";

const char STR_ErrYehaBuf[22] = "Can't allocat bomber\n";

const char STR_ErrZoomSheetMem[28] = "Can't Allocate current 47K\n";

const char intro_STR_GraphicsLibrary[17] = "graphics.library";

const char intro_STR_IconLibrary[13] = "icon.library";

const char intro_STR_IntuitionLibrary[18] = "intuition.library";

const char STR_NotEnoughMemory[19] = "Not enough memory.";

const char STR_PathBcloud[26] = "Nuclear War 1:data/bcloud";

const char STR_PathBigb[24] = "Nuclear war 1:data/bigb";

const char STR_PathBomberSnd[30] = "Nuclear War 1:data/bomber.snd";

const char STR_PathBomtiles[30] = "Nuclear War 1:data/bomtiles.z";

const char STR_PathBomtilesMask[32] = "Nuclear War 1:data/bomtilesmask";

const char STR_PathBomtilesMask2[32] = "Nuclear War 1:data/bomtilesmask";

const char STR_PathBong[24] = "Nuclear War 1:data/bong";

const char STR_PathLcloud[26] = "Nuclear War 1:data/lcloud";

const char STR_PathMcloud[26] = "Nuclear War 1:data/mcloud";

const char STR_PathNuke[24] = "Nuclear war 1:data/nuke";

const char STR_PathNwc[25] = "Nuclear War 1:data/nwc.z";

const char STR_PathSiren[25] = "Nuclear war 1:data/siren";

const char STR_PathSkynclds[30] = "Nuclear War 1:data/skynclds.z";

const char STR_PathSpaceMap[31] = "Nuclear War 1:data/space.map.z";

const char STR_PathSpin2[27] = "Nuclear War 1:data/spin2.z";

const char STR_PathSpin3[27] = "Nuclear War 1:data/spin3.z";

const char STR_PathSpin4[27] = "Nuclear War 1:data/spin4.z";

const char STR_PathSword[27] = "Nuclear War 1:data/sword.z";

const char STR_PathVil[25] = "Nuclear War 1:data/vil.z";

const char STR_PathWindSnd[28] = "Nuclear War 1:data/wind.snd";

const char STR_PathYeha[24] = "Nuclear War 1:data/yeha";

const char STR_PathZoom1[31] = "Nuclear War 1:data/zoom1.dat.z";

const char intro_STR_ProgramName[18] = "Nuclear War Intro";

const char STR_RunGameCmd[34] = "\"Nuclear war 2:quick nuclear war\"";

const char intro_STR_SoundChannel[14] = "Sound Channel";

const char intro_STR_StarConsole[2] = "*";

const char STR_StarConsole2[2] = "*";

const char STR_VBlankName[18] = "Nuke War Vblank-1";

const char intro_STR_Window[7] = "WINDOW";

const short VIL_CHUNK_SIZES[5] = { 6053, 6367, 5912, 5854, 4612 };

const short ZOOM1_CHUNK_SIZES[5] = { 7084, 6897, 5659, 7570, 3798 };

const short ZOOM_H[29] = {
    16, 16, 16, 16, 16, 16, 16, 16, 16, 32, 32, 32, 32, 32, 32, 32, 32, 48, 48, 48, 48, 64, 64, 64, 80, 80, 96, 96,
    0,
};

const short ZOOM_TILE[29] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 21, 23, 25, 27, 29, 63, 65, 67, 10, 13, 16, 105, 108, 70, 74, 189, 79, 175, 181, 0 };

const short ZOOM_W[29] = {
    16, 16, 16, 16, 16, 16, 16, 16, 16, 32, 32, 32, 32, 32, 32, 32, 48, 48, 48, 48, 48, 64, 64, 80, 80, 80, 96,
    112, 0,
};

const short ZOOM_X[29] = {
    161, 160, 159, 159, 158, 157, 156, 155, 153, 151, 150, 149, 148, 147, 146, 145, 143, 142, 140, 138, 136, 132,
    130, 126, 124, 119, 117, 113, 0,
};

const short ZOOM_Y[29] = {
    99, 98, 98, 97, 97, 96, 95, 94, 93, 91, 90, 90, 88, 87, 86, 84, 83, 81, 79, 78, 76, 73, 70, 67, 63, 61, 58, 54,
    0,
};
