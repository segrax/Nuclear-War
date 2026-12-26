/*
 * scenes.c: the scenes of the intro program (0x20013e and 0x202500-0x2042ff): the mushroom scene (siren while
 * the mushroom frames load from disk, the nuke flash, the mushroom cloud animation) and the bomber scene (the
 * bomber over the village between three parallax cloud layers, the doors opening and the bomb with its rider),
 * with their buffer allocation and release.
 *
 * The mushroom frames stay raw plane memory, as allocated, and are converted into the draw buffer when shown.
 * The bomber scene's pictures are chunky Bitmaps; their planes are unpacked into port staging planes first and
 * converted once loaded.
 */
#include "intro.h"
#include "intro_data.h"
#include "scenes.h"
#include "../engine/aztec.h"

/* port: was bitmapB.Planes[i]: the packed sky, village and tile planes were read into buffer B (hidden then) */
static unsigned char bomberStaging[8000];
/* port: was skyBitMap.Planes[0..4] (one 40000-byte block) */
static unsigned char skyPlanes[5][8000];
/* port: was villageBitMap.Planes[0..4] (one 40000-byte block) */
static unsigned char vilPlanes[5][8000];
/* port: was bomberTilesBitMap.Planes[0..5] (one 48000-byte block; plane 5 = the bomtilesmask) */
static unsigned char tilePlanes[6][8000];
/* port: was bcloudBitMap.Planes[0..3] (4000 bytes apart in one 16000-byte block) */
static unsigned char bcloudPlanes[4][4000];
/* port: was mcloudBitMap.Planes[0..3] (0xc30 bytes apart in one 0x30c0-byte block) */
static unsigned char mcloudPlanes[4][0xc30];
/* port: was lcloudBitMap.Planes[0..3] (0xcd0 bytes apart in one 0x3340-byte block) */
static unsigned char lcloudPlanes[4][0xcd0];

/* 0x20013e Intro_FreeMushroomBuffers — release the mushroom frame bitmaps and sound/packed buffers (safe to call twice). */
void Intro_FreeMushroomBuffers(void)
{
    short plane, frame;

    if (mushroomSoundBuffer) {
        free(mushroomSoundBuffer);                  /* was: FreeMem(mushroomSoundBuffer, 0x7ff8) */
        mushroomSoundBuffer = 0;
    }
    if (mushroomPackedBuffer) {
        free(mushroomPackedBuffer);                 /* was: FreeMem(mushroomPackedBuffer, 0x1b53) */
        mushroomPackedBuffer = 0;
    }
    for (plane = 0; plane < 5; plane++) {
        for (frame = 0; frame < (lowMemFlag == 0 ? 8 : 6); frame++) {
            if (mushroomChipFrames[frame * 5 + plane]) {
                free(mushroomChipFrames[frame * 5 + plane]);    /* was: FreeMem(..., 0x1ba8) */
                mushroomChipFrames[frame * 5 + plane] = 0;
            }
        }
    }
    if (lowMemFlag == 0) {
        for (plane = 0; plane < 5; plane++) {
            if (mushroomFastBuffers[plane]) {
                free(mushroomFastBuffers[plane]);       /* was: FreeMem(mushroomFastBuffers[plane], 0x11490) */
                mushroomFastBuffers[plane] = 0;
            }
        }
    }
}

/* 0x202500 Intro_AllocMushroomBuffers — create the mushroom frame bitmaps and the sound/packed buffers. */
void Intro_AllocMushroomBuffers(void)
{
    short plane, frame;
    unsigned char *mem;

    for (plane = 0; plane < 5; plane++) {
        for (frame = 0; frame < (lowMemFlag == 0 ? 8 : 6); frame++) {
            mem = calloc(1, 0x1ba8);                /* was: AllocMem(0x1ba8, MEMF_CHIP) */
            mushroomChipFrames[frame * 5 + plane] = mem;
            if (mem == 0) Intro_Cleanup(STR_ErrMushroomChipBuf);
        }
    }
    mushroomSoundBuffer = calloc(1, 0x7ff8);        /* was: AllocMem(0x7ff8, MEMF_CHIP) */
    if (mushroomSoundBuffer == 0) Intro_Cleanup(STR_ErrSoundBuf);
    mushroomPackedBuffer = calloc(1, 0x1b53);       /* was: AllocMem(0x1b53, MEMF_CHIP) */
    if (mushroomPackedBuffer == 0) Intro_Cleanup(STR_ErrPackedFrameBuf);
    if (lowMemFlag == 0) {
        for (plane = 0; plane < 5; plane++) {
            mem = calloc(1, 0x11490);               /* was: AllocMem(0x11490, MEMF_FAST|MEMF_CLEAR) */
            mushroomFastBuffers[plane] = mem;
            if (mem == 0) Intro_Cleanup(STR_ErrMushroomFastBuf);
        }
    }
}

/* 0x202666 Intro_MushroomScene — siren while loading the mushroom frames, nuke flash, then the mushroom animation with the explosion sound. */
void Intro_MushroomScene(void)
{
    IntroFile *fh;
    IOAudio *io;
    short frame, plane, k, size;
    unsigned char *src, *dst;
    const unsigned char *planes[5];
    double diskFrames;
    int whole;

    io = 0;
    bufferFlag = 1;
    Intro_SwapBuffers();
    setPalette(blackPalette, 32);                   /* was: LoadRGB4(vp, blackPalette, 32) */
    /* was: for (plane = 0; plane < 5; plane++) CopyMemQuick(screen plane, bitmapB.Planes[plane], 8000) */
    memcpy(bitmapB->pixels, screenBitMap->pixels, (size_t)320 * 200);
    /* UNCERTAIN: the 40000-byte copy and the copper rebuild below kept the black palette on screen for about a
       frame; one frame is waited so the blackout stays visible. */
    waitFrames(1);
    setPalette(PALETTE_CLOUD, 32);                  /* was: LoadRGB4(vp, PALETTE_CLOUD, 32) */
    /* was: FreeCprList(the two saved copper lists of buffer B); MakeVPort(view, vp); MrgCop(view); LoadView(view) */
    bufferFlag = 1;
    /* was: save the copper lists of buffer A and clear them; RasInfo->BitMap = &bitmapB; MakeVPort(view, vp);
       MrgCop(view); LoadView(view); save the new lists as buffer B's */
    Intro_InitDrawPlanes();
    bufferFlag = 1;
    Intro_SwapBuffers();

    Intro_AllocMushroomBuffers();
    if (lowMemFlag == 0) {
        /* the 5 fast blocks hold the planes of frames 8..16: block p holds plane p of each, 0x1ba8 bytes apart */
        for (k = 0; k < 9; k++) {
            for (plane = 0; plane < 5; plane++)
                mushroomFastFrames[k * 5 + plane] = mushroomFastBuffers[plane] + k * 0x1ba8;
        }
    }

    fh = IntroFile_Open(STR_PathSiren);
    if (!fh) Intro_Cleanup(STR_ErrOpenSiren);
    IntroFile_Read(fh, mushroomSoundBuffer, 6);         /* the header, overwritten by the next read */
    IntroFile_Read(fh, mushroomSoundBuffer, 0x7ff8);
    /* ORIGINAL BUG: the siren file is never closed. */

    /* ORIGINAL BUG: the bigb Open is not checked; without the file nothing is read (and the frames are unpacked
       from whatever the packed buffer holds). */
    fh = IntroFile_Open(STR_PathBigb);
    diskFrames = 0;
    for (frame = 0; frame < 0x11; frame++) {
        if (frame == 9) io = IntroSound_Play(mushroomSoundBuffer, 0x7ff8, 4, 0x2cb, 0x40, 0);
        for (plane = 0; plane < 5; plane++) {
            size = BIGB_CHUNK_SIZES[frame * 5 + plane];
            if (lowMemFlag == 0 || frame > 10) {
                IntroFile_Read(fh, mushroomPackedBuffer, size);
                src = mushroomPackedBuffer;
                if (lowMemFlag == 0) {
                    if (frame < 8)
                        dst = mushroomChipFrames[frame * 5 + plane];
                    else
                        dst = mushroomFastFrames[(frame - 8) * 5 + plane];
                } else {
                    dst = mushroomChipFrames[(frame - 11) * 5 + plane];
                }
                Intro_UnpackByteRun(&src, &dst, size, 0x1ba8);
            } else {
                IntroFile_Seek(fh, size);               /* was: Seek(fh, size, OFFSET_CURRENT) */
            }
            /* UNCERTAIN: the floppy's read time of this chunk (about 11000 bytes a second for these chunked reads
               from a DD floppy). It sets how long the siren is heard: it plays from frame 9 until the last frame
               is loaded. */
            diskFrames += size * NTSC_FIELD_HZ / 11000.0;
            whole = (int)diskFrames;
            if (whole > 0) {
                diskFrames -= whole;
                waitFrames(whole);
            }
        }
    }
    IntroFile_Close(fh);
    IntroSound_Stop(io);

    fh = IntroFile_Open(STR_PathNuke);
    if (!fh) Intro_Cleanup(STR_ErrOpenNuke);
    IntroFile_Read(fh, mushroomSoundBuffer, 6);         /* the header, overwritten by the next read */
    IntroFile_Read(fh, mushroomSoundBuffer, 32000);
    /* ORIGINAL BUG: the nuke file is never closed. */
    /* was: ScreenToFront(screen) */

    for (k = 0; k < 0x10; k++) {
        setPalette(PALETTE_FLASH_A, 32);    /* was: LoadRGB4(vp, PALETTE_FLASH_A, 32); MakeVPort; MrgCop; LoadView */
        waitFrames(1);                      /* was: WaitTOF() */
        setPalette(PALETTE_FLASH_B, 32);    /* was: LoadRGB4(vp, PALETTE_FLASH_B, 32); MakeVPort; MrgCop; LoadView */
        waitFrames(1);                      /* was: WaitTOF() */
    }
    setPalette(PALETTE_CLOUD, 32);          /* was: LoadRGB4(vp, PALETTE_CLOUD, 32); MakeVPort; MrgCop; LoadView */
    /* was: FreeCprList(buffer B's copper lists); save buffer A's lists and clear them; RasInfo->BitMap = &bitmapB;
       MakeVPort(view, vp); MrgCop(view); LoadView(view); save the new lists as buffer B's */
    Intro_InitDrawPlanes();
    bufferFlag = 1;
    Intro_SwapBuffers();

    for (frame = 0; frame < (lowMemFlag == 0 ? 0x11 : 6); frame++) {
        for (plane = 0; plane < 5; plane++) {
            if (frame < 8)
                planes[plane] = mushroomChipFrames[frame * 5 + plane];
            else
                planes[plane] = mushroomFastFrames[(frame - 8) * 5 + plane];
        }
        /* was: for each plane: copy the frame's 0x6ea longs (rows 0..176) into the draw plane, then clear the
           0xe6 longs below (rows 177..199) */
        planesToBitmap(planes, 5, 320, 177, 40, planeTable.drawPlane);
        fillRect(planeTable.drawPlane, 0, 177, 319, 199, 0);
        if (frame != 0) {
            for (k = 0; k < 0x16; k++) waitFrames(1);  /* was: WaitTOF() */
        }
        bufferFlag = 1 - bufferFlag;
        Intro_SwapBuffers();
        if (frame == 0) io = IntroSound_Play(mushroomSoundBuffer, 32000, 1, 0x2e9, 0x40, 0);
    }
    IntroSound_Stop(io);
    delayTicks(400);                        /* was: Delay(400) */
    Intro_FreeMushroomBuffers();
}

/* 0x202d7c Intro_JitterPosition — shake the bomber by -1..+1 on each axis and keep it inside its box */
static void Intro_JitterPosition(short *x, short *y)
{
    *y = (short)rand() % 3 - 1 + *y;
    *x = (short)rand() % 3 - 1 + *x;
    if (*x > 0x55) *x = 0x55;
    if (*x < 0x23) *x = 0x23;
    if (*y < 0x29) *y = 0x29;
}

/* 0x202dee Intro_AllocBomberBuffers — create the bomber scene sounds and bitmaps. */
void Intro_AllocBomberBuffers(void)
{
    bomberSound = calloc(1, 0x3392);                /* was: AllocMem(0x3392, MEMF_CHIP) */
    if (bomberSound == 0) Intro_Cleanup(STR_ErrBomberSnd);
    yehaSound = calloc(1, 0x3863);                  /* was: AllocMem(0x3863, MEMF_CHIP) */
    if (yehaSound == 0) Intro_Cleanup(STR_ErrYehaBuf);
    /* was: villageBitMap.Planes[0] = AllocMem(40000, MEMF_CHIP) (failure -> Intro_Cleanup(STR_ErrVillageBuf));
       InitBitMap(&villageBitMap, 5, 320, 200); Planes[1..4] 8000 bytes apart */
    villageBitMap = newBitmap(320, 200);
    /* was: skyBitMap the same (STR_ErrSkyBuf) */
    skyBitMap = newBitmap(320, 200);
    /* was: bomberTilesBitMap.Planes[0] = AllocMem(48000, MEMF_CHIP) (STR_ErrTilesBuf);
       InitBitMap(&bomberTilesBitMap, 6, 320, 200); Planes[1..5] 8000 bytes apart */
    bomberTilesBitMap = newBitmap(320, 200);
    /* was: bcloudBitMap.Planes[0] = AllocMem(16000, MEMF_CHIP) (STR_ErrBcloudBuf);
       InitBitMap(&bcloudBitMap, 4, 640, 50); Planes[1..3] 4000 bytes apart */
    bcloudBitMap = newBitmap(640, 50);
    /* was: mcloudBitMap.Planes[0] = AllocMem(0x30c0, MEMF_CHIP) (STR_ErrMcloudBuf);
       InitBitMap(&mcloudBitMap, 4, 640, 39); Planes[1..3] 0xc30 bytes apart */
    mcloudBitMap = newBitmap(640, 39);
    /* was: lcloudBitMap.Planes[0] = AllocMem(0x3340, MEMF_CHIP) (STR_ErrLcloudBuf);
       InitBitMap(&lcloudBitMap, 4, 640, 41); Planes[1..3] 0xcd0 bytes apart */
    lcloudBitMap = newBitmap(640, 41);
}

/* 0x2031cc Intro_FreeBomberBuffers — release the bomber scene sounds and bitmaps (safe to call twice). */
void Intro_FreeBomberBuffers(void)
{
    if (yehaSound) {
        free(yehaSound);                            /* was: FreeMem(yehaSound, 0x3863) */
        yehaSound = 0;
    }
    if (bomberSound) {
        free(bomberSound);                          /* was: FreeMem(bomberSound, 0x3392) */
        bomberSound = 0;
    }
    if (villageBitMap) {
        freeBitmap(villageBitMap);                  /* was: FreeMem(villageBitMap.Planes[0], 40000) */
        villageBitMap = 0;
    }
    if (skyBitMap) {
        freeBitmap(skyBitMap);                      /* was: FreeMem(skyBitMap.Planes[0], 40000) */
        skyBitMap = 0;
    }
    if (bomberTilesBitMap) {
        freeBitmap(bomberTilesBitMap);              /* was: FreeMem(bomberTilesBitMap.Planes[0], 48000) */
        bomberTilesBitMap = 0;
    }
    if (bcloudBitMap) {
        freeBitmap(bcloudBitMap);                   /* was: FreeMem(bcloudBitMap.Planes[0], 16000) */
        bcloudBitMap = 0;
    }
    if (mcloudBitMap) {
        freeBitmap(mcloudBitMap);                   /* was: FreeMem(mcloudBitMap.Planes[0], 0x30c0) */
        mcloudBitMap = 0;
    }
    if (lcloudBitMap) {
        freeBitmap(lcloudBitMap);                   /* was: FreeMem(lcloudBitMap.Planes[0], 0x3340) */
        lcloudBitMap = 0;
    }
}

/* 0x2032aa Intro_BomberScene — the bomber jitters over the village between parallax clouds, opens its doors and drops the bomb. */
void Intro_BomberScene(void)
{
    IntroFile *fh;
    IOAudio *bomberIo, *yehaIo;
    short i;
    unsigned char *src, *dst;
    const unsigned char *planes[6];
    short backScroll, midScroll, frontScroll, t;
    short backRow, midRow, frontRow;
    short backSrc, midSrc, frontSrc;
    short state, bomberH, x, y, startDelay;
    short hoverSteps, doorSteps, riderFrame, doorH, h, off;

    yehaIo = 0;
    Intro_AllocBomberBuffers();
    /* was: for (i = 0; i < 5; i++) CopyMemQuick(bitmapB.Planes[i], screen plane i, 8000) */
    memcpy(screenBitMap->pixels, bitmapB->pixels, (size_t)320 * 200);
    bufferFlag = 1;
    Intro_SwapBuffers();

    fh = IntroFile_Open(STR_PathBomberSnd);
    if (!fh) Intro_Cleanup(STR_ErrOpenBomberSnd);
    IntroFile_Read(fh, bomberSound, 0x3392);            /* no header skipped for this one */
    IntroFile_Close(fh);
    fh = IntroFile_Open(STR_PathYeha);                  /* optional: no error when it is missing */
    if (fh) {
        IntroFile_Read(fh, yehaSound, 6);               /* the header, overwritten by the next read */
        IntroFile_Read(fh, yehaSound, 0x3863);
        IntroFile_Close(fh);
    }

    fh = IntroFile_Open(STR_PathSkynclds);
    if (!fh) Intro_Cleanup(STR_ErrOpenSkynclds);
    for (i = 0; i < 5; i++) {
        IntroFile_Read(fh, bomberStaging, SKYNCLDS_CHUNK_SIZES[i]);    /* was: into bitmapB.Planes[i] */
        src = bomberStaging;
        dst = skyPlanes[i];
        Intro_UnpackByteRun(&src, &dst, SKYNCLDS_CHUNK_SIZES[i], 8000);
    }
    IntroFile_Close(fh);
    for (i = 0; i < 5; i++) planes[i] = skyPlanes[i];
    planesToBitmap(planes, 5, 320, 200, 40, skyBitMap);                 /* port */

    fh = IntroFile_Open(STR_PathVil);
    if (!fh) Intro_Cleanup(STR_ErrOpenVil);
    for (i = 0; i < 5; i++) {
        IntroFile_Read(fh, bomberStaging, VIL_CHUNK_SIZES[i]);         /* was: into bitmapB.Planes[i] */
        src = bomberStaging;
        dst = vilPlanes[i];
        Intro_UnpackByteRun(&src, &dst, VIL_CHUNK_SIZES[i], 8000);
    }
    IntroFile_Close(fh);
    for (i = 0; i < 5; i++) planes[i] = vilPlanes[i];
    planesToBitmap(planes, 5, 320, 200, 40, villageBitMap);             /* port */

    fh = IntroFile_Open(STR_PathBomtiles);
    if (!fh) Intro_Cleanup(STR_ErrOpenBomtiles);
    for (i = 0; i < 5; i++) {
        IntroFile_Read(fh, bomberStaging, BOMTILES_CHUNK_SIZES[i]);    /* was: into bitmapB.Planes[i] */
        src = bomberStaging;
        dst = tilePlanes[i];
        Intro_UnpackByteRun(&src, &dst, BOMTILES_CHUNK_SIZES[i], 8000);
    }
    IntroFile_Close(fh);
    fh = IntroFile_Open(STR_PathBomtilesMask);
    if (!fh) Intro_Cleanup(STR_ErrOpenBomtilesMask);
    IntroFile_Read(fh, tilePlanes[5], 8000);
    IntroFile_Close(fh);

    fh = IntroFile_Open(STR_PathBcloud);
    if (!fh) Intro_Cleanup(STR_ErrOpenBcloud);
    for (i = 0; i < 4; i++) IntroFile_Read(fh, bcloudPlanes[i], 4000);
    IntroFile_Close(fh);
    for (i = 0; i < 4; i++) planes[i] = bcloudPlanes[i];
    planesToBitmap(planes, 4, 640, 50, 80, bcloudBitMap);               /* port */
    fh = IntroFile_Open(STR_PathMcloud);
    if (!fh) Intro_Cleanup(STR_ErrOpenMcloud);
    for (i = 0; i < 4; i++) IntroFile_Read(fh, mcloudPlanes[i], 0xc30);
    IntroFile_Close(fh);
    for (i = 0; i < 4; i++) planes[i] = mcloudPlanes[i];
    planesToBitmap(planes, 4, 640, 39, 80, mcloudBitMap);               /* port */
    fh = IntroFile_Open(STR_PathLcloud);
    if (!fh) Intro_Cleanup(STR_ErrOpenLcloud);
    for (i = 0; i < 4; i++) IntroFile_Read(fh, lcloudPlanes[i], 0xcd0);
    IntroFile_Close(fh);
    for (i = 0; i < 4; i++) planes[i] = lcloudPlanes[i];
    planesToBitmap(planes, 4, 640, 41, 80, lcloudBitMap);               /* port */

    /* the mask a second time, into the same plane (the same picture: no visible effect) */
    fh = IntroFile_Open(STR_PathBomtilesMask2);
    if (!fh) Intro_Cleanup(STR_ErrOpenBomtilesMask2);
    IntroFile_Read(fh, tilePlanes[5], 8000);
    IntroFile_Close(fh);
    for (i = 0; i < 6; i++) planes[i] = tilePlanes[i];
    planesToBitmap(planes, 6, 320, 200, 40, bomberTilesBitMap);         /* port */

    bufferFlag = 1;
    Intro_SwapBuffers();
    /* was: for (i = 0; i < 5; i++) { CopyMemQuick(skyBitMap.Planes[i], screen plane i, 8000);
       CopyMemQuick(skyBitMap.Planes[i], bitmapB.Planes[i], 8000); } */
    memcpy(screenBitMap->pixels, skyBitMap->pixels, (size_t)320 * 200);
    memcpy(bitmapB->pixels, skyBitMap->pixels, (size_t)320 * 200);
    setPalette(PALETTE_BOMBER, 32);                 /* was: LoadRGB4(vp, PALETTE_BOMBER, 32) */
    /* was: ScreenToFront(screen) */
    waitFrames(1);                                  /* was: WaitTOF() */
    /* was: FreeCprList(buffer B's copper lists); MakeVPort(view, vp); MrgCop(view); LoadView(view) */
    bufferFlag = 1;
    /* was: save buffer A's copper lists and clear them; RasInfo->BitMap = &bitmapB; MakeVPort(view, vp);
       MrgCop(view); LoadView(view); save the new lists as buffer B's */
    Intro_InitDrawPlanes();
    bufferFlag = 0;
    Intro_SwapBuffers();

    bomberIo = IntroSound_Play(bomberSound, 0x3392, 0, 0x10f, 0x20, 0);
    Intro_InstallVBlank(Intro_VBlankServer);

    backScroll = 0;
    midScroll = 0;
    state = 0;
    frontScroll = 0;
    bomberH = 10;
    backSrc = 0x28;
    midSrc = 0x140;
    frontSrc = 0x140;
    x = 0x50;
    y = 0xa4;
    startDelay = 0x1e;
    hoverSteps = 0;
    doorSteps = 0;
    riderFrame = 0;
    for (;;) {
        vblankCount = 0;
        /* was: drawBitMap = bufferFlag == 0 ? screen's BitMap : &bitmapB (never used) */
        backScroll++;
        if (backScroll > 0x13f) backScroll = 0;
        t = midScroll + 4;
        if ((short)(midScroll + 4) > 0x13f) t = midScroll - 0x13c;
        midScroll = t;
        t = frontScroll + 8;
        if ((short)(frontScroll + 8) > 0x13f) t = frontScroll - 0x138;
        frontScroll = t;
        backRow = 0x7f - backScroll / 0x140;
        midRow = 0x8b - midScroll / 0x140;
        frontRow = 0x9f - frontScroll / 0x140;
        backSrc = ((short)(0x140 - backScroll) >> 4) << 1;
        midSrc = ((short)(0x140 - midScroll) >> 4) << 1;
        frontSrc = ((short)(0x140 - frontScroll) >> 4) << 1;

        /* restore the sky behind the bomber, or behind the falling bomb and rider */
        if (state < 2) {
            off = (y - 2) * 0x28 + ((short)(x - 2) >> 3);
            /* was: OwnBlitter() */
            Intro_BlitCopyRect(off, off, 0, 0xf0, bomberH + 5, bomberH + 5, 0);
            /* was: DisownBlitter() */
        }
        if (state == 3) {
            if (y < 0x24) {
                off = (short)(x - 2) >> 3;
                /* was: OwnBlitter() */
                Intro_BlitCopyRect(off, off, x - 2, 0x80, 0xc0, 0xc0, 0);
                /* was: DisownBlitter() */
            } else if (y < 0x34) {
                off = (short)(x - 0x14) >> 3;
                /* was: OwnBlitter() */
                Intro_BlitCopyRect(off, off, x - 0x14, 0x80, 0xc0, 0xc0, 0);
                /* was: DisownBlitter() */
            } else {
                off = (short)(x - 0x12) >> 3;
                if (y < 0x72)
                    h = 0x56;
                else
                    h = 199 - y;
                (void)h;    /* port: computed, never used (the copy is always 0xc0 rows) */
                /* was: OwnBlitter() */
                Intro_BlitCopyRect(off, off, x - 0x12, 0x80, 0xc0, 0xc0, 0);
                /* was: DisownBlitter() */
            }
        }

        /* the back cloud layer */
        /* was: OwnBlitter() */
        if ((backScroll & 0xf) == 0)
            Intro_BlitMasked(backSrc, backRow * 0x28, backScroll & 0xf, 0x140, 0x28, 0x28, bcloudBitMap, 3);
        else
            Intro_BlitMasked(backSrc, backRow * 0x28 - 2, backScroll & 0xf, 0x150, 0x28, 0x28, bcloudBitMap, 3);
        /* was: DisownBlitter() */

        if (startDelay != 0) startDelay--;
        if (startDelay == 0) {
            /* state 0: climb from the village up to the top */
            if (state == 0 && (backScroll & 1) != 0) {
                y -= 2;
                if (y < 0x2a) {
                    state = 1;
                    hoverSteps = 0x23;
                } else {
                    if (x > 0x18) x--;
                    Intro_JitterPosition(&x, &y);
                }
            }
            /* state 1: hover, then draw the belly into both buffers */
            if (state == 1 && (backScroll & 1) != 0) {
                if (hoverSteps == 0) {
                    off = (y - 2) * 0x28 + ((short)(x - 2) >> 3);
                    bufferFlag = 1 - bufferFlag;
                    hoverSteps--;
                    Intro_SwapBuffers();
                    waitFrames(1);                  /* was: WaitTOF() */
                    /* was: OwnBlitter() */
                    Intro_BlitCopyRect(off, off, 0, 0xf0, bomberH + 5, bomberH + 5, 0);
                    Intro_BlitMasked(0, 0, 0, 0x140, 0x20, 0x20, bomberTilesBitMap, 5);
                    /* was: DisownBlitter() */
                    bufferFlag = 1 - bufferFlag;
                    Intro_SwapBuffers();
                    waitFrames(1);                  /* was: WaitTOF() */
                    /* was: OwnBlitter() */
                    Intro_BlitCopyRect(off, off, 0, 0xf0, bomberH + 5, bomberH + 5, 0);
                    Intro_BlitMasked(0, 0, 0, 0x140, 0x20, 0x20, bomberTilesBitMap, 5);
                    /* was: DisownBlitter() */
                    state = 2;
                    doorSteps = 0;
                } else {
                    hoverSteps--;
                    Intro_JitterPosition(&x, &y);
                }
            }
            /* state 2: open the bomb bay doors, one door frame every 25 steps */
            if (state == 2) {
                doorSteps++;
                off = doorSteps / 0x19;
                if (off < 4) {
                    if (off < 2) {
                        doorH = 4;
                        off = 0x1e00;
                    } else {
                        doorH = 0x10;
                        off = 0x1b80;
                    }
                    if ((doorSteps / 0x19 & 1) != 0) off += 0xc;
                    /* was: OwnBlitter() */
                    Intro_BlitMasked(off, 0x3a3, 0x58, 0x60, doorH, doorH, bomberTilesBitMap, 5);
                    /* was: DisownBlitter() */
                } else {
                    state = 3;
                    riderFrame = 0;
                    x = 0x58;
                    y = 1;
                }
            }
            /* state 3: the bomb falls with its rider */
            if (state == 3) {
                y += 4;
                if (y > 0xb3) goto done;
                /* was: OwnBlitter() */
                if (y < 0x2a) {
                    Intro_BlitMasked(0x191e, (x >> 3) + y * 0x28, x, 0x50, 0x20, 0x20, bomberTilesBitMap, 5);
                } else if (y < 0x5c) {
                    if (yehaIo == 0) yehaIo = IntroSound_Play(yehaSound, 0x3863, 1, 0x163, 0x2a, 0);
                    t = y - 0xf;
                    y++;
                    Intro_BlitMasked(0xf1e, t * 0x28 + ((short)(x + 0x18) >> 3), x + 0x18, 0x50, 0x40, 0x40,
                                     bomberTilesBitMap, 5);
                } else if (y < 0xb6) {
                    h = 0xc6 - y;
                    if (h > 0x40) h = 0x40;
                    t = y - 0xe;
                    y += 2;
                    Intro_BlitMasked(0x51c, t * 0x28 + ((short)(x + 0x1e) >> 3), x + 0x1e, 0x50, h, h,
                                     bomberTilesBitMap, 5);
                }
                t = x >> 3;
                if (y < 0x20) {
                    Intro_BlitMasked(riderFrame * 10 + 0x15e0, t + y * 0x28, x, 0x50, 0x20, 0x20,
                                     bomberTilesBitMap, 5);
                } else if (y < 0x30) {
                    Intro_BlitMasked(riderFrame * 10 + 0x10e0, t + (y - 0x20) * 0x28, x, 0x50, 0x40, 0x40,
                                     bomberTilesBitMap, 5);
                } else {
                    if (y < 0x77)
                        h = 0x50;
                    else
                        h = 0xc6 - y;
                    Intro_BlitMasked(riderFrame * 10 + 0xe60, t + (y - 0x30) * 0x28, x, 0x50, h, h,
                                     bomberTilesBitMap, 5);
                }
                /* the belly strip over the rider */
                Intro_BlitMasked(0, 0, 0, 0x140, 0x20, 0x20, bomberTilesBitMap, 5);
                if ((y & 4) != 0) {
                    riderFrame++;
                    if (riderFrame == 3) riderFrame = 0;
                }
                /* the doors, kept fully open */
                off = 3;
                if (off < 2) {
                    doorH = 4;
                    off = 0x1e00;
                } else {
                    doorH = 0x10;
                    off = 0x1b80;
                }
                /* ORIGINAL BUG: tests the offset, not the door frame (one variable held both), so the odd door
                   frame (+0xc) is never drawn here. */
                if ((off & 1) != 0) off += 0xc;
                Intro_BlitMasked(off, 0x3a3, 0x58, 0x60, doorH, doorH, bomberTilesBitMap, 5);
                /* was: DisownBlitter() */
            }
        }

        /* was: OwnBlitter() */
        if (state < 2) {
            bomberH = 0xc1 - y;
            if (bomberH > 0x40) bomberH = 0x40;
            Intro_BlitMasked(0x500, (x >> 3) + y * 0x28, x & 0xf, 0xe0, bomberH, bomberH, bomberTilesBitMap, 5);
        }
        /* the middle and front cloud layers */
        if ((midScroll & 0xf) == 0)
            Intro_BlitMasked(midSrc, midRow * 0x28, midScroll & 0xf, 0x140, 0x28, 0x28, mcloudBitMap, 3);
        else
            Intro_BlitMasked(midSrc, midRow * 0x28 - 2, midScroll & 0xf, 0x150, 0x28, 0x28, mcloudBitMap, 3);
        if ((frontScroll & 0xf) == 0)
            Intro_BlitMasked(frontSrc, frontRow * 0x28, frontScroll & 0xf, 0x140, 0x28, 0x28, lcloudBitMap, 3);
        else
            Intro_BlitMasked(frontSrc, frontRow * 0x28 - 2, frontScroll & 0xf, 0x150, 0x28, 0x28, lcloudBitMap,
                             3);
        /* was: DisownBlitter() */

        bufferFlag = 1 - bufferFlag;
        Intro_SwapBuffers();
        off = vblankCount;                  /* at least 5 frames a step */
        while (off++ < 5) waitFrames(1);    /* was: WaitTOF() */
    }

done:
    IntroSound_Stop(bomberIo);
    IntroSound_Stop(yehaIo);
    /* was: for (i = 0; i < 5; i++) { CopyMemQuick(villageBitMap.Planes[i], screen plane i, 8000);
       CopyMemQuick(villageBitMap.Planes[i], bitmapB.Planes[i], 8000); } */
    memcpy(screenBitMap->pixels, villageBitMap->pixels, (size_t)320 * 200);
    memcpy(bitmapB->pixels, villageBitMap->pixels, (size_t)320 * 200);
    Intro_FreeBomberBuffers();
    Intro_RemoveVBlank();
}
