/*
 * sound.c: the four Paula channels, mixed in software.
 *
 * Each channel plays signed 8-bit samples at NTSC_CLOCK / period (nearest sample, no filtering), volume 0..64
 * linear. Channels 0 and 3 are the left output, 1 and 2 the right (the Amiga's hard panning). A channel holds a
 * list of sounds: the first one plays; queued sounds follow without a gap (the chunked streaming the original did
 * with queued audio.device requests). A sound that ends is moved to the ended list; its onEnd runs on the game
 * thread at the next tick (the reply message the task would have found at its next GetMsg).
 *
 * The mixer runs on the platform's audio thread under the audio lock. Without an audio output (hidden mode, no
 * device) soundTick mixes a field's worth of samples at every tick instead, so sounds still end in game time.
 */
#include <stdlib.h>
#include <string.h>

#include "sound.h"
#include "timing.h"
#include "../platform/platform.h"

#define OUTPUT_RATE 44100
#define CHANNELS 4
#define MAX_VOLUME 64
/** Two full channels on one side: 2 * 127 * 64 * 2 = 32512, just inside int16. */
#define OUTPUT_GAIN 2

typedef struct Voice {
    struct Voice *next;
    signed char *samples;
    long length;
    unsigned long long step;        /* 32.32 fixed source samples per output frame */
    int volume;
    char loop;
    SoundEndFn onEnd;
    void *user;
} Voice;

typedef struct Channel {
    Voice *head, *tail;
    unsigned long long pos;         /* 32.32 fixed position in head */
} Channel;

static Channel channels[CHANNELS];
static Voice *endedHead, *endedTail;    /* finished sounds whose onEnd is due */
static int initialised;
static int outputRunning;               /* the platform calls mix() itself */
static double silentFrames;             /* without output: frames owed to the mixer */

static int clampVolume(int volume)
{
    return volume < 0 ? 0 : volume > MAX_VOLUME ? MAX_VOLUME : volume;
}

/** Mixer (audio lock held): the head of the channel ended. */
static void endHead(Channel *c)
{
    Voice *v = c->head;

    c->head = v->next;
    if (!c->head) c->tail = NULL;
    v->next = NULL;
    if (endedTail) endedTail->next = v;
    else endedHead = v;
    endedTail = v;
}

/** The audio fill function (audio lock held). stereo may be NULL (mix and discard). */
static void mix(int16_t *stereo, int frames)
{
    int i, ch;
    long left, right, s;
    Channel *c;
    Voice *v;

    for (i = 0; i < frames; i++) {
        left = right = 0;
        for (ch = 0; ch < CHANNELS; ch++) {
            c = &channels[ch];
            while ((v = c->head) != NULL && (long)(c->pos >> 32) >= v->length) {
                if (v->loop && v->length > 0) {
                    c->pos -= (unsigned long long)v->length << 32;
                    if ((long)(c->pos >> 32) >= v->length) c->pos %= (unsigned long long)v->length << 32;
                } else {
                    c->pos -= (unsigned long long)v->length << 32;     /* the next one goes on seamlessly */
                    endHead(c);
                    if (!c->head) c->pos = 0;
                }
            }
            if (!v) continue;
            s = (long)v->samples[c->pos >> 32] * v->volume;
            c->pos += v->step;
            if (ch == 0 || ch == 3) left += s;
            else right += s;
        }
        if (stereo) {
            left *= OUTPUT_GAIN;
            right *= OUTPUT_GAIN;
            stereo[2 * i] = (int16_t)(left < -32768 ? -32768 : left > 32767 ? 32767 : left);
            stereo[2 * i + 1] = (int16_t)(right < -32768 ? -32768 : right > 32767 ? 32767 : right);
        }
    }
}

void soundInit(void)
{
    if (initialised) return;
    initialised = 1;
    outputRunning = platformAudioStart(OUTPUT_RATE, mix);
}

/** Free a list of voices. */
static void freeVoices(Voice *v)
{
    Voice *next;

    for (; v; v = next) {
        next = v->next;
        free(v->samples);
        free(v);
    }
}

/** Unlink everything on a channel (audio lock held); returns the list to free. */
static Voice *takeChannel(int channel)
{
    Channel *c = &channels[channel & 3];
    Voice *list = c->head;

    c->head = c->tail = NULL;
    c->pos = 0;
    return list;
}

void playSample(int channel, const signed char *samples, long length, int period, int volume, const SampleOpts *opts)
{
    Voice *v, *stopped = NULL;
    Channel *c = &channels[channel & 3];

    soundInit();
    if (length < 0) length = 0;
    v = calloc(1, sizeof *v);
    v->samples = malloc(length > 0 ? (size_t)length : 1);
    if (length > 0) memcpy(v->samples, samples, (size_t)length);
    v->length = length;
    if (period < 1) period = 1;
    v->step = (unsigned long long)((double)NTSC_CLOCK / period / OUTPUT_RATE * 4294967296.0);
    v->volume = clampVolume(volume);
    if (opts) {
        v->loop = opts->loop;
        v->onEnd = opts->onEnd;
        v->user = opts->user;
    }

    platformAudioLock();
    if (!(opts && opts->queue && c->head)) stopped = takeChannel(channel);
    if (c->tail) c->tail->next = v;
    else c->head = v;
    c->tail = v;
    platformAudioUnlock();
    freeVoices(stopped);
}

void stopChannel(int channel)
{
    Voice *stopped;

    platformAudioLock();
    stopped = takeChannel(channel);
    platformAudioUnlock();
    freeVoices(stopped);
}

void stopAllSound(void)
{
    int ch;

    for (ch = 0; ch < CHANNELS; ch++) stopChannel(ch);
}

int isPlaying(int channel)
{
    int playing;

    platformAudioLock();
    playing = channels[channel & 3].head != NULL;
    platformAudioUnlock();
    return playing;
}

void setChannelVolume(int channel, int volume)
{
    Voice *v;

    platformAudioLock();
    for (v = channels[channel & 3].head; v; v = v->next) v->volume = clampVolume(volume);
    platformAudioUnlock();
}

void soundTick(void)
{
    Voice *ended, *v;
    int frames;

    soundInit();
    platformAudioLock();
    if (!outputRunning) {
        silentFrames += (double)OUTPUT_RATE / NTSC_FIELD_HZ;
        frames = (int)silentFrames;
        silentFrames -= frames;
        mix(NULL, frames);
    }
    ended = endedHead;
    endedHead = endedTail = NULL;
    platformAudioUnlock();

    for (v = ended; v; v = v->next)
        if (v->onEnd) v->onEnd(v->user);
    freeVoices(ended);
}
