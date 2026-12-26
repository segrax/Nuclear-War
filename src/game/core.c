/*
 * core.c: the game's main loop and exit path, the hand-written blitter routines (Blit_*), the per-frame sprite
 * animator (Anim_ExceptionHandler) with the interrupt servers that trigger it, and the display flip.
 *
 * Interrupt model: the original added a copper/VBlank interrupt server that Signal()ed the main task with a
 * signal enabled for exceptions (SetExcept); the task's tc_ExceptCode then ran the animator. Here
 * Anim_InstallInterrupt registers the server with the engine's onFrame; the "signal" calls the installed exception
 * code (mainTaskExceptCode, the tc_ExceptCode that Game_Loop / Anim_InstallInterrupt set) with the signal mask.
 *
 * Blit routines: they keep their original parameters (screen byte offsets y*40 + (x>>3), the shift, sheet offsets
 * from SPRITE_OFFSETS / CELL32_OFFSETS). The original programmed the blitter with linear addresses and modulos, so
 * a blit wraps from one row into the next and an odd width/8 skews the rows. To keep that, they run on a small
 * linear helper (blitRows) over the chunky 320-pixel-wide Bitmaps: byte address a -> pixel index (a & ~1) * 8,
 * row stride = (bytes per row + (modulo & ~1)) * 8 pixels. A save slot is one chunky buffer (saveBufPlane0[slot],
 * 8 pixels per original plane byte) holding all five planes.
 */
#include "globals.h"
#include "data.h"
#include "constants.h"
#include "core.h"
#include "init.h"
#include "opponents.h"
#include "select.h"
#include "resolve.h"
#include "endgame.h"
#include "ai.h"
#include "gamesound.h"
#include "selectanim.h"
#include "../engine/aztec.h"

/* Every plane the Blit_* routines address (screen, background, tile sheets) is SCREEN_ROW_BYTES wide. */
/* Blitter modulo of a 1-word (16-pixel) window: SCREEN_ROW_BYTES - 2. */
#define MODULO_1_WORD 0x26
/* Blitter modulo of a 2-word (32-pixel) window: SCREEN_ROW_BYTES - 4. */
#define MODULO_2_WORDS 0x24

/* Frame numbers >= this encode (rows down) * 1000 + frame (see Anim_ExceptionHandler). */
#define FRAME_ROW_UNIT 1000

/* Hatred change per step of an erratic (PERSONALITY_3) leader's drift: (rand % 5 - 2) steps per turn. */
#define ERRATIC_HATRED_STEP 9000

/* Number the original AllocSignal(-1) returned. UNCERTAIN: any free user signal; only "nonzero" matters here. */
#define EXCEPT_SIGNAL_BIT 29

/* Per-plane bytes of the save buffers Game_Init allocates (slots 0..2); other slots get the largest size. */
#define SAVE_BUF_SLOTS_ALLOCATED 3
#define SAVE_BUF_FALLBACK_BYTES 0x380
static const short SAVE_BUF_PLANE_BYTES[SAVE_BUF_SLOTS_ALLOCATED] = { 0x120, 0x100, 0x380 };

/* port: tc_ExceptCode of the main task: the function the "signal" runs (NULL = no exception code set). */
static unsigned long (*mainTaskExceptCode)(unsigned long sigMask);
/* port: is_Code of animInterrupt (0x9a85f2), the server the frame handler runs (NULL = not installed). */
static long (*animInterruptCode)(void);
/* port: save buffers of the slots Game_Init did not allocate (NULL pointers in the original). */
static unsigned char *saveBufFallback[10];

/* port: the frame handler registered with onFrame: runs the installed interrupt server. */
static void animInterruptTick(void)
{
    if (animInterruptCode != NULL) {
        animInterruptCode();
    }
}

/* port: was Signal(mainTask, mask) with mask in tc_SigExcept: the exception code runs with the signal mask. */
static void signalMainTask(unsigned long mask)
{
    if (mainTaskExceptCode != NULL) {
        mainTaskExceptCode(mask);
    }
}

/* port: a blitter channel over chunky pixels: start pixel, pixels per row step, and the array bounds. */
typedef struct BlitChannel {
    unsigned char *px;
    long size;
    long base;
    long stride;
} BlitChannel;

/* port: a channel over a Bitmap: byte address `off` of a 40-byte-wide plane, `rowBytes` bytes per row step. */
static BlitChannel planeChannel(Bitmap *bm, short off, short rowBytes)
{
    BlitChannel ch;
    ch.px = bm->pixels;
    ch.size = (long)bm->width * bm->height;
    ch.base = (long)(off & ~1) * 8;
    ch.stride = (long)rowBytes * 8;
    return ch;
}

/* port: a channel over the save buffer of a slot (packed rows, modulo 0). */
static BlitChannel saveChannel(short slot, short rowBytes)
{
    BlitChannel ch;
    if (slot >= 0 && slot < SAVE_BUF_SLOTS_ALLOCATED && saveBufPlane0[slot] != NULL) {
        ch.px = saveBufPlane0[slot];
        ch.size = (long)SAVE_BUF_PLANE_BYTES[slot] * 8;
    } else {
        /* UNCERTAIN: slots >= 3 were NULL pointers in the original (the blits went to chip address 0); a buffer
           is used. */
        if (saveBufFallback[slot] == NULL) {
            saveBufFallback[slot] = calloc((size_t)SAVE_BUF_FALLBACK_BYTES * 8, 1);
        }
        ch.px = saveBufFallback[slot];
        ch.size = (long)SAVE_BUF_FALLBACK_BYTES * 8;
    }
    ch.base = 0;
    ch.stride = (long)rowBytes * 8;
    return ch;
}

/* port: BLTSIZE = height << 6 | words, decoded as the blitter does (height 0 = 1024 rows, words 0 = 64). */
static void bltSize(short height, short words, short *rowsOut, short *wordsOut)
{
    unsigned short size = (unsigned short)(height << 6 | words);
    *rowsOut = (short)(size >> 6) != 0 ? (short)(size >> 6) : 1024;
    *wordsOut = (size & 0x3f) != 0 ? (short)(size & 0x3f) : 64;
}

/*
 * port: one blit, all five planes at once (the original ran it once per plane with the same parameters).
 * Per row r and pixel j of the `words`x16 wide window: k = j - shift; if k is inside [0, width) and the mask pixel
 * at k is set (or there is no mask), D = B[k], else D = C[j] (or D unchanged with no C). Pixels outside the arrays
 * are skipped.
 */
static void blitRows(short rows, short words, short shift, short width, BlitChannel *d, BlitChannel *b,
                     BlitChannel *mask, BlitChannel *c)
{
    long w = (long)words * 16;
    long r, j;
    for (r = 0; r < rows; r++) {
        long dRow = d->base + r * d->stride;
        long bRow = b->base + r * b->stride;
        long mRow = mask != NULL ? mask->base + r * mask->stride : 0;
        long cRow = c != NULL ? c->base + r * c->stride : 0;
        for (j = 0; j < w; j++) {
            long di = dRow + j;
            long k = j - shift;
            int useB;
            if (di < 0 || di >= d->size) continue;
            useB = k >= 0 && k < width;
            if (useB && mask != NULL) {
                long mi = mRow + k;
                useB = mi >= 0 && mi < mask->size && mask->px[mi] != 0;
            }
            if (useB) {
                long bi = bRow + k;
                d->px[di] = bi >= 0 && bi < b->size ? b->px[bi] : 0;
            } else if (c != NULL) {
                long ci = cRow + j;
                if (ci >= 0 && ci < c->size) d->px[di] = c->px[ci];
            }
        }
    }
}

/* port: plain copy of `words` words per row from channel a to channel d (minterm 0xf0, no shift, full masks). */
static void copyRows(short rows, short words, BlitChannel a, BlitChannel d)
{
    blitRows(rows, words, 0, (short)(words * 16), &d, &a, NULL, NULL);
}

/* port: the tile sheet of a `sheet` argument: 0 = big tiles, else small tiles (planes and mask). */
static Bitmap *sheetPlanes(short sheet)
{
    return sheet != SHEET_BIG_TILES ? smallTilesPlanes : bigTilesPlanes;
}
static Bitmap *sheetMask(short sheet)
{
    return sheet != SHEET_BIG_TILES ? smallTilesMask : bigTilesMask;
}

/* port: geometry of the sheet blits (the shared set-up of Blit_CopySheetRect / Blit_DrawMaskedOverBackground /
   Blit_DrawMasked). */
typedef struct SheetBlitGeometry {
    short rows, words, shift, aWidth, rowBytes;
} SheetBlitGeometry;

/*
 * port: shift 0 -> width>>4 words, last-word mask 0xffff; else one more word and last-word mask 0 (the extra word
 * only carries the shifted-out pixels). Modulo 40 - (width>>3) (+2 bytes when shifted) for every channel.
 */
static SheetBlitGeometry sheetBlitGeometry(short xShift, short width, short height)
{
    SheetBlitGeometry g;
    short bytes = (short)(width >> 3);
    short words;
    short modulo;
    if ((xShift & 0xf) == 0) {
        words = (short)(width >> 4);
    } else {
        words = (short)((width >> 4) + 1);
        bytes = (short)(bytes + 2);
    }
    modulo = (short)(SCREEN_ROW_BYTES - bytes);
    bltSize(height, words, &g.rows, &g.words);
    /* ORIGINAL BUG: for width % 16 >= 8 the modulo is odd; the blitter ignores bit 0, so rows are 1 byte short
       (skew). */
    g.rowBytes = (short)(g.words * 2 + (modulo & ~1));
    /* The A data (mask or constant) covers (width>>4)*16 pixels: the masked-off last word when shifted. */
    g.shift = (short)(xShift & 0xf);
    g.aWidth = (short)((width >> 4) * 16);
    return g;
}

/* 0x989b56 Game_CleanupAndExit — stop the sound, free everything, close the screen and exit (msg is unused). */
void Game_CleanupAndExit(char *msg)
{
    short slot;
    (void)msg;
    if (audioIORequest != NULL) {
        Sound_Stop(audioIORequest);
    }
    /* was: FindTask(0)->pr_WindowPtr = savedWindowPtr */
    /* was: FreeMem of the background planes (5 x 8000), the save buffers (slots 0..2, 5 planes each), the masks
       and the tile sheets; the port frees the save buffers (the bitmaps go with the process) */
    for (slot = 0; slot < SAVE_BUF_SLOTS_ALLOCATED; slot++) {
        free(saveBufPlane0[slot]);
        saveBufPlane0[slot] = NULL;
        free(saveBufPlane1[slot]);
        saveBufPlane1[slot] = NULL;
        free(saveBufPlane2[slot]);
        saveBufPlane2[slot] = NULL;
        free(saveBufPlane3[slot]);
        saveBufPlane3[slot] = NULL;
        free(saveBufPlane4[slot]);
        saveBufPlane4[slot] = NULL;
    }
    clearMenuStrip(); /* was: ClearMenuStrip(mainWindow); CloseWindow(mainWindow) */
    /* was: CloseFont(ldFont), FreeMem of the sound buffers, CloseScreen(mainScreen), CloseLibrary x n,
       OpenWorkBench() */
    /* port: exit() ended the process with the interrupt server and the sound; the port stops them first. */
    offFrame(animInterruptTick);
    animInterruptCode = NULL;
    mainTaskExceptCode = NULL;
    stopAllSound();
    exit(0);
}

/* 0x98a092 Game_Loop — start-up, then the opponent menu → turns → end-game cycle until the player quits. */
void Game_Loop(void)
{
    short result;
    short leader, enemy, p, i;
    short livingPlayers;
    long hatred;
    /* was: SPAtan(...) (result stored and never used; it only opened the math library) */
    gameFlagAEE = 0;
    animFrameRequest = 1;
    copyProtectionPassed = KeyDisk_Check(keyDiskName);
    Game_Init();
    /* was: mainTask = FindTask(0); Forbid(); mainTask->tc_ExceptCode = Anim_ExceptionHandler;
       mainTask->tc_ExceptData = 0; Permit() */
    mainTaskExceptCode = Anim_ExceptionHandler;
    exceptSignalBit = EXCEPT_SIGNAL_BIT; /* was: AllocSignal(-1); -1 -> Game_CleanupAndExit("No Signal\n") */
    exceptSignalMask = (long)(1UL << (exceptSignalBit & 63));
    /* was: SetExcept(exceptSignalMask, exceptSignalMask) */
    for (i = 0; i < 6; i++) {
        /* ORIGINAL BUG: the loop clears 6 shorts of the 5-entry array; the 6th is the high word of
           savedWindowPtr (not a port global, so it is skipped). */
        if (i < 5) gameArrayAF0[i] = 0;
    }
    for (;;) {
        result = Menu_SelectOpponents();
        if (result != SELECT_START_GAME) break;
        result = 0;
        if (demoMode != 0) {
            /* was: CopyMemQuick of the 5 background planes (8000 bytes each) into displayBitMap's planes */
            memcpy(displayBitMap->pixels, backgroundPlaneMem->pixels, (size_t)SCREEN_WIDTH * SCREEN_HEIGHT);
            City_DrawAllIcons();
        }
        /* was: ScreenToFront(mainScreen) */
        do {
            if (Player_CountLivingCities(HUMAN_PLAYER) != 0) {
                result = User_SelectMovement();
            }
            AI_TakeTurns();
            AI_UpdateMoodsPerTurn();
            if (result != 0 || Map_ShowMovements() != 0) goto check; /* result 0 -> back to the menu */
            /* Erratic leaders: random hatred drift towards every other living player. */
            for (leader = 0; leader < HUMAN_PLAYER; leader++) {
                if (Player_CountLivingCities(leader) != 0 && players[leader].personality == PERSONALITY_3) {
                    for (enemy = 0; enemy < PLAYER_COUNT; enemy++) {
                        if (Player_CountLivingCities(enemy) != 0 && enemy != leader) {
                            hatred = (short)((short)(rand() % 5 - 2) * ERRATIC_HATRED_STEP)
                                     + (long)players[leader].hatred[enemy];
                            if (hatred < -0x7fff) hatred = -0x7fff;
                            if (hatred > 0x7fff) hatred = 0x7fff;
                            players[leader].hatred[enemy] = (short)hatred;
                        }
                    }
                }
            }
            livingPlayers = 0;
            for (p = 0; p < PLAYER_COUNT; p++) {
                if (Player_CountLivingCities(p) != 0) livingPlayers++;
            }
        } while (livingPlayers > 1);
        result = EndGame_Main();
    check: /* 2 = quit, from User_SelectMovement or EndGame_Main */
        if (result == ENDGAME_QUIT) break;
    }
    if (exceptSignalBit != 0) {
        /* was: FreeSignal(exceptSignalBit) */
        exceptSignalBit = 0;
    }
    Game_CleanupAndExit(NULL);
}

/* 0x98a542 Blit_InitPlanePointers — the background planes are the background memory, the display planes the screen's. */
void Blit_InitPlanePointers(void)
{
    backgroundPlanes = backgroundPlaneMem; /* was: backgroundPlanes[i] = backgroundPlaneMem[i], i = 0..4 */
    displayPlanes = displayBitMap;         /* was: displayPlanes[i] = displayBitMap->Planes[i] */
}

/* 0x98a59a Blit_SaveRect — copy the target rectangle at screenOff ((width>>4)+1 words × height) into save slot `slot`. */
void Blit_SaveRect(short screenOff, short slot, short width, short height)
{
    short rows, words;
    short modulo;
    bltSize(height, (short)((width >> 4) + 1), &rows, &words);
    modulo = (short)(SCREEN_ROW_BYTES - ((width >> 3) + 2));
    /* was: Forbid(); WaitBlit; BLTCON0 0x9f0 (A->D), masks 0xffff, AMOD as above, DMOD 0; once per plane; Permit() */
    copyRows(rows, words,
             planeChannel(blitTargetPlanes, screenOff, (short)(words * 2 + (modulo & ~1))),
             saveChannel(slot, (short)(words * 2)));
}

/* 0x98a7a2 Blit_SaveRect32x16 — Blit_SaveRect for a fixed 2-word × 16-row rectangle (modulo 0x24). */
void Blit_SaveRect32x16(short screenOff, short slot)
{
    /* was: BLTSIZE 0x402, AMOD 0x24, DMOD 0 */
    copyRows(16, 2, planeChannel(blitTargetPlanes, screenOff, 4 + MODULO_2_WORDS), saveChannel(slot, 4));
}

/* 0x98a986 Blit_RestoreRect — copy save slot `slot` back to the target rectangle at screenOff. */
void Blit_RestoreRect(short screenOff, short slot, short width, short height)
{
    short rows, words;
    short modulo;
    bltSize(height, (short)((width >> 4) + 1), &rows, &words);
    modulo = (short)(SCREEN_ROW_BYTES - ((width >> 3) + 2));
    /* was: BLTCON0 0x9f0 (A->D), AMOD 0, DMOD as above; once per plane */
    copyRows(rows, words,
             saveChannel(slot, (short)(words * 2)),
             planeChannel(blitTargetPlanes, screenOff, (short)(words * 2 + (modulo & ~1))));
}

/* 0x98ab8e Blit_RestoreRect32x16 — Blit_RestoreRect for the fixed 2-word × 16-row rectangle. */
void Blit_RestoreRect32x16(short screenOff, short slot)
{
    /* was: BLTSIZE 0x402, AMOD 0, DMOD 0x24 */
    copyRows(16, 2, saveChannel(slot, 4), planeChannel(blitTargetPlanes, screenOff, 4 + MODULO_2_WORDS));
}

/* 0x98ad7a Blit_CopySheetRect — copy a sheet rectangle (no mask) shifted by xShift into the target at dstOff. */
void Blit_CopySheetRect(short srcOff, short dstOff, short xShift, short width, short unused, short height, short sheet)
{
    SheetBlitGeometry g;
    BlitChannel d, b;
    (void)unused;
    if (height == 0) return;
    g = sheetBlitGeometry(xShift, width, height);
    /* was: BLTCON0 shift<<12 | 0x7ca (B, C, D; D = A ? B : C), BLTADAT 0xffff, C = D = target */
    d = planeChannel(blitTargetPlanes, dstOff, g.rowBytes);
    b = planeChannel(sheetPlanes(sheet), srcOff, g.rowBytes);
    blitRows(g.rows, g.words, g.shift, g.aWidth, &d, &b, NULL, &d);
}

/* 0x98b05a Blit_DrawMaskedOverBackground — draw a masked sheet image at dstOff; outside the mask, the background shows. */
void Blit_DrawMaskedOverBackground(short srcOff, short dstOff, short xShift, short width, short unused, short height,
                                   short sheet)
{
    SheetBlitGeometry g;
    BlitChannel d, b, a, c;
    (void)unused;
    if (height == 0) return;
    g = sheetBlitGeometry(xShift, width, height);
    /* was: BLTCON0 shift<<12 | 0xfca (A mask, B sheet, C background planes, D target) */
    d = planeChannel(blitTargetPlanes, dstOff, g.rowBytes);
    b = planeChannel(sheetPlanes(sheet), srcOff, g.rowBytes);
    a = planeChannel(sheetMask(sheet), srcOff, g.rowBytes);
    c = planeChannel(backgroundPlaneMem, dstOff, g.rowBytes);
    blitRows(g.rows, g.words, g.shift, g.aWidth, &d, &b, &a, &c);
}

/* 0x98b3f6 Blit_DrawMasked — draw a masked sheet image (cookie cut) into the target at dstOff. */
void Blit_DrawMasked(short srcOff, short dstOff, short xShift, short width, short unused, short height, short sheet)
{
    SheetBlitGeometry g;
    BlitChannel d, b, a;
    (void)unused;
    if (height == 0) return; /* the warhead scene relies on this */
    g = sheetBlitGeometry(xShift, width, height);
    /* was: BLTCON0 shift<<12 | 0xfca (A mask, B sheet, C = D = target) */
    d = planeChannel(blitTargetPlanes, dstOff, g.rowBytes);
    b = planeChannel(sheetPlanes(sheet), srcOff, g.rowBytes);
    a = planeChannel(sheetMask(sheet), srcOff, g.rowBytes);
    blitRows(g.rows, g.words, g.shift, g.aWidth, &d, &b, &a, &d);
}

/* 0x98b756 Blit_DrawMasked16 — draw a masked 16×16 small-tiles image into the target at dstOff. */
void Blit_DrawMasked16(short srcOff, short dstOff, short xShift)
{
    short words, modulo, rowBytes;
    BlitChannel d, b, a;
    if ((xShift & 0xf) == 0) {
        words = 1; /* BLTSIZE 0x401, last-word mask 0xffff */
        modulo = MODULO_1_WORD;
    } else {
        words = 2; /* BLTSIZE 0x402, last-word mask 0 */
        modulo = MODULO_2_WORDS;
    }
    rowBytes = (short)(words * 2 + modulo);
    d = planeChannel(blitTargetPlanes, dstOff, rowBytes);
    b = planeChannel(smallTilesPlanes, srcOff, rowBytes);
    a = planeChannel(smallTilesMask, srcOff, rowBytes);
    blitRows(16, words, (short)(xShift & 0xf), 16, &d, &b, &a, &d);
}

/* 0x98b9dc Blit_DrawMasked16OverSaved — draw a masked 16×16 image over the 32×16 saved rectangle of `slot`. */
void Blit_DrawMasked16OverSaved(short srcOff, short dstOff, short xShift, short slot, short sheet)
{
    BlitChannel d, b, a, c;
    /* was: BLTCON0 shift<<12 | 0xfca, last-word mask 0, BLTSIZE 0x402; A/B/D modulo 0x24, C = save buffer,
       modulo 0 */
    d = planeChannel(blitTargetPlanes, dstOff, 4 + MODULO_2_WORDS);
    b = planeChannel(sheetPlanes(sheet), srcOff, 4 + MODULO_2_WORDS);
    a = planeChannel(sheetMask(sheet), srcOff, 4 + MODULO_2_WORDS);
    c = saveChannel(slot, 4);
    blitRows(16, 2, (short)(xShift & 0xf), 16, &d, &b, &a, &c);
}

/* 0x98bd2e Anim_ExceptionHandler — one animation frame: erase, city redraw, save, draw, advance; returns the mask. */
unsigned long Anim_ExceptionHandler(unsigned long sigMask)
{
    short count = spriteCount;
    short i;
    short offsetIndex;
    short frame, rows, src;
    short x, y, population;
    /* was: geta4; OwnBlitter(); Forbid(); (saves and later restores SysBase->ThisTask->tc_SigWait) */
    /* Erase the sprites of the previous frame (restore what was under them). */
    for (i = (short)(count - 1); i >= 0; i--) {
        if (spritePrevScreenOffset[i] != 0) {
            Blit_RestoreRect(spritePrevScreenOffset[i], i, spritePrevWidth[i], spritePrevHeight[i]);
        }
    }
    /* A city icon that changed size is redrawn over the background. */
    if (cityRedrawPending != 0) {
        x = players[cityRedrawPlayer].cityX[cityRedrawIndex];
        y = players[cityRedrawPlayer].cityY[cityRedrawIndex];
        population = players[cityRedrawPlayer].cityPopulation[cityRedrawIndex];
        if (population < 1) frame = FRAME_CITY_RUINS;
        else if (population < 5) frame = FRAME_CITY_TENT;
        else if (population < 10) frame = FRAME_CITY_HUT;
        else if (population < 20) frame = FRAME_CITY_HOUSE;
        else if (population < 30) frame = FRAME_CITY_TOWN;
        else if (population < 60) frame = FRAME_CITY_TOWER;
        else frame = FRAME_CITY_DOME;
        Blit_DrawMaskedOverBackground(SPRITE_OFFSETS[frame], screenOffset(x, y), x, 16, 16, 16, SHEET_SMALL_TILES);
        cityRedrawIndex = 0;
        cityRedrawPlayer = 0;
        cityRedrawPending = 0;
    }
    /* Save what is under the new positions. */
    offsetIndex = (short)(count - 1);
    for (i = (short)(count - 1); i >= 0; i--) {
        if (spriteScreenOffset[offsetIndex] != 0) {
            Blit_SaveRect(spriteScreenOffset[offsetIndex], i, spriteWidth[i], spriteHeight[i]);
            /* ORIGINAL BUG: the offset pointer only moves on a nonzero entry, so after the first slot with offset 0
               (from the top) no lower slot is saved. */
            offsetIndex--;
        }
    }
    /* Draw the sprites. Frame numbers >= 1000 select a frame (f % 1000) moved down by f / 1000 rows. */
    for (i = (short)(count - 1); i >= 0; i--) {
        frame = spriteFrame[i];
        if (frame < FRAME_ROW_UNIT) {
            src = SPRITE_OFFSETS[frame];
        } else {
            rows = (short)(frame / FRAME_ROW_UNIT);
            src = (short)((short)(rows * SCREEN_ROW_BYTES) + SPRITE_OFFSETS[(short)(frame - (short)(rows * FRAME_ROW_UNIT))]);
        }
        if (spriteFrame[i] != 0) {
            Blit_DrawMasked(src, spriteScreenOffset[i], spriteShift[i], spriteWidth[i], spriteHeight[i],
                            spriteHeight[i], spriteSheet[i]);
        }
    }
    /* Remember this frame's rectangles (and the previous ones). */
    for (i = (short)(count - 1); i >= 0; i--) {
        spritePrev2Height[i] = spritePrevHeight[i];
        spritePrev2Width[i] = spritePrevWidth[i];
        spritePrev2ScreenOffset[i] = spritePrevScreenOffset[i];
        spritePrev2Shift[i] = spritePrevShift[i];
        spritePrevScreenOffset[i] = spriteScreenOffset[i];
        spritePrevShift[i] = spriteShift[i];
        spritePrevWidth[i] = spriteWidth[i];
        spritePrevHeight[i] = spriteHeight[i];
        spritePrevSheet[i] = spriteSheet[i];
    }
    /* Advance the frame counters. */
    for (i = 0; i < spriteCount; i++) {
        spriteFrameTimer[i] = (short)(spriteFrameTimer[i] - 1);
        if (spriteFrameTimer[i] < 1) {
            if (spriteFrame[i] != 0) {
                if (spritePrevSheet[i] == SHEET_BIG_TILES) {
                    spriteFrame[i] = (short)(spriteFrame[i] + 1);
                } else {
                    /* Small-sheet frames are 16 pixels wide: a wider sprite spans two consecutive frames. */
                    spriteFrame[i] = (short)((spritePrevWidth[i] == 16 ? 1 : 2) + spriteFrame[i]);
                }
                if (spriteLastFrame[i] < spriteFrame[i]) {
                    if (spriteLoopFrame[i] == 0) {
                        spriteLastFrame[i] = 0;
                        spriteFrame[i] = 0;
                    } else {
                        spriteFrame[i] = spriteLoopFrame[i];
                    }
                }
            }
            spriteFrameTimer[i] = spriteFramePeriod[i];
        }
    }
    /* was: DisownBlitter(); restore tc_SigWait; Permit() */
    animFrameRequest = 0;
    return sigMask;
}

/* 0x98c2ce Anim_CopperServer — interrupt server: signal the main task when a frame is requested; count frames. */
long Anim_CopperServer(void)
{
    if (animFrameRequest != 0) {
        signalMainTask((unsigned long)exceptSignalMask); /* was: Signal(mainTask, exceptSignalMask) */
    }
    animFrameCounter = (short)(animFrameCounter + 1);
    return 0;
}

/* 0x98c2fe Anim_InstallInterrupt — set the exception code for the server and add it as the frame interrupt server. */
void Anim_InstallInterrupt(long (*serverCode)(void))
{
    /* was: Forbid() */
    if (serverCode == Anim_CopperServer) {
        mainTaskExceptCode = Anim_ExceptionHandler; /* was: mainTask->tc_ExceptCode = ...; tc_ExceptData = 0 */
    } else {
        mainTaskExceptCode = Anim_AltExceptionTrampoline;
    }
    /* was: animInterrupt = { ln_Type NT_INTERRUPT, ln_Pri -60, is_Data 0, is_Code serverCode };
       AddIntServer(INTB_COPER, &animInterrupt); Permit() */
    animInterruptCode = serverCode;
    onFrame(animInterruptTick); /* registered at most once, like the one node in the server list */
}

/* 0x98c38a Anim_RemoveInterrupt — stop frame requests, let the last frames run, remove the server. */
void Anim_RemoveInterrupt(void)
{
    animFrameRequest = 0;
    waitFrames(1); /* was: WaitTOF() */
    waitFrames(1); /* was: WaitTOF() */
    offFrame(animInterruptTick); /* was: RemIntServer(INTB_COPER, &animInterrupt) */
    animInterruptCode = NULL;
    waitFrames(1); /* was: WaitTOF() */
}

/* 0x99374e Anim_IsExceptSignalFree — 1 when no exception signal is allocated. */
short Anim_IsExceptSignalFree(void)
{
    return exceptSignalMask == 0 ? 1 : 0;
}

/* 0x994390 VBlank_SignalMainTask — interrupt server: signal the main task when a frame is requested. */
long VBlank_SignalMainTask(void)
{
    if (animFrameRequest != 0) {
        signalMainTask((unsigned long)exceptSignalMask); /* was: Signal(mainTask, exceptSignalMask) */
    }
    return 0;
}

/* 0x99ef66 Display_ShowBuffer — flip: show one buffer (text goes there too), blit into the other. */
void Display_ShowBuffer(void)
{
    if (blitTargetIsDisplay == 0) {
        blitTargetPlanes = displayPlanes;
    } else {
        blitTargetPlanes = backgroundPlanes;
    }
    /* was: Forbid(); Disable() */
    if (blitTargetIsDisplay == 0) {
        /* was: view copper lists = the background buffer's lists; RasInfo->BitMap = &backgroundBitMap */
        showBitmap(backgroundBitMap);
        mainRastPort->bitmap = backgroundBitMap;
    } else {
        /* was: view copper lists = the display buffer's lists; RasInfo->BitMap = displayBitMap */
        showBitmap(displayBitMap);
        mainRastPort->bitmap = displayBitMap;
    }
    /* was: LoadView(&view); Enable(); Permit() */
}

/* 0x9a017c Display_SetDrawPlanesToShown_Unused — blit into the shown buffer (never called). */
void Display_SetDrawPlanesToShown_Unused(void)
{
    if (blitTargetIsDisplay == 0) {
        blitTargetPlanes = backgroundPlanes;
    } else {
        blitTargetPlanes = displayPlanes;
    }
}

/* 0x9a2b3c Anim_AltExceptionTrampoline — exception code for the VBlank server: one selection-screen animation tick. */
unsigned long Anim_AltExceptionTrampoline(unsigned long sigMask)
{
    /* was: movem save; jsr Select_AnimationTick; movem restore (D0, the signal mask, passes through) */
    Select_AnimationTick();
    return sigMask;
}
