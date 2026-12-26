/*
 * missilearc.c: the ballistic arc of a missile on the map (a parabola through launcher and target) and the
 * per-step missile sprite (row on the arc, rotation frame chosen from the slope). Original range
 * 0x98f4f0-0x9901c6, called by Attack_MissileFlight (0x9a1494).
 *
 * The original was float C compiled to Motorola FFP: every operation is written here as the thunk call the
 * binary makes (FfpAdd 0x9a488e ... FfpMul 0x9a48de), with the operands in register order (first = D0,
 * second = D1), and every constant as its FFP bit pattern.
 *
 * Arc model: y(x) = (x - apexX)^2 / arcDivisor in rows below the apex level (arcDivisor < 0 for an arc that
 * rises). Missile_ArcPointF/I return that row + 16 (the sprite y) after the rotation offset is applied.
 */
#include "globals.h"
#include "data.h"
#include "constants.h"
#include "missilearc.h"
#include "../engine/aztec.h"

#define FFP_NINE        0x90000044UL    /* 9.0: one rotation frame step in degrees */
#define FFP_RAD_TO_DEG  0xe52ee146UL    /* 57.2958 (180/pi) */

/* 0x98f4f0 Missile_ComputeArc — fits the parabola y = (x - apexX)^2 / arcDivisor through (x1,y1) and (x2,y2). */
void Missile_ComputeArc(short x1, short y1, short x2, short y2, FFP *arcDivisor, FFP *apexX)
{
    short tmp;
    FFP t, apex, d, r;
    FFP fx1, fy1, x1y1, fx2, fy2, x1sq, x2sq, x2y1;

    if (x1 > x2) {
        tmp = x2;
        x2 = x1;
        x1 = tmp;
        tmp = y2;
        y2 = y1;
        y1 = tmp;
    }
    if (x1 == x2)
        x2++;
    fx1 = FfpFlt(x1);
    fy1 = FfpFlt(y1);
    fx2 = FfpFlt(x2);
    fy2 = FfpFlt(y2);
    if (FfpCmp(fy2, fy1) == 0)
        fy2 = FfpAdd(fy2, FFP_ONE);
    x1y1 = FfpMul(fx1, fy1);
    x1sq = FfpMul(fx1, fx1);
    x2sq = FfpMul(fx2, fx2);
    x2y1 = FfpMul(fx2, fy1);
    /* c = (y1*x1^2 - y1*x2^2) / (y1 - y2), kept in r */
    t = FfpSub(FfpMul(fy1, x1sq), FfpMul(fy1, x2sq));
    r = FfpDiv(t, FfpSub(fy1, fy2));
    /* r = sqrt(((x2*y1 - x1*y1) / (y1 - y2) + x1)^2 - x1^2 + c) */
    t = FfpSub(x2y1, x1y1);
    t = FfpDiv(t, FfpSub(fy1, fy2));
    t = FfpAdd(t, fx1);
    t = FfpMul(t, t);
    t = FfpSub(t, x1sq);
    t = FfpAdd(t, r);
    r = sqrt(t);
    /* (the binary stores r onto itself here, 0x98f6b0) */
    t = FfpSub(x2y1, x1y1);
    t = FfpDiv(t, FfpSub(fy1, fy2));
    /* apex = r + k + x1, or -r + k + x1 when that is not strictly between x1 and x2 */
    apex = FfpAdd(FfpAdd(r, t), fx1);
    if (FfpCmp(fx1, apex) >= 0 || FfpCmp(apex, fx2) >= 0)
        apex = FfpAdd(FfpAdd(FfpNeg(r), t), fx1);
    r = apex;
    /* divisor = (x1^2 - x2^2 - 2*apex*x1 + 2*apex*x2) / (y1 - y2) */
    d = x1sq;
    t = x2sq;
    d = FfpSub(d, t);
    t = FfpMul(FfpMul(r, fx1), FFP_TWO);
    d = FfpSub(d, t);
    t = FfpMul(FfpMul(r, fx2), FFP_TWO);
    d = FfpAdd(d, t);
    t = FfpSub(fy1, fy2);
    d = FfpDiv(d, t);
    *arcDivisor = d;
    *apexX = r;
}

/*
 * 0x98f800 Missile_ArcPointF — missile sprite at FFP x on the arc (long-range missiles, x stepped in FFP).
 * Writes the row + 16 before the offset to *rawY, the rotation index to *frameIdx and its image/height/width;
 * unless noOffset, subtracts the rotation's dx from *spriteX and its dy from the row. Returns the sprite y.
 */
short Missile_ArcPointF(FFP x, short *spriteX, FFP arcDivisor, FFP apexX, short *image, short movingRight,
                        short *rawY, short *height, short *width, short *frameIdx, short noOffset)
{
    FFP t, slope, angle;
    short idx, n;

    t = x;
    t = FfpSub(t, apexX);
    t = FfpMul(t, t);
    t = FfpDiv(t, arcDivisor);
    n = (short)FfpFix(t);
    *rawY = n + 16;
    if (n != 0) {
        /* slope = (2x - 2*apex) * (1 / n) */
        slope = FfpMul(x, FFP_TWO);
        t = FfpMul(apexX, FFP_TWO);
        slope = FfpSub(slope, t);
        t = FfpDiv(FFP_ONE, FfpFlt(n));
        slope = FfpMul(slope, t);
        if (FfpTst(slope) < 0) {
            angle = FfpMul(atan(slope), FFP_RAD_TO_DEG);
            angle = FfpNeg(angle);
            angle = FfpSub(angle, FFP_NINE);
            if (!(FfpTst(angle) > 0))
                angle = FFP_ZERO;
            idx = (short)FfpFix(angle);
            idx = idx << 7;
            idx = idx / 9;
            idx += 0x40;
            idx = idx >> 7;
            if (idx < 0)
                idx = 0;
            if (movingRight) {
                *frameIdx = idx;
                *image = MISSILE_ARC_IMG_RIGHT_RISE[idx];
                *width = MISSILE_ARC_W_RIGHT_RISE[idx];
                *height = MISSILE_ARC_H_RIGHT_RISE[idx];
                if (!noOffset) {
                    *spriteX -= MISSILE_ARC_DX_RIGHT_RISE[idx];
                    n -= MISSILE_ARC_DY_RIGHT_RISE[idx];
                }
            } else {
                *frameIdx = idx;
                *image = MISSILE_ARC_IMG_LEFT_FALL[idx];
                *width = MISSILE_ARC_W_LEFT_FALL[idx];
                *height = MISSILE_ARC_H_LEFT_FALL[idx];
                if (!noOffset) {
                    *spriteX -= MISSILE_ARC_DX_LEFT_FALL[idx];
                    n -= MISSILE_ARC_DY_LEFT_FALL[idx];
                }
            }
        } else {
            angle = FfpMul(atan(slope), FFP_RAD_TO_DEG);
            /* (the binary stores angle onto itself here, 0x98fa84) */
            angle = FfpSub(angle, FFP_NINE);
            idx = (short)FfpFix(angle);
            idx = idx << 7;
            idx = idx / 9;
            idx -= 0x40;
            idx = idx >> 7;
            if (idx < 0)
                idx = 0;
            if (movingRight) {
                *frameIdx = idx;
                *image = MISSILE_ARC_IMG_RIGHT_FALL[idx];
                *width = MISSILE_ARC_W_RIGHT_FALL[idx];
                *height = MISSILE_ARC_H_RIGHT_FALL[idx];
                if (!noOffset) {
                    *spriteX -= MISSILE_ARC_DX_RIGHT_FALL[idx];
                    n -= MISSILE_ARC_DY_RIGHT_FALL[idx];
                }
            } else {
                *frameIdx = idx;
                *image = MISSILE_ARC_IMG_LEFT_RISE[idx];
                *width = MISSILE_ARC_W_LEFT_RISE[idx];
                *height = MISSILE_ARC_H_LEFT_RISE[idx];
                if (!noOffset) {
                    *spriteX -= MISSILE_ARC_DX_LEFT_RISE[idx];
                    n -= MISSILE_ARC_DY_LEFT_RISE[idx];
                }
            }
        }
    } else {
        slope = FFP_ZERO;
        idx = 9;
        if (movingRight) {
            *frameIdx = idx;
            *image = MISSILE_ARC_IMG_RIGHT_RISE[idx];
            *width = MISSILE_ARC_W_RIGHT_RISE[idx];
            *height = MISSILE_ARC_H_RIGHT_RISE[idx];
            if (!noOffset) {
                *spriteX -= MISSILE_ARC_DX_RIGHT_RISE[idx];
                n -= MISSILE_ARC_DY_RIGHT_RISE[idx];
            }
        } else {
            *frameIdx = idx;
            *image = MISSILE_ARC_IMG_LEFT_FALL[idx];
            *width = MISSILE_ARC_W_LEFT_FALL[idx];
            *height = MISSILE_ARC_H_LEFT_FALL[idx];
            if (!noOffset) {
                *spriteX -= MISSILE_ARC_DX_LEFT_FALL[idx];
                n -= MISSILE_ARC_DY_LEFT_FALL[idx];
            }
        }
    }
    (void)slope;
    n += 16;
    return n;
}

/*
 * 0x98fcde Missile_ArcPointI — missile sprite at integer x = *spriteX on the arc (short-range missiles).
 * Same outputs as Missile_ArcPointF.
 */
short Missile_ArcPointI(short *spriteX, FFP arcDivisor, FFP apexX, short *image, short movingRight,
                        short *rawY, short *height, short *width, short *frameIdx, short noOffset)
{
    FFP t, slope, angle;
    short idx, n;

    t = FfpFlt(*spriteX);
    t = FfpSub(t, apexX);
    t = FfpMul(t, t);
    t = FfpDiv(t, arcDivisor);
    n = (short)FfpFix(t);
    *rawY = n + 16;
    if (n != 0) {
        /* slope = (2x - 2*apex) * (1 / n) */
        slope = FfpFlt((short)(*spriteX << 1));
        t = FfpMul(apexX, FFP_TWO);
        slope = FfpSub(slope, t);
        t = FfpDiv(FFP_ONE, FfpFlt(n));
        slope = FfpMul(slope, t);
        if (FfpTst(slope) < 0) {
            angle = FfpMul(atan(slope), FFP_RAD_TO_DEG);
            angle = FfpNeg(angle);
            angle = FfpSub(angle, FFP_NINE);
            if (!(FfpTst(angle) > 0))
                angle = FFP_ZERO;
            idx = (short)FfpFix(angle);
            idx = idx << 7;
            idx = idx / 9;
            idx += 0x40;
            idx = idx >> 7;
            if (idx < 0)
                idx = 0;
            if (movingRight) {
                *frameIdx = idx;
                *image = MISSILE_ARC_IMG_RIGHT_RISE[idx];
                *width = MISSILE_ARC_W_RIGHT_RISE[idx];
                *height = MISSILE_ARC_H_RIGHT_RISE[idx];
                if (!noOffset) {
                    *spriteX -= MISSILE_ARC_DX_RIGHT_RISE[idx];
                    n -= MISSILE_ARC_DY_RIGHT_RISE[idx];
                }
            } else {
                *frameIdx = idx;
                *image = MISSILE_ARC_IMG_LEFT_FALL[idx];
                *width = MISSILE_ARC_W_LEFT_FALL[idx];
                *height = MISSILE_ARC_H_LEFT_FALL[idx];
                if (!noOffset) {
                    *spriteX -= MISSILE_ARC_DX_LEFT_FALL[idx];
                    n -= MISSILE_ARC_DY_LEFT_FALL[idx];
                }
            }
        } else {
            angle = FfpMul(atan(slope), FFP_RAD_TO_DEG);
            /* (the binary stores angle onto itself here, 0x98ff6e) */
            angle = FfpSub(angle, FFP_NINE);
            idx = (short)FfpFix(angle);
            idx = idx << 7;
            idx = idx / 9;
            idx -= 0x40;
            idx = idx >> 7;
            if (idx < 0)
                idx = 0;
            if (movingRight) {
                *frameIdx = idx;
                *image = MISSILE_ARC_IMG_RIGHT_FALL[idx];
                *width = MISSILE_ARC_W_RIGHT_FALL[idx];
                *height = MISSILE_ARC_H_RIGHT_FALL[idx];
                if (!noOffset) {
                    *spriteX -= MISSILE_ARC_DX_RIGHT_FALL[idx];
                    n -= MISSILE_ARC_DY_RIGHT_FALL[idx];
                }
            } else {
                *frameIdx = idx;
                *image = MISSILE_ARC_IMG_LEFT_RISE[idx];
                *width = MISSILE_ARC_W_LEFT_RISE[idx];
                *height = MISSILE_ARC_H_LEFT_RISE[idx];
                if (!noOffset) {
                    *spriteX -= MISSILE_ARC_DX_LEFT_RISE[idx];
                    n -= MISSILE_ARC_DY_LEFT_RISE[idx];
                }
            }
        }
    } else {
        slope = FFP_ZERO;
        idx = 9;
        if (movingRight) {
            *frameIdx = idx;
            *image = MISSILE_ARC_IMG_RIGHT_RISE[idx];
            *width = MISSILE_ARC_W_RIGHT_RISE[idx];
            *height = MISSILE_ARC_H_RIGHT_RISE[idx];
            /* ORIGINAL BUG: the test is inverted here (beq at 0x990118 where every other branch has bne), so
               at the apex row of a rightward missile the rotation offset is applied only when noOffset is set. */
            if (noOffset) {
                *spriteX -= MISSILE_ARC_DX_RIGHT_RISE[idx];
                n -= MISSILE_ARC_DY_RIGHT_RISE[idx];
            }
        } else {
            *frameIdx = idx;
            *image = MISSILE_ARC_IMG_LEFT_FALL[idx];
            *width = MISSILE_ARC_W_LEFT_FALL[idx];
            *height = MISSILE_ARC_H_LEFT_FALL[idx];
            if (!noOffset) {
                *spriteX -= MISSILE_ARC_DX_LEFT_FALL[idx];
                n -= MISSILE_ARC_DY_LEFT_FALL[idx];
            }
        }
    }
    (void)slope;
    n += 16;
    return n;
}
