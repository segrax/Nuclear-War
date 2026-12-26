/*
 * timing.c: the frame tick (the NTSC field), run on the game thread inside the waits.
 *
 * On the Amiga the per-frame code ran from interrupts (the copper / VBlank servers and the task exception they
 * signalled) while the task waited in WaitTOF / Delay / Wait. Here the game thread runs the due ticks itself when
 * it waits. A tick, in order: poll the input (platform events -> mouse state and event queue), track the menu,
 * deliver the sound end callbacks, run the onFrame handlers in registration order, and present the shown bitmap
 * (at most once per real field).
 */
#include <time.h>
#include "timing.h"
#include "input.h"
#include "menu.h"
#include "sound.h"
#include "screen.h"
#include "../platform/platform.h"

#define MAX_HANDLERS 32
/** If the game falls more than this behind, the schedule is resynchronised (the ticks are not all caught up). */
#define MAX_BEHIND_FIELDS 4

static const double FIELD_SECONDS = 1.0 / NTSC_FIELD_HZ;

static long frame;
static FrameHandler handlers[MAX_HANDLERS];
static int handlerCount;
static int handlerIndex = -1;       /* the handler being run by the current tick, -1 outside */
static int turbo = 1;
static double tickSeconds = 1.0 / NTSC_FIELD_HZ;
static double nextTickTime;         /* real time when the next tick is due */
static double lastPresentTime;
static int started;
static void (*tickHook)(long frame);

long frameCount(void)
{
    return frame;
}

void onFrame(FrameHandler fn)
{
    int i;

    for (i = 0; i < handlerCount; i++)
        if (handlers[i] == fn) return;
    if (handlerCount < MAX_HANDLERS) handlers[handlerCount++] = fn;
}

void offFrame(FrameHandler fn)
{
    int i, j;

    for (i = 0; i < handlerCount; i++) {
        if (handlers[i] != fn) continue;
        for (j = i; j < handlerCount - 1; j++) handlers[j] = handlers[j + 1];
        handlerCount--;
        if (i <= handlerIndex) handlerIndex--;      /* a running tick goes on with the next handler */
        return;
    }
}

void setTurbo(int factor)
{
    turbo = factor < 1 ? 1 : factor;
    tickSeconds = FIELD_SECONDS / turbo;
}

void setTickHook(void (*fn)(long frame))
{
    tickHook = fn;
}

static int clockFixed;
static unsigned long fixedSecs, fixedMicros;

void currentTime(unsigned long *secs, unsigned long *micros)
{
    time_t now;
    double t;

    if (clockFixed) {
        *secs = fixedSecs;
        *micros = fixedMicros;
        return;
    }
    now = time(NULL);
    t = platformTime();
    *secs = (unsigned long)now;
    *micros = (unsigned long)((t - (double)(long long)t) * 1000000.0) % 1000000UL;
}

void setFixedClock(unsigned long secs, unsigned long micros)
{
    clockFixed = 1;
    fixedSecs = secs;
    fixedMicros = micros;
}

/** The schedule starts at the first wait. */
static void startTiming(void)
{
    if (started) return;
    started = 1;
    soundInit();
    menuInit();
    nextTickTime = platformTime() + tickSeconds;
    lastPresentTime = platformTime() - FIELD_SECONDS;
}

/** One field. */
static void runTick(void)
{
    double now;

    frame++;
    if (tickHook) tickHook(frame);
    pollInput();
    menuPoll();
    soundTick();
    for (handlerIndex = 0; handlerIndex < handlerCount; handlerIndex++) handlers[handlerIndex]();
    handlerIndex = -1;

    nextTickTime += tickSeconds;
    now = platformTime();
    if (now - nextTickTime > MAX_BEHIND_FIELDS * FIELD_SECONDS) nextTickTime = now;    /* resynchronise */
    /* Present when caught up (real time: every field), or once a real field has passed (turbo, catching up). */
    if ((turbo == 1 && now < nextTickTime) || now - lastPresentTime >= FIELD_SECONDS - 0.002) {
        lastPresentTime = now;
        present();
    }
}

/** Sleep until the next tick is due. */
static void sleepUntilTick(void)
{
    double wait = nextTickTime - platformTime();

    if (wait > 0) platformSleep(wait);
    while (platformTime() < nextTickTime) platformSleep(0.0002);    /* woke a little early */
}

void waitFrames(int n)
{
    long target;

    startTiming();
    target = frame + (n < 1 ? 1 : n);
    while (frame < target) {
        sleepUntilTick();
        runTick();
    }
}

void delayTicks(int n)
{
    if (n <= 0) return;
    waitFrames((int)(((long long)n * 5994 + 4999) / 5000));     /* ceil(n * 59.94 / 50) */
}

static int deterministicYield;

void setDeterministicYield(int on)
{
    deterministicYield = on;
}

void yieldIfNeeded(void)
{
    int count = 0;

    startTiming();
    if (deterministicYield) return;     /* test runs: ticks only in the real waits, so frames repeat exactly */
    while (platformTime() >= nextTickTime && count++ <= MAX_BEHIND_FIELDS * turbo) runTick();
}

void waitTick(void)
{
    startTiming();
    sleepUntilTick();
    runTick();
}
