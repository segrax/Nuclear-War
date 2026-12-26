/* gamesound.h: the gamesound functions of the game, in address order. */
#ifndef NW_GAMESOUND_H
#define NW_GAMESOUND_H

#include "globals.h"

/*
 * The audio.device request of a game sound: only the fields the game's sound code uses (the original was a
 * 0x44-byte struct IOAudio). One request per Sound_Play; it holds its channel until Sound_Stop.
 */
struct IOAudio {
    short channel;              /* allocated Paula channel 0..3, -1 if none (was: ioa_AllocKey / io_Unit) */
    short deviceOpen;           /* was: io_Device != 0 (OpenDevice succeeded; CloseDevice in Sound_Stop) */
    char *ioa_Data;             /* 0x22 at open: the channel map; then the sample chunk */
    unsigned long ioa_Length;   /* 0x26 at open: 4 (the map length); then the chunk byte length */
    unsigned short ioa_Period;  /* 0x2a Paula period; rate = 3579545 / period */
    unsigned short ioa_Volume;  /* 0x2c volume 0..64 */
    unsigned short ioa_Cycles;  /* 0x2e repeat count of the write, 0 = until stopped */
};

/* 0x9943bc Sound_Load — load a sound file's PCM samples into buf (8SVX or raw {long length; short rate; PCM}); returns the rate */
short Sound_Load(char *path, char *buf);
/* 0x9944aa Sound_Get8SVXLength — if path is an IFF FORM 8SVX file, its VHDR oneShotHiSamples + repeatHiSamples; else 0 */
long Sound_Get8SVXLength(char *path);
/* 0x9945da Sound_Load8SVX — read an IFF 8SVX file's BODY into buf; returns VHDR samplesPerSec (0 = no file, 6 = bad header) */
short Sound_Load8SVX(char *path, char *buf);
/* 0x994756 IFF_FindChunk — skip IFF chunks until the 4-byte id `id` has been read (returns 1), or end of file */
short IFF_FindChunk(char *id, void *fp);
/* 0x9947f8 Sound_OpenChannel — create an audio request on a free channel with period, volume and repeat count in *ioOut */
void Sound_OpenChannel(short period, short volume, short cycles, long length, IOAudio **ioOut, short altMap);
/* 0x994944 Sound_Play — start `length` bytes of data on a channel, `loops` times (0 = until Sound_Stop); returns the request */
IOAudio *Sound_Play(char *data, long length, short loops, short period, short volume, short altMap);
/* 0x994a64 Sound_Stop — abort a sound request and release its channel */
void Sound_Stop(IOAudio *io);
/* 0x994abe Sound_SetFirstChunk — point io at the first chunk (at most 131000 bytes) of a sample; sets *remaining, *ptr */
void Sound_SetFirstChunk(unsigned long *remaining, unsigned long length, char **ptr, IOAudio *io);
/* 0x994b2a Sound_SetNextChunk — point io at the next chunk (at most 131000 bytes); sets *remaining, *ptr */
void Sound_SetNextChunk(unsigned long *remaining, char **ptr, IOAudio *io);

#endif
