/*
 * sound.h: the four Paula channels.
 * Channels 0 and 3 are left, 1 and 2 right. Rate = NTSC_CLOCK / period, volume 0..64 (linear).
 */
#ifndef NW_SOUND_H
#define NW_SOUND_H

#define NTSC_CLOCK 3579545
#define PAL_CLOCK  3546895

typedef void (*SoundEndFn)(void *user);

typedef struct SampleOpts {
    char loop;          /* repeat until stopped (ioa_Cycles 0) */
    char queue;         /* start when the sounds already on the channel end (chunked streaming, ADCMD queueing) */
    SoundEndFn onEnd;   /* called on the game thread (at the next tick) when this sound finishes; may be NULL */
    void *user;
} SampleOpts;

/**
 * Play length signed 8-bit samples on a channel. The samples are COPIED at the call,
 * so the caller may reuse its buffer at once. Without opts->queue, whatever plays on the channel is stopped first
 * (its onEnd is not called). opts may be NULL.
 */
void playSample(int channel, const signed char *samples, long length, int period, int volume, const SampleOpts *opts);
/** Stop everything playing or queued on a channel (no onEnd calls). */
void stopChannel(int channel);
void stopAllSound(void);
int isPlaying(int channel);
/** was: ADCMD_PERVOL on a playing channel */
void setChannelVolume(int channel, int volume);

/** Engine internal: start the mixer and the audio output (done by the first tick or playSample; idempotent). */
void soundInit(void);
/** Engine internal, per tick: mix a field's worth when there is no audio output; deliver the due onEnd calls. */
void soundTick(void);

#endif
