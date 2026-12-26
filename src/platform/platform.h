/*
 * platform.h: the OS layer under the engine. platform_win32.c implements it with Win32 + waveOut; an SDL
 * backend can implement the same functions. Only engine code (src/engine, src/main.c) includes this.
 *
 * Threads: the platform (window / message loop) runs on the main thread; the game runs on the game thread
 * started by platformRun(). Functions marked [any] are thread-safe.
 */
#ifndef NW_PLATFORM_H
#define NW_PLATFORM_H

#include <stdint.h>

typedef enum {
    PEV_MOUSE_MOVE,     /* x, y in screen pixels (0..319, 0..199, clamped) */
    PEV_BUTTON_DOWN,    /* button 0 left, 1 right; x, y */
    PEV_BUTTON_UP,
    PEV_KEY,            /* key: VANILLAKEY character ('\r', '\b', 0x1b, '\t', 0x7f or the typed character) */
    PEV_QUIT            /* window closed */
} PlatformEventType;

typedef struct PlatformEvent {
    PlatformEventType type;
    int button, x, y;
    int key;
} PlatformEvent;

typedef struct PlatformConfig {
    const char *title;
    int hidden;         /* no window (tests) */
    int scale;          /* initial window scale of 320x200 (4:3 shown: 320x240 per unit) */
    int fullscreen;
} PlatformConfig;

/** Create the window and audio, start gameMain on the game thread, run the message loop; returns the exit code. */
int platformRun(const PlatformConfig *cfg, int (*gameMain)(void));

/** [any] Take the oldest queued raw input event; 0 if none. */
int platformPollEvent(PlatformEvent *ev);
/** [any] Hand a finished 320x200 0x00RRGGBB frame to the window (copied). */
void platformPresent(const uint32_t *rgb, int width, int height);
/** [any] Monotonic seconds. */
double platformTime(void);
/** [any] Sleep about this many seconds (high-resolution timer). */
void platformSleep(double seconds);

/** Audio: the platform calls fill() from its audio thread for frames stereo int16 frames at rate Hz. */
typedef void (*AudioFillFn)(int16_t *stereo, int frames);
/** Returns 1 if the output runs, 0 if there is none (hidden mode, no device): the engine then mixes per tick. */
int platformAudioStart(int rate, AudioFillFn fill);
void platformAudioLock(void);
void platformAudioUnlock(void);

/** Directory containing the assets (HighScores, data/, fonts/), with a trailing '/'. */
const char *platformAssetDir(void);

/** [any] End the program now (the game called exit()). */
void platformExit(int code);

/** Case-insensitive lookup of name in directory dir (with a trailing '/'): the actual name into actual; 0 if none. */
int platformMatchName(const char *dir, const char *name, char *actual, int actualSize);

/** [any] Test hooks (main.c's --script / --shots): queue a raw input event as if the window had sent it; copy the
 *  last frame handed to platformPresent (width * height 0x00RRGGBB, black before the first one). */
void platformPushEvent(const PlatformEvent *ev);
void platformLastFrame(uint32_t *rgb, int width, int height);

#endif
