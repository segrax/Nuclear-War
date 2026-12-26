/*
 * timing.h: the frame tick.
 *
 * The game runs on its own thread (the Amiga task) and blocks in waitFrames()/delayTicks() exactly where the
 * original blocked in WaitTOF()/Delay()/Wait(). A tick (59.94 Hz, NTSC fields) is run only on the game thread,
 * inside those waits and in yieldIfNeeded(): it advances frameCount, polls input and the menu, delivers sound
 * end callbacks, runs the onFrame handlers (the original interrupt servers) and presents the screen.
 * Handlers therefore never run in the middle of game code (on the Amiga they could, but the game only shared flags and counters with them).
 */
#ifndef NW_TIMING_H
#define NW_TIMING_H

#define NTSC_FIELD_HZ 59.94
#define PAL_FIELD_HZ 50.0
#define DOS_TICKS_PER_SECOND 50

/** Fields since start. */
long frameCount(void);

typedef void (*FrameHandler)(void);
/** Run fn on every tick (the original copper/VBlank interrupt code). A function is registered at most once. */
void onFrame(FrameHandler fn);
void offFrame(FrameHandler fn);

/** Wait n ticks, at least 1 (was: WaitTOF() n times). */
void waitFrames(int n);
/** Wait n DOS ticks of 1/50 s = ceil(n * 59.94 / 50) fields (was: Delay(n)); n <= 0 returns at once. */
void delayTicks(int n);
/** For busy loops (spinning on a flag the handlers change): run the ticks that are due, without sleeping. */
void yieldIfNeeded(void);
/** Sleep until the next tick and run it (a spin loop that must let time pass). */
void waitTick(void);

/** The time of day in seconds and microseconds (was: CurrentTime(&secs, &micros)). */
void currentTime(unsigned long *secs, unsigned long *micros);
/** Test hook: currentTime() returns these from now on (makes the game's clock-seeded srand repeatable). */
void setFixedClock(unsigned long secs, unsigned long micros);

/** Test hook: run factor fields per real field (1 = real time). */
void setTurbo(int factor);
/** Test hook: yieldIfNeeded() runs no ticks (the tick schedule then depends only on the waits, not on wall time).
    Only for loops that also wait somewhere; a pure spin on a handler-set flag would never end. */
void setDeterministicYield(int on);
/** Test hook: called at the start of every tick (frameCount() already advanced), before the input is polled. */
void setTickHook(void (*fn)(long frame));

#endif
