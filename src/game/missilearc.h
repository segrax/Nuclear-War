/* missilearc.h: the missilearc functions of the game, in address order. */
#ifndef NW_MISSILEARC_H
#define NW_MISSILEARC_H

#include "globals.h"

/* 0x98f4f0 Missile_ComputeArc — fits the parabola y = (x - apexX)^2 / arcDivisor through (x1,y1) and (x2,y2). */
void Missile_ComputeArc(short x1, short y1, short x2, short y2, FFP *arcDivisor, FFP *apexX);

/* 0x98f800 Missile_ArcPointF — missile sprite at FFP x on the arc; returns the sprite y. */
short Missile_ArcPointF(FFP x, short *spriteX, FFP arcDivisor, FFP apexX, short *image, short movingRight,
                        short *rawY, short *height, short *width, short *frameIdx, short noOffset);

/* 0x98fcde Missile_ArcPointI — missile sprite at integer x = *spriteX on the arc; returns the sprite y. */
short Missile_ArcPointI(short *spriteX, FFP arcDivisor, FFP apexX, short *image, short movingRight,
                        short *rawY, short *height, short *width, short *frameIdx, short noOffset);

#endif
