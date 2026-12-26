/*
 * init.c: game start-up (0x9a20b2-0x9a3e48) and the helpers that live next to it in the binary: the .z ByteRun
 * unpacker, the key-disk copy protection and the fade to black.
 *
 * Key disk: the original reads a raw MFM track of the "Nuclear Key Disk" through trackdisk.device and checks for a
 * signature plus "weak bits" that read differently every time (a copy reads the same every time). There is no
 * floppy, so every KeyDisk_* function is ported statement by statement and the four OS services it needs (Lock,
 * Info, DoIO TD_RAWREAD, DoIO TD_MOTOR) are answered by the small stand-ins at the end of this file ("Key-disk
 * stand-ins"). They describe a genuine key disk in drive 0: the raw track holds the sync word, the MFM-encoded
 * "MJG" 0x0003 "MJG" signature and four weak bytes that change on every read, so the original code paths all run
 * and the check passes.
 */
#include "globals.h"
#include "data.h"
#include "constants.h"
#include "init.h"
#include "core.h"
#include "messages.h"
#include "gamesound.h"
#include "ai.h"
#include "../engine/aztec.h"

/* 0x9a3e48 the font OpenDiskFont(LD_FONT_ATTR = {"ld.font", 8}) loads. */
static char STR_LdFontPath[] = "fonts:ld/8";

/* 0x9a40c9..0x9a41a8 the sound files Game_Init loads, each with the byte size of the buffer it gets (the AllocMem
   size). A file is a 6-byte header (long length, short rate) and the raw 8-bit samples. */
static char STR_SndDoorPath[] = "Nuclear war 2:data/door.snd";
#define SND_DOOR_BYTES 10000
static char STR_SndExpPath[] = "Nuclear war 2:data/exp";
#define SND_EXP_BYTES 5000
static char STR_SndPropPath[] = "Nuclear war 2:data/prop";
#define SND_PROP_BYTES 5399 /* 0x1517 */
static char STR_SndEnginePath[] = "Nuclear war 2:data/engine";
#define SND_ENGINE_BYTES 7818 /* 0x1e8a */
static char STR_SndMissilePath[] = "Nuclear war 2:data/missile";
#define SND_MISSILE_BYTES 6467 /* 0x1943 */
static char STR_SndFeetPath[] = "Nuclear war 2:data/feet";
#define SND_FEET_BYTES 5060 /* 0x13c4 */
static char STR_SndMooPath[] = "Nuclear war 2:data/moo";
#define SND_MOO_BYTES 11861 /* 0x2e55 */
static char STR_SndOooPath[] = "Nuclear war 2:data/ooo";
#define SND_OOO_BYTES 12904 /* 0x3268 */
static char STR_SndSixteenTonPath[] = "Nuclear war 2:data/16ton";
#define SND_SIXTEEN_TON_BYTES 5405 /* 0x151d */
static char STR_SndBuildPath[] = "Nuclear war 2:data/build";
#define SND_BUILD_BYTES 20031 /* 0x4e3f */
/* AllocMem hands out memory in blocks of 8 bytes (MEM_BLOCKSIZE). */
#define MEM_BLOCK_BYTES 8
#define MEM_BLOCK_ROUND(n) (((n) + MEM_BLOCK_BYTES - 1) & ~(MEM_BLOCK_BYTES - 1))

/* Colours of the 5-plane screen (LoadRGB4 count, SetRGB4 loops). */
#define PALETTE_COLORS 32
/* Delay(0x78) at the start of Game_Init: 120 ticks of 1/50 s. */
#define STARTUP_DELAY_TICKS 120
/* Free memory below which Game_Init sets lowMemory (small big-tiles sheet, five sounds skipped). */
#define LOW_MEMORY_BYTES 500000L
/* Lines of the small tile sheet (smallTilesMask/Planes: 0x2a80 bytes per plane). */
#define SMALL_TILES_LINES 272
/* Lines of the big tile sheet: 432 (0x4380 bytes per plane), or 288 (0x2d00) when lowMemory. */
#define BIG_TILES_LINES 432
#define BIG_TILES_LINES_LOW_MEMORY 288
/* Per-plane bytes of the sprite save buffers: slot 0, slot 1 (also the default), slot 2. */
#define SAVE_BUF_SLOT0_BYTES 288 /* 0x120 */
#define SAVE_BUF_BYTES 256       /* 0x100 */
#define SAVE_BUF_SLOT2_BYTES 896 /* 0x380 */
/* Save buffer slots Game_Init allocates. */
#define SAVE_BUF_SLOTS 3
/* Pixels per plane byte. */
#define PIXELS_PER_BYTE 8
/* CELL32_OFFSETS: 60 cells of 32x32 pixels, 10 per row of the tile sheet. */
#define CELL32_COUNT 60
#define CELL32_PER_ROW 10
#define CELL32_SIZE 32
/* SPRITE_OFFSETS: 500 frames of 16x16 pixels, 20 per row of the tile sheet. */
#define SPRITE_FRAME_COUNT 500
#define SPRITE_FRAMES_PER_ROW 20
#define SPRITE_FRAME_SIZE 16
/* Largest amplitude of the buzz sample (synthBuffer). */
#define BUZZ_PEAK 127

/* Key disk: raw-track read size, track number, and the bit-aligned window copied out of it. */
#define KEYDISK_TRACK_BYTES 512 /* 0x200 */
#define KEYDISK_TRACK 159       /* 0x9f */
#define KEYDISK_WINDOW_BYTES 48 /* 0x30 */
/* Raw-track offset where the search for the sync byte starts (after 0x20 bytes of gap). */
#define KEYDISK_SYNC_SEARCH_START 32 /* 0x20 */
/* KeyDisk_ReadRawTrack: bit shift not found yet. */
#define SHIFT_NOT_FOUND 0xff
/* The weak bytes: their offset in the aligned window and their count. */
#define KEYDISK_WEAK_POS 44 /* 0x2c */
#define KEYDISK_WEAK_BYTES 4
/* KeyDisk_VerifyTrack re-reads the track this often and fails at this many weak-byte repeats. */
#define KEYDISK_REREADS 5
#define KEYDISK_MAX_REPEATS 16 /* 0x10 */
/* KeyDisk_Check reads and verifies the track up to this many times. */
#define KEYDISK_TRIES 5
/* Bytes of the volume-name buffer (AllocMem(0x80)). */
#define KEYDISK_VOLUME_NAME_BYTES 0x80

/* 0x9a29f8 the device KeyDisk_OpenDevice opens. */
static char STR_TrackdiskDevice[] = "trackdisk.device";
/* 0x9a246e "" (the current directory) locked by KeyDisk_GetCurrentVolume. */
static char STR_CurrentDir[] = "";
/* trackdisk.device commands and flags used by the key-disk code. */
#define TD_MOTOR 9
#define TD_RAWREAD 0x10
#define IOTDF_WORDSYNC 0x10

/*
 * Free memory reported by AvailMem(MEMF_CHIP) + AvailMem(MEMF_FAST). The port has no such limit, so it reports a
 * 512K chip + 512K fast machine: the full game (lowMemory = 0), as on any expanded Amiga.
 */
#define AVAILABLE_MEMORY (0x80000L + 0x80000L)

/* The OS objects of the key-disk code (only the fields the game reads or writes). */
typedef struct KeyDiskInfoData {
    long id_UnitNumber;
    unsigned char *id_VolumeNode; /* was: BPTR to the DosList node; here its dol_Name BSTR (length byte, characters) */
    long id_InUse;
} KeyDiskInfoData;

typedef struct KeyDiskIOReq {
    unsigned short io_Command;
    unsigned char io_Flags;
    unsigned long io_Length;
    unsigned char *io_Data;
    unsigned long io_Offset;
    short io_Unit;
} KeyDiskIOReq;

typedef struct KeyDiskLock {
    char volume[KEYDISK_VOLUME_NAME_BYTES];
} KeyDiskLock;

/* 0x9a89b6 struct InfoData * keyDiskInfo */
static KeyDiskInfoData *keyDiskInfo;
/* 0x9a89ba struct IOExtTD * keyDiskIOReq */
static KeyDiskIOReq *keyDiskIOReq;
/* 0x9a89be struct MsgPort * keyDiskPort (no fields used) */
static void *keyDiskPort;

static KeyDiskLock *simLock(char *name);
static void simUnLock(KeyDiskLock *lock);
static long simInfo(KeyDiskLock *lock, KeyDiskInfoData *info);
static long simOpenDevice(char *name, short unit, KeyDiskIOReq *ioReq, long flags);
static long simDoIO(KeyDiskIOReq *ioReq);

/* 0x9a20b2 Unpack_ByteRun — decode one ByteRun1 (.z) plane of dstLen bytes, advancing *src and *dst; returns 1.
   n >= 0 copies n+1 literal bytes, -127..-1 repeats the next byte 1-n times, -128 is a no-op. */
short Unpack_ByteRun(unsigned char **src, unsigned char **dst, short srcLen, short dstLen)
{
    short count;
    unsigned char fill;
    unsigned char *s = *src; /* was: A2 */
    unsigned char *d = *dst; /* was: A3 */
    while (dstLen != 0) {
        srcLen--; /* never tested: srcLen only tracks the bytes consumed */
        count = (signed char)*s++;
        if (count >= 0) {
            /* literal run of count+1 bytes */
            count++;
            srcLen -= count;
            dstLen -= count;
            do {
                *d++ = *s++;
                count--;
            } while (count != 0);
        } else if (count != -128) {
            /* repeat run: the next byte 1-count times */
            count = -count;
            count++;
            srcLen--;
            dstLen -= count;
            fill = *s++;
            do {
                *d++ = fill;
                count--;
            } while (count != 0);
        }
    }
    *src = s;
    *dst = d;
    return 1;
}

/* 0x9a214c KeyDisk_Check — the copy protection: find the drive holding `driveName` ("dfN:" or a volume name), read
   its raw track up to 5 times until it verifies, and check the original volume is still there. 1 = genuine. */
short KeyDisk_Check(char *driveName)
{
    short unit;
    short volMode;
    unsigned char tries;
    short ok = 0;
    if (KeyDisk_Alloc() == 0) {
        KeyDisk_Cleanup();
        return 0;
    }
    unit = KeyDisk_ParseDrive(driveName);
    volMode = unit == -1 ? 1 : 0;
    if (volMode != 0 && KeyDisk_GetCurrentVolume() == 0) {
        KeyDisk_Cleanup();
        return 0;
    }
    if (volMode != 0) {
        unit = KeyDisk_GetUnitOfVolume(driveName);
        if (unit == -1) {
            KeyDisk_Cleanup();
            return 0;
        }
    }
    if (KeyDisk_OpenDevice(unit) == 0) {
        KeyDisk_Cleanup();
        return 0;
    }
    for (tries = 0; tries < KEYDISK_TRIES; tries++) {
        ok = KeyDisk_VerifyTrack();
        if (ok != 0) break;
    }
    KeyDisk_MotorOff();
    if (volMode != 0 && KeyDisk_CheckVolumeName() == 0) {
        KeyDisk_Cleanup();
        return 0;
    }
    KeyDisk_Cleanup();
    return ok != 0 ? 1 : 0;
}

/* 0x9a2226 KeyDisk_Alloc — allocate the InfoData, the raw-track buffers, the volume-name buffer and the IORequest. */
short KeyDisk_Alloc(void)
{
    keyDiskInfo = calloc(1, sizeof(KeyDiskInfoData));               /* was: AllocMem(0x24, MEMF_PUBLIC) */
    if (keyDiskInfo == NULL) return 0;
    keyDiskTrackBuf = calloc(KEYDISK_TRACK_BYTES, 1);               /* was: AllocMem(0x200, MEMF_CHIP) */
    if (keyDiskTrackBuf == NULL) return 0;
    keyDiskAligned = calloc(KEYDISK_WINDOW_BYTES, 1);               /* was: AllocMem(0x30, MEMF_PUBLIC) */
    if (keyDiskAligned == NULL) return 0;
    keyDiskPrevBytes = calloc(KEYDISK_WEAK_BYTES, 1);               /* was: AllocMem(4, MEMF_PUBLIC) */
    if (keyDiskPrevBytes == NULL) return 0;
    keyDiskVolumeName = calloc(KEYDISK_VOLUME_NAME_BYTES, 1);       /* was: AllocMem(0x80, MEMF_PUBLIC) */
    if (keyDiskVolumeName == NULL) return 0;
    keyDiskPort = calloc(1, 1);                                     /* was: CreatePort(0, 0) */
    if (keyDiskPort == NULL) return 0;
    keyDiskIOReq = calloc(1, sizeof(KeyDiskIOReq));                 /* was: CreateExtIO(port, 0x30) */
    if (keyDiskIOReq == NULL) return 0;
    keyDiskIOReq->io_Unit = -1;
    return 1;
}

/* 0x9a2304 KeyDisk_ParseDrive — "df0:".."df3:" gives the unit number, anything else -1 (a volume name). */
short KeyDisk_ParseDrive(char *name)
{
    if (name[0] == 'd' && name[1] == 'f' && name[3] == ':' && (name[2] & 0xf) <= 3) {
        return (short)(name[2] & 0xf);
    }
    return -1;
}

/* 0x9a2356 KeyDisk_GetCurrentVolume — store the name of the volume holding the current directory ("Name:") in keyDiskVolumeName. */
short KeyDisk_GetCurrentVolume(void)
{
    unsigned short i;
    char *name;
    KeyDiskLock *lock = simLock(STR_CurrentDir); /* was: Lock("", ACCESS_READ) */
    if (lock == NULL) {
        return 0;
    }
    if (simInfo(lock, keyDiskInfo) == 0) { /* was: Info(lock, keyDiskInfo) */
        simUnLock(lock);                   /* was: UnLock(lock) */
        return 0;
    }
    if (keyDiskInfo->id_UnitNumber < 0) {
        keyDiskVolumeName[0] = 'r';
        keyDiskVolumeName[1] = 'a';
        keyDiskVolumeName[2] = 'm';
        keyDiskVolumeName[3] = ':';
        keyDiskVolumeName[4] = 0;
    } else {
        /* the BSTR at BADDR(BADDR(id_VolumeNode)->dol_Name): length byte, then the characters */
        name = (char *)keyDiskInfo->id_VolumeNode;
        for (i = 1; i < (unsigned short)(name[0] + 1); i++) {
            keyDiskVolumeName[(unsigned short)(i - 1)] = name[i];
        }
        keyDiskVolumeName[(short)name[0]] = ':';
        keyDiskVolumeName[(short)(name[0] + 1)] = 0;
    }
    simUnLock(lock); /* was: UnLock(lock) */
    return 1;
}

/* 0x9a2470 KeyDisk_GetUnitOfVolume — the trackdisk unit of the drive holding `volumeName`, or -1 if it is not mounted. */
short KeyDisk_GetUnitOfVolume(char *volumeName)
{
    short unit;
    KeyDiskLock *lock = simLock(volumeName); /* was: Lock(volumeName, ACCESS_READ) */
    if (lock == NULL) {
        return -1;
    }
    if (simInfo(lock, keyDiskInfo) == 0) { /* was: Info(lock, keyDiskInfo) */
        simUnLock(lock);                   /* was: UnLock(lock) */
        return -1;
    }
    if (keyDiskInfo->id_InUse == 0) {
        simUnLock(lock); /* was: UnLock(lock) */
        return -1;
    }
    unit = (short)keyDiskInfo->id_UnitNumber; /* the low word of id_UnitNumber */
    simUnLock(lock);                          /* was: UnLock(lock) */
    return unit;
}

/* 0x9a24ee KeyDisk_OpenDevice — open trackdisk.device on `unit`; keyDiskDeviceOpen records success. */
short KeyDisk_OpenDevice(short unit)
{
    long r = simOpenDevice(STR_TrackdiskDevice, unit, keyDiskIOReq, 0); /* was: OpenDevice("trackdisk.device", unit, ioReq, 0) */
    keyDiskDeviceOpen = r == 0 ? 1 : 0;
    return r == 0 ? 1 : 0;
}

/* 0x9a253e KeyDisk_VerifyTrack — read the raw track and check the MFM signature "MJG" 0x0003 "MJG"; then read it
   5 more times and count how often the 4 weak bytes repeat. A real key disk (fewer than 16 repeats) returns 1. */
short KeyDisk_VerifyTrack(void)
{
    short bad;
    unsigned short word;
    unsigned char k, read, matches;
    unsigned char *a = keyDiskAligned;
    unsigned char *prev = keyDiskPrevBytes;
    if (KeyDisk_ReadRawTrack() == 0) {
        return 0;
    }
    bad = Mfm_DecodeByte(a[4], a[5]) != 'M' ? 1 : 0;
    bad = (Mfm_DecodeByte(a[6], a[7]) != 'J' ? 1 : 0) | bad;
    if (!(Mfm_DecodeByte(a[8], a[9]) == 'G' && bad == 0)) {
        return 0;
    }
    word = (unsigned short)(Mfm_DecodeByte(a[10], a[11]) << 8);
    if ((unsigned short)(Mfm_DecodeByte(a[12], a[13]) | word) != 3) {
        return 0;
    }
    bad = Mfm_DecodeByte(a[14], a[15]) != 'M' ? 1 : 0;
    bad = (Mfm_DecodeByte(a[16], a[17]) != 'J' ? 1 : 0) | bad;
    if (!(Mfm_DecodeByte(a[18], a[19]) == 'G' && bad == 0)) {
        return 0;
    }
    for (k = 0; k < KEYDISK_WEAK_BYTES; k++) {
        prev[k] = a[k + KEYDISK_WEAK_POS];
    }
    matches = 0;
    for (read = 0; read < KEYDISK_REREADS; read++) {
        if (KeyDisk_ReadRawTrack() == 0) {
            return 0;
        }
        for (k = 0; k < KEYDISK_WEAK_BYTES; k++) {
            if (a[k + KEYDISK_WEAK_POS] == prev[k]) {
                matches++;
            }
            prev[k] = a[k + KEYDISK_WEAK_POS];
        }
    }
    return matches < KEYDISK_MAX_REPEATS ? 1 : 0;
}

/* 0x9a2796 KeyDisk_ReadRawTrack — TD_RAWREAD 0x200 bytes of track 0x9f with word sync, find the sync byte and its
   bit shift, and copy 0x30 bit-aligned bytes into keyDiskAligned. Returns 1 if the sync was found. */
short KeyDisk_ReadRawTrack(void)
{
    unsigned short pos;
    unsigned char shift;
    short found;
    unsigned char byte;
    short syncPos;
    unsigned short k;
    unsigned char *buf = keyDiskTrackBuf;
    unsigned char *a = keyDiskAligned;
    keyDiskIOReq->io_Length = KEYDISK_TRACK_BYTES;
    keyDiskIOReq->io_Data = buf;
    keyDiskIOReq->io_Offset = KEYDISK_TRACK;
    keyDiskIOReq->io_Flags = IOTDF_WORDSYNC;
    keyDiskIOReq->io_Command = TD_RAWREAD;
    /* was: BeginIO(ioReq); WaitIO(ioReq) (the stand-in completes at once) */
    if (simDoIO(keyDiskIOReq) != 0) {
        return 0;
    }
    /* Skip the gap (0xaa, or 0x55 one bit out of phase) and recognise the first byte of the 0x4489 sync word at
       any of the 8 bit shifts. */
    pos = KEYDISK_SYNC_SEARCH_START;
    shift = SHIFT_NOT_FOUND;
    found = 0;
    if (buf[KEYDISK_SYNC_SEARCH_START] == 0xaa) {
        while (!found && pos < KEYDISK_TRACK_BYTES) {
            found = 1;
            byte = buf[pos];
            pos++;
            if (byte == 0x44) shift = 0;
            else if (byte == 0x91) shift = 2;
            else if (byte == 0xa4) shift = 4;
            else if (byte == 0xa9) shift = 6;
            else if (byte == 0xaa) found = 0;
        }
    } else if (buf[KEYDISK_SYNC_SEARCH_START] == 0x55) {
        while (!found && pos < KEYDISK_TRACK_BYTES) {
            found = 1;
            byte = buf[pos];
            pos++;
            if (byte == 0x22) shift = 1;
            else if (byte == 0x48) shift = 3;
            else if (byte == 0x52) shift = 5;
            else if (byte == 0x54) shift = 7;
            else if (byte == 0x55) found = 0;
        }
    }
    if (found && shift != SHIFT_NOT_FOUND) {
        syncPos = (short)(pos - 1);
        for (k = 0; k < KEYDISK_WINDOW_BYTES; k++) {
            a[k] = (unsigned char)((buf[(unsigned short)(k + syncPos)] << shift)
                                   | (buf[(unsigned short)(k + syncPos + 1)] >> (8 - shift)));
        }
        return 1;
    }
    return 0;
}

/* 0x9a29a6 KeyDisk_MotorOff — TD_MOTOR with length 0: switch the drive motor off. */
void KeyDisk_MotorOff(void)
{
    keyDiskIOReq->io_Length = 0;
    keyDiskIOReq->io_Command = TD_MOTOR;
    simDoIO(keyDiskIOReq); /* was: DoIO(ioReq) */
}

/* 0x9a29cc Mfm_DecodeByte — the data bits (6, 4, 2, 0) of the MFM byte pair hi, lo as one byte. */
unsigned char Mfm_DecodeByte(short mfmHi, short mfmLo)
{
    return (unsigned char)(((mfmHi & 0x40) << 1) | ((mfmHi & 0x10) << 2) | ((mfmHi & 0x04) << 3)
                           | ((mfmHi & 0x01) << 4) | ((mfmLo & 0x40) >> 3) | ((mfmLo & 0x10) >> 2)
                           | ((mfmLo & 0x04) >> 1) | (mfmLo & 0x01));
}

/* 0x9a2a58 KeyDisk_CheckVolumeName — 1 if the volume recorded by KeyDisk_GetCurrentVolume is still mounted. */
short KeyDisk_CheckVolumeName(void)
{
    KeyDiskLock *lock = simLock(keyDiskVolumeName); /* was: Lock(keyDiskVolumeName, ACCESS_READ) */
    short ok = lock != NULL ? 1 : 0;
    if (lock != NULL) {
        simUnLock(lock); /* was: UnLock(lock) */
    }
    return ok;
}

/* 0x9a2a8c KeyDisk_Cleanup — free the key-disk buffers, close the device and delete the IORequest and port. */
void KeyDisk_Cleanup(void)
{
    if (keyDiskInfo != NULL) {
        free(keyDiskInfo); /* was: FreeMem(keyDiskInfo, 0x24) */
        keyDiskInfo = NULL;
    }
    if (keyDiskTrackBuf != NULL) {
        free(keyDiskTrackBuf); /* was: FreeMem(trackBuf, 0x200) */
        keyDiskTrackBuf = NULL;
    }
    if (keyDiskAligned != NULL) {
        free(keyDiskAligned); /* was: FreeMem(aligned, 0x30) */
        keyDiskAligned = NULL;
    }
    if (keyDiskPrevBytes != NULL) {
        free(keyDiskPrevBytes); /* was: FreeMem(prevBytes, 4) */
        keyDiskPrevBytes = NULL;
    }
    if (keyDiskVolumeName != NULL) {
        free(keyDiskVolumeName); /* was: FreeMem(volumeName, 0x80) */
        keyDiskVolumeName = NULL;
    }
    if (keyDiskIOReq != NULL) {
        if (keyDiskDeviceOpen != 0) {
            /* was: CloseDevice(ioReq) */
        }
        free(keyDiskIOReq); /* was: DeleteExtIO(ioReq) */
        keyDiskIOReq = NULL;
    }
    if (keyDiskPort != NULL) {
        free(keyDiskPort); /* was: DeletePort(port) */
        keyDiskPort = NULL;
    }
}

/* 0x9a30ae Palette_FadeOutToBlack — step every colour of currentPalette down by one per component until all are 0,
   two steps per frame. Each colour is shown with its value before the step, so the last colours shown are 0x111 or
   less (the screen is all black at the next palette change). */
void Palette_FadeOutToBlack(void)
{
    short toggle = 1;
    short i;
    unsigned short c, r, g, b;
    short allZero;
    for (;;) {
        for (i = 0; i < PALETTE_COLORS; i++) {
            c = currentPalette[i];
            r = (c >> 8) & 0xf;
            g = (c >> 4) & 0xf;
            b = c & 0xf;
            setColor(i, (unsigned short)((r << 8) | (g << 4) | b)); /* was: SetRGB4(mainViewPort, i, r, g, b) */
            if (b != 0) b--;
            if (r != 0) r--;
            if (g != 0) g--;
            currentPalette[i] = (unsigned short)((r << 8) | (g << 4) | b);
        }
        allZero = 1;
        for (i = 0; i < PALETTE_COLORS; i++) {
            if (currentPalette[i] != 0) {
                allZero = 0;
                break;
            }
        }
        if (allZero) break;
        if (toggle != 0) waitFrames(1); /* was: WaitTOF() */
        toggle = 1 - toggle;
    }
}

/* 0x9a31ca Game_Init — open the font, screen and window, create every picture buffer, the sprite offset tables, the
   save buffers, the buzz sample and the sounds, and set up the double buffer. Called once by Game_Loop.
   The game graphics themselves are loaded later by Menu_SelectOpponents. */
void Game_Init(void)
{
    short i, slot, bigTilesLines, saveBufBytes, amplitude, x;
    long memory;
    long fontSize;
    unsigned char *fontBytes;
    Bitmap *screenBitMap;
    unsigned long secs, micros;

    delayTicks(STARTUP_DELAY_TICKS); /* was: Delay(0x78) */
    /* was: DiskfontBase = OpenLibrary("diskfont.library", 0) */
    fontBytes = readFile(STR_LdFontPath, &fontSize);
    ldFont = loadFont(fontBytes, fontSize); /* was: ldFont = OpenDiskFont(&LD_FONT_ATTR) */
    /* was: Close(Open("Nuclear war 2:Highscores", MODE_OLDFILE)): a volume probe that only makes AmigaDOS ask for disk 2 */
    /* was: IntuitionBase = OpenLibrary("intuition.library", 0); CloseWorkBench() */
    memory = AVAILABLE_MEMORY; /* was: AvailMem(MEMF_CHIP) + AvailMem(MEMF_FAST) */
    lowMemory = 0;
    /* was: if (memory < 260000) Game_CleanupAndExit() (out-of-memory path, dropped) */
    if (memory < LOW_MEMORY_BYTES) {
        lowMemory = 1;
    }
    /* was: savedWindowPtr = FindTask(0)->pr_WindowPtr */
    /* was: DOSBase = OpenLibrary("dos.library", 0); GfxBase = OpenLibrary("graphics.library", 0) */
    screenBitMap = newBitmap(SCREEN_WIDTH, SCREEN_HEIGHT); /* was: mainScreen = OpenScreen(&MAIN_NEW_SCREEN) (320x200x5, opened behind) */
    for (i = 0; i < PALETTE_COLORS; i++) {
        currentPalette[i] = 0;
    }
    /* was: mainViewPort = &mainScreen->ViewPort */
    setPalette(currentPalette, PALETTE_COLORS); /* was: LoadRGB4(mainViewPort, currentPalette, 32) */
    /* was: FindTask(0)->pr_WindowPtr = -1 (no DOS requesters) */
    backgroundBitMap = newBitmap(SCREEN_WIDTH, SCREEN_HEIGHT); /* was: InitBitMap(&backgroundBitMap, 5, 320, 200) */
    backgroundPlaneMem = backgroundBitMap; /* was: backgroundPlaneMem[0..4] = 5 x AllocMem(8000, MEMF_CHIP|MEMF_CLEAR) */
    /* was: MAIN_NEW_WINDOW.Screen = mainScreen; mainWindow = OpenWindow(&MAIN_NEW_WINDOW) */
    showBitmap(screenBitMap); /* was: ScreenToFront(mainScreen) */
    /* UNCERTAIN: the pens the screen RastPort starts with; the TextPen defaults (pen 1 on 0, JAM2) are used. */
    mainRastPort = newTextPen(screenBitMap, ldFont); /* was: mainRastPort = &mainScreen->RastPort */
    /* was: mainView = ViewAddress(); viewLOFCprListPtr = &mainView->LOFCprList; viewSHFCprListPtr = &mainView->SHFCprList */
    /* was: rasInfoBitMapPtr = &mainViewPort->RasInfo->BitMap (`*rasInfoBitMapPtr = bm` is showBitmap(bm) in the port) */
    displayBitMap = screenBitMap; /* displayBitMap = *rasInfoBitMapPtr */
    setColor(0, 0); /* was: SetRGB4(mainViewPort, 0, 0, 0, 0) */
    currentTime(&secs, &micros); /* was: CurrentTime(&secs, &micros) */
    srand((unsigned short)micros); /* srand(low word of micros) */
    for (i = 0; i < PALETTE_COLORS; i++) {
        setColor(i, 0); /* was: SetRGB4(mainViewPort, i, 0, 0, 0) */
    }
    /* The mask planes are empty 0/1 Bitmaps until Menu_SelectOpponents decodes smallmask/bigmask into them. */
    smallTilesMask = newBitmap(SCREEN_WIDTH, SMALL_TILES_LINES);   /* was: smallTilesMask = AllocMem(0x2a80, MEMF_CHIP|MEMF_CLEAR) */
    smallTilesPlanes = newBitmap(SCREEN_WIDTH, SMALL_TILES_LINES); /* was: smallTilesPlanes[0..4] = 5 x AllocMem(0x2a80, MEMF_CHIP|MEMF_CLEAR) */
    smallTilesBitMap = smallTilesPlanes; /* was: InitBitMap(&smallTilesBitMap, 5, 320, 272); Planes[0..4] = smallTilesPlanes[0..4] */
    /* was: size = lowMemory == 0 ? 0x4380 : 0x2d00 (bytes per plane) */
    bigTilesLines = lowMemory == 0 ? BIG_TILES_LINES : BIG_TILES_LINES_LOW_MEMORY;
    bigTilesMask = newBitmap(SCREEN_WIDTH, bigTilesLines);   /* was: bigTilesMask = AllocMem(size, MEMF_CHIP|MEMF_CLEAR) */
    bigTilesPlanes = newBitmap(SCREEN_WIDTH, bigTilesLines); /* was: bigTilesPlanes[0..4] = 5 x AllocMem(size, MEMF_CHIP|MEMF_CLEAR) */
    panelPlanes = newBitmap(SCREEN_WIDTH, SCREEN_PLANE_BYTES / SCREEN_ROW_BYTES); /* was: panelPlanes[0..4] = 5 x AllocMem(8000, MEMF_CHIP|MEMF_CLEAR) */
    /* was: InitBitMap(&bigTilesBitMap, 5, 320, lowMemory == 0 ? 432 : 288); Planes[0..4] = bigTilesPlanes[0..4] */
    bigTilesBitMap = bigTilesPlanes;
    /* was: InitBitMap(&panelBitMap, 5, 320, 200); Planes[0..4] = panelPlanes[0..4] */
    panelBitMap = panelPlanes;
    installMenuStrip(); /* was: SetMenuStrip(mainWindow, &MENU_GAME) */
    AI_InitPlayers();
    /* Byte offset of each 32x32 cell and 16x16 frame in a tile-sheet plane (rows of cells, left to right). */
    for (i = 0; i < CELL32_COUNT; i++) {
        CELL32_OFFSETS[i] = (short)((i / CELL32_PER_ROW) * (CELL32_SIZE * SCREEN_ROW_BYTES)
                                    + ((i % CELL32_PER_ROW) * CELL32_SIZE) / 8);
    }
    for (i = 0; i < SPRITE_FRAME_COUNT; i++) {
        x = (short)((i % SPRITE_FRAMES_PER_ROW) * SPRITE_FRAME_SIZE); /* the original also computes y = (i / 20) * 16 and never uses it */
        SPRITE_OFFSETS[i] = (short)((i / SPRITE_FRAMES_PER_ROW) * (SPRITE_FRAME_SIZE * SCREEN_ROW_BYTES) + x / 8);
    }
    for (slot = 0; slot < SAVE_BUF_SLOTS; slot++) {
        saveBufBytes = slot == 0 ? SAVE_BUF_SLOT0_BYTES : SAVE_BUF_BYTES;
        if (slot == 2) saveBufBytes = SAVE_BUF_SLOT2_BYTES;
        /* was: saveBufPlane0..4[slot] = 5 x AllocMem(saveBufBytes, MEMF_CHIP|MEMF_CLEAR).
           port: the Blit_* code is chunky, so a slot is one buffer of saveBufBytes * 8 pixels (all five planes) in
           saveBufPlane0[slot]; saveBufPlane1..4 stay NULL. */
        saveBufPlane0[slot] = calloc((size_t)saveBufBytes * PIXELS_PER_BYTE, 1);
        saveBufPlane1[slot] = NULL;
        saveBufPlane2[slot] = NULL;
        saveBufPlane3[slot] = NULL;
        saveBufPlane4[slot] = NULL;
    }
    /* The "buzz" sample: 1,-1,2,-2,...,126,-126 then 127,-127,...,1,-1 (506 bytes). */
    synthBufferLength = 0;
    for (amplitude = 1; amplitude < BUZZ_PEAK; amplitude++) {
        synthBuffer[synthBufferLength++] = (signed char)amplitude;
        synthBuffer[synthBufferLength++] = (signed char)-amplitude;
    }
    for (amplitude = BUZZ_PEAK; amplitude > 0; amplitude--) {
        synthBuffer[synthBufferLength++] = (signed char)amplitude;
        synthBuffer[synthBufferLength++] = (signed char)-amplitude;
    }
    /* was: copperUserList = AllocMem(12); savedUCopIns = mainViewPort->UCopIns; UCopperListInit(ucl, 10);
            CWait(175, 0); CMove(INTREQ, 0x8010); CWait(10000, 255); mainViewPort->UCopIns = ucl;
            MakeVPort(mainView, mainViewPort); MrgCop(mainView); LoadView(mainView)
       (a COPER interrupt at line 175 of every frame: the engine frame tick) */
    /* Each sound: buf = AllocMem(bytes, MEMF_CHIP|MEMF_CLEAR); if (buf != NULL) Sound_Load(path, buf).
       ORIGINAL BUG: prop, missile, moo, 16ton and build get a buffer 1 byte smaller than their sample, so Sound_Load
       writes 1 byte past it (harmless: AllocMem rounds up to 8 bytes). The port allocates the rounded-up size too. */
    sndDoor = calloc(MEM_BLOCK_ROUND(SND_DOOR_BYTES), 1);
    if (sndDoor != NULL) Sound_Load(STR_SndDoorPath, (char *)sndDoor);
    sndExplosion = calloc(MEM_BLOCK_ROUND(SND_EXP_BYTES), 1);
    if (sndExplosion != NULL) Sound_Load(STR_SndExpPath, (char *)sndExplosion);
    sndProp = calloc(MEM_BLOCK_ROUND(SND_PROP_BYTES), 1);
    if (sndProp != NULL) Sound_Load(STR_SndPropPath, (char *)sndProp);
    sndEngine = calloc(MEM_BLOCK_ROUND(SND_ENGINE_BYTES), 1);
    if (sndEngine != NULL) Sound_Load(STR_SndEnginePath, (char *)sndEngine);
    sndMissile = calloc(MEM_BLOCK_ROUND(SND_MISSILE_BYTES), 1);
    if (sndMissile != NULL) Sound_Load(STR_SndMissilePath, (char *)sndMissile);
    if (lowMemory == 0) {
        sndFeet = calloc(MEM_BLOCK_ROUND(SND_FEET_BYTES), 1);
        if (sndFeet != NULL) Sound_Load(STR_SndFeetPath, (char *)sndFeet);
    }
    if (lowMemory == 0) {
        sndMoo = calloc(MEM_BLOCK_ROUND(SND_MOO_BYTES), 1);
        if (sndMoo != NULL) Sound_Load(STR_SndMooPath, (char *)sndMoo);
    }
    if (lowMemory == 0) {
        sndOoo = calloc(MEM_BLOCK_ROUND(SND_OOO_BYTES), 1);
        if (sndOoo != NULL) Sound_Load(STR_SndOooPath, (char *)sndOoo);
    }
    if (lowMemory == 0) {
        sndSixteenTon = calloc(MEM_BLOCK_ROUND(SND_SIXTEEN_TON_BYTES), 1);
        if (sndSixteenTon != NULL) Sound_Load(STR_SndSixteenTonPath, (char *)sndSixteenTon);
    }
    if (lowMemory == 0) {
        sndBuild = calloc(MEM_BLOCK_ROUND(SND_BUILD_BYTES), 1);
        if (sndBuild != NULL) Sound_Load(STR_SndBuildPath, (char *)sndBuild);
    }
    blitTargetIsDisplay = 1;
    /* was: displayLOFCprList = *viewLOFCprListPtr; displaySHFCprList = *viewSHFCprListPtr */
    Blit_InitPlanePointers();
    Blit_SelectTargetPlanes();
}

/* ---------------------------------------------------------------------------------------------------------------
 * Key-disk stand-ins (not game functions): the answers a genuine key disk in df0: gives to dos.library Lock/Info
 * and trackdisk.device OpenDevice/DoIO. See the file header.
 * --------------------------------------------------------------------------------------------------------------- */
/* port: the volume the game was started from (the current directory of the original process). */
static const char SIM_CURRENT_VOLUME[] = "Nuclear War 1";
/* port: volumes the stand-in Lock finds besides existing files: the two game disks and ram:. */
static const char *const SIM_VOLUMES[] = { "nuclear war 1:", "nuclear war 2:", "ram:" };
#define SIM_VOLUME_COUNT 3
/* port: offset of the sync word in the raw track (the 0x20 bytes before it and the gap after it are MFM zeros, 0xaa). */
#define SIM_SYNC_POS 0x28
/* port: raw track reads so far: the weak bytes differ on every read, like the unformatted area of the real disk. */
static long simTrackReads;
/* port: the dol_Name BSTR simInfo returns. */
static unsigned char simVolumeNode[KEYDISK_VOLUME_NAME_BYTES];

/* port: was Lock(name, ACCESS_READ): a lock on the volume of `name`, or NULL. */
static KeyDiskLock *simLock(char *name)
{
    KeyDiskLock *lock;
    const char *colon;
    size_t len;
    short i, found = 0;
    if (name[0] == 0) {
        lock = calloc(1, sizeof(KeyDiskLock));
        strcpy(lock->volume, SIM_CURRENT_VOLUME);
        return lock;
    }
    for (i = 0; i < SIM_VOLUME_COUNT; i++) {
        len = strlen(SIM_VOLUMES[i]);
        if (strlen(name) >= len) {
            size_t j;
            for (j = 0; j < len; j++) {
                char c = name[j];
                if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
                if (c != SIM_VOLUMES[i][j]) break;
            }
            if (j == len) found = 1;
        }
    }
    if (!found && !fileExists(name)) return NULL;
    lock = calloc(1, sizeof(KeyDiskLock));
    colon = strchr(name, ':');
    len = colon != NULL ? (size_t)(colon - name) : strlen(name);
    if (len >= KEYDISK_VOLUME_NAME_BYTES) len = KEYDISK_VOLUME_NAME_BYTES - 1;
    memcpy(lock->volume, name, len);
    lock->volume[len] = 0;
    return lock;
}

/* port: was UnLock(lock). */
static void simUnLock(KeyDiskLock *lock)
{
    free(lock);
}

/* port: was Info(lock, info): drive 0 (ram: -1), the volume's name, in use. */
static long simInfo(KeyDiskLock *lock, KeyDiskInfoData *info)
{
    size_t len = strlen(lock->volume);
    char lower[KEYDISK_VOLUME_NAME_BYTES];
    size_t j;
    for (j = 0; j <= len; j++) {
        char c = lock->volume[j];
        lower[j] = (char)(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
    }
    info->id_UnitNumber = strcmp(lower, "ram") == 0 ? -1 : 0;
    simVolumeNode[0] = (unsigned char)len;
    memcpy(simVolumeNode + 1, lock->volume, len);
    info->id_VolumeNode = simVolumeNode;
    info->id_InUse = 1;
    return 1;
}

/* port: was OpenDevice(name, unit, ioReq, flags): always succeeds. */
static long simOpenDevice(char *name, short unit, KeyDiskIOReq *ioReq, long flags)
{
    (void)name;
    (void)flags;
    ioReq->io_Unit = unit;
    return 0;
}

/* port: MFM-encode `count` bytes into `out` from `pos` (clock bit = neither neighbouring data bit set). */
static short simMfmEncode(const unsigned char *bytes, short count, unsigned char *out, short pos, short prevBit)
{
    short n, bit, d, clock;
    unsigned short word;
    for (n = 0; n < count; n++) {
        word = 0;
        for (bit = 7; bit >= 0; bit--) {
            d = (bytes[n] >> bit) & 1;
            clock = prevBit == 0 && d == 0 ? 1 : 0;
            word = (unsigned short)((word << 2) | (clock << 1) | d);
            prevBit = d;
        }
        out[pos++] = (unsigned char)(word >> 8);
        out[pos++] = (unsigned char)(word & 0xff);
    }
    return prevBit;
}

/* port: was DoIO(ioReq) / BeginIO + WaitIO: TD_RAWREAD returns the key-disk track, TD_MOTOR does nothing. */
static long simDoIO(KeyDiskIOReq *ioReq)
{
    static const unsigned char SYNC[4] = { 0x44, 0x89, 0x44, 0x89 };
    static const unsigned char SIGNATURE[8] = { 0x4d, 0x4a, 0x47, 0x00, 0x03, 0x4d, 0x4a, 0x47 };
    unsigned char *buf;
    short k;
    if (ioReq->io_Command == TD_RAWREAD) {
        buf = ioReq->io_Data;
        memset(buf, 0xaa, ioReq->io_Length);
        memcpy(buf + SIM_SYNC_POS, SYNC, sizeof(SYNC));
        simMfmEncode(SIGNATURE, sizeof(SIGNATURE), buf, SIM_SYNC_POS + 4, 1);
        buf[SIM_SYNC_POS + 0x14] = 0x2a; /* MFM zero after the final data bit 1 of 'G' */
        simTrackReads++;
        for (k = 0; k < KEYDISK_WEAK_BYTES; k++) {
            buf[SIM_SYNC_POS + KEYDISK_WEAK_POS + k] = (unsigned char)((simTrackReads * 0x25 + k * 0x49) & 0xff);
        }
        return 0;
    }
    return 0; /* TD_MOTOR */
}
