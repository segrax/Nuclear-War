/*
 * opponents.c: Menu_SelectOpponents, the pre-game screen on which the player picks the four computer opponents.
 *
 * It loads the selection screen (start.z), the diplomacy panel and the leader portraits, animates the ten faces,
 * lets the player toggle up to four leaders by clicking their portraits (Intuition boolean gadgets, GADGHNONE |
 * GADGIMMEDIATE) and starts when the player clicks the title area. Missing picks are filled at random. Then it
 * loads the in-game graphics and initialises the players.
 *
 * The original has no keyboard handling here (VANILLAKEY messages are fetched and ignored), so the human country
 * keeps its default name playerNames[4] = "Your Country".
 *
 * File loading: the original Read() each packed plane into the memory of bigTilesMask and unpacked it straight into
 * the planes of the target BitMap. Here the packed bytes go to readBuffer, the planes to planeBuffer, and the five
 * planes are converted into the chunky Bitmap with planesToBitmap once the file is read.
 */
#include "globals.h"
#include "data.h"
#include "constants.h"
#include "opponents.h"
#include "core.h"
#include "init.h"
#include "gamesound.h"
#include "events.h"
#include "ai.h"
#include "attacks.h"
#include "../engine/aztec.h"

/* Intuition IDCMP classes and codes the selection loop tests */
#define IDCMP_MOUSEBUTTONS 0x00000008L
#define IDCMP_GADGETDOWN   0x00000020L
#define IDCMP_MENUPICK     0x00000100L
#define IDCMP_MENUVERIFY   0x00002000L
#define IDCMP_VANILLAKEY   0x00200000L
#define SELECTDOWN 0x68
#define SELECTUP   0xe8
/* dos.library Open() mode */
#define MODE_OLDFILE 1005

/* The ten leader gadgets leaderGadgets[0..9] (GadgetID '0' + leader) */
#define LEADER_COUNT 10

static char STR_DoorSoundPath[] = "Nuclear war 2:data/door.snd";       /* 0x99ff84 */
static char STR_SmallMaskPath[] = "Nuclear War 2:data/smallmask.z.m";  /* 0x99ffa0 */
static char STR_ErrSmallMask[] = "Can't Open smallmask!1\n";           /* 0x99ffc1 */
static char STR_SmallTilesPath[] = "Nuclear War 2:data/smalltiles.z";  /* 0x99ffd9 */
static char STR_ErrSmallTiles[] = "Can't Open smalltiles.z!1\n";       /* 0x99fff9 */
static char STR_DipPath[] = "Nuclear War 2:data/dip.z";                /* 0x9a0014 */
static char STR_ErrDip[] = "Can't Open Diplo Screen!1\n";              /* 0x9a002d */
static char STR_StartPath[] = "Nuclear War 2:data/start.z";            /* 0x9a0048 */
static char STR_ErrStart[] = "Can't Open start\n";                     /* 0x9a0063 */
static char STR_LeadersPath[] = "Nuclear War 2:data/leaders";          /* 0x9a0075 */
static char STR_ErrLeaders[] = "Can't Open leaders\n";                 /* 0x9a0090 */
static char STR_Big512Path[] = "Nuclear War 2:data/big512.z";          /* 0x9a00a4 */
static char STR_BigTilesPath[] = "Nuclear War 2:data/bigtiles.z";      /* 0x9a00c0 */
static char STR_ErrBigTiles[] = "Can't Open bigtiles!1\n";             /* 0x9a00de */
static char STR_WorldMapPath[] = "Nuclear War 2:data/world.map.z";     /* 0x9a00f5 */
static char STR_ErrWorldMap[] = "Can't Open world.map.z\n";            /* 0x9a0114 */
static char STR_Big512MaskPath[] = "Nuclear War 2:data/big512mask";    /* 0x9a012c */
static char STR_BigMaskPath[] = "Nuclear War 2:data/bigmask";          /* 0x9a014a */
static char STR_ErrBigMask[] = "Can't Open bigmask!1\n";               /* 0x9a0165 */

/* port: the packed bytes of one Read(); the original read them into the memory of bigTilesMask (its face rows are
   refilled before the selection and the whole mask is loaded afterwards, so dropping that has no visible effect). */
static unsigned char readBuffer[0x4380];
/* port: the five unpacked planes of the file being loaded (the original unpacked into the BitMap planes) */
static unsigned char planeBuffer[5][0x4380];
static const unsigned char *const planeBuffers[5] = {
    planeBuffer[0], planeBuffer[1], planeBuffer[2], planeBuffer[3], planeBuffer[4]
};

/* port: an open file: the whole file from readFile and the Read() cursor */
typedef struct DataFile {
    unsigned char *data;
    long size;
    long pos;
} DataFile;
static DataFile dataFile;

/* port: was Open(path, MODE_OLDFILE): the whole file, or NULL if it does not exist */
static DataFile *openData(char *path)
{
    dataFile.data = readFile(path, &dataFile.size);
    dataFile.pos = 0;
    if (dataFile.data == NULL) return NULL;
    return &dataFile;
}

/* port: was Read(fh, buf, size): copy the next size bytes (fewer at the end of the file) */
static long readData(DataFile *fh, unsigned char *buf, long size)
{
    if (size > fh->size - fh->pos) size = fh->size - fh->pos;
    memcpy(buf, fh->data + fh->pos, size);
    fh->pos += size;
    return size;
}

/* port: was Close(fh) */
static void closeData(DataFile *fh)
{
    free(fh->data);
    fh->data = NULL;
}

/* 0x99f08e Menu_SelectOpponents — pick the four computer leaders, then load the game graphics; returns SelectResult */
short Menu_SelectOpponents(void)
{
    unsigned char *src;
    unsigned char *dst;
    int msg;                /* was: struct IntuiMessage *msg */
    InputEvent ev;          /* port: the engine event behind msg */
    long class;
    unsigned short code;
    struct Gadget *iAddress;
    short result;
    DataFile *fh;
    short d;
    short x;
    short y;
    short i;
    short leader;
    short selectedCount;
    short mouseX;
    short mouseY;
    short idleFrames;       /* counts frames; 0 = stopped (a menu is open or was used) */
    struct Gadget *gad;

    storkFramesFlipped = 0;
    defectorFramesFlipped = 1;
    catapultFramesFlipped = 1;
    humanFramesFlipped = 1;
    idleFrames = 1;
    result = SELECT_START_GAME;
    Palette_FadeOutToBlack();
    if (sndDoor) {
        Sound_Load(STR_DoorSoundPath, (char *)sndDoor);
    }

    fh = openData(STR_SmallMaskPath);                     /* was: Open(STR_SmallMaskPath, MODE_OLDFILE) */
    if (fh == NULL) {
        Game_CleanupAndExit(STR_ErrSmallMask);
    }
    readData(fh, readBuffer, 0x12fe);                     /* was: Read(fh, bigTilesMask, 0x12fe) */
    src = readBuffer;
    dst = planeBuffer[0];                                 /* was: dst = smallTilesMask */
    Unpack_ByteRun(&src, &dst, 0x12fe, 0x2a80);
    /* port: the unpacked 320x272 plane becomes the 0/1 mask Bitmap */
    planesToBitmap(planeBuffers, 1, SCREEN_WIDTH, 0x2a80 / SCREEN_ROW_BYTES, SCREEN_ROW_BYTES, smallTilesMask);
    closeData(fh);                                        /* was: Close(fh) */

    fh = openData(STR_SmallTilesPath);                    /* was: Open(STR_SmallTilesPath, MODE_OLDFILE) */
    if (fh == NULL) {
        Game_CleanupAndExit(STR_ErrSmallTiles);
    }
    for (i = 0; i < 5; i++) {
        readData(fh, readBuffer, SMALLTILES_CHUNK_SIZES[i]); /* was: Read(fh, bigTilesMask, ...) */
        src = readBuffer;
        dst = planeBuffer[i];                             /* was: dst = smallTilesBitMap.Planes[i] */
        Unpack_ByteRun(&src, &dst, SMALLTILES_CHUNK_SIZES[i], 0x2a80);
    }
    /* port: the planes are converted after the loop */
    planesToBitmap(planeBuffers, 5, SCREEN_WIDTH, 0x2a80 / SCREEN_ROW_BYTES, SCREEN_ROW_BYTES, smallTilesBitMap);
    closeData(fh);                                        /* was: Close(fh) */

    fh = openData(STR_DipPath);                           /* was: Open(STR_DipPath, MODE_OLDFILE) */
    if (fh == NULL) {
        Game_CleanupAndExit(STR_ErrDip);
    }
    for (i = 0; i < 5; i++) {
        readData(fh, readBuffer, DIP_CHUNK_SIZES[i]);    /* was: Read(fh, bigTilesMask, ...) */
        src = readBuffer;
        dst = planeBuffer[i];                             /* was: dst = panelBitMap.Planes[i] */
        Unpack_ByteRun(&src, &dst, DIP_CHUNK_SIZES[i], SCREEN_PLANE_BYTES);
    }
    /* port: the planes are converted after the loop */
    planesToBitmap(planeBuffers, 5, SCREEN_WIDTH, SCREEN_HEIGHT, SCREEN_ROW_BYTES, panelBitMap);
    closeData(fh);                                        /* was: Close(fh) */

    fh = openData(STR_StartPath);                         /* was: Open(STR_StartPath, MODE_OLDFILE) */
    if (fh == NULL) {
        Game_CleanupAndExit(STR_ErrStart);
    }
    for (i = 0; i < 5; i++) {
        readData(fh, readBuffer, START_CHUNK_SIZES[i]);  /* was: Read(fh, bigTilesMask, ...) */
        src = readBuffer;
        dst = planeBuffer[i];                             /* was: dst = displayBitMap->Planes[i] */
        Unpack_ByteRun(&src, &dst, START_CHUNK_SIZES[i], SCREEN_PLANE_BYTES);
        /* was: CopyMemQuick(displayBitMap->Planes[i], backgroundPlaneMem[i], 8000) (done below) */
    }
    /* port: the planes are converted after the loop, into the display and its background copy */
    planesToBitmap(planeBuffers, 5, SCREEN_WIDTH, SCREEN_HEIGHT, SCREEN_ROW_BYTES, displayBitMap);
    planesToBitmap(planeBuffers, 5, SCREEN_WIDTH, SCREEN_HEIGHT, SCREEN_ROW_BYTES, backgroundPlaneMem);
    closeData(fh);                                        /* was: Close(fh) */

    /* The leaders file is not packed: 5 planes of 160 rows, into the top of the big sheet. */
    fh = openData(STR_LeadersPath);                       /* was: Open(STR_LeadersPath, MODE_OLDFILE) */
    if (fh == NULL) {
        Game_CleanupAndExit(STR_ErrLeaders);
    }
    for (i = 0; i < 5; i++) {
        readData(fh, planeBuffer[i], 0x1900);             /* was: Read(fh, bigTilesBitMap.Planes[i], 0x1900) */
    }
    /* port: the planes are converted after the loop (rows 0..159 of the sheet; the rest is kept) */
    planesToBitmap(planeBuffers, 5, SCREEN_WIDTH, 0x1900 / SCREEN_ROW_BYTES, SCREEN_ROW_BYTES, bigTilesBitMap);
    closeData(fh);                                        /* was: Close(fh) */
    /* UNCERTAIN: assumes displayBitMap is the Bitmap the main screen shows (the display owner may flip buffers). */
    showBitmap(displayBitMap);                            /* was: ScreenToFront(mainScreen) */

    /* The faces reuse the sprite arrays: spritePrevShift = face x, spritePrevScreenOffset = byte offset of the
       face, spriteFrame = current CELL32 frame, spriteLoopFrame = lowest frame, spriteLastFrame = highest frame,
       spriteFramePeriod = step (+1/-1), spriteFrameTimer = frames until the next step. Each leader has five
       frames (0..2 resting, 3..4 the reaction), two leaders per 10-cell row. */
    for (leader = 0; leader < 10; leader++) {
        leaderSelected[leader] = 0;
        x = leaderGadgets[leader].LeftEdge + 13;
        y = leaderGadgets[leader].TopEdge + 5;
        spritePrevShift[leader] = x;
        spritePrevScreenOffset[leader] = (short)(y * 40 + (x >> 3));
        d = -2;
        x = (leader / 2) * 10 + 2;
        if (leader & 1) {
            x += 5;
        }
        y = (leader / 2) << 5;                            /* unused */
        spriteLoopFrame[leader] = spriteFrame[leader] = d + x;
        spriteLastFrame[leader] = x;
        spriteFramePeriod[leader] = 1;
        spriteFrameTimer[leader] = 1;                     /* overwritten at once */
        spriteFrameTimer[leader] = rand() % 75 + rand() % 75 + 2;
    }
    /* The faces are the first 160 rows of the big sheet; make them fully opaque. */
    /* was: for (i = 0; i < 0xc80; i++) ((short *)bigTilesMask)[i] = -1; */
    fillRect(bigTilesMask, 0, 0, SCREEN_WIDTH - 1, 0xc80 * 16 / SCREEN_WIDTH - 1, 1);
    /* was: AddGList(mainWindow, &leaderGadgets[9], -1, 10, NULL); the chain runs from [9] down to [0] */
    setGadgets(&leaderGadgets[LEADER_COUNT - 1], LEADER_COUNT);
    Palette_FadeInToGame();
    selectedCount = 0;
    demoMode = 0;
    /* was: while ((msg = GetMsg(mainWindow->UserPort)) != NULL) ReplyMsg(msg); */
    while (nextEvent(&ev)) {
    }

    for (;;) {
        if (idleFrames) {
            idleFrames++;
            if (idleFrames >= 7200) {
                demoMode = 1;
                goto SelectOpponents_Finish;
            }
        }
        /* was: msg = GetMsg(mainWindow->UserPort); class = msg->Class; code = msg->Code;
           iAddress = msg->IAddress; mouseX = msg->MouseX; mouseY = msg->MouseY; */
        /* ORIGINAL BUG: the message fields are read before the NULL test (reads from address 0; no effect). */
        /* port: the engine event as the IntuiMessage fields. A left press on an attached leader gadget is
           GADGETDOWN; other left presses and releases are MOUSEBUTTONS; a right press opens the menus, which
           sends MENUVERIFY first (its release is consumed by the menus); the pick is MENUPICK. */
        msg = nextEvent(&ev);
        class = 0;
        code = 0;
        iAddress = NULL;
        switch (ev.type) {
        case EV_GADGETDOWN:
            class = IDCMP_GADGETDOWN;
            iAddress = ev.gadget;
            break;
        case EV_DOWN:
            if (ev.button == BUTTON_RIGHT) {
                class = IDCMP_MENUVERIFY;
            } else {
                class = IDCMP_MOUSEBUTTONS;
                code = SELECTDOWN;
            }
            break;
        case EV_UP:
            if (ev.button == BUTTON_LEFT) {
                class = IDCMP_MOUSEBUTTONS;
                code = SELECTUP;
            }
            break;
        case EV_MENUPICK:
            class = IDCMP_MENUPICK;
            code = ev.code;
            break;
        case EV_KEY:
            class = IDCMP_VANILLAKEY;
            code = (unsigned char)ev.key;
            break;
        }
        mouseX = ev.x;
        mouseY = ev.y;
        if (msg) {
            /* was: ReplyMsg(msg) */
            if (class == IDCMP_MENUVERIFY) {
                idleFrames = 0;
            }
            if (class == IDCMP_MENUPICK) {
                /* Repair the menu bar strip that the menu rendering left behind. */
                /* was: Forbid(); BltBitMap(&backgroundBitMap, 0, 0, displayBitMap, 0, 0, 320, 15, 0xc0, 0xff,
                   NULL); Permit() */
                blit(backgroundBitMap, 0, 0, displayBitMap, 0, 0, 320, 15, NULL);
                if (code != MENUNULL) {
                    if (MENUNUM(code) == 0) {
                        /* UNCERTAIN: the asm computes ITEMNUM(code) twice here, the first result unused. */
                        if (ITEMNUM(code) == 1) {
                            result = SELECT_QUIT;
                            goto SelectOpponents_Finish;
                        }
                    }
                } else {
                    idleFrames = 1;
                }
            }
            /* The click areas that start the game: the strip above the faces, and the title box between them. */
            if (class == IDCMP_MOUSEBUTTONS && code == SELECTDOWN) {
                if (mouseY < 47) {
                    goto SelectOpponents_Finish;
                }
                if (mouseY < 88 && mouseX > 83 && mouseX < 236) {
                    goto SelectOpponents_Finish;
                }
            }
            if (class == IDCMP_GADGETDOWN) {
                gad = iAddress;
                leader = (short)(gad->GadgetID - '0');
                if (!leaderSelected[leader]) {
                    if (selectedCount < 4) {
                        leaderSelected[leader] = 1;
                        selectedCount++;
                        Synth_PlayClick(500);
                    }
                } else {
                    leaderSelected[leader] = 0;
                    selectedCount--;
                    Synth_PlayClick(1000);
                }
                /* the small-sheet tile 32 pixels right of the face: a smiley when selected, else blank */
                i = leaderSelected[leader];
                i = (i == 1) ? 0xe9 : 0x82;
                /* was: OwnBlitter() */
                Blit_DrawMasked(SPRITE_OFFSETS[i], spritePrevScreenOffset[leader] + 4, spritePrevShift[leader] + 32,
                                16, 16, 16, SHEET_SMALL_TILES);
                /* was: DisownBlitter() */
                if (leaderSelected[leader]) {
                    /* The other faces animate up to their two reaction frames and wait a little longer. */
                    for (i = 0; i <= 9; i++) {
                        if (i != leader) {
                            d = 2;
                            x = (i / 2) * 10 + 2;
                            if (i & 1) {
                                x += 5;
                            }
                            spriteLastFrame[i] = x + d;
                            if (spriteLastFrame[i] == spriteFrame[i]) {
                                spriteFramePeriod[i] = -1;
                            } else {
                                spriteFramePeriod[i] = 1;
                            }
                            spriteFrameTimer[i] += rand() % 12 + 1;
                        }
                    }
                }
            }
        }
        waitFrames(1);                                    /* was: WaitTOF() */
        /* was: OwnBlitter() */
        for (leader = 0; leader <= 9; leader++) {
            Blit_DrawMasked(CELL32_OFFSETS[spriteFrame[leader]], spritePrevScreenOffset[leader],
                            spritePrevShift[leader], 32, 32, 32, SHEET_BIG_TILES);
            if (spriteFrameTimer[leader] == 0) {
                /* a step every 13 frames (the timer counts 12 down to 0) */
                spriteFrame[leader] += spriteFramePeriod[leader];
                spriteFrameTimer[leader] = 12;
                if (spriteFrame[leader] == spriteLoopFrame[leader]) {
                    spriteFramePeriod[leader] = 1;
                    spriteFrameTimer[leader] = rand() % 150 + rand() % 150 + 2;
                }
                if (spriteFrame[leader] == spriteLastFrame[leader]) {
                    spriteFramePeriod[leader] = -1;
                    x = (leader / 2) * 10 + 2;
                    if (leader & 1) {
                        x += 5;
                    }
                    if (spriteLastFrame[leader] != x) {
                        /* ORIGINAL BUG: this delay is overwritten by the 12 below (the rand() calls still happen). */
                        spriteFrameTimer[leader] = rand() % 75 + rand() % 75 + 2;
                    }
                    spriteLastFrame[leader] = x;
                    spriteFrameTimer[leader] = 12;
                }
            } else {
                spriteFrameTimer[leader]--;
            }
        }
        /* was: DisownBlitter() */
    }

SelectOpponents_Finish:
    setGadgets(NULL, 0);                                  /* was: RemoveGList(mainWindow, &leaderGadgets[9], 10) */
    /* Select random leaders until four are selected. */
    for (i = selectedCount; i < 4; i++) {
        leader = rand() % 10;
        if (leaderSelected[leader]) {
            i--;
        } else {
            leaderSelected[leader] = 1;
        }
    }
    /* Each computer player gets the next selected leader at or after a random start (wrapping); the leader's 160x32
       face strip goes into the player's row of the small sheet, the leader's 68x5 name plate into the panel. */
    selectedCount = 0;
    while (selectedCount < 4) {
        leader = rand() % 10;
        while (!leaderSelected[leader]) {
            leader++;
            if (leader == 10) {
                leader = 0;
            }
        }
        players[selectedCount].personality = LEADER_PERSONALITY[leader];
        playerLeader[selectedCount] = leader;
        retaliationDone[selectedCount] = 0;
        x = (leader & 1) ? 0xa0 : 0;
        y = (leader / 2) << 5;
        /* was: Forbid(); BltBitMap(&bigTilesBitMap, x, y, &smallTilesBitMap, 0, selectedCount << 5, 0xa0, 0x20, 0xc0,
           0xff, NULL) */
        blit(bigTilesBitMap, x, y, smallTilesBitMap, 0, selectedCount << 5, 0xa0, 0x20, NULL);
        x = leaderGadgets[leader].LeftEdge;
        y = leaderGadgets[leader].TopEdge + 0x2c;
        mouseX = (selectedCount <= 1) ? 0 : 0xfb;
        mouseY = (selectedCount & 1) ? 0xc1 : 0x2c;
        /* was: BltBitMap(displayBitMap, x, y, &panelBitMap, mouseX, mouseY, 0x44, 5, 0xc0, 0xff, NULL); Permit() */
        blit(displayBitMap, x, y, panelBitMap, mouseX, mouseY, 0x44, 5, NULL);
        playerNames[selectedCount] = (char *)LEADER_NAMES[leader];
        selectedCount++;
        leaderSelected[leader] = 0;
    }
    Palette_FadeOutToBlack();
    if (result) {
        return SELECT_QUIT;
    }

    /* was: Open(lowMemory ? STR_Big512Path : STR_BigTilesPath, MODE_OLDFILE) */
    fh = openData(lowMemory ? STR_Big512Path : STR_BigTilesPath);
    if (fh == NULL) {
        Game_CleanupAndExit(STR_ErrBigTiles);
    }
    for (i = 0; i < 5; i++) {
        /* was: Read(fh, bigTilesMask, ...) */
        readData(fh, readBuffer, lowMemory ? BIG512_CHUNK_SIZES[i] : BIGTILES_CHUNK_SIZES[i]);
        src = readBuffer;
        dst = planeBuffer[i];                             /* was: dst = bigTilesBitMap.Planes[i] */
        /* ORIGINAL BUG: the srcLen argument is always the bigtiles size, also for big512 (Unpack_ByteRun stops
           at dstLen, so it has no effect). */
        Unpack_ByteRun(&src, &dst, BIGTILES_CHUNK_SIZES[i], lowMemory ? 0x2d00 : 0x4380);
    }
    /* port: the planes are converted after the loop (320x432, or 320x288 for big512) */
    planesToBitmap(planeBuffers, 5, SCREEN_WIDTH, (lowMemory ? 0x2d00 : 0x4380) / SCREEN_ROW_BYTES,
                   SCREEN_ROW_BYTES, bigTilesBitMap);
    closeData(fh);                                        /* was: Close(fh) */

    fh = openData(STR_WorldMapPath);                      /* was: Open(STR_WorldMapPath, MODE_OLDFILE) */
    if (fh == NULL) {
        Game_CleanupAndExit(STR_ErrWorldMap);
    }
    for (i = 0; i < 5; i++) {
        readData(fh, readBuffer, WORLDMAP_CHUNK_SIZES[i]); /* was: Read(fh, bigTilesMask, ...) */
        src = readBuffer;
        dst = planeBuffer[i];                             /* was: dst = backgroundPlaneMem[i] */
        Unpack_ByteRun(&src, &dst, WORLDMAP_CHUNK_SIZES[i], SCREEN_PLANE_BYTES);
    }
    /* port: the planes are converted after the loop */
    planesToBitmap(planeBuffers, 5, SCREEN_WIDTH, SCREEN_HEIGHT, SCREEN_ROW_BYTES, backgroundPlaneMem);
    closeData(fh);                                        /* was: Close(fh) */

    /* was: Open(lowMemory ? STR_Big512MaskPath : STR_BigMaskPath, MODE_OLDFILE) */
    fh = openData(lowMemory ? STR_Big512MaskPath : STR_BigMaskPath);
    if (fh == NULL) {
        Game_CleanupAndExit(STR_ErrBigMask);
    }
    /* was: Read(fh, bigTilesMask, lowMemory ? 0x2d00 : 0x4380) */
    readData(fh, planeBuffer[0], lowMemory ? 0x2d00 : 0x4380);
    /* port: the plane becomes the 0/1 mask Bitmap */
    planesToBitmap(planeBuffers, 1, SCREEN_WIDTH, (lowMemory ? 0x2d00 : 0x4380) / SCREEN_ROW_BYTES,
                   SCREEN_ROW_BYTES, bigTilesMask);
    closeData(fh);                                        /* was: Close(fh) */
    if (copyProtectionFailed) {
        demoMode = 1;
    }
    AI_InitPlayers();
    /* was: CopyMemQuick(panelPlanes[i], displayBitMap->Planes[i], 8000) for the 5 planes (unrolled) */
    blit(panelPlanes, 0, 0, displayBitMap, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, NULL);
    firstTurnPending = 1;
    Palette_FadeInToGame();
    return SELECT_START_GAME;
}
