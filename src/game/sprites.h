/* sprites.h: port helpers for the animated sprite slots (no original functions). */
#ifndef NW_SPRITES_H
#define NW_SPRITES_H

#include "globals.h"

/* port: the five animation stores of a slot (spriteFrame, spriteLoopFrame, spriteLastFrame, spriteFramePeriod,
   spriteFrameTimer). */
void Sprite_SetAnimation(short slot, short frame, short loopFrame, short lastFrame, short period, short timer);
/* port: place a slot at pixel column x and screen byte offset screenOff, for the current and both remembered
   rectangles (spriteScreenOffset / spritePrevScreenOffset / spritePrev2ScreenOffset = screenOff,
   spritePrevShift / spritePrev2Shift = x). spriteShift and spriteStartY are not stored. */
void Sprite_SetPosition(short slot, short x, short screenOff);
/* port: sheet and size of a slot, current and previous rectangles alike (spriteSheet / spritePrevSheet = sheet,
   spriteWidth / spritePrevWidth / spritePrev2Width = width, the same three heights = height). */
void Sprite_SetSize(short slot, short sheet, short width, short height);

#endif
