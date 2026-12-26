/*
 * intro.c: the intro program (0x200016-0x2024fe, without the scenes in scenes.c).
 * Set-up and loading (Intro_Init), the zoom into the planet and the spinning NWC logo (Intro_ZoomSpinScene), the
 * double buffering, the two blitter routines, the VBlank frame counter, the audio.device write requests and the
 * ByteRun1 unpacker. The mushroom and bomber scenes are in scenes.c.
 *
 * Buffer A is the screen's own bitmap (screenBitMap), buffer B the extra bitmapB; bufferFlag selects which one is
 * drawn into (planeTable.drawPlane) and which is shown. The blitter routines keep the original argument values
 * (byte offsets into 40-byte-per-row planes, the 42-byte-per-row zoom sheet) and work on the chunky Bitmaps.
 *
 * The intro was a separate program that ended in exit(0) after starting the game with Execute(); here it runs on
 * the game thread first, and Intro_Cleanup's exit returns from Intro_Run.
 */
#include <setjmp.h>
#include "intro.h"
#include "intro_data.h"
#include "scenes.h"
#include "../engine/aztec.h"

/* port: where Intro_Cleanup's exit(0) goes (Intro_Run returns) */
static jmp_buf introExit;

/* port: the channels the intro's write requests have allocated from audio.device (was: the device's allocation) */
static short audioChannelInUse[4];

/* port: was the screen bitmap's planes: the packed space.map planes are read into them before unpacking */
static unsigned char spaceMapPacked[8000];
/* port: was bitmapB.Planes[0..4] (5 x AllocMem(8000)): space.map is unpacked into them; bitmapB is the chunky
   form of these planes */
static unsigned char bitmapBPlaneMemory[5 * 8000];

/* port: the parts of the Workbench start-up message (argv when argc is 0) Intro_Main reads */
struct WBArg {
    long wa_Lock;
    char *wa_Name;
};
struct WBStartup {
    struct WBArg *sm_ArgList;      /* was: at offset 0x24, after the message and sm_Process/sm_Segment/sm_NumArgs */
};

/* port: runs the intro program; returns when it exits (was: the C start-up at 0x200000, which called
   Intro_Main and then exit()) */
void Intro_Run(short argc, char **argv)
{
    if (setjmp(introExit) == 0) {
        Intro_Main(argc, argv);
    }
}

/* port: was Open(path, MODE_OLDFILE): the file, or NULL when it does not exist */
IntroFile *IntroFile_Open(const char *path)
{
    IntroFile *fh;
    unsigned char *bytes;
    long size;

    bytes = readFile(path, &size);
    if (!bytes) return 0;
    fh = malloc(sizeof *fh);
    if (!fh) {
        free(bytes);
        return 0;
    }
    fh->bytes = bytes;
    fh->size = size;
    fh->pos = 0;
    return fh;
}

/* port: was Read(fh, buf, n): copies up to n bytes; returns the count (a NULL fh reads nothing) */
long IntroFile_Read(IntroFile *fh, void *buf, long n)
{
    long count;

    if (!fh) return 0;
    count = fh->size - fh->pos;
    if (n < count) count = n;
    if (count <= 0) return 0;
    memcpy(buf, fh->bytes + fh->pos, count);
    fh->pos += count;
    return count;
}

/* port: was Seek(fh, offset, OFFSET_CURRENT): returns the old position */
long IntroFile_Seek(IntroFile *fh, long offset)
{
    long old;

    if (!fh) return -1;
    old = fh->pos;
    fh->pos += offset;
    if (fh->pos < 0) fh->pos = 0;
    if (fh->pos > fh->size) fh->pos = fh->size;
    return old;
}

/* port: was Close(fh) */
void IntroFile_Close(IntroFile *fh)
{
    if (!fh) return;
    free(fh->bytes);
    free(fh);
}

/* port: the 0x835-long copy of the 5 spin buffer planes into the zoom sheet planes (the original repeated this
   loop inline at both places), then the chunky form of the sheet */
static void copySpinBufferToSheet(void)
{
    short plane;
    short n;
    unsigned char *s, *d;

    for (plane = 0; plane < 5; plane++) {
        s = spinBufferBitMap[plane];
        d = zoomSheetPlanes[plane];
        /* 0x835 longs = 8404 bytes: 4 more than a 0x20d0 plane (the first 4 bytes of the next plane, sheet
           row 200) */
        for (n = 0x834; n != -1; n--) {
            memcpy(d, s, 4);
            d += 4;
            s += 4;
        }
    }
    planesToBitmap((const unsigned char *const *)zoomSheetPlanes, 5, 336, 224, 42, zoomSheetBitMap);
}

/* port: was BeginIO(io) for the CMD_WRITE request: start its current chunk on its channel */
static void IntroSound_BeginWrite(IOAudio *io)
{
    SampleOpts opts;
    signed char *samples;
    unsigned short k;

    memset(&opts, 0, sizeof opts);
    if (io->ioa_Cycles == 0) {
        opts.loop = 1;      /* ioa_Cycles 0: until aborted */
        playSample(io->channel, (const signed char *)io->ioa_Data, io->ioa_Length, io->ioa_Period,
                   io->ioa_Volume, &opts);
        return;
    }
    if (io->ioa_Cycles == 1) {
        playSample(io->channel, (const signed char *)io->ioa_Data, io->ioa_Length, io->ioa_Period,
                   io->ioa_Volume, &opts);
        return;
    }
    samples = malloc(io->ioa_Length * io->ioa_Cycles);
    if (!samples) return;
    for (k = 0; k < io->ioa_Cycles; k++) {
        memcpy(samples + k * io->ioa_Length, io->ioa_Data, io->ioa_Length);
    }
    playSample(io->channel, samples, io->ioa_Length * io->ioa_Cycles, io->ioa_Period, io->ioa_Volume, &opts);
    free(samples);
}

/* 0x200016 Intro_CheckMouseSkip — take one IDCMP message; a left-button press sets the skip flag; returns the flag */
short Intro_CheckMouseSkip(void)
{
    InputEvent message;
    short got;
    short type, button;

    /* was: GetMsg(introWindow->UserPort). The window's IDCMP is MOUSEBUTTONS only, so other input was never
       queued: it is passed over here without counting as the message. */
    got = nextEvent(&message);
    while (got && message.type != EV_DOWN && message.type != EV_UP) got = nextEvent(&message);
    if (got) {
        type = message.type;            /* im_Class */
        button = message.button;        /* im_Code */
        /* was: ReplyMsg(message) */
        if (type == EV_DOWN && button == BUTTON_LEFT) {    /* MOUSEBUTTONS, SELECTDOWN */
            skipFlag = 1;
        }
    }
    return skipFlag;
}

/* 0x20007e Intro_SwapBuffers — point the draw planes at the hidden buffer and show the other one */
void Intro_SwapBuffers(void)
{
    if (bufferFlag == 0) {
        planeTable.drawPlane = planeTable.screenPlane;     /* draw into buffer A */
    } else {
        planeTable.drawPlane = bitmapB;                    /* was: the bitmapBPlaneCopy planes: draw into buffer B */
    }
    /* was: Forbid(); Disable(); */
    if (bufferFlag == 0) {
        /* was: the View's LOF/SHF copper lists = buffer B's; RasInfo and RastPort BitMap = &bitmapB */
        showBitmap(bitmapB);
    } else {
        /* was: the View's LOF/SHF copper lists = buffer A's; RasInfo and RastPort BitMap = the screen's */
        showBitmap(screenBitMap);
    }
    /* was: LoadView(view); Enable(); Permit(); */
}

/* 0x20025c Intro_FreeZoomBuffers — release the bong/wind samples, zoom sheet, spin buffer and packed spin groups */
void Intro_FreeZoomBuffers(void)
{
    short group;
    short plane;
    long size;

    if (bongSound) {
        free(bongSound);                    /* was: FreeMem(bongSound, 0x2a94) */
        bongSound = 0;
    }
    if (windSound) {
        free(windSound);                    /* was: FreeMem(windSound, 0x8f38) */
        windSound = 0;
    }
    if (zoomSheetPlanes[0]) {
        free(zoomSheetPlanes[0]);           /* was: FreeMem(zoomSheetPlanes[0], 0xb7c0) */
        zoomSheetPlanes[0] = 0;
        freeBitmap(zoomSheetBitMap);        /* port: the chunky form of the sheet */
        zoomSheetBitMap = 0;
    }
    if (spinBufferBitMap[0]) {
        free(spinBufferBitMap[0]);          /* was: FreeMem(spinBufferBitMap[0], 42000) */
        spinBufferBitMap[0] = 0;
    }
    for (group = 0; group < 4; group++) {
        size = 0;
        for (plane = 0; plane < 5; plane++) size += SPIN_PACKED_CHUNK_SIZES[group][plane];
        (void)size;     /* port: was the FreeMem size */
        if (spinPackedPlanes[group * 5]) {
            free(spinPackedPlanes[group * 5]);  /* was: FreeMem(spinPackedPlanes[group * 5], size) */
            spinPackedPlanes[group * 5] = 0;
        }
    }
}

/* 0x200354 Intro_Cleanup — free everything, then run the game (the intro process ends here) */
void Intro_Cleanup(const char *msg)
{
    short i;

    /* msg (an error text, or " All is well \n") is pushed by every caller but never used. */
    /* was: FindTask(0)->pr_WindowPtr = the saved window pointer */
    if (bufferFlag == 0) {
        /* was: FreeCprList of buffer A's LOF/SHF copper lists (0x205536, 0x20552e) */
    } else {
        /* was: FreeCprList of buffer B's LOF/SHF copper lists (0x20554a, 0x205546) */
    }
    if (bitmapB) {
        /* was: for (i = 0; i < 5; i++) if (bitmapB.Planes[i]) FreeMem(bitmapB.Planes[i], 8000) */
        freeBitmap(bitmapB);
        bitmapB = 0;
    }
    Intro_FreeZoomBuffers();
    Intro_FreeMushroomBuffers();
    Intro_FreeBomberBuffers();
    clearEvents();          /* was: if (introWindow) CloseWindow(introWindow) (its pending messages go with it) */
    if (screenBitMap) {
        freeBitmap(screenBitMap);   /* was: if (introScreen) CloseScreen(introScreen) */
        screenBitMap = 0;
    }
    planeTable.screenPlane = 0;
    planeTable.drawPlane = 0;
    /* was: if (GfxBase) CloseLibrary(GfxBase); if (IntuitionBase) CloseLibrary(IntuitionBase) */
    /* port: the closed screen vanishes during the game's start-up Delay; black stands in for it */
    for (i = 0; i < 32; i++) setColor(i, 0);
    /* was: Execute("Assign fonts: \"Nuclear war 1:fonts\"", 0, 0) (the engine maps fonts: itself) */
    /* was: Execute("\"Nuclear war 2:quick nuclear war\"", 0, 0) (the game runs after Intro_Run returns) */
    randSeed = 1;           /* port: the game was a new process: its rand() seed started at 1 */
    longjmp(introExit, 1);  /* was: exit(0) */
}

/* 0x2004a2 Intro_Main — run the intro: zoom/spin, bomber and mushroom scenes, each skippable by a click */
void Intro_Main(short argc, char **argv)
{
    char *name;

    skipFlag = 0;
    Intro_Init();
    if (argc == 0) {
        /* Started from Workbench: argv is the WBStartup message. An icon whose name starts with a lower-case
           'n' skips straight to the logo. */
        name = ((struct WBStartup *)argv)->sm_ArgList[0].wa_Name;
        if (*name == 'n') skipFlag = 1;
    }
    Intro_ZoomSpinScene();
    Intro_FreeZoomBuffers();
    Intro_CheckMouseSkip();
    if (skipFlag == 0) Intro_BomberScene();
    Intro_CheckMouseSkip();
    if (skipFlag == 0) Intro_MushroomScene();
    delayTicks(0x1e);       /* was: Delay(0x1e) */
    Intro_Cleanup(STR_AllIsWell);
}

/* 0x200530 Intro_Init — open the screen, allocate and load all zoom/spin data and sounds, fade in the palette */
void Intro_Init(void)
{
    long avail;
    IntroFile *fh;
    unsigned char *src, *dst;
    short group;
    short total;
    short i;
    long n;
    unsigned long secs, micros;
    unsigned short target, current;
    unsigned short targetBlue, targetGreen, targetRed;
    unsigned short blue, green, red;
    short done;

    avail = 0x200000L;      /* was: AvailMem(MEMF_CHIP) + AvailMem(MEMF_FAST) (port: 2 MB stands for them) */
    lowMemFlag = 0;
    if (avail < 260000) Intro_Cleanup(STR_NotEnoughMemory);
    if (avail < 500000) lowMemFlag = 1;
    /* was: savedWindowPtr = FindTask(0)->pr_WindowPtr */
    /* was: IntuitionBase = OpenLibrary("intuition.library", 0); if (!IntuitionBase) Intro_Cleanup(STR_ErrIntuitionLib) */
    /* was: GfxBase = OpenLibrary("graphics.library", 0); if (!GfxBase) Intro_Cleanup(STR_ErrGraphicsLib) */
    screenBitMap = newBitmap(320, 200);     /* was: introScreen = OpenScreen(&introNewScreen) (320x200x5, behind) */
    if (!screenBitMap) Intro_Cleanup(STR_ErrOpenScreen);
    /* was: InitBitMap(&bitmapB, 5, 320, 200); bitmapB.Planes[0..4] = AllocMem(8000, MEMF_CHIP|MEMF_CLEAR)
       (failure -> Intro_Cleanup(STR_ErrBitmapMem)) */
    bitmapB = newBitmap(320, 200);
    /* was: introNewWindow.Screen = introScreen; introWindow = OpenWindow(&introNewWindow) (failure ->
       Intro_Cleanup(STR_ErrOpenWindow)); remember the screen's ViewPort and RasInfo, ViewAddress()'s View and its
       copper list pointers, and the screen's BitMap */
    for (n = 0; n < 0x20; n++) {
        setColor((int)n, 0);        /* was: SetRGB4(introViewPort, n, 0, 0, 0) */
        intro_currentPalette[n] = 0;
    }
    currentTime(&secs, &micros);    /* was: CurrentTime(&secs, &micros) */
    /* ORIGINAL BUG: the long micros is pushed to the 16-bit srand(), which takes the high word: the seed is
       micros >> 16 (0..15). */
    srand((unsigned short)(micros >> 16));
    windSound = calloc(1, 0x8f38);  /* was: AllocMem(0x8f38, MEMF_CHIP|MEMF_CLEAR) */
    bongSound = calloc(1, 0x2a94);  /* was: AllocMem(0x2a94, MEMF_CHIP|MEMF_CLEAR) */
    if (!windSound) Intro_Cleanup(STR_ErrWindBuffer);
    zoomSheetPlanes[0] = calloc(1, 0xb7c0);     /* was: AllocMem(0xb7c0, MEMF_CHIP|MEMF_CLEAR) */
    if (!zoomSheetPlanes[0]) Intro_Cleanup(STR_ErrZoomSheetMem);
    zoomSheetPlanes[1] = zoomSheetPlanes[0] + 0x24c0;
    zoomSheetPlanes[2] = zoomSheetPlanes[0] + 0x4980;
    zoomSheetPlanes[3] = zoomSheetPlanes[0] + 0x6e40;
    zoomSheetPlanes[4] = zoomSheetPlanes[0] + 0x9300;
    /* was: InitBitMap(&zoomSheet, 5, 336, 1024); zoomSheet.Planes[0..4] = zoomSheetPlanes[0..4]
       (port: the chunky form holds the 224 rows the planes have) */
    zoomSheetBitMap = newBitmap(336, 224);
    /* was: AllocMem(42000, MEMF_CHIP|MEMF_CLEAR) (port: 4 more bytes for the 0x835-long sheet copy, which reads 4
       bytes past the last plane) */
    spinBufferBitMap[0] = calloc(1, 42000 + 4);
    if (!spinBufferBitMap[0]) Intro_Cleanup(STR_ErrSpinBufferMem);
    spinBufferBitMap[1] = spinBufferBitMap[0] + 0x20d0;
    spinBufferBitMap[2] = spinBufferBitMap[0] + 0x41a0;
    spinBufferBitMap[3] = spinBufferBitMap[0] + 0x6270;
    spinBufferBitMap[4] = spinBufferBitMap[0] + 0x8340;
    for (group = 0; group < 4; group++) {
        total = 0;
        for (i = 0; i < 5; i++) total = SPIN_PACKED_CHUNK_SIZES[group][i] + total;
        spinPackedPlanes[group * 5] = calloc(1, total);     /* was: AllocMem(total, MEMF_CHIP|MEMF_CLEAR) */
        if (!spinPackedPlanes[group * 5]) Intro_Cleanup(STR_ErrPackedDataMem);
        for (i = 1; i < 5; i++) {
            spinPackedPlanes[group * 5 + i] = spinPackedPlanes[group * 5 + i - 1] + SPIN_PACKED_CHUNK_SIZES[group][i - 1];
        }
    }
    for (i = 0; i < 0x168; i++) {
        /* tile i of the sheet: 21 tiles of 16x16 per row of 16 lines x 42 bytes */
        zoomTileOffsets[i] = i / 0x15 * 0x2a0 + i % 0x15 * 0x10 / 8;
    }

    fh = IntroFile_Open(STR_PathSpaceMap);
    if (!fh) Intro_Cleanup(STR_ErrOpenSpaceMap);
    for (i = 0; i < 5; i++) {
        IntroFile_Read(fh, spaceMapPacked, intro_SPACEMAP_CHUNK_SIZES[i]);     /* was: into screen plane i */
        src = spaceMapPacked;
        dst = bitmapBPlaneMemory + i * 8000;    /* was: bitmapB.Planes[i] */
        Intro_UnpackByteRun(&src, &dst, intro_SPACEMAP_CHUNK_SIZES[i], 8000);
        /* was: CopyMemQuick(bitmapB.Planes[i], screen plane i, 8000) (done for all planes below) */
    }
    {
        /* port: the chunky forms of the unpacked planes, in both buffers */
        const unsigned char *planes[5];
        for (i = 0; i < 5; i++) planes[i] = bitmapBPlaneMemory + i * 8000;
        planesToBitmap(planes, 5, 320, 200, 40, bitmapB);
        memcpy(screenBitMap->pixels, bitmapB->pixels, 320 * 200);
    }
    IntroFile_Close(fh);

    fh = IntroFile_Open(STR_PathZoom1);
    if (!fh) Intro_Cleanup(STR_ErrOpenZoom1);
    for (i = 0; i < 5; i++) {
        IntroFile_Read(fh, windSound, ZOOM1_CHUNK_SIZES[i]);       /* the wind buffer is the staging buffer */
        src = (unsigned char *)windSound;
        dst = zoomSheetPlanes[i];
        Intro_UnpackByteRun(&src, &dst, ZOOM1_CHUNK_SIZES[i], 0x24c0);
    }
    planesToBitmap((const unsigned char *const *)zoomSheetPlanes, 5, 336, 224, 42, zoomSheetBitMap);    /* port */
    IntroFile_Close(fh);

    fh = IntroFile_Open(STR_PathSpin2);
    if (!fh) Intro_Cleanup(STR_ErrOpenSpin2);
    for (i = 0; i < 5; i++) {
        IntroFile_Read(fh, windSound, SPIN2_CHUNK_SIZES[i]);
        src = (unsigned char *)windSound;
        dst = spinBufferBitMap[i];
        Intro_UnpackByteRun(&src, &dst, SPIN2_CHUNK_SIZES[i], 0x20d0);
    }
    IntroFile_Close(fh);

    fh = IntroFile_Open(STR_PathSpin3);
    if (!fh) Intro_Cleanup(STR_ErrOpenSpin3);
    for (i = 0; i < 5; i++) IntroFile_Read(fh, spinPackedPlanes[i], SPIN_PACKED_CHUNK_SIZES[0][i]);
    IntroFile_Close(fh);
    fh = IntroFile_Open(STR_PathSpin4);
    if (!fh) Intro_Cleanup(STR_ErrOpenSpin4);
    for (i = 0; i < 5; i++) IntroFile_Read(fh, spinPackedPlanes[5 + i], SPIN_PACKED_CHUNK_SIZES[1][i]);
    IntroFile_Close(fh);
    fh = IntroFile_Open(STR_PathSword);
    if (!fh) Intro_Cleanup(STR_ErrOpenSword);
    for (i = 0; i < 5; i++) IntroFile_Read(fh, spinPackedPlanes[10 + i], SPIN_PACKED_CHUNK_SIZES[2][i]);
    IntroFile_Close(fh);
    fh = IntroFile_Open(STR_PathNwc);
    if (!fh) Intro_Cleanup(STR_ErrOpenNwc);
    for (i = 0; i < 5; i++) IntroFile_Read(fh, spinPackedPlanes[15 + i], SPIN_PACKED_CHUNK_SIZES[3][i]);
    IntroFile_Close(fh);

    fh = IntroFile_Open(STR_PathWindSnd);
    if (!fh) Intro_Cleanup(STR_ErrOpenWind);
    IntroFile_Read(fh, windSound, 6);           /* the header, overwritten by the next read */
    IntroFile_Read(fh, windSound, 0x8f38);
    /* ORIGINAL BUG: the wind and bong files are never closed. */
    fh = IntroFile_Open(STR_PathBong);
    if (!fh) Intro_Cleanup(STR_ErrOpenBong);
    IntroFile_Read(fh, bongSound, 6);
    IntroFile_Read(fh, bongSound, 0x2a94);

    /* Fade from black up to PALETTE_SPACEMAP, one step per component every 4 frames (the screen is still behind,
       so only the time it takes is seen). */
    for (;;) {
        for (n = 0; n < 0x20; n++) {
            target = PALETTE_SPACEMAP[n];
            targetBlue = target & 0xf;
            targetGreen = target >> 4 & 0xf;
            targetRed = target >> 8 & 0xf;
            current = intro_currentPalette[n];
            blue = current & 0xf;
            green = current >> 4 & 0xf;
            red = current >> 8 & 0xf;
            if (blue < targetBlue) blue++;
            if (red < targetRed) red++;
            if (green < targetGreen) green++;
            intro_currentPalette[n] = blue | red << 8 | green << 4;
            setColor((int)n, intro_currentPalette[n]);  /* was: SetRGB4(introViewPort, n, red, green, blue) */
        }
        done = 1;
        for (n = 0; n < 0x20; n++) {
            if (intro_currentPalette[n] != PALETTE_SPACEMAP[n]) done = 0;
        }
        if (done) break;
        for (done = 0; done < 4; done++) {
            waitFrames(1);  /* was: WaitTOF() */
        }
    }
    bufferFlag = 1;
    /* was: ScreenToFront(introScreen); save the View's LOF/SHF copper lists (buffer A's) and clear them; RasInfo
       BitMap = &bitmapB; MakeVPort/MrgCop/LoadView; save the new copper lists (buffer B's) */
    showBitmap(bitmapB);
    Intro_InitDrawPlanes();
    Intro_SwapBuffers();
}

/* 0x2012f0 Intro_InitDrawPlanes — record the screen bitmap's planes (buffer A) for Intro_SwapBuffers */
void Intro_InitDrawPlanes(void)
{
    /* was: bitmapBPlaneCopy[0..4] = bitmapB.Planes[0..4] (Intro_SwapBuffers uses bitmapB itself) */
    planeTable.screenPlane = screenBitMap;     /* was: planeTable[0..4].screenPlane = the screen BitMap's Planes */
}

/* 0x201348 Intro_BlitCopyRect — blitter copy of a width x height rectangle from the zoom sheet (or the sky) to the
   draw planes, all 5 planes, shifted to dstX's pixel within its word */
void Intro_BlitCopyRect(short srcOff, short dstOff, short dstX, short width, short unused, short height,
                        short fromZoomSheet)
{
    long srcStart;
    unsigned short con0, con1;
    unsigned short firstMask, lastMask;
    unsigned short size;
    short dstMod, srcMod;
    short shift, words, rows, row, px;
    unsigned short mask;
    long dstStart, dstStride, srcStride, span;
    long dstRow, srcRow, di, si, dstLen, srcLen;
    Bitmap *src, *dst;

    if (height == 0) return;
    srcStart = srcOff;
    con1 = (dstX & 0xf) << 12;
    con1 &= 0xf000;                 /* BLTCON1: B shifted to dstX's pixel */
    con0 = 0x7ca;                   /* BLTCON0: B, C, D; D = A ? B : C (A = BLTADAT 0xffff, masked) */
    lastMask = 0xffff;
    if (dstX & 0xf) {
        firstMask = FWM_TABLE[dstX & 0xf];  /* pixels shift..15 of the first word */
        lastMask = LWM_TABLE[dstX & 0xf];   /* pixels 0..shift-1 of the last word */
        size = (width >> 4) + 1;
        size |= height << 6;
        dstMod = 40 - ((width >> 3) + 2);
        srcMod = 42 - ((width >> 3) + 2);
    } else {
        firstMask = 0xffff;
        lastMask = 0xffff;
        size = width >> 4;
        size |= height << 6;
        dstMod = 40 - (width >> 3);
        srcMod = 42 - (width >> 3);
    }
    if (fromZoomSheet == 0) srcMod -= 2;    /* the sky has 40-byte rows, the sheet 42 */
    if (dstMod < 0) dstMod = 0;
    if (srcMod < 0) srcMod = 0;
    (void)con0;
    /* was: for each plane p of 5: D6 = drawPlane[p] + dstOff, D4 = (fromZoomSheet ? zoomSheetPlanes[p] :
       skyBitMap.Planes[p]) + srcOff; WaitBlit; BLTCON0 = con0, BLTCON1 = con1, BLTAFWM = firstMask,
       BLTALWM = lastMask, BLTCPT = BLTDPT = D6, BLTBPT = D4, BLTCMOD = BLTDMOD = dstMod, BLTBMOD = srcMod,
       BLTAMOD = 0, BLTADAT = 0xffff, BLTSIZE = size.
       port: the 5 plane blits share one geometry: one pass over the chunky pixels does them all. */
    shift = con1 >> 12;
    words = size & 0x3f;
    if (words == 0) words = 64;
    rows = size >> 6;
    if (rows == 0) rows = 1024;
    src = fromZoomSheet ? zoomSheetBitMap : skyBitMap;
    dst = planeTable.drawPlane;
    if (!src || !dst) return;
    dstStart = ((long)dstOff & ~1L) * 8;    /* the blitter ignores bit 0 of its addresses */
    srcStart = (srcStart & ~1L) * 8;
    dstStride = (words * 2 + dstMod) * 8L;
    srcStride = (words * 2 + srcMod) * 8L;
    span = words * 16L;
    dstLen = (long)dst->width * dst->height;
    srcLen = (long)src->width * src->height;
    for (row = 0; row < rows; row++) {
        dstRow = dstStart + row * dstStride;
        srcRow = srcStart + row * srcStride;
        for (px = 0; px < span; px++) {
            mask = 0xffff;
            if (px < 16) mask &= firstMask;
            if (px >= span - 16) mask &= lastMask;
            if (((mask >> (15 - (px & 15))) & 1) == 0) continue;   /* A = 0: D = C (unchanged) */
            di = dstRow + px;
            si = srcRow + px - shift;   /* the pixels shifted in from the previous word are masked off above */
            if (di < 0 || di >= dstLen) continue;
            dst->pixels[di] = si >= 0 && si < srcLen ? src->pixels[si] & 0x1f : 0;
        }
    }
}

/* 0x2016b8 Intro_BlitMasked — blitter cookie-cut of a width x height rectangle of src through its plane maskPlane
   onto the draw planes */
void Intro_BlitMasked(short srcOff, short dstOff, short dstX, short width, short unused, short height, Bitmap *src,
                      short maskPlane)
{
    short srcStart;
    unsigned short con0, con1;
    unsigned short firstMask, lastMask;
    unsigned short size;
    short dstMod, srcMod;
    short bytesPerRow;
    short shift, words, rows, row, px, srcPx;
    long dstStart, srcStart8, dstStride, srcStride, span;
    long dstRow, srcRow, di, si, dstLen, srcLen;
    unsigned char colour;
    Bitmap *dst;

    if (height == 0) return;
    srcStart = srcOff;
    con1 = (dstX & 0xf) << 12;     /* BLTCON1: B shifted to dstX's pixel */
    con0 = con1 | 0xfca;            /* BLTCON0: A, B, C, D, A shifted too; D = A ? B : C */
    lastMask = 0xffff;
    bytesPerRow = src->width >> 3;  /* was: src->BytesPerRow */
    if (dstX & 0xf) {
        firstMask = 0xffff;
        lastMask = 0;               /* the extra word of A is masked off */
        size = (width >> 4) + 1;
        size |= height << 6;
        dstMod = 40 - ((width >> 3) + 2);
        srcMod = bytesPerRow - ((width >> 3) + 2);
    } else {
        firstMask = 0xffff;
        lastMask = 0xffff;
        size = width >> 4;
        size |= height << 6;
        dstMod = 40 - (width >> 3);
        srcMod = bytesPerRow - (width >> 3);
    }
    /* The modulos are not clamped here: a negative destination modulo (a 336-wide shifted cloud strip) makes the
       end of each row spill onto the start of the next, as on the hardware. */
    (void)con0;
    (void)firstMask;
    /* was: for each plane p of 5: D5 = src->Planes[maskPlane] + srcOff, D6 = drawPlane[p] + dstOff,
       D4 = src->Planes[p] + srcOff; WaitBlit; BLTAFWM = firstMask, BLTALWM = lastMask, BLTCPT = BLTDPT = D6,
       BLTCMOD = BLTDMOD = dstMod, BLTAMOD = BLTBMOD = srcMod (planes 0 and 1 only: they stay set), BLTBPT = D4,
       BLTAPT = D5, BLTCON0 = con0, BLTCON1 = con1, BLTSIZE = size. With maskPlane 3 (the 4-plane clouds) the
       plane 3 blit uses BLTCON0 = con1 | 0x0b0a (D = ~A & C) with BLTBDAT = 0, and the plane 4 blit
       con1 | 0x0bfa (D = A | C) after BLTBDAT = 0xffff: under the mask planes 0-2 are copied, plane 3 cleared,
       plane 4 set.
       port: the 5 plane blits share one geometry: one pass over the chunky pixels does them all. */
    shift = con1 >> 12;
    words = size & 0x3f;
    if (words == 0) words = 64;
    rows = size >> 6;
    if (rows == 0) rows = 1024;
    dst = planeTable.drawPlane;
    if (!dst) return;
    dstStart = ((long)dstOff & ~1L) * 8;
    srcStart8 = ((long)srcStart & ~1L) * 8;
    dstStride = (words * 2 + dstMod) * 8L;
    srcStride = (words * 2 + srcMod) * 8L;
    span = words * 16L;
    dstLen = (long)dst->width * dst->height;
    srcLen = (long)src->width * src->height;
    for (row = 0; row < rows; row++) {
        dstRow = dstStart + row * dstStride;
        srcRow = srcStart8 + row * srcStride;
        for (px = 0; px < span; px++) {
            srcPx = px - shift;     /* this row's A/B data */
            /* UNCERTAIN: for srcPx < 0 the blitter shifts in the previous A word (the previous row's last word,
               masked to 0 by BLTALWM when shifted; for the first row whatever the previous blit left). Taken as 0
               (no mask). */
            if (srcPx < 0) continue;
            if (srcPx >= span - 16 && ((lastMask >> (15 - (srcPx & 15))) & 1) == 0) continue;
            si = srcRow + srcPx;
            di = dstRow + px;
            /* UNCERTAIN: rows past the source bitmap (mcloud has 39 rows and is blitted as 40) read whatever
               memory follows it: taken as no mask. */
            if (si < 0 || si >= srcLen) continue;
            colour = src->pixels[si];
            if (((colour >> maskPlane) & 1) == 0) continue;
            if (di < 0 || di >= dstLen) continue;
            dst->pixels[di] = maskPlane == 3 ? 0x10 | (colour & 7) : colour & 0x1f;
        }
    }
}

/* 0x201a8e Intro_VBlankServer — vertical-blank interrupt: count frames */
void Intro_VBlankServer(void)
{
    /* was: geta4 around the body; returned 0 (the server chain goes on) */
    vblankCount++;
}

/* 0x201aa8 Intro_InstallVBlank — install `code` as the VBlank interrupt server ("Nuke War Vblank-1", pri 0) */
void Intro_InstallVBlank(FrameHandler code)
{
    /* was: vblankInterrupt.is_Data = 0; is_Code = code; ln_Type = NT_INTERRUPT; ln_Pri = 0;
       ln_Name = STR_VBlankName; AddIntServer(INTB_VERTB, &vblankInterrupt) */
    onFrame(code);
    vblankInterrupt = code;
}

/* 0x201aee Intro_RemoveVBlank — remove the VBlank interrupt server */
void Intro_RemoveVBlank(void)
{
    offFrame(vblankInterrupt);      /* was: RemIntServer(INTB_VERTB, &vblankInterrupt) */
}

/* 0x201b06 Intro_ZoomSpinScene — wind sound, 28-step zoom into the planet, then the spinning NWC logo (bong) */
void Intro_ZoomSpinScene(void)
{
    short step;
    long srcOff;
    short dstOff;
    short n;
    IOAudio *windIo;
    short x, y, width, height;
    short group, plane, passes, tile;
    IOAudio *bongIo;
    unsigned char *src, *dst;

    srcOff = 0;
    dstOff = 0;
    x = y = width = height = 0;
    group = plane = 0;
    bongIo = 0;
    windIo = IntroSound_Play(windSound, 0x8f38L, 2, 0x4ec, 0xd, 0);    /* played twice */
    delayTicks(0x78);       /* was: Delay(0x78) */
    Intro_InstallVBlank(Intro_VBlankServer);
    for (step = 0; step < 0x1c; step++) {
        Intro_CheckMouseSkip();
        if (skipFlag) break;
        x = ZOOM_X[step];
        y = ZOOM_Y[step];
        width = ZOOM_W[step];
        height = ZOOM_H[step];
        tile = ZOOM_TILE[step];
        srcOff = zoomTileOffsets[tile];
        dstOff = y * 40 + (x >> 3);
        /* was: OwnBlitter() */
        Intro_BlitCopyRect(srcOff, dstOff, x, width, height, height, 1);
        /* was: DisownBlitter() */
        bufferFlag = 1 - bufferFlag;
        Intro_SwapBuffers();
        if (step == 0x1b) {
            vblankCount = 0;
            copySpinBufferToSheet();    /* spin2 (the first logo frames) replaces the zoom tiles */
            for (n = vblankCount; n < 8; n++) {
                waitFrames(1);  /* was: WaitTOF() */
            }
        } else {
            for (n = 0; n < 8; n++) {
                waitFrames(1);  /* was: WaitTOF() */
            }
        }
    }
    do {
        if (skipFlag) {
            /* Skipped: show the final NWC logo frame at once. */
            group = 3;
            for (plane = 0; plane < 5; plane++) {
                src = spinPackedPlanes[group * 5 + plane];
                dst = zoomSheetPlanes[plane];
                Intro_UnpackByteRun(&src, &dst, SPIN_PACKED_CHUNK_SIZES[group][plane], 0x20d0);
            }
            planesToBitmap((const unsigned char *const *)zoomSheetPlanes, 5, 336, 224, 42, zoomSheetBitMap); /* port */
            x = 0;
            y = 0;
            width = 0x140;
            height = 200;
            /* was: OwnBlitter() */
            Intro_BlitCopyRect(0, 0, x, width, height, height, 1);
            /* was: DisownBlitter() */
            bufferFlag = 1 - bufferFlag;
            Intro_SwapBuffers();
            waitFrames(1);      /* was: WaitTOF() */
            /* was: OwnBlitter() */
            Intro_BlitCopyRect(0, 0, x, width, height, height, 1);
            /* was: DisownBlitter() */
            Intro_SwapBuffers();
            delayTicks(0x1e);   /* was: Delay(0x1e) */
            goto end;
        }
        /* The spin buffer holds 6 logo frames of 112x100 (3 across, 2 down); SPIN_SRCOFS picks one per step. */
        width = 0x70;
        height = 100;
        x = ZOOM_X[27] - 4;
        y = ZOOM_Y[27] - 4;
        dstOff = (x >> 3) + y * 40;
        step = 1;
        passes = 1;
        group = 0;
        plane = 0;
        src = spinPackedPlanes[group * 5 + plane];
        dst = spinBufferBitMap[plane];
        Intro_UnpackByteRun(&src, &dst, SPIN_PACKED_CHUNK_SIZES[group][plane], 0x20d0);
        plane = 1;
        do {
            Intro_CheckMouseSkip();
            if (skipFlag) break;
            /* Steps 18-23 (the sword frames) are blitted from the top of the screen, 149 or 196 rows tall. */
            if (step > 0x11 && step < 0x18) {
                switch (step) {
                case 0x15:
                    if (!bongIo) bongIo = IntroSound_Play(bongSound, 0x2a94L, 1, 0x2bc, 0x20, 0);
                    /* falls through */
                case 0x12:
                case 0x13:
                case 0x14:
                    y = 0;
                    dstOff = x >> 3;
                    height = 0x95;
                    break;
                case 0x16:
                case 0x17:
                    y = 0;
                    dstOff = x >> 3;
                    height = 0xc4;
                    break;
                }
            }
            srcOff = SPIN_SRCOFS[step];
            if (step == 0x18) {
                x = 0;
                y = 0;
                srcOff = 0;
                dstOff = 0;
                width = 0x140;
                height = 200;
            }
            /* was: OwnBlitter() */
            Intro_BlitCopyRect(srcOff, dstOff, x, width, height, height, 1);
            /* was: DisownBlitter() */
            bufferFlag = 1 - bufferFlag;
            Intro_SwapBuffers();
            /* port: the original loaded src and dst here, before the tests below (spinPackedPlanes[group * 5 +
               plane] is past the table when group is 4); they are loaded where they are used */
            vblankCount = 0;
            /* Each step unpacks one more plane of the next group; on the 6th the 6 new frames replace the sheet. */
            if (plane < 5) {
                if (group < 4) {
                    src = spinPackedPlanes[group * 5 + plane];
                    dst = spinBufferBitMap[plane];
                    Intro_UnpackByteRun(&src, &dst, SPIN_PACKED_CHUNK_SIZES[group][plane], 0x20d0);
                }
            } else {
                copySpinBufferToSheet();
            }
            for (n = vblankCount; n < 8; n++) {
                waitFrames(1);  /* was: WaitTOF() */
            }
            if (plane < 5) {
                plane++;
            } else {
                plane = 0;
                group++;
            }
            step++;
            if (step > 0x18) {
                step = 0;
                passes--;
            }
        } while (passes != 0);
    } while (skipFlag);
    /* The last logo frame into the hidden buffer too (not swapped), so both buffers hold it. */
    /* was: OwnBlitter() */
    Intro_BlitCopyRect(srcOff, dstOff, x, width, height, height, 1);
    /* was: DisownBlitter() */
end:
    Intro_RemoveVBlank();
    delayTicks(0x1e);       /* was: Delay(0x1e) */
    IntroSound_Stop(windIo);
    if (bongIo) IntroSound_Stop(bongIo);
    Intro_FreeZoomBuffers();
}

/* 0x2020d4 IntroSound_OpenChannel — create a write request on the first free channel of the left-first (or
   right-first) allocation map; *ioOut = the request */
void IntroSound_OpenChannel(short period, short volume, short cycles, long length, IOAudio **ioOut, short altMap)
{
    IOAudio *io;
    const unsigned char *map;
    short i, ch, channel;

    io = calloc(1, sizeof *io);     /* was: AllocMem(0x44, MEMF_PUBLIC|MEMF_CLEAR) */
    *ioOut = io;
    if (!io) return;
    /* was: io->ln_Pri = 10; io->mn_ReplyPort = CreatePort("Sound Channel", 0) (failure -> FreeMem(io, 0x44) and
       return, the out-pointer left set) */
    map = altMap ? AUDIO_MAP_RIGHT_FIRST : AUDIO_MAP_LEFT_FIRST;
    /* was: io->ioa_Data = map; io->ioa_Length = 4; if (OpenDevice("audio.device", 0, io, 0)) fail: the device
       allocates the first channel of the map that is free (1 = left 0, 8 = left 3, 2 = right 1, 4 = right 2) */
    channel = -1;
    for (i = 0; i < 4 && channel < 0; i++) {
        for (ch = 0; ch < 4; ch++) {
            if (map[i] & 1 << ch) break;
        }
        if (ch < 4 && !audioChannelInUse[ch]) channel = ch;
    }
    if (channel < 0) {
        /* was: DeletePort(io->mn_ReplyPort); FreeMem(io, 0x44) */
        free(io);
        /* ORIGINAL BUG: the out-pointer was left pointing at the freed request (port: cleared) */
        *ioOut = 0;
        return;
    }
    audioChannelInUse[channel] = 1;
    io->channel = channel;
    /* was: io->io_Flags = ADIOF_PERVOL; io->io_Command = CMD_WRITE */
    io->ioa_Period = period;
    io->ioa_Volume = volume;
    /* Samples of 0x1ffb8 bytes or more are written in chunks (IntroSound_Play), each played once. */
    if ((unsigned long)length < 0x1ffb8) {
        io->ioa_Cycles = cycles;
    } else {
        io->ioa_Cycles = 1;
    }
}

/* 0x202220 IntroSound_Play — play length bytes of samples cycles times (0 = until stopped) on a free channel;
   returns the request for IntroSound_Stop */
IOAudio *IntroSound_Play(char *data, long length, short cycles, short period, short volume, short altMap)
{
    unsigned long remaining;
    short done;
    short repeats;
    char *ptr;
    IOAudio *io;

    remaining = 0;
    done = 0;
    if (cycles) {
        repeats = cycles - 1;
    } else {
        repeats = -1;
    }
    ptr = data;
    IntroSound_OpenChannel(period, volume, cycles, length, &io, altMap);
    /* ORIGINAL BUG: a failed OpenChannel was not tested: the original went on with the freed request
       (port: returns no request) */
    if (!io) return 0;
    IntroSound_SetFirstChunk(&remaining, length, &ptr, io);
    IntroSound_BeginWrite(io);      /* was: BeginIO(io) */
    if (remaining == 0) return io;
    /* A sample longer than one chunk (none in the intro): stay here, writing the next chunk (and the whole sample
       again, repeats more times) each time the last one has played. */
    for (;;) {
        if (done) {
            IntroSound_Stop(io);
            /* UNCERTAIN: the original returned the D0 IntroSound_Stop left (the result of FreeMem) */
            io = 0;
            return io;
        }
        if (!isPlaying(io->channel)) {     /* was: CheckIO(io) */
            if (remaining) {
                IntroSound_SetNextChunk(&remaining, &ptr, io);
                IntroSound_BeginWrite(io);  /* was: BeginIO(io) */
                if (remaining == 0 && repeats == 0) return io;
            } else if (repeats) {
                ptr = data;
                IntroSound_SetFirstChunk(&remaining, length, &ptr, io);
                IntroSound_BeginWrite(io);  /* was: BeginIO(io) */
                if (repeats > 0) repeats--;
            } else {
                done = 1;
            }
        } else {
            waitTick();     /* port: let the sound play (the original spun on CheckIO) */
        }
    }
}

/* 0x202340 IntroSound_Stop — abort the request, release its channel and free it */
void IntroSound_Stop(IOAudio *io)
{
    /* ORIGINAL BUG: there was no NULL test (the bomber scene stops a yeha request that may never have started) */
    if (!io) return;
    stopChannel(io->channel);       /* was: AbortIO(io) */
    audioChannelInUse[io->channel] = 0;     /* was: if (io->io_Device) CloseDevice(io) */
    /* was: DeletePort(io->mn_ReplyPort) */
    free(io);                       /* was: FreeMem(io, 0x44) */
}

/* 0x20239a IntroSound_SetFirstChunk — point the request at the first (at most 0x1ffb8-byte) chunk of a sample */
void IntroSound_SetFirstChunk(unsigned long *remaining, unsigned long length, char **ptr, IOAudio *io)
{
    if (length < 0x1ffb9) {
        *remaining = length;
    } else {
        *remaining = 0x1ffb8;
    }
    io->ioa_Length = *remaining;
    io->ioa_Data = *ptr;
    if (*remaining == length) {
        *remaining = 0;
    } else {
        *remaining = length - 0x1ffb8;
        *ptr += 0x1ffb8;
    }
}

/* 0x202406 IntroSound_SetNextChunk — point the request at the next chunk of the sample */
void IntroSound_SetNextChunk(unsigned long *remaining, char **ptr, IOAudio *io)
{
    if (*remaining < 0x1ffb9) {
        io->ioa_Length = *remaining;
        io->ioa_Data = *ptr;
        *remaining = 0;
    } else {
        io->ioa_Length = 0x1ffb8;
        io->ioa_Data = *ptr;
        *remaining -= 0x1ffb8;
        *ptr += 0x1ffb8;
    }
}

/* 0x202466 Intro_UnpackByteRun — ByteRun1 decoder: unpack until dstLen bytes are written, advancing *src and *dst;
   returns 1 */
short Intro_UnpackByteRun(unsigned char **src, unsigned char **dst, short srcLen, short dstLen)
{
    short inLeft;
    short outLeft;
    short n;
    unsigned char *s, *d;
    unsigned char v;

    inLeft = srcLen;        /* counted down, never tested */
    outLeft = dstLen;
    d = *dst;
    s = *src;
    while (outLeft != 0) {
        inLeft--;
        n = (signed char)*s++;
        if (n >= 0) {
            /* 0..127: copy n + 1 bytes */
            n++;
            inLeft -= n;
            outLeft -= n;
            do {
                *d++ = *s++;
            } while (--n != 0);
        } else if (n != -0x80) {
            /* -127..-1: repeat the next byte 1 - n times (-128 is a no-op) */
            n = -n + 1;
            inLeft--;
            outLeft -= n;
            v = *s++;
            do {
                *d++ = v;
            } while (--n != 0);
        }
    }
    (void)inLeft;
    *src = s;
    *dst = d;
    return 1;
}
