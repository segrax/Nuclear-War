/*
 * gamesound.c: the game's sound loader and player (0x9943bc-0x994b88).
 *
 * Sound files are raw: a 6-byte big-endian header {long length; short rate} (RawSoundHeader) and `length`
 * signed 8-bit PCM samples. Sound_Load reads the header into locals and only the PCM into the caller's buffer
 * (sndDoor .. sndOoo). The IFF 8SVX path (Sound_Get8SVXLength / Sound_Load8SVX / IFF_FindChunk) is ported as
 * written, but no shipped file is 8SVX, so it never runs with game data.
 *
 * Playback: each Sound_Play opens its own audio.device request that allocates one channel (AUDIO_CHANNEL_MAP:
 * channel 0, 3, 1, then 2) and writes the sample with ioa_Cycles repeats (0 = until stopped). The request is a
 * struct IOAudio (gamesound.h); BeginIO becomes playSample on the allocated channel, AbortIO stopChannel.
 * The files come through readFile, with a byte cursor in place of the Aztec stdio FILE.
 */
#include "globals.h"
#include "data.h"
#include "constants.h"
#include "gamesound.h"
#include "../engine/aztec.h"

/* Not needed: 0x9944a8 STR_ModeRead "r" (fopen mode), 0x994928 STR_SoundChannel "Sound Channel" (CreatePort name),
   0x994936 STR_AudioDevice "audio.device" (OpenDevice name). */
/* 0x994741 STR_Form, 0x994746 STR_8svx, 0x99474b STR_Vhdr, 0x994750 STR_Body: the ids of Sound_Load8SVX
   (Sound_Get8SVXLength uses identical copies at 0x9945cb..0x9945d5) */
static char STR_Form[] = "FORM";
static char STR_8svx[] = "8SVX";
static char STR_Vhdr[] = "VHDR";
static char STR_Body[] = "BODY";

/* 0x1ffb8 = 131000: the largest chunk Sound_Play hands to the device in one write */
#define SOUND_CHUNK_MAX 0x1ffb8UL

/* Paula audio channels (0 and 3 left, 1 and 2 right). */
#define PAULA_CHANNELS 4
/* Bytes of an AUDIO_CHANNEL_MAP(_ALT): the ioa_Length of the allocation request. */
#define CHANNEL_MAP_LENGTH 4

/* Bytes of an IFF chunk id ("FORM", "VHDR", ...) and of a chunk / FORM size. */
#define IFF_ID_BYTES 4
#define IFF_SIZE_BYTES 4
/* sizeof(Voice8Header) and the offsets of the fields read */
#define VHDR_BYTES 20
#define VHDR_ONE_SHOT_HI_SAMPLES 0x00
#define VHDR_REPEAT_HI_SAMPLES 0x04
#define VHDR_SAMPLES_PER_SEC 0x0c
/* Sound_Load8SVX's return for a file that is not FORM 8SVX. */
#define SVX_NOT_8SVX 6
/* Bytes of the raw sound header fields: long length, short rate. */
#define RAW_LENGTH_BYTES 4
#define RAW_RATE_BYTES 2

/* The code-segment scratch id buffers ("    \0"). They are static, so their contents persist between calls
   (which only matters after a short read at end of file). */
/* 0x9945c4 sound8svxIdBuf (Sound_Get8SVXLength) */
static unsigned char sound8svxIdBuf[5] = "    ";
/* 0x99473a sound8svxChunkIdBuf (Sound_Load8SVX) */
static unsigned char sound8svxChunkIdBuf[5] = "    ";
/* 0x9947f2 the chunk id buffer of IFF_FindChunk */
static unsigned char iffFindChunkIdBuf[5] = "    ";
/* high word of the address 0x9947f2 of iffFindChunkIdBuf (see the ORIGINAL BUG in IFF_FindChunk) */
#define IFF_ID_BUF_ADDR_HIGH 0x0099
/*
 * Stand-in for the memory at the wild address IFF_FindChunk reads ids into after its pointer is corrupted.
 * UNCERTAIN: the byte after the 4 id bytes at that address is unknown; it is taken as NUL here, so the compare
 * behaves like a plain 4-character id compare.
 */
static unsigned char iffWildIdBuf[5];

/* port: the Aztec stdio stream (fopen / getc / fread / fclose): the whole file from readFile plus a read cursor.
   `eof` is the _flags EOF bit (bit 3, fp+0xc), which _filbuf sets when a read finds no more data. */
typedef struct SoundFile {
    unsigned char *bytes;
    long size;
    long pos;
    short eof;
} SoundFile;

#define SOUND_EOF (-1)

/* The channel allocations of the audio.device: which request holds channel 0..3 (NULL = free). */
static IOAudio *channelOwner[PAULA_CHANNELS];

/* port: was fopen(path, "r"). Returns the stream, or NULL when the file does not exist. */
static SoundFile *soundFileOpen(char *path)
{
    long size;
    unsigned char *bytes = readFile(path, &size);
    SoundFile *fp;
    if (bytes == NULL) return NULL;
    fp = calloc(1, sizeof(SoundFile));
    fp->bytes = bytes;
    fp->size = size;
    return fp;
}

/* port: was fclose(fp). */
static void soundFileClose(SoundFile *fp)
{
    free(fp->bytes);
    free(fp);
}

/* port: was getc(fp) (0x9a4b5a / _filbuf 0x9a4b86): next byte 0..255, or EOF (and sets the EOF flag). */
static short soundFileGetc(SoundFile *fp)
{
    if (fp->eof) return SOUND_EOF; /* _filbuf: (flags & (EOF|ERR)) -> -1 */
    if (fp->pos < fp->size) return fp->bytes[fp->pos++];
    fp->eof = 1; /* read() returned 0 */
    return SOUND_EOF;
}

/*
 * port: was fread(dst, size, count, fp) (0x9a4ab8): byte by byte with getc; a partial item is still copied;
 * returns the number of complete items. The item loop compares count signed (blt), the byte loop counts the
 * 16-bit size down to zero (so it is unsigned).
 */
static short soundFileRead(void *dst, short size, short count, SoundFile *fp)
{
    unsigned char *d = dst;
    short items;
    unsigned short n;
    short c;
    for (items = 0; items < count; items++) {
        for (n = (unsigned short)size; n != 0; n--) {
            c = soundFileGetc(fp);
            if (c == SOUND_EOF) return items;
            *d++ = (unsigned char)c;
        }
    }
    return items;
}

/*
 * port: was OpenDevice("audio.device", 0, io, 0) with ioa_Data = map, ioa_Length = 4: allocate the first free
 * channel of the map (each byte is a one-channel mask). Returns the channel or -1.
 * UNCERTAIN: with no channel free (never the case in the game: one sound at a time) the request is treated as
 * failed; the real device would also weigh ln_Pri 10 against other owners.
 */
static short soundAllocChannel(IOAudio *io, const unsigned char *map, unsigned long mapLength)
{
    unsigned long i;
    short ch;
    for (i = 0; i < mapLength; i++) {
        for (ch = 0; ch < PAULA_CHANNELS; ch++) {
            if (map[i] == 1 << ch && channelOwner[ch] == NULL) {
                channelOwner[ch] = io;
                return ch;
            }
        }
    }
    return -1;
}

/*
 * port: was BeginIO(io) with CMD_WRITE, ADIOF_PERVOL: play ioa_Length bytes at ioa_Data, ioa_Cycles times
 * (0 = until AbortIO), at ioa_Period / ioa_Volume. Paula plays whole words (the device programs
 * AUDxLEN = length / 2), so an odd last byte is not heard. Repeats are one buffer, so AbortIO (stopChannel) cuts
 * all of them, like the hardware.
 */
static void soundBeginIO(IOAudio *io)
{
    long length;
    long i;
    signed char *samples;
    SampleOpts opts = { 0 };
    if (!io->deviceOpen) return; /* UNCERTAIN: the original wrote to a freed request (see Sound_OpenChannel) */
    length = (long)(io->ioa_Length >> 1) * 2;
    opts.loop = io->ioa_Cycles == 0;
    if (io->ioa_Cycles > 1) {
        samples = malloc((size_t)length * io->ioa_Cycles + 1);
        for (i = 0; i < io->ioa_Cycles; i++) memcpy(samples + i * length, io->ioa_Data, (size_t)length);
        playSample(io->channel, samples, length * io->ioa_Cycles, io->ioa_Period, io->ioa_Volume, &opts);
        free(samples); /* playSample copied them */
    } else {
        playSample(io->channel, (signed char *)io->ioa_Data, length, io->ioa_Period, io->ioa_Volume, &opts);
    }
}

/* port: was CheckIO(io) != 0: the write has finished (a request without a channel plays nothing). */
static short soundCheckIO(IOAudio *io)
{
    if (!io->deviceOpen) return 1;
    return isPlaying(io->channel) ? 0 : 1;
}

/* 0x9943bc Sound_Load — load a sound file's PCM samples into buf (8SVX or raw {long length; short rate; PCM}); returns the rate */
short Sound_Load(char *path, char *buf)
{
    unsigned char lengthBytes[RAW_LENGTH_BYTES]; /* local -8: long length (low word at -6 = fread size) */
    unsigned char rateBytes[RAW_RATE_BYTES];     /* local -0xa: short rate */
    long svxLength;
    SoundFile *fp;
    svxLength = Sound_Get8SVXLength(path);
    /* -8 = svxLength: always 0 on the raw path, so lengthBytes starts zeroed */
    memset(lengthBytes, 0, sizeof(lengthBytes));
    memset(rateBytes, 0, sizeof(rateBytes));
    if (svxLength != 0) return Sound_Load8SVX(path, buf);
    fp = soundFileOpen(path); /* was: fopen(path, STR_ModeRead) */
    /* UNCERTAIN (every failure return below): the original returns the low word of the `path` pointer (D0 = path);
       callers ignore the result, 0 here. */
    if (fp == NULL) return 0;
    if (soundFileRead(lengthBytes, RAW_LENGTH_BYTES, 1, fp) == 0) {
        soundFileClose(fp); /* was: fclose(fp) */
        return 0;
    }
    if (soundFileRead(rateBytes, RAW_RATE_BYTES, 1, fp) == 0) {
        soundFileClose(fp); /* was: fclose(fp) */
        return 0;
    }
    /* the size argument is the low word of the long length (a 16-bit int); fread treats it as unsigned */
    if (soundFileRead(buf, (short)peekU16(lengthBytes, 2), 1, fp) == 0) {
        soundFileClose(fp); /* was: fclose(fp) */
        return 0;
    }
    soundFileClose(fp); /* was: fclose(fp) */
    return peekS16(rateBytes, 0);
}

/* 0x9944aa Sound_Get8SVXLength — if path is an IFF FORM 8SVX file, its VHDR oneShotHiSamples + repeatHiSamples; else 0 */
long Sound_Get8SVXLength(char *path)
{
    unsigned char *idBuf = sound8svxIdBuf;       /* local -8 (pointer to the static buffer) */
    unsigned char chunkSize[IFF_SIZE_BYTES];     /* local -0xc */
    unsigned char vhdr[VHDR_BYTES];              /* local -0x20 Voice8Header */
    SoundFile *fp;
    /* UNCERTAIN: vhdr is uninitialised stack in the original; 0 here. */
    memset(vhdr, 0, sizeof(vhdr));
    fp = soundFileOpen(path); /* was: fopen(path, "r") */
    if (fp == NULL) return 0;
    soundFileRead(idBuf, IFF_ID_BYTES, 1, fp);
    if (strcmp((char *)idBuf, STR_Form) != 0) {
        soundFileClose(fp); /* was: fclose(fp) */
        return 0;
    }
    soundFileRead(idBuf, IFF_SIZE_BYTES, 1, fp); /* the FORM size, skipped */
    soundFileRead(idBuf, IFF_ID_BYTES, 1, fp);
    if (strcmp((char *)idBuf, STR_8svx) != 0) {
        soundFileClose(fp); /* was: fclose(fp) */
        return 0;
    }
    IFF_FindChunk(STR_Vhdr, fp);
    soundFileRead(chunkSize, IFF_SIZE_BYTES, 1, fp);
    soundFileRead(vhdr, VHDR_BYTES, 1, fp);
    soundFileClose(fp); /* was: fclose(fp) */
    return (long)(peekU32(vhdr, VHDR_ONE_SHOT_HI_SAMPLES) + peekU32(vhdr, VHDR_REPEAT_HI_SAMPLES));
}

/* 0x9945da Sound_Load8SVX — read an IFF 8SVX file's BODY into buf; returns VHDR samplesPerSec (0 = no file, 6 = bad header) */
short Sound_Load8SVX(char *path, char *buf)
{
    unsigned char *idBuf = sound8svxChunkIdBuf; /* local -8 */
    unsigned char chunkSize[IFF_SIZE_BYTES];    /* local -0xc */
    unsigned char vhdr[VHDR_BYTES];             /* local -0x20 Voice8Header */
    long bodyLength;
    SoundFile *fp;
    (void)buf;
    /* UNCERTAIN: vhdr is uninitialised stack in the original; 0 here. */
    memset(vhdr, 0, sizeof(vhdr));
    fp = soundFileOpen(path); /* was: fopen(path, STR_ModeRead8svx) */
    if (fp == NULL) return 0;
    soundFileRead(idBuf, IFF_ID_BYTES, 1, fp);
    if (strcmp((char *)idBuf, STR_Form) != 0) {
        soundFileClose(fp); /* was: fclose(fp) */
        return SVX_NOT_8SVX;
    }
    soundFileRead(idBuf, IFF_SIZE_BYTES, 1, fp); /* the FORM size, skipped */
    soundFileRead(idBuf, IFF_ID_BYTES, 1, fp);
    if (strcmp((char *)idBuf, STR_8svx) != 0) {
        soundFileClose(fp); /* was: fclose(fp) */
        return SVX_NOT_8SVX;
    }
    IFF_FindChunk(STR_Vhdr, fp);
    soundFileRead(chunkSize, IFF_SIZE_BYTES, 1, fp);
    soundFileRead(vhdr, VHDR_BYTES, 1, fp);
    IFF_FindChunk(STR_Body, fp);
    soundFileRead(chunkSize, IFF_SIZE_BYTES, 1, fp);
    bodyLength = (long)(peekU32(vhdr, VHDR_ONE_SHOT_HI_SAMPLES) + peekU32(vhdr, VHDR_REPEAT_HI_SAMPLES));
    /* ORIGINAL BUG: fread(buf, oneShot + repeat, 1, fp) pushes the length as a LONG where fread takes a 16-bit
       size, so the arguments shift: size = high word of the length, count = its low word, and the FILE pointer
       becomes (1 << 16) | (high word of fp), a wild address. What that reads is undefined; here it reads nothing,
       so buf keeps its contents (UNCERTAIN). Unreachable with the shipped files (none is 8SVX). */
    (void)bodyLength;
    soundFileClose(fp); /* was: fclose(fp) */
    return peekS16(vhdr, VHDR_SAMPLES_PER_SEC);
}

/* 0x994756 IFF_FindChunk — skip IFF chunks until the 4-byte id `id` has been read (returns 1), or end of file */
short IFF_FindChunk(char *id, void *stream)
{
    SoundFile *fp = stream;
    unsigned char *idBuf = iffFindChunkIdBuf; /* local -4: pointer to the static id buffer */
    /* locals -6..-3: the 4-byte chunk length is read into the short at -6, so its low word lands on the high word
       of the pointer at -4 (which starts as the high word of 0x9947f2) */
    unsigned char lengthBytes[4] = { 0, 0, IFF_ID_BUF_ADDR_HIGH >> 8, IFF_ID_BUF_ADDR_HIGH & 0xff };
    unsigned char byteBuf[1]; /* local -0xa */
    short skipped = 0;        /* local -8 (its last value is what D0 holds at the EOF return) */
    for (;;) {
        if (fp->eof) return skipped; /* UNCERTAIN: D0 is not set for this return; callers ignore it */
        soundFileRead(idBuf, IFF_ID_BYTES, 1, fp);
        if (strcmp(id, (char *)idBuf) == 0) return 1;
        soundFileRead(lengthBytes, IFF_SIZE_BYTES, 1, fp);
        /* ORIGINAL BUG: the long chunk length is read into a short local, so
         *  - only its HIGH word (the short at -6) is used as the number of bytes to skip (0 for any chunk < 64K), and
         *  - its low word overwrites the high word of the id-buffer pointer, so the next id is read to (and compared
         *    at) a wild address (the 4 bytes are also written to whatever memory is there; not reproducible).
         * So only a chunk directly at the read position is found; after one non-matching chunk the search reads
         * the chunk's data as ids and lengths. The pointer stays valid only if the low word happens to be 0x0099. */
        idBuf = peekU16(lengthBytes, 2) == IFF_ID_BUF_ADDR_HIGH ? iffFindChunkIdBuf : iffWildIdBuf;
        for (skipped = 0; skipped < peekS16(lengthBytes, 0); skipped++) {
            soundFileRead(byteBuf, 1, 1, fp);
        }
    }
}

/* 0x9947f8 Sound_OpenChannel — create an audio request on a free channel with period, volume and repeat count in *ioOut */
void Sound_OpenChannel(short period, short volume, short cycles, long length, IOAudio **ioOut, short altMap)
{
    IOAudio *io;
    io = calloc(1, sizeof(IOAudio)); /* was: *ioOut = AllocMem(0x44, MEMF_PUBLIC|MEMF_CLEAR) */
    io->channel = -1;
    *ioOut = io;
    /* was: io->ln_Pri = 10 (allocation precedence) */
    /* was: port = CreatePort(STR_SoundChannel, 0); io->ReplyPort = port */
    io->ioa_Data = (char *)(altMap != 0 ? AUDIO_CHANNEL_MAP_ALT : AUDIO_CHANNEL_MAP);
    io->ioa_Length = CHANNEL_MAP_LENGTH;
    /* was: if (OpenDevice(STR_AudioDevice, 0, io, 0) != 0) { DeletePort(port); FreeMem(io, 0x44); return; } */
    io->channel = soundAllocChannel(io, (const unsigned char *)io->ioa_Data, io->ioa_Length);
    if (io->channel < 0) {
        /* UNCERTAIN: the original leaves *ioOut pointing at the freed block and Sound_Play goes on using it; the
           request is kept here with no channel, so it plays nothing */
        return;
    }
    io->deviceOpen = 1;
    /* was: io->io_Flags = ADIOF_PERVOL (0x10); io->io_Command = CMD_WRITE (3) */
    io->ioa_Period = (unsigned short)period;
    io->ioa_Volume = (unsigned short)volume;
    io->ioa_Cycles = (unsigned long)length < SOUND_CHUNK_MAX ? (unsigned short)cycles : 1;
}

/* 0x994944 Sound_Play — start `length` bytes of data on a channel, `loops` times (0 = until Sound_Stop); returns the request */
IOAudio *Sound_Play(char *data, long length, short loops, short period, short volume, short altMap)
{
    IOAudio *io = NULL;           /* local -4 */
    char *ptr = data;             /* local -8: the chunk pointer */
    unsigned long remaining = 0;  /* local -0xc */
    short done = 0;               /* local -0xe */
    short loopsLeft;              /* local -0x10; -1 = forever */
    if (loops == 0) {
        loopsLeft = -1;
    } else {
        loopsLeft = (short)(loops - 1);
    }
    Sound_OpenChannel(period, volume, loops, length, &io, altMap); /* the result is not checked */
    Sound_SetFirstChunk(&remaining, (unsigned long)length, &ptr, io);
    soundBeginIO(io); /* was: BeginIO(io) */
    /* Every game sound (< 131000 bytes) returns here; it plays on its own. Longer samples (none in the game) are
       written chunk by chunk, each when the previous one has finished. */
    if (remaining != 0) {
        do {
            for (;;) {
                for (;;) {
                    if (done) {
                        Sound_Stop(io);
                        /* UNCERTAIN: the original returns Sound_Stop's D0; dead code (done is never set while a
                           chunk remains) */
                        return NULL;
                    }
                    if (soundCheckIO(io) != 0) break; /* was: CheckIO(io) */
                    waitTick();
                }
                if (remaining != 0) break;
                if (loopsLeft == 0) {
                    done = 1;
                } else {
                    ptr = data;
                    Sound_SetFirstChunk(&remaining, (unsigned long)length, &ptr, io);
                    soundBeginIO(io); /* was: BeginIO(io) */
                    if (loopsLeft > 0) loopsLeft--;
                }
            }
            Sound_SetNextChunk(&remaining, &ptr, io);
            soundBeginIO(io); /* was: BeginIO(io) */
            /* ORIGINAL BUG: with loops == 0 (loopsLeft -1) this loop never ends: the game hangs, restarting the
               sample for ever */
        } while (remaining != 0 || loopsLeft != 0);
    }
    return io;
}

/* 0x994a64 Sound_Stop — abort a sound request and release its channel */
void Sound_Stop(IOAudio *io)
{
    /* UNCERTAIN: the original calls AbortIO(io) without a NULL test (a NULL io would crash); NULL does nothing */
    if (io == NULL) return;
    /* was: AbortIO(io) (no WaitIO): stops the sound if it is still on the channel */
    if (io->deviceOpen && channelOwner[io->channel] == io) stopChannel(io->channel);
    /* was: if (io->io_Device) CloseDevice(io): frees the channel allocation */
    if (io->deviceOpen) {
        channelOwner[io->channel] = NULL;
        io->deviceOpen = 0;
    }
    /* was: if (io->ReplyPort) DeletePort(io->ReplyPort) */
    /* was: if (io) FreeMem(io, 0x44). port: the request is not freed: callers keep the pointer in audioIORequest
       and some stop it again later (harmless on the Amiga, where the freed block stayed readable). */
}

/* 0x994abe Sound_SetFirstChunk — point io at the first chunk (at most 131000 bytes) of a sample; sets *remaining, *ptr */
void Sound_SetFirstChunk(unsigned long *remaining, unsigned long length, char **ptr, IOAudio *io)
{
    *remaining = length <= SOUND_CHUNK_MAX ? length : SOUND_CHUNK_MAX; /* *remaining holds the chunk size first */
    io->ioa_Length = *remaining;
    io->ioa_Data = *ptr;
    if (*remaining != length) {
        *remaining = length - SOUND_CHUNK_MAX;
        *ptr += SOUND_CHUNK_MAX;
    } else {
        *remaining = 0;
    }
}

/* 0x994b2a Sound_SetNextChunk — point io at the next chunk (at most 131000 bytes); sets *remaining, *ptr */
void Sound_SetNextChunk(unsigned long *remaining, char **ptr, IOAudio *io)
{
    if (*remaining > SOUND_CHUNK_MAX) {
        io->ioa_Length = SOUND_CHUNK_MAX;
        io->ioa_Data = *ptr;
        *remaining = *remaining - SOUND_CHUNK_MAX;
        *ptr += SOUND_CHUNK_MAX;
    } else {
        io->ioa_Length = *remaining;
        io->ioa_Data = *ptr;
        *remaining = 0;
    }
}
