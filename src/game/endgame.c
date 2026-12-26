/*
 * endgame.c: the end of the game (0x99d84a-0x99ef66).
 * The Hall of Fame table, the final score, the high-score file and name entry, and EndGame_Main: the "desolate
 * earth" picture with the winner's bounce, or the exploding earth when nobody survived, then the Hall of Fame and a
 * wait for Game > Restart Game / Quit.
 *
 * Text goes through mainRastPort, a TextPen whose bitmap is the shown bitmap (Display_ShowBuffer keeps it there).
 * The explosion frames go through Blit_CopySheetRect with the original argument values (srcOff = a SPRITE_OFFSETS
 * value, dstOff = y*40 + (x>>3), xShift = x).
 *
 * The window's IDCMP port (mainWindow->UserPort; flags MOUSEBUTTONS|GADGETDOWN|MENUPICK|MENUVERIFY|VANILLAKEY|
 * INTUITICKS) is replaced by idcmpGetMsg(), which turns engine input events into Class / Code pairs.
 */
#include "globals.h"
#include "data.h"
#include "types.h"
#include "constants.h"
#include "endgame.h"
#include "core.h"
#include "init.h"
#include "gamesound.h"
#include "ai.h"
#include "messages.h"
#include "events.h"
#include "../engine/aztec.h"

/* 0x99d9f4 */
static char STR_HofTitle[] = " NUCLEAR WAR";
/* 0x99da01 */
static char STR_HofSubtitle[] = "Hall -O- Fame";
/* 0x99da0f (the "% " is an unknown conversion to the Aztec format engine, so the '%' is not printed) */
static char STR_HofHeader[] = "#    Name   % Left  Cities  Score";
/* 0x99da31 */
static char STR_HofRowFormat[] = "%2.2d %-10.10s  %3.3d    %1.1d   %3.3d Million";
/* 0x99deea */
static char STR_NameEntryCursor[] = "\\";
/* 0x99deec */
static char STR_NameEntryCursor2[] = "\\";
/* 0x99deee */
static char STR_NameEntryCharFormat[] = "%c\\";
/* 0x99def2 */
static char STR_NameEntrySpinnerFormat[] = "%c";
/* 0x99dfcc */
static char STR_HighScoresPathLoad[] = "Nuclear War 2:HighScores";
/* 0x99e0be */
static char STR_HighScoresPathSave[] = "Nuclear War 2:HighScores";
/* 0x99e292 */
static char STR_NamePadFormat[] = "%-10.10s";
/* 0x99e29b */
static char STR_TenSpaces[] = "          ";
/* 0x99ee24 */
static char STR_IWonSoundPath[] = "Nuclear war 2:data/iwon";
/* 0x99ee3c */
static char STR_DesolateMapPath[] = "Nuclear War 2:data/desolate.map.z";
/* 0x99ee5e */
static char STR_EndCharPath[] = "Nuclear War 2:data/endchar";
/* 0x99ee79 */
static char STR_EndCharMaskPath[] = "Nuclear War 2:data/endchar.mask";
/* 0x99ee99 */
static char STR_SpaceMapPath[] = "Nuclear War 2:data/spacemap.z";
/* 0x99eeb7 */
static char STR_ExpMapPath[] = "Nuclear War 2:data/expmap.z";
/* 0x99eed3 */
static char STR_SmallExpPath[] = "Nuclear War 2:data/smallexp.z";
/* 0x99eef1 */
static char STR_BigExpPath[] = "Nuclear War 2:data/bigexp.z";
/* 0x99ef0d */
static char STR_YourScoreFormat[] = " Your Score:  %3.3d    %1.1d   %3.3d Million";
/* 0x99ef3a */
static char STR_WinnerScoreFormat[] = " %-10.10s:  %3.3d    %1.1d   %3.3d Million";
/* Not needed: 0x99dfe5 STR_ModeRead_2 "r" and 0x99e0d7 STR_ModeWrite "w" (fopen modes; readFile/writeFile replace fopen). */

/* Size of a name buffer highScoreNames[i] (char[11]: 10 chars and the NUL). */
#define HIGH_SCORE_NAME_SIZE 11
/* Longest name the human can type (the buffer less its NUL). */
#define HIGH_SCORE_NAME_MAX (HIGH_SCORE_NAME_SIZE - 1)
/* Number of Hall of Fame rows. */
#define HIGH_SCORE_COUNT 10
/* Index of the last Hall of Fame row (a new score must beat it to get in). */
#define HIGH_SCORE_LAST_ROW (HIGH_SCORE_COUNT - 1)
/* Bytes of a short field of the high-score file. */
#define HIGH_SCORE_FIELD_BYTES 2
/* EndGame_ComputeFinalScore: points per living city after the first. */
#define CITY_BONUS 25

/* Bit planes of the screen and of every picture. */
#define PLANE_COUNT 5
/* endchar / endchar.mask: raw 320x112 planes (0x1180 bytes), the top of the big sheet. */
#define ENDCHAR_ROWS 112
#define ENDCHAR_PLANE_SIZE (ENDCHAR_ROWS * SCREEN_ROW_BYTES)
/* smallexp.z unpacks to 320x176 planes (0x1b80 bytes), bigexp.z to 320x432 planes (0x4380 bytes). */
#define SMALLEXP_ROWS 176
#define SMALLEXP_PLANE_SIZE (SMALLEXP_ROWS * SCREEN_ROW_BYTES)
#define BIGEXP_ROWS 432
#define BIGEXP_PLANE_SIZE (BIGEXP_ROWS * SCREEN_ROW_BYTES)
/* Rows of a full-screen picture plane. */
#define SCREEN_ROWS (SCREEN_PLANE_BYTES / SCREEN_ROW_BYTES)

/* Pens (colour registers). 31 is white (0xfff) in both end palettes; 16 is yellow (0xfe0) on the desolate earth
   and dark red (0x500) on the space picture. */
#define PEN_HOF_TEXT 31
#define PEN_HOF_HIGHLIGHT 16

/* Hall of Fame layout (baseline coordinates of Move/Text) */
#define HOF_TITLE_X 124
#define HOF_TITLE_Y 10
#define HOF_SUBTITLE_Y 20
#define HOF_TABLE_X 45
#define HOF_HEADER_Y 35
#define HOF_FIRST_ROW_Y 45
#define HOF_ROW_HEIGHT 10
/* The "Your Score" / winner line below the table. */
#define HOF_SCORE_LINE_Y 165
/* Text lengths of the title lines (Text(rp, s, 12) / 13). */
#define HOF_TITLE_LEN 12
#define HOF_SUBTITLE_LEN 13

/* Name entry. x always stands one glyph to the right of the cursor cell; the first cursor cell is text column 3
   of the row, where "%-10.10s" puts the name. */
#define NAME_ENTRY_START_X 69
/* Width of a glyph of the game font. */
#define GLYPH_WIDTH 6
/* Rows of the font above the baseline. */
#define GLYPH_BASELINE 6
/* Rectangle restored from the background before each redraw: the cursor cell and the cell after it. */
#define NAME_ERASE_WIDTH 12
#define NAME_ERASE_HEIGHT 8
/* Frames of the spinning cursor (NAME_ENTRY_SPINNER "|/-\"). */
#define SPINNER_FRAME_COUNT 4
#define KEY_BACKSPACE 0x08
#define KEY_RETURN 0x0d
#define KEY_ESCAPE 0x1b

/* The exploding earth (EndGame_ExplosionAnim): END_EXPLOSION_* steps 0-4 come from the small sheet (smallexp),
   steps 5-9 from the big sheet (bigexp), which is not loaded with 512K. */
#define EXPLOSION_SMALL_STEPS 5
#define EXPLOSION_STEPS 10
#define EXPLOSION_LAST_SMALL_STEP (EXPLOSION_SMALL_STEPS - 1)
/* The explosion sound starts at this step. */
#define EXPLOSION_SOUND_STEP 3
/* Steps below this one wait 9 frames, the later ones 10. */
#define EXPLOSION_SLOW_STEP 4
#define EXPLOSION_FAST_STEP_FRAMES 9
#define EXPLOSION_SLOW_STEP_FRAMES 10
/* Pause on the clean space picture before the Hall of Fame. */
#define EXPLOSION_END_PAUSE_FRAMES 30
/* Sound_Play period and volume (64 = full Amiga volume) of the explosion sound. */
#define EXPLOSION_SOUND_PERIOD 0x26c
#define EXPLOSION_SOUND_VOLUME 0x40

/* Height of the menu bar strip repaired after a menu was open. */
#define MENU_BAR_HEIGHT 15
/* EndGame_WaitMenuLoop: frames before any message counts as "time out" (0x1c20). */
#define MENU_TIMEOUT_FRAMES 7200

/* Intuition message classes and codes (intuition/intuition.h, devices/inputevent.h) */
#define IDCMP_MOUSEBUTTONS 0x00000008L
#define IDCMP_MENUPICK     0x00000100L
#define IDCMP_MENUVERIFY   0x00002000L
#define IDCMP_VANILLAKEY   0x00200000L
#define IDCMP_INTUITICKS   0x00400000L
#define SELECTDOWN 0x68
#define SELECTUP   0xe8
/* INTUITICKS arrive about ten times a second: every 6 fields at 59.94 Hz. */
#define INTUITICKS_FRAMES 6

/* port: frame of the last INTUITICKS message idcmpGetMsg produced. */
static long lastTickFrame;

/* port: an open file as AmigaDOS Read / Aztec fread see it: the bytes from readFile and a read position. */
typedef struct EndFile {
    unsigned char *bytes;
    long size;
    long pos;
} EndFile;

/*
 * port: was GetMsg(mainWindow->UserPort): the next IDCMP message as Class / Code; 0 if none is waiting.
 * Engine events: key -> VANILLAKEY (code = the character), left button -> MOUSEBUTTONS (SELECTDOWN/SELECTUP), right
 * button down -> MENUVERIFY (the window has no RMBTRAP, so the right button opens the menus), menupick -> MENUPICK
 * with its packed im->Code (MENUNULL when nothing was picked). The right release produces no message, and gadget
 * events are ignored (this window has no gadgets). When no event is waiting, an INTUITICKS message (code 0) is
 * produced every INTUITICKS_FRAMES frames. UNCERTAIN: tick rate.
 */
static short idcmpGetMsg(long *msgClass, unsigned short *code)
{
    InputEvent ev;
    long now;
    while (nextEvent(&ev)) {
        if (ev.type == EV_KEY) {
            *msgClass = IDCMP_VANILLAKEY;
            *code = (unsigned char)ev.key;
            return 1;
        }
        if (ev.type == EV_MENUPICK) {
            *msgClass = IDCMP_MENUPICK;
            *code = ev.code;
            return 1;
        }
        if ((ev.type == EV_DOWN || ev.type == EV_UP) && ev.button == BUTTON_LEFT) {
            *msgClass = IDCMP_MOUSEBUTTONS;
            *code = ev.type == EV_DOWN ? SELECTDOWN : SELECTUP;
            return 1;
        }
        if (ev.type == EV_DOWN && ev.button == BUTTON_RIGHT) {
            *msgClass = IDCMP_MENUVERIFY;
            *code = 0;
            return 1;
        }
    }
    now = frameCount();
    if (now - lastTickFrame >= INTUITICKS_FRAMES) {
        lastTickFrame = now;
        *msgClass = IDCMP_INTUITICKS;
        *code = 0;
        return 1;
    }
    return 0;
}

/* port: was fp = fopen(path, mode) / fh = Open(path, MODE_OLDFILE): NULL if the file does not exist. */
static EndFile *endFileOpen(char *path)
{
    long size;
    unsigned char *bytes = readFile(path, &size);
    EndFile *fp;
    if (bytes == NULL) return NULL;
    fp = calloc(1, sizeof(EndFile));
    fp->bytes = bytes;
    fp->size = size;
    return fp;
}

/* port: was fclose(fp) / Close(fh). */
static void endFileClose(EndFile *fp)
{
    free(fp->bytes);
    free(fp);
}

/* port: was Read(fh, dst, n) / fread(dst, n, 1, fp): the next n bytes (fewer at end of file; the rest of dst stays
   as it was). Returns the bytes read. */
static long endFileRead(EndFile *fp, unsigned char *dst, long n)
{
    long left = fp->size - fp->pos;
    if (n > left) n = left;
    if (n < 0) n = 0;
    memcpy(dst, fp->bytes + fp->pos, (size_t)n);
    fp->pos += n;
    return n;
}

/* port: fread(&field, 2, 1, fp) into a 16-bit big-endian field; a short read leaves the low byte as it was. */
static void endFileReadShort(EndFile *fp, short *field)
{
    unsigned char bytes[HIGH_SCORE_FIELD_BYTES];
    pokeU16(bytes, 0, (unsigned short)*field);
    endFileRead(fp, bytes, HIGH_SCORE_FIELD_BYTES);
    *field = peekS16(bytes, 0);
}

/*
 * port: the five `Read(fh, bigTilesMask, chunkSizes[i]); src = bigTilesMask; dst = Planes[i];
 * Unpack_ByteRun(&src, &dst, chunkSizes[i], planeSize)` of one .z picture (the original repeats them for every
 * file), then the planes converted into `target` (rows x 320). The original used bigTilesMask as the scratch buffer
 * for the packed data; the port uses its own (the mask rows it overwrote are not drawn before the next load).
 */
static void endUnpackPicture(EndFile *fh, const short *chunkSizes, short planeSize, short rows, Bitmap *target)
{
    unsigned char *planes[PLANE_COUNT];
    unsigned char *scratch;
    unsigned char *src;
    unsigned char *dst;
    short i;
    for (i = 0; i < PLANE_COUNT; i++) {
        planes[i] = calloc((size_t)(unsigned short)planeSize, 1);
        scratch = calloc((size_t)(unsigned short)chunkSizes[i] + 1, 1);
        endFileRead(fh, scratch, (unsigned short)chunkSizes[i]); /* was: Read(fh, bigTilesMask, chunkSizes[i]) */
        src = scratch;
        dst = planes[i];
        Unpack_ByteRun(&src, &dst, chunkSizes[i], planeSize);
        free(scratch);
    }
    planesToBitmap((const unsigned char *const *)planes, PLANE_COUNT, SCREEN_WIDTH, rows, SCREEN_ROW_BYTES, target);
    for (i = 0; i < PLANE_COUNT; i++) free(planes[i]);
}

/* port: blit explosion step `step` at (x, dstOff) from the small sheet (steps 0-4) or the big sheet (5-9). The
   original repeats this if/else twice per step. */
static void endBlitExplosionStep(short step, short dstOff, short x)
{
    if (step <= EXPLOSION_LAST_SMALL_STEP) {
        Blit_CopySheetRect(SPRITE_OFFSETS[END_EXPLOSION_TILE[step]], dstOff, x, END_EXPLOSION_WIDTH[step],
                           END_EXPLOSION_HEIGHT[step], END_EXPLOSION_HEIGHT[step], SHEET_SMALL_TILES);
    } else {
        Blit_CopySheetRect(SPRITE_OFFSETS[END_EXPLOSION_TILE[step]], dstOff, x, END_EXPLOSION_WIDTH[step],
                           END_EXPLOSION_HEIGHT[step], END_EXPLOSION_HEIGHT[step], SHEET_BIG_TILES);
    }
}

/* 0x99d84a HighScores_ShowHallOfFame — print the Hall of Fame table (JAM1, over the current picture) */
void HighScores_ShowHallOfFame(void)
{
    TextPen *rp = mainRastPort;
    short row;
    rp->fgPen = PEN_HOF_TEXT; /* was: SetAPen(rp, 0x1f) */
    rp->drawMode = JAM1;      /* was: SetDrMd(rp, 0) */
    penMoveTo(rp, HOF_TITLE_X, HOF_TITLE_Y);
    drawText(rp, STR_HofTitle, HOF_TITLE_LEN);
    penMoveTo(rp, HOF_TITLE_X, HOF_SUBTITLE_Y);
    drawText(rp, STR_HofSubtitle, HOF_SUBTITLE_LEN);
    penMoveTo(rp, HOF_TABLE_X, HOF_HEADER_Y);
    sprintf(messageBuffer, STR_HofHeader);
    drawText(rp, messageBuffer, (int)strlen(messageBuffer));
    for (row = 0; row < HIGH_SCORE_COUNT; row++) {
        if (row == hallOfFameHighlightRow && hallOfFameHighlightRow != -1) {
            rp->fgPen = PEN_HOF_HIGHLIGHT; /* the new entry */
        } else {
            rp->fgPen = PEN_HOF_TEXT;
        }
        sprintf(messageBuffer, STR_HofRowFormat, row + 1, highScoreNames[row], highScorePopLeft[row],
                highScoreCities[row], highScoreScore[row]);
        penMoveTo(rp, HOF_TABLE_X, (short)(HOF_FIRST_ROW_Y + row * HOF_ROW_HEIGHT));
        drawText(rp, messageBuffer, (int)strlen(messageBuffer));
    }
}

/* 0x99da60 EndGame_FindLastSurvivor — the highest-numbered player with a living city, or -1 if none */
short EndGame_FindLastSurvivor(void)
{
    short survivor = -1;
    short player;
    for (player = 0; player < PLAYER_COUNT; player++) {
        if (Player_CountLivingCities(player) != 0) survivor = player;
    }
    return survivor;
}

/* 0x99da98 EndGame_ComputeFinalScore — score = population left + 25 per living city after the first */
short EndGame_ComputeFinalScore(short player, short *citiesLeft, short *popLeft)
{
    short count = 0;
    short sum = 0;
    short city;
    short pop;
    for (city = 0; city < CITIES_PER_PLAYER; city++) {
        sum += players[player].cityPopulation[city]; /* every value is added, also a negative one */
        count += players[player].cityPopulation[city] > 0 ? 1 : 0;
    }
    pop = sum;
    sum += (short)((count - 1) * CITY_BONUS);
    *citiesLeft = count;
    *popLeft = pop;
    return sum;
}

/* 0x99db24 HighScores_EnterName — let the human type a name (up to 10 chars) into Hall of Fame row `row` */
void HighScores_EnterName(short row)
{
    TextPen *rp = mainRastPort;
    short lastKey = 0;
    short spinFrame = 0;
    short len = 0;
    /* x stays within 63..129 (10 chars of 6 pixels at most) */
    short x = NAME_ENTRY_START_X;
    short y = (short)(HOF_FIRST_ROW_Y + row * HOF_ROW_HEIGHT);
    long msgClass;
    unsigned short code;

    rp->fgPen = PEN_HOF_HIGHLIGHT; /* was: SetAPen(rp, 0x10) */
    penMoveTo(rp, NAME_ENTRY_START_X, y);
    drawText(rp, STR_NameEntryCursor, 1);
    while (lastKey != KEY_RETURN && lastKey != KEY_ESCAPE) {
        while (!idcmpGetMsg(&msgClass, &code)) waitTick(); /* was: WaitPort(mainWindow->UserPort); msg = GetMsg(...) */
        /* was: ReplyMsg(msg) */
        if (msgClass == IDCMP_VANILLAKEY) {
            lastKey = code & 0xff;
            if (code == KEY_BACKSPACE && len != 0) {
                x -= GLYPH_WIDTH;
                /* was: BltBitMap(&backgroundBitMap, x, y-6, displayBitMap, x, y-6, 12, 8, 0xc0, 0xff, NULL) */
                blit(backgroundBitMap, x, y - GLYPH_BASELINE, displayBitMap, x, y - GLYPH_BASELINE,
                     NAME_ERASE_WIDTH, NAME_ERASE_HEIGHT, NULL);
                penMoveTo(rp, x, y);
                /* was: WaitBOVP(mainViewPort) (beam sync against tearing; the port draws between frames) */
                drawText(rp, STR_NameEntryCursor2, 1);
                len--;
                highScoreNames[row][len] = 0;
                continue; /* the INTUITICKS test is skipped for this message */
            }
            if (code == KEY_BACKSPACE || code == KEY_RETURN || code == KEY_ESCAPE) continue;
            if (len < HIGH_SCORE_NAME_MAX) {
                x -= GLYPH_WIDTH;
                /* was: BltBitMap(&backgroundBitMap, x, y-6, displayBitMap, x, y-6, 12, 8, 0xc0, 0xff, NULL) */
                blit(backgroundBitMap, x, y - GLYPH_BASELINE, displayBitMap, x, y - GLYPH_BASELINE,
                     NAME_ERASE_WIDTH, NAME_ERASE_HEIGHT, NULL);
                penMoveTo(rp, x, y);
                sprintf(messageBuffer, STR_NameEntryCharFormat, code);
                /* was: WaitBOVP(mainViewPort) */
                drawText(rp, messageBuffer, 1); /* only the character, not the '\' after it */
                x += 2 * GLYPH_WIDTH;
                highScoreNames[row][len] = (char)code;
                len++;
                highScoreNames[row][len] = 0;
            }
        }
        if (msgClass == IDCMP_INTUITICKS) { /* the spinning cursor */
            x -= GLYPH_WIDTH;
            /* was: BltBitMap(&backgroundBitMap, x, y-6, displayBitMap, x, y-6, 12, 8, 0xc0, 0xff, NULL) */
            blit(backgroundBitMap, x, y - GLYPH_BASELINE, displayBitMap, x, y - GLYPH_BASELINE,
                 NAME_ERASE_WIDTH, NAME_ERASE_HEIGHT, NULL);
            penMoveTo(rp, x, y);
            sprintf(messageBuffer, STR_NameEntrySpinnerFormat, NAME_ENTRY_SPINNER[spinFrame++]);
            /* was: WaitBOVP(mainViewPort) */
            drawText(rp, messageBuffer, 1);
            x += GLYPH_WIDTH;
            if (spinFrame == SPINNER_FRAME_COUNT) spinFrame = 0;
        }
    }
    x -= GLYPH_WIDTH;
    /* was: BltBitMap(&backgroundBitMap, x, y-6, displayBitMap, x, y-6, 12, 8, 0xc0, 0xff, NULL) */
    blit(backgroundBitMap, x, y - GLYPH_BASELINE, displayBitMap, x, y - GLYPH_BASELINE, NAME_ERASE_WIDTH,
         NAME_ERASE_HEIGHT, NULL);
}

/* 0x99def6 HighScores_Load — read the 10 high-score records from "Nuclear War 2:HighScores" if it exists */
void HighScores_Load(void)
{
    short i;
    EndFile *fp = endFileOpen(STR_HighScoresPathLoad); /* was: fp = fopen(path, "r") */
    if (fp != NULL) {
        for (i = 0; i < HIGH_SCORE_COUNT; i++) {
            /* fread(highScoreNames[i], 11, 1, fp): a short read leaves the rest of the buffer as it was */
            endFileRead(fp, (unsigned char *)highScoreNames[i], HIGH_SCORE_NAME_SIZE);
            endFileReadShort(fp, &highScoreScore[i]);   /* fread(&highScoreScore[i], 2, 1, fp) */
            endFileReadShort(fp, &highScorePopLeft[i]); /* fread(&highScorePopLeft[i], 2, 1, fp) */
            endFileReadShort(fp, &highScoreCities[i]);  /* fread(&highScoreCities[i], 2, 1, fp) */
        }
        endFileClose(fp); /* was: fclose(fp) */
    }
}

/* 0x99dfe8 HighScores_Save — write the 10 high-score records to "Nuclear War 2:HighScores" */
void HighScores_Save(void)
{
    unsigned char bytes[HIGH_SCORE_COUNT * sizeof(HighScoreRecord)];
    long pos = 0;
    short i;
    /* was: fp = fopen(path, "w"); if (fp != NULL) { ... fclose(fp); } */
    for (i = 0; i < HIGH_SCORE_COUNT; i++) {
        memcpy(bytes + pos, highScoreNames[i], HIGH_SCORE_NAME_SIZE); /* fwrite(highScoreNames[i], 11, 1, fp) */
        pos += HIGH_SCORE_NAME_SIZE;
        pokeU16(bytes, pos, (unsigned short)highScoreScore[i]); /* fwrite(&highScoreScore[i], 2, 1, fp) */
        pos += HIGH_SCORE_FIELD_BYTES;
        pokeU16(bytes, pos, (unsigned short)highScorePopLeft[i]); /* fwrite(&highScorePopLeft[i], 2, 1, fp) */
        pos += HIGH_SCORE_FIELD_BYTES;
        pokeU16(bytes, pos, (unsigned short)highScoreCities[i]); /* fwrite(&highScoreCities[i], 2, 1, fp) */
        pos += HIGH_SCORE_FIELD_BYTES;
    }
    writeFile(STR_HighScoresPathSave, bytes, pos);
}

/* 0x99e0da HighScores_Insert — put a score into the table (called only when it beats the last row), let the human
   type a name (a computer winner gets the first word of its name), and save the file */
void HighScores_Insert(short player, short score, short popLeft, short cities)
{
    short i;
    short row;
    char *space;
    i = 0;
    do {
        if (score > highScoreScore[i]) break; /* strict >: an equal score ranks below the old one */
        i++;
    } while (i < HIGH_SCORE_LAST_ROW);
    row = i;
    for (i = HIGH_SCORE_LAST_ROW; i >= row; i--) { /* shift the rows below down; the last one drops out */
        if (i != HIGH_SCORE_LAST_ROW) {
            strcpy(highScoreNames[i + 1], highScoreNames[i]);
            highScoreScore[i + 1] = highScoreScore[i];
            highScoreCities[i + 1] = highScoreCities[i];
            highScorePopLeft[i + 1] = highScorePopLeft[i];
        }
    }
    hallOfFameHighlightRow = (short)(i + 1);
    highScoreScore[row] = score;
    highScorePopLeft[row] = popLeft;
    highScoreCities[row] = cities;
    if (player == HUMAN_PLAYER) {
        strcpy(highScoreNames[row], STR_TenSpaces);
        HighScores_ShowHallOfFame();
        HighScores_EnterName(row);
    } else {
        strcpy(messageBuffer, playerNames[player]);
        space = strchr(messageBuffer, ' ');
        /* ORIGINAL BUG: a name without a space ("Infidel", "Khadaffy", ...) makes strchr return NULL and the
           original writes a 0 byte to address 0. That has no visible effect; the name is kept whole. */
        if (space != NULL) *space = 0;
        sprintf(highScoreNames[row], STR_NamePadFormat, messageBuffer);
    }
    HighScores_Save();
}

/* 0x99e2a6 EndGame_Main — the end of the game: the winner on the desolate earth (or the earth exploding), the Hall
   of Fame, then wait for Game > Restart Game (returns ENDGAME_RESTART) or Game > Quit (ENDGAME_QUIT) */
short EndGame_Main(void)
{
    TextPen *rp = mainRastPort;
    short result;
    short winner;
    short err;
    EndFile *fh;
    unsigned char *planes[PLANE_COUNT];
    short i;
    short step;
    short x;
    short dstOff;
    short timer;
    short gotMsg;
    long msgClass;
    unsigned short code;
    short item;
    /* ORIGINAL BUG: score, citiesLeft and popLeft are never set when a file is missing (err != 0) or nobody
       survived; the winner line then prints stack garbage. UNCERTAIN: their stack contents; 0 here. */
    short score = 0;
    short citiesLeft = 0;
    short popLeft = 0;

    Palette_SlowFadeOut((unsigned short *)GAME_PALETTE);
    result = 0;
    HighScores_Load();
    winner = EndGame_FindLastSurvivor();
    err = 0;

    /* A failed Open sets err and continues at EndGame_SetupDisplay (0x99e722).
       ORIGINAL BUG: desolate.map.z, spacemap.z, expmap.z, smallexp.z and bigexp.z are never Closed (no visible
       effect; the port frees them). */
    if (winner == -1) goto EndGame_LoadNoSurvivorAssets;
    if (sndDoor != NULL) Sound_Load(STR_IWonSoundPath, (char *)sndDoor);
    fh = endFileOpen(STR_DesolateMapPath); /* was: Open(path, MODE_OLDFILE) */
    if (fh == NULL) {
        err = 1;
        goto EndGame_SetupDisplay;
    }
    endUnpackPicture(fh, DESOLATEMAP_CHUNK_SIZES, SCREEN_PLANE_BYTES, SCREEN_ROWS, displayBitMap);
    endFileClose(fh); /* port: the original leaves it open */
    /* was: CopyMemQuick(displayBitMap->Planes[i], backgroundPlaneMem[i], 8000) and (..., panelPlanes[i], 8000) */
    memcpy(backgroundBitMap->pixels, displayBitMap->pixels, (size_t)SCREEN_WIDTH * SCREEN_HEIGHT);
    memcpy(panelBitMap->pixels, displayBitMap->pixels, (size_t)SCREEN_WIDTH * SCREEN_HEIGHT);

    fh = endFileOpen(STR_EndCharPath);
    if (fh == NULL) {
        err = 1;
        goto EndGame_SetupDisplay;
    }
    for (i = 0; i < PLANE_COUNT; i++) {
        planes[i] = calloc(ENDCHAR_PLANE_SIZE, 1);
        endFileRead(fh, planes[i], ENDCHAR_PLANE_SIZE); /* was: Read(fh, bigTilesPlanes[i], 0x1180) */
    }
    endFileClose(fh); /* was: Close(fh) */
    /* the top 112 rows of the big sheet */
    planesToBitmap((const unsigned char *const *)planes, PLANE_COUNT, SCREEN_WIDTH, ENDCHAR_ROWS, SCREEN_ROW_BYTES,
                   bigTilesBitMap);
    for (i = 0; i < PLANE_COUNT; i++) free(planes[i]);

    fh = endFileOpen(STR_EndCharMaskPath);
    if (fh == NULL) {
        err = 1;
        goto EndGame_SetupDisplay;
    }
    planes[0] = calloc(ENDCHAR_PLANE_SIZE, 1);
    endFileRead(fh, planes[0], ENDCHAR_PLANE_SIZE); /* was: Read(fh, bigTilesMask, 0x1180) */
    endFileClose(fh); /* was: Close(fh) */
    /* the top 112 rows of the big-sheet mask */
    planesToBitmap((const unsigned char *const *)planes, 1, SCREEN_WIDTH, ENDCHAR_ROWS, SCREEN_ROW_BYTES,
                   bigTilesMask);
    free(planes[0]);
    Palette_SlowFadeIn((unsigned short *)DESOLATE_END_PALETTE);
    goto EndGame_SetupDisplay;

EndGame_LoadNoSurvivorAssets: /* 0x99e48e */
    fh = endFileOpen(STR_SpaceMapPath);
    if (fh == NULL) {
        err = 1;
        goto EndGame_SetupDisplay;
    }
    endUnpackPicture(fh, SPACEMAP_CHUNK_SIZES, SCREEN_PLANE_BYTES, SCREEN_ROWS, panelBitMap); /* into panelPlanes */
    endFileClose(fh); /* port: the original leaves it open */

    fh = endFileOpen(STR_ExpMapPath);
    if (fh == NULL) {
        err = 1;
        goto EndGame_SetupDisplay;
    }
    endUnpackPicture(fh, EXPMAP_CHUNK_SIZES, SCREEN_PLANE_BYTES, SCREEN_ROWS, displayBitMap);
    endFileClose(fh); /* port: the original leaves it open */
    /* was: CopyMemQuick(displayBitMap->Planes[i], backgroundPlaneMem[i], 8000) */
    memcpy(backgroundBitMap->pixels, displayBitMap->pixels, (size_t)SCREEN_WIDTH * SCREEN_HEIGHT);

    fh = endFileOpen(STR_SmallExpPath);
    if (fh == NULL) {
        err = 1;
        goto EndGame_SetupDisplay;
    }
    endUnpackPicture(fh, SMALLEXP_CHUNK_SIZES, SMALLEXP_PLANE_SIZE, SMALLEXP_ROWS, smallTilesBitMap);
    endFileClose(fh); /* port: the original leaves it open */

    fh = endFileOpen(STR_BigExpPath);
    if (fh == NULL) {
        err = 1;
        goto EndGame_SetupDisplay;
    }
    if (lowMemory == 0) { /* with 512K only the small explosion frames are played */
        endUnpackPicture(fh, BIGEXP_CHUNK_SIZES, BIGEXP_PLANE_SIZE, BIGEXP_ROWS, bigTilesBitMap);
    }
    endFileClose(fh); /* port: the original leaves it open */
    Palette_SlowFadeIn((unsigned short *)SPACE_END_PALETTE);

EndGame_SetupDisplay: /* 0x99e722 */
    if (err != 0) Palette_SlowFadeIn((unsigned short *)SPACE_END_PALETTE);
    /* was: ScreenToFront(mainScreen) */
    blitTargetIsDisplay = 1;
    /* was: displayLOFCprList = *viewLOFCprListPtr; displaySHFCprList = *viewSHFCprListPtr; both slots = 0;
            *rasInfoBitMapPtr = &backgroundBitMap; MakeVPort(mainView, mainViewPort); MrgCop(mainView);
            LoadView(mainView); backLOFCprList = *viewLOFCprListPtr; backSHFCprList = *viewSHFCprListPtr (builds the
            copper lists of the background buffer; Display_ShowBuffer below replaces the view before the next frame) */
    blitTargetIsDisplay = 1;
    Display_ShowBuffer();
    /* was: MakeVPort(mainView, mainViewPort); MrgCop(mainView); LoadView(mainView) */

    if (err != 0) goto EndGame_ShowHallOfFame;
    if (winner == -1) goto EndGame_ExplosionAnim;
    if (winner != HUMAN_PLAYER) EndGame_LeaderBounce(winner);
    blitTargetIsDisplay = 1;
    Display_ShowBuffer();
    score = EndGame_ComputeFinalScore(winner, &citiesLeft, &popLeft);
    hallOfFameHighlightRow = -1;
    if (winner == HUMAN_PLAYER && hallOfFameHighlightRow == -1) {
        rp->fgPen = PEN_HOF_TEXT; /* was: SetAPen(rp, 0x1f) */
        penMoveTo(rp, HOF_TABLE_X, HOF_SCORE_LINE_Y);
        sprintf(messageBuffer, STR_YourScoreFormat, popLeft, citiesLeft, score);
        drawText(rp, messageBuffer, (int)strlen(messageBuffer));
    }
    if (score > highScoreScore[HIGH_SCORE_LAST_ROW]) HighScores_Insert(winner, score, popLeft, citiesLeft);
    goto EndGame_ShowHallOfFame;

EndGame_ExplosionAnim: /* 0x99e8ba: nobody survived, the earth explodes */
    blitTargetIsDisplay = 1;
    Display_ShowBuffer();
    for (step = 0; step < (lowMemory != 0 ? EXPLOSION_SMALL_STEPS : EXPLOSION_STEPS); step++) {
        if (step == EXPLOSION_SOUND_STEP) {
            if (audioIORequest != NULL) Sound_Stop(audioIORequest);
            if (sndExplosion != NULL) {
                audioIORequest = Sound_Play((char *)sndExplosion, SND_EXPLOSION_LENGTH, 1, EXPLOSION_SOUND_PERIOD,
                                            EXPLOSION_SOUND_VOLUME, 0);
            }
        }
        /* was: WaitTOF(mainViewPort) 9 or 10 times */
        waitFrames(step < EXPLOSION_SLOW_STEP ? EXPLOSION_FAST_STEP_FRAMES : EXPLOSION_SLOW_STEP_FRAMES);
        x = END_EXPLOSION_X[step];
        dstOff = screenOffset(x, END_EXPLOSION_Y[step]);
        /* was: OwnBlitter() */
        endBlitExplosionStep(step, dstOff, x);
        /* was: DisownBlitter() */
        blitTargetIsDisplay = (short)(1 - blitTargetIsDisplay);
        Display_ShowBuffer();
        waitFrames(1); /* was: WaitTOF(mainViewPort) */
        /* was: OwnBlitter()  (the same frame again, into the buffer that is now hidden) */
        endBlitExplosionStep(step, dstOff, x);
        /* was: DisownBlitter() */
    }
    blitTargetIsDisplay = 0;
    Display_ShowBuffer();
    waitFrames(1); /* was: WaitTOF(mainViewPort) */
    /* was: CopyMemQuick(panelPlanes[i], displayBitMap->Planes[i], 8000) for 5 planes (the clean space picture) */
    memcpy(displayBitMap->pixels, panelBitMap->pixels, (size_t)SCREEN_WIDTH * SCREEN_HEIGHT);
    blitTargetIsDisplay = 1;
    Display_ShowBuffer();
    waitFrames(1); /* was: WaitTOF(mainViewPort) */
    /* was: CopyMemQuick(panelPlanes[i], backgroundPlaneMem[i], 8000) for 5 planes */
    memcpy(backgroundBitMap->pixels, panelBitMap->pixels, (size_t)SCREEN_WIDTH * SCREEN_HEIGHT);
    waitFrames(EXPLOSION_END_PAUSE_FRAMES); /* was: WaitTOF(mainViewPort) 30 times */
    hallOfFameHighlightRow = -1;

EndGame_ShowHallOfFame: /* 0x99ec38 */
    HighScores_ShowHallOfFame();
    if (winner != HUMAN_PLAYER && winner >= 0) {
        rp->fgPen = PEN_HOF_TEXT; /* was: SetAPen(rp, 0x1f) */
        penMoveTo(rp, HOF_TABLE_X, HOF_SCORE_LINE_Y);
        sprintf(messageBuffer, STR_WinnerScoreFormat, playerNames[winner], popLeft, citiesLeft, score);
        drawText(rp, messageBuffer, (int)strlen(messageBuffer));
    }
    blitTargetIsDisplay = 1;
    Display_ShowBuffer();
    Blit_SelectTargetPlanes();
    /* was: FreeCprList(backLOFCprList); FreeCprList(backSHFCprList); backLOFCprList = backSHFCprList = 0 */

    /* 0x99ecf6 EndGame_WaitMenuLoop: poll once per frame; the frame counter stops while a menu is open (MENUVERIFY) */
    timer = 1;
    for (;;) {
        if (timer != 0) timer++;
        gotMsg = idcmpGetMsg(&msgClass, &code); /* was: msg = GetMsg(mainWindow->UserPort) */
        /* ORIGINAL BUG: Class, Code and IAddress are read through msg before the NULL test (harmless reads of low
           memory) */
        if (gotMsg) {
            /* was: ReplyMsg(msg) */
            if (msgClass == IDCMP_MENUVERIFY) timer = 0;
            if (msgClass == IDCMP_MENUPICK || timer > MENU_TIMEOUT_FRAMES) {
                /* was: BltBitMap(&panelBitMap, 0, 0, displayBitMap, 0, 0, 320, 15, 0xc0, 0xff, NULL): repair the
                   menu bar strip */
                blit(panelBitMap, 0, 0, displayBitMap, 0, 0, SCREEN_WIDTH, MENU_BAR_HEIGHT, NULL);
                HighScores_ShowHallOfFame();
                if (code != MENUNULL || timer > MENU_TIMEOUT_FRAMES) {
                    /* ORIGINAL BUG: the test "code > 7200" lets any menu other than Game through as well (every
                       real menu number has NOSUB in bits 11-15). The About items are enabled, so About's first line
                       restarts the game and its second line quits, like Restart Game and Quit. */
                    if (MENUNUM(code) == 0 || code > MENU_TIMEOUT_FRAMES) { /* MENUNUM(code) == 0: the Game menu */
                        item = ITEMNUM(code);
                        if (item == 0) {
                            result = ENDGAME_RESTART;
                            break;
                        }
                        if (item == 1) {
                            result = ENDGAME_QUIT;
                            break;
                        }
                    }
                } else if (code == MENUNULL) {
                    timer = 1; /* menu closed without a pick: start the time-out again */
                }
            }
        }
        waitFrames(1); /* was: WaitTOF(mainViewPort) */
    }
    if (audioIORequest != NULL) Sound_Stop(audioIORequest);
    audioIORequest = NULL;
    return result;
}
