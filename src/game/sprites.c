/*
 * sprites.c: port helpers for the animated sprite slots (sprite*[0..9], drawn by Anim_ExceptionHandler).
 *
 * NOT original functions. The original wrote each slot's fields one statement at a time (separate short[10]
 * arrays: spriteFrame 0x9a84ba, spriteLoopFrame 0x9a84f6, ...), and repeats the same runs of stores all over the
 * game. These helpers do exactly the same stores, so they only replace a run of statements that stores all of these
 * fields with the same values. The stores have no side effects and the animator only runs inside the engine waits,
 * so their order within one call does not matter.
 *
 * Animation (Anim_ExceptionHandler): every frame spriteFrameTimer counts down; at < 1 the frame advances (+1, or +2
 * for 32-wide small-sheet sprites) and the timer reloads from spriteFramePeriod. Past spriteLastFrame the frame goes
 * back to spriteLoopFrame, or the sprite ends (frame 0) when spriteLoopFrame is 0.
 */
#include "globals.h"
#include "sprites.h"
#include "../engine/aztec.h"

/* port: the five animation stores of a slot. */
void Sprite_SetAnimation(short slot, short frame, short loopFrame, short lastFrame, short period, short timer)
{
    spriteFrame[slot] = frame;
    spriteLoopFrame[slot] = loopFrame;
    spriteLastFrame[slot] = lastFrame;
    spriteFramePeriod[slot] = period;
    spriteFrameTimer[slot] = timer;
}

/* port: place a slot at pixel column x and screen byte offset screenOff (normally screenOffset(x, y)), for the
   current and both remembered rectangles. */
void Sprite_SetPosition(short slot, short x, short screenOff)
{
    spriteScreenOffset[slot] = screenOff;
    spritePrevScreenOffset[slot] = screenOff;
    spritePrev2ScreenOffset[slot] = screenOff;
    spritePrevShift[slot] = x;
    spritePrev2Shift[slot] = x;
}

/* port: sheet and size of a slot, current and previous rectangles alike. */
void Sprite_SetSize(short slot, short sheet, short width, short height)
{
    spriteSheet[slot] = sheet;
    spritePrevSheet[slot] = sheet;
    spriteWidth[slot] = width;
    spritePrevWidth[slot] = width;
    spritePrev2Width[slot] = width;
    spriteHeight[slot] = height;
    spritePrevHeight[slot] = height;
    spritePrev2Height[slot] = height;
}
