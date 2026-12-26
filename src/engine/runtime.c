/*
 * runtime.c: the Manx Aztec C 68k runtime the game was linked with (cluster 0x9a41c2-0x9a6030): formatted output,
 * rand/srand, movmem and the FFP floating point calls.
 *
 * Floating point: the game calls mathffp.library (Kickstart 1.3 ROM, 34.1) through the FfpAdd... thunks and
 * mathtrans.library (33.8, game disk) through atan / sqrt. Both libraries are transliterated below bit for bit on
 * the raw FFP longs (d0..d7 are the 68000 data registers; `& 0xff` and `& 0xffff` model byte and word operations;
 * the hex labels are the ROM / library addresses).
 * Raw FFP long: bits 31..8 mantissa (top bit set unless 0), bit 7 sign, bits 6..0 exponent excess-64;
 * value = mantissa / 2^24 * 2^(exp - 64). A long whose low byte is 0 is zero to every routine.
 *
 * Layout: the library model (no address in the game) first, then the game's functions in address order.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "runtime.h"

/* ---------------------------------------------------------------------------------------------------------------
 * The FFP library model (Kickstart 1.3 mathffp.library 34.1 and mathtrans.library 33.8)
 * ------------------------------------------------------------------------------------------------------------- */

/* Bits 31..8: the 24-bit mantissa, normalised so that bit 31 is set (unless the value is 0). */
#define FFP_MANTISSA_MASK 0xffffff00UL
#define FFP_MANTISSA_BITS 24
/* Bit 7: the sign (set = negative). */
#define FFP_SIGN          0x80
/* Bits 6..0: the exponent, excess-64. */
#define FFP_EXPONENT_MASK 0x7f
#define FFP_EXPONENT_BIAS 0x40
/* The exponent of 1 <= |x| < 2. */
#define FFP_EXPONENT_ONE  (FFP_EXPONENT_BIAS + 1)
/* The largest magnitude (mantissa 0xffffff, exponent 0x7f), positive and negative. */
#define FFP_MAX_POSITIVE  0xffffff7fUL
#define FFP_MAX_NEGATIVE  0xffffffffUL
/* pi/2 (mathtrans' constant in SPAtan). */
#define FFP_HALF_PI       0xc90fdb41UL
/* The smaller operand of SPAdd gets its bits below the register dropped; the larger a 0x80 guard byte (round
 * half-up), cleared again when the result has to be shifted left. */
#define GUARD_BYTE        0x80

/* `move.b b,reg`: replaces the low byte of a long register (of an FFP long: its sign/exponent byte). */
static FFP withLowByte(unsigned long reg, unsigned b)
{
    return (reg & FFP_MANTISSA_MASK) | (b & 0xff);
}

/* mathffp SPFix (ROM fe3ed4), D0 -> long: truncates toward zero; |x| < 1 -> 0; saturates to 0x7fffffff /
 * 0x80000000. */
static long SPFix(FFP d0)
{
    unsigned signExp = d0 & 0xff;
    unsigned long mantissa, r;
    unsigned e, shift;

    if (signExp & FFP_SIGN) {
        mantissa = d0 & FFP_MANTISSA_MASK;
        e = (signExp - (FFP_SIGN | FFP_EXPONENT_ONE)) & 0xff;  /* the integer part's bit count - 1 */
        if (e & 0x80)
            return 0;                                           /* |x| < 1 */
        e = (e - 31) & 0xff;
        if (!(e & 0x80)) {                                      /* |x| >= 2^31: only -2^31 itself fits */
            if (e != 0)
                return (long)0x80000000UL;
            r = 0 - mantissa;
            return (long)((r & 0x80000000UL) ? r : 0x80000000UL);
        }
        shift = (0 - e) & 63;                                   /* lsr.l: a count of 32 or more gives 0 */
        return (long)(0 - (shift >= 32 ? 0 : mantissa >> shift));
    }
    if (signExp == 0)
        return (long)d0;                                        /* a "zero" is returned unchanged */
    mantissa = d0 & FFP_MANTISSA_MASK;
    e = (signExp - FFP_EXPONENT_ONE) & 0xff;
    if (e & 0x80)
        return 0;
    e = (e - 31) & 0xff;
    if (!(e & 0x80))
        return 0x7fffffffL;
    shift = (0 - e) & 63;
    return (long)(shift >= 32 ? 0 : mantissa >> shift);
}

/* The normalise-and-round tail shared by SPFlt (fe3f38..fe3f5c) and mathtrans FFPTNORM (100af6..100b1a).
 * d0 is a positive non-zero long, w the exponent register's low word (dbmi counts on the word). */
static FFP normaliseRound(unsigned long d0, unsigned short w)
{
    unsigned long s;

    if (d0 <= 0x7fff) {
        d0 <<= 16;
        w = (unsigned short)((w & 0xff00) | ((w - 0x10) & 0xff));
    }
    for (;;) {                                  /* add.l d0,d0 ; dbmi w */
        d0 <<= 1;
        if (d0 & 0x80000000UL)
            break;
        w = (unsigned short)(w - 1);
        if (w == 0xffff)
            break;
    }
    if (d0 & 0x80) {                            /* tst.b ; bpl: round half-up at bit 7 */
        s = d0 + 0x100;
        if (s < d0) {                           /* carry: roxr, exponent + 1 */
            d0 = 0x80000000UL | (s >> 1);
            w = (unsigned short)((w & 0xff00) | ((w + 1) & 0xff));
        } else
            d0 = s;
    }
    return withLowByte(d0, w);
}

/* mathffp SPFlt (ROM fe3f28), D0 = signed long -> FFP. Exact below 2^24; larger values round half-up. */
static FFP SPFlt(long n)
{
    unsigned long d0 = (unsigned long)n;
    unsigned short w;

    if (d0 == 0)
        return 0;
    w = FFP_EXPONENT_BIAS + 31;                 /* the exponent if bit 30 is the top bit; counted down */
    if (d0 & 0x80000000UL) {
        w = 0xffe0;                             /* low byte: FFP_SIGN | exponent 0x60, the exponent of 2^31 */
        d0 = 0 - d0;
        if (d0 == 0x80000000UL)
            return withLowByte(d0, w);          /* bvs: -2^31 */
        w = 0xffdf;
    }
    return normaliseRound(d0, w);
}

/* mathffp SPCmp (ROM fe3f60): compares D0 with D1 the way the game's CCR reads after the call: -1 (D0 < D1),
 * 0 (equal), +1 (D0 > D1). (The library's own D0 result has the opposite sign.) */
static long SPCmp(FFP d0, FFP d1)
{
    signed char b0 = (signed char)(d0 & 0xff), b1 = (signed char)(d1 & 0xff);
    long l0 = (long)d0, l1 = (long)d1;

    if (b1 < 0 && b0 < 0) {
        /* both negative: cmp.b d0,d1 ; cmp.l d0,d1, i.e. the flags of d1 - d0 (which orders two negatives) */
        if (b1 != b0)
            return b1 > b0 ? 1 : -1;
        return l1 > l0 ? 1 : l1 < l0 ? -1 : 0;
    }
    /* cmp.b d1,d0 ; cmp.l d1,d0: the flags of d0 - d1 */
    if (b0 != b1)
        return b0 > b1 ? 1 : -1;
    return l0 > l1 ? 1 : l0 < l1 ? -1 : 0;
}

/* mathffp SPTst (ROM fe3f9c), argument in D1: -1 / 0 / +1 from the sign/exponent byte. */
static long SPTst(FFP d1)
{
    signed char b = (signed char)(d1 & 0xff);

    return b < 0 ? -1 : b > 0 ? 1 : 0;
}

/* mathffp SPNeg (ROM fe3fca). */
static FFP SPNeg(FFP d0)
{
    return (d0 & 0xff) == 0 ? d0 : d0 ^ FFP_SIGN;
}

/* mathffp SPAdd (ROM fe3fee) / SPSub (ROM fe3fd4: flips D1's sign byte and joins SPAdd). The labels are the low
 * 16 bits of the ROM addresses. */
static FFP SPAddSub(FFP d0, FFP d1, int isSub)
{
    unsigned long d3, s;
    unsigned short d4, d5, t, w;
    int carry, v, c;

    d5 = 0;
    d4 = d1 & 0xff;
    if (isSub) {
        if (d4 == 0)
            return d0;
        d4 ^= FFP_SIGN;
        if (d4 & FFP_SIGN)
            goto L4068;
        d5 = d0 & 0xff;
        if (d5 & FFP_SIGN)
            goto L406e;
        if (d5 != 0)
            goto L3ffe;
        goto L4038;
    }
    if (d4 & FFP_SIGN)
        goto L4068;
    if (d4 == 0)
        return d0;
    d5 = d0 & 0xff;
    if (d5 & FFP_SIGN)
        goto L406e;
    if (d5 == 0)
        goto L4038;
    goto L3ffe;

L4068:
    d5 = d0 & 0xff;
    if (d5 & FFP_SIGN)
        goto L3ffe;
    if (d5 == 0)
        goto L4038;
    goto L406e;

L3ffe:                                          /* same signs */
    d5 = (d5 - d4) & 0xff;
    if (d5 & 0x80)
        goto L404a;
    d4 = d0 & 0xff;
    if (d5 >= FFP_MANTISSA_BITS)
        return d0;
    d3 = (d1 & FFP_MANTISSA_MASK) >> d5;
    d0 = withLowByte(d0, GUARD_BYTE);
    s = d0 + d3;
    carry = s < d0;
    d0 = s;
    if (carry)
        goto L4020;
L4018:
    return withLowByte(d0, d4);

L4020:                                          /* carry out: roxr, exponent + 1 */
    d0 = 0x80000000UL | (d0 >> 1);
    v = d4 == FFP_EXPONENT_MASK;                /* exponent at its maximum */
    c = d4 == (FFP_SIGN | FFP_EXPONENT_MASK);
    d4 = (d4 + 1) & 0xff;
    if (v || c) {                               /* overflow: max magnitude (V) */
        d4 = (d4 - 1) & 0xff;
        return withLowByte(0xffffffffUL, d4);
    }
    return withLowByte(d0, d4);

L4038:
    return withLowByte(d1, d4);

L404a:
    if ((signed char)d5 <= -FFP_MANTISSA_BITS)
        goto L4038;
    d5 = (0 - d5) & 0xff;
    d3 = withLowByte(d1, GUARD_BYTE);
    d0 = (d0 & FFP_MANTISSA_MASK) >> d5;
    s = d0 + d3;
    carry = s < d0;
    d0 = s;
    if (carry)
        goto L4020;
    goto L4018;

L406e:                                          /* opposite signs */
    d3 = GUARD_BYTE;
    d5 ^= FFP_SIGN;
    d5 = (d5 - d4) & 0xff;
    if (d5 == 0)
        goto L40d0;
    if (d5 & 0x80)
        goto L40bc;
    if (d5 >= FFP_MANTISSA_BITS)
        return d0;
    d4 = d0 & 0xff;
    d0 = withLowByte(d0, GUARD_BYTE);
    d3 = (d1 & FFP_MANTISSA_MASK) >> d5;
L4088:
    d0 = d0 - d3;
    if (d0 & 0x80000000UL)
        goto L4018;
L408c:
    d5 = d4 & 0xff;
L408e:                                          /* normalise by shifting left (guard byte dropped) */
    d0 &= FFP_MANTISSA_MASK;
    w = (unsigned short)((d4 & 0xff00) | ((d4 - 1) & 0xff));
    if (d0 <= 0x7fff) {
        d0 <<= 16;
        w = (unsigned short)((w & 0xff00) | ((w - 0x10) & 0xff));
    }
    for (;;) {
        d0 <<= 1;
        if (d0 & 0x80000000UL)
            break;
        w = (unsigned short)(w - 1);
        if (w == 0xffff)
            break;
    }
    if ((d5 ^ w) & FFP_SIGN)
        return 0;                               /* exponent underflow */
    if ((w & 0xff) == 0)
        return 0;
    return withLowByte(d0, w);

L40bc:
    if ((signed char)d5 <= -FFP_MANTISSA_BITS)
        goto L4038;
    d5 = (0 - d5) & 0xff;
    d3 = d0;
    d0 = withLowByte(d1, GUARD_BYTE);
    d3 = (d3 & FFP_MANTISSA_MASK) >> d5;
    goto L4088;

L40d0:                                          /* equal exponents, opposite signs */
    t = d0 & 0xff;                              /* move.b d0,d5 ; exg d5,d4 */
    d5 = d4;
    d4 = t;
    d0 = withLowByte(d0, d1) - d1;
    if (d0 == 0)
        return 0;
    if (!(d0 & 0x80000000UL))
        goto L408c;
    d0 = 0 - d0;
    d4 = d5;
    goto L408e;
}

/* mathffp SPAdd: D0 + D1. */
static FFP SPAdd(FFP d0, FFP d1) { return SPAddSub(d0, d1, 0); }
/* mathffp SPSub: D0 - D1. */
static FFP SPSub(FFP d0, FFP d1) { return SPAddSub(d0, d1, 1); }

/* mathffp SPMul (ROM fe40e4): D0 * D1. The 1.3 ROM uses four 16x16 partial products, so the high long is exactly
 * floor(A*B / 2^32) (A, B = the mantissa longs with the low byte cleared); then round half-up at bit 7 (bit 6
 * before the one-bit normalising shift). */
static FFP SPMul(FFP d0, FFP d1)
{
    unsigned signExp0 = d0 & 0xff, signExp1 = d1 & 0xff;
    unsigned long A, B, r;
    unsigned eb;
    int sum, carry;

    if (signExp0 == 0)
        return d0;
    if (signExp1 == 0)
        return 0;
    /* Each exponent unbiased and doubled into a signed byte (the sign bit shifted out): add.b sets V on overflow. */
    sum = (signed char)(((signExp0 << 1) & 0xff) ^ 0x80) + (signed char)(((signExp1 << 1) & 0xff) ^ 0x80);
    if (sum < -128 || sum > 127) {              /* bvs fe4168 */
        if (!(sum & 0x80))
            return 0;                           /* underflow */
        return FFP_MAX_POSITIVE | ((signExp0 ^ signExp1) & FFP_SIGN);   /* overflow (V) */
    }
    eb = ((signExp0 ^ signExp1) & FFP_SIGN) | (((unsigned)(sum + 128) & 0xff) >> 1);   /* sign | exponent */
    A = d0 & FFP_MANTISSA_MASK;
    B = d1 & FFP_MANTISSA_MASK;
    r = (unsigned long)(((unsigned long long)A * B) >> 32);   /* floor(A * B / 2^32), the four partial products */
    if (r & 0x80000000UL) {
        r += 0x80;                              /* round half-up at bit 7 */
        if (eb == 0)
            return 0;
        return withLowByte(r, eb);
    }
    if (eb == 0x80 || eb == 0x00)
        return 0;                               /* subq.b #1: V or C */
    eb = (eb - 1) & 0xff;
    r += 0x40;
    carry = (r & 0x80000000UL) != 0;
    r <<= 1;
    if (carry) {
        r = 0x80000000UL | (r >> 1);
        eb = (eb + 1) & 0xff;
    }
    /* UNCERTAIN (library quirk): a negative result with exponent 0 (byte 0x80) is returned, not flushed to 0. */
    if (eb == 0)
        return 0;
    return withLowByte(r, eb);
}

/* mathffp SPDiv (ROM fe41ac): D0 / D1. Two divu.w steps with a correction loop, then +0x80 (round half-up).
 * Library quirks kept: the correction loop adds the divisor long INCLUDING its exponent byte; an overflowing second
 * divu.w leaves the low word 0; exponent overflow after the pre-shift takes the divisor's sign only (fe419a).
 * Division by 0 executes `divu.w #0` (fe4180): a zero-divide trap, i.e. a guru on the Amiga. */
static FFP SPDiv(FFP d0, FFP d1)
{
    unsigned signExp1 = d1 & 0xff, signExp0;
    unsigned long A, Ahi, Bhi, num, q2, res;
    unsigned long long q1, rem;
    long long R, r32, x;
    unsigned e4, eb;
    int diff, t;

    if (signExp1 == 0) {
        fprintf(stderr, "FFP division by zero (SPDiv traps with divu.w #0)\n");
        abort();
    }
    if (d0 == 0)
        return 0;
    signExp0 = d0 & 0xff;
    diff = (signed char)(((signExp0 << 1) & 0xff) ^ 0x80) - (signed char)(((signExp1 << 1) & 0xff) ^ 0x80);
    if (diff < -128 || diff > 127)
        return (diff & 0x80) ? FFP_MAX_POSITIVE | ((signExp0 ^ signExp1) & FFP_SIGN) : 0;
    e4 = (unsigned)diff & 0xff;
    A = d0 & FFP_MANTISSA_MASK;
    Ahi = A >> 16;
    Bhi = d1 >> 16;
    if (!(((Ahi - Bhi) & 0xffff) & 0x8000)) {   /* cmp.w d1,d0 ; bmi */
        t = (signed char)e4 + 2;
        if (t > 127)                            /* fe419a: D0's sign byte was cleared (fe41c6), sign = D1's */
            return FFP_MAX_POSITIVE | (signExp1 & FFP_SIGN);
        e4 = (unsigned)t & 0xff;
        A >>= 1;
    }
    eb = ((signExp0 ^ signExp1) & FFP_SIGN) | (((e4 ^ 0x80) & 0xff) >> 1);
    q1 = A / Bhi;                               /* divu.w d1,d3 (no overflow: A < Bhi << 16) */
    rem = A - q1 * Bhi;
    R = (long long)(rem * 65536) - (long long)(q1 * (d1 & 0xff00));
    if (R >= 0)
        r32 = R;
    else {
        x = R + 0x100000000LL;
        do {
            q1 = (q1 - 1) & 0xffff;
            x += (long long)d1;
        } while (x <= 0xffffffffLL);
        r32 = x - 0x100000000LL;
    }
    num = (unsigned long)r32 & 0xffff0000UL;
    q2 = num / Bhi >= 65536 ? 0 : num / Bhi;    /* divu.w overflow leaves the low word 0 */
    res = (unsigned long)(q1 * 65536 + q2);
    if (!(q1 & 0x8000)) {
        res <<= 1;
        eb = (eb & 0xff00) | ((eb - 1) & 0xff);
    }
    res += 0x80;
    if ((eb & 0xff) == 0)
        return 0;
    return withLowByte(res, eb);
}

/* mathffp SPAbs (ROM fe3fc4). */
FFP SPAbs(FFP a)
{
    return a & ~(FFP)FFP_SIGN;
}

/* mathtrans SPSqrt (1001b8): bit-by-bit root of the 24/25-bit mantissa, +1 unless exact/high.
 * sqrt(-x) = sqrt(|x|). */
FFP SPSqrt(FFP d0)
{
    unsigned signExp = d0 & 0xff, e;
    unsigned short cnt;
    unsigned long d4, d5, d6, r, a;
    int N, Z, C;

    if (signExp == 0)
        return d0;
    if (signExp & FFP_SIGN)
        return SPSqrt(d0 & ~(FFP)FFP_SIGN);    /* 1001ac: andi.b #$7f, then sets V */
    e = signExp >> 1;                           /* halve the exponent; an odd one shifts the mantissa */
    if (signExp & 1) {
        e = (e + 1) & 0xff;
        d0 >>= 1;
    }
    e = (e + FFP_EXPONENT_BIAS / 2) & 0xff;     /* restore the halved bias */
    cnt = 0x17;
    d0 >>= 7;
    d4 = d0;
    d5 = d0;
    d6 = 0x200000;
    d0 = 0x800000;
    d4 = d4 - d0;
    a = d5;                                     /* sub.l #$1200000,d5 */
    r = a - 0x1200000UL;
    N = (r & 0x80000000UL) != 0; Z = r == 0; C = a < 0x1200000UL;
    d5 = r;
L1fe:
    if (!N) {                                   /* dbmi d1,1f0 */
        if ((cnt = (unsigned short)(cnt - 1)) != 0xffff)
            goto L1f0;
    } else {                                    /* dbpl d1,1f4 */
        if ((cnt = (unsigned short)(cnt - 1)) != 0xffff)
            goto L1f4;
    }
    goto done;
L1f0:
    d0 |= 1UL << (cnt & 31);
    d4 = d5;
L1f4:
    d4 <<= 1;
    d5 = d4;
    d6 >>= 1;
    d5 = d5 - d6;
    a = d5;                                     /* sub.l d0,d5 */
    r = a - d0;
    N = (r & 0x80000000UL) != 0; Z = r == 0; C = a < d0;
    d5 = r;
    goto L1fe;
done:
    if (!(C || Z) && d0 != 0xffffff)
        d0 += 1;
    return withLowByte(d0 << 8, e);
}

/* atan(2^-i) * 2^29 for i = 1..26 (mathtrans 0x100b24; the entry for i = 0 at 0x100b20 is never used). */
static const long ATAN_TABLE[27] = {
    0x0ed63382, 0x07d6dd7e, 0x03fab753, 0x01ff55bb, 0x00ffeaad, 0x007ffd55, 0x003fffaa, 0x001ffff5,
    0x000ffffe, 0x0007ffff, 0x0003ffff, 0x0001ffff, 0x0000ffff, 0x00007fff, 0x00003fff, 0x00001fff, 0x00000fff,
    0x000007ff, 0x000003ff, 0x000001ff, 0x000000ff, 0x0000007f, 0x0000003f, 0x0000001f, 0x0000000f, 0x00000007, 0
};

/* mathtrans SPAtan (100466 -> 100588, FFPTNORM 100ae8): |x| > 1 -> pi/2 - atan(1/|x|) (via SPDiv/SPSub);
 * fixed-point (2^29 = 1.0) shift-and-add with atan(2^-i), i = 1..25, each step repeated while it does not
 * overshoot; normalised like SPFlt; sign restored. */
FFP SPAtan(FFP x)
{
    unsigned long d7 = x, d6, t;
    unsigned signByte = d7 & 0xff, e7, cnt;
    int invert = 0;
    long d1, d2, d3, d4, d5, s6;
    int k;
    unsigned short w;

    d7 = withLowByte(d7, d7 & FFP_EXPONENT_MASK);   /* |x| */
    d6 = FFP_ONE;
    e7 = d7 & 0xff;
    if (e7 > FFP_EXPONENT_ONE || (e7 == FFP_EXPONENT_ONE && d7 > FFP_ONE)) {   /* |x| > 1 */
        invert = 1;
        t = d6; d6 = d7; d7 = t;
        d7 = SPDiv(d7, d6);                     /* 1 / |x| */
    }
    cnt = (0 - (((d7 & 0xff) - 0x43) & 0xff)) & 0xff;
    d7 = withLowByte(d7, cnt);
    if (cnt > 0x1f)
        d6 = 0;
    else {
        long y = (long)(d7 >> cnt);             /* lsr.l d7,d7: y in 2^29 fixed point */
        s6 = 0;
        d5 = 0x20000000;                        /* x = 1.0 */
        k = 0; d1 = 0x18; d2 = 1;
L5da:
        d4 = y;
        d3 = d5 >> d2;
L5e0:
        y = (long)((unsigned long)y - (unsigned long)d3);
        if (y >= 0) {                           /* bpl 5d4: accept the rotation */
            d4 = d4 >> d2;
            d5 = (long)((unsigned long)d5 + (unsigned long)d4);
            s6 = (long)((unsigned long)s6 + (unsigned long)ATAN_TABLE[k]);
            goto L5da;
        }
        y = d4;
        k++; d2++;
        d3 = (long)((unsigned long)d3 >> 1);
        d1--;
        if (d1 != -1)
            goto L5e0;
        /* 100ae8 FFPTNORM: normalise the 2^29 fixed-point angle (exponent register starts at 0x42) */
        d6 = (unsigned long)s6;
        if (s6 != 0) {
            w = 0x42;
            if (s6 < 0) {
                s6 = -s6;
                w = 0xc2;
            }
            d6 = normaliseRound((unsigned long)s6, w);
        }
    }
    d7 = d6;
    if (invert)
        d7 = SPSub(FFP_HALF_PI, d6);            /* pi/2 - atan(1/|x|) */
    if ((d7 & 0xff) != 0)
        d7 |= signByte & FFP_SIGN;
    return d7;
}

/* Not used by the game (no bit-exact model): through double, truncated to FFP like toFfp. */
FFP SPFloor(FFP a) { return toFfp(floor(fromFfp(a))); }
FFP SPCeil(FFP a)  { return toFfp(ceil(fromFfp(a))); }
FFP SPSin(FFP a)   { return toFfp(sin(fromFfp(a))); }
FFP SPCos(FFP a)   { return toFfp(cos(fromFfp(a))); }

/* Port helpers (no address): FFP long <-> double. Every FFP value is exactly a double. */

/* FFP long -> double (exact). A low byte of 0 is zero, as for every library routine. */
double fromFfp(FFP f)
{
    double v;

    if ((f & 0xff) == 0)
        return 0.0;
    v = ldexp((double)(f >> 8), (int)(f & FFP_EXPONENT_MASK) - FFP_EXPONENT_BIAS - FFP_MANTISSA_BITS);
    return (f & FFP_SIGN) ? -v : v;
}

/* double -> FFP long. Exact for every FFP value. Other numbers are truncated to 24 mantissa bits; out-of-range
 * values saturate (too large) or become 0 (too small). */
FFP toFfp(double x)
{
    int neg, k, e;
    double a, m;

    if (x == 0 || !isfinite(x)) {
        if (x == 0 || isnan(x))
            return 0;
        return x > 0 ? FFP_MAX_POSITIVE : FFP_MAX_NEGATIVE;
    }
    neg = x < 0;
    a = fabs(x);
    (void)frexp(a, &k);                         /* 2^(k-1) <= a < 2^k */
    m = floor(ldexp(a, FFP_MANTISSA_BITS - k));
    if (m >= 16777216.0) {
        m = floor(m / 2);
        k++;
    }
    e = k + FFP_EXPONENT_BIAS;
    if (e > FFP_EXPONENT_MASK)
        return neg ? FFP_MAX_NEGATIVE : FFP_MAX_POSITIVE;
    if (e < 0 || (e == 0 && !neg))
        return 0;                               /* byte 0x80 (negative, exponent 0) is still a value */
    return (unsigned long)m << 8 | (neg ? FFP_SIGN : 0) | (unsigned long)e;   /* mantissa << 8 | sign | exponent */
}

/* ---------------------------------------------------------------------------------------------------------------
 * Game data used by this module
 * ------------------------------------------------------------------------------------------------------------- */

/* 0x9a775c HEX_DIGITS: lowercase, so %x prints lowercase. */
static const char HEX_DIGITS[17] = "0123456789abcdef";
/* 0x9a776e FTOA_TEN: FFP 10.0. */
static const FFP FTOA_TEN = 0xa0000044UL;
/* 0x9a7772 FTOA_ROUND[17]: FFP 1.0, 0.5, 0.05, ... 5e-16. [0] is also ftoa's 1.0. */
static const FFP FTOA_ROUND[17] = {
    0x80000041UL, 0x80000040UL, 0xcccccd3cUL, 0xa3d70a39UL, 0x83126e36UL, 0xd1b71632UL, 0xa7c5ab2fUL, 0x8637bc2cUL,
    0xd6bf9328UL, 0xabcc7625UL, 0x89705e22UL, 0xdbe6fd1eUL, 0xafebfe1bUL, 0x8cbccb18UL, 0xe12e1214UL, 0xb424db11UL,
    0x901d7c0eUL
};
/* ftoa: digits produced before it pads with '0'. */
#define MAXDIGITS 16
/* 0x9a77b6 randSeed: the LCG state. Its initial value is 1 (DATA, not BSS). */
unsigned long randSeed = 1;
/* 0x9a7ae4 sprintfOutPtr: SprintfPutc's output position. */
static char *sprintfOutPtr;

static short SprintfPutc(short c);
static char *FormatInteger(void *argp, short base, char *bufEnd, short size);

/* ---------------------------------------------------------------------------------------------------------------
 * The game functions (address order)
 * ------------------------------------------------------------------------------------------------------------- */

/* 0x9a41c2 sprintf — format into buf, NUL-terminate; returns the char count. */
short Aztec_sprintf(char *buf, const char *fmt, ...)
{
    short count;
    va_list args;

    sprintfOutPtr = buf;
    va_start(args, fmt);
    count = Aztec_format(SprintfPutc, fmt, args);
    va_end(args);
    *sprintfOutPtr = 0;
    return count;
}

/* 0x9a41f2 SprintfPutc — format's putc for sprintf: stores the byte, returns c & 0xff (never -1). */
static short SprintfPutc(short c)
{
    *sprintfOutPtr++ = (char)c;
    return (short)(c & 0xff);
}

/* 0x9a420e FormatInteger — the digit string of the integer at argp, written backwards ending at bufEnd; returns
 * its start. size 4 -> long; otherwise base > 0 -> unsigned short (zero-extended), base <= 0 -> short
 * (sign-extended). base < 0 -> signed with |base|: a negative value gets a leading '-'. Digits from unsigned 32-bit
 * div/mod (_modu32/_divu32), so -0x80000000 prints as "-2147483648". */
static char *FormatInteger(void *argp, short base, char *bufEnd, short size)
{
    unsigned long value;
    char *cp = bufEnd;

    if (size == 4)
        value = (unsigned long)*(long *)argp;
    else if (base > 0)
        value = *(unsigned short *)argp;
    else
        value = (unsigned long)(long)*(short *)argp;
    size = 0;                                   /* the size argument is reused as the sign flag */
    if (base < 0) {
        base = (short)-base;
        if ((long)value < 0) {
            value = 0 - value;
            size = 1;
        }
    }
    do {
        *--cp = HEX_DIGITS[value % (unsigned long)(long)base];   /* was: _modu32 */
    } while ((value = value / (unsigned long)(long)base) != 0);  /* was: _divu32 */
    if (size)
        *--cp = '-';
    return cp;
}

/* 0x9a429c format — the Aztec printf engine: %[-][0][width|*][.[prec|*]][l|h]conv. putc is called per emitted
 * char; if it returns -1, format returns -1. Returns the count of emitted chars.
 * A conversion's text is emitted up to its first NUL and at most `maxwidth` (the precision) chars; padding uses
 * len = min(text length, maxwidth). In the binary the arguments are read from the stack: a word for int, %c and
 * '*', a long for %ld and %s, the 8 bytes of a double (the FFP long and a pad) for %e/%f/%g. */
short Aztec_format(short (*putc)(short), const char *fmt, va_list args)
{
    short c;
    short charcount;
    short rj, fillc;
    short maxwidth, width;
    short i, k;
    char *cp;
    char s[200];                                /* ftoa's buffer; the integer digits end at s + 14 */
    short shortArg;
    long longArg;

    charcount = 0;
    while ((c = *fmt++) != 0) {
        if (c == '%') {
            s[14] = 0;
            rj = 1;
            fillc = ' ';
            maxwidth = 10000;
            if ((c = *fmt++) == '-') {
                rj = 0;
                c = *fmt++;
            }
            if (c == '0') {
                fillc = '0';
                c = *fmt++;
            }
            if (c == '*') {
                width = (short)va_arg(args, int);
                c = *fmt++;
            } else {
                for (width = 0; c >= '0' && c <= '9'; c = *fmt++)   /* was: isdigit (CTYPE_TABLE 0x9a77f0) */
                    width = (short)(width * 10 + c - '0');
            }
            if (c == '.') {
                if ((c = *fmt++) == '*') {
                    maxwidth = (short)va_arg(args, int);
                    c = *fmt++;
                } else {
                    for (maxwidth = 0; c >= '0' && c <= '9'; c = *fmt++)
                        maxwidth = (short)(maxwidth * 10 + c - '0');
                }
            }
            i = 2;                              /* sizeof(int) */
            if (c == 'l') {
                c = *fmt++;
                i = 4;                          /* sizeof(long) */
            } else if (c == 'h')
                c = *fmt++;

            switch (c) {
            case 'o':
                k = 8;
                goto do_conversion;
            case 'u':
                k = 10;
                goto do_conversion;
            case 'x':
                k = 16;
                goto do_conversion;
            case 'd':
                k = -10;
            do_conversion:
                /* port: the argument is taken from the va_list into a short or a long for FormatInteger */
                if (i == 4) {
                    longArg = va_arg(args, long);
                    cp = FormatInteger(&longArg, k, s + 14, i);
                } else {
                    shortArg = (short)va_arg(args, int);
                    cp = FormatInteger(&shortArg, k, s + 14, i);
                }
                break;
            case 's':
                i = (short)strlen(cp = va_arg(args, char *));
                goto havelen;
            case 'e':
            case 'f':
            case 'g':
                Aztec_ftoa(va_arg(args, FFP), s, maxwidth == 10000 ? 6 : maxwidth, (short)(c - 'e'));
                i = (short)strlen(cp = s);
                maxwidth = 200;
                goto havelen;
            case 'c':
                c = (short)va_arg(args, int);
                /* fall through */
            default:
                *(cp = s + 13) = (char)c;
                break;
            }
            i = (short)(s + 14 - cp);
        havelen:
            if (i > maxwidth)
                i = maxwidth;

            if (rj) {
                if ((*cp == '-' || *cp == '+') && fillc == '0') {
                    --width;                    /* the sign before zero padding is not counted */
                    if ((*putc)(*cp++) == -1)
                        return -1;
                }
                for (; width-- > i; ++charcount)
                    if ((*putc)(fillc) == -1)
                        return -1;
            }
            for (k = 0; *cp && k < maxwidth; ++k)
                if ((*putc)(*cp++) == -1)
                    return -1;
            charcount += k;

            if (!rj) {
                for (; width-- > i; ++charcount)
                    if ((*putc)(' ') == -1)
                        return -1;
            }
            /* ORIGINAL BUG: a '%' (with flags) at the very end of fmt takes the NUL as its conversion and the loop
             * goes on reading past the terminator. Not used by the game; here the padding is done and formatting
             * stops. (fmt[-1] is the conversion character: c may be the %c argument by now.) */
            if (fmt[-1] == 0)
                break;
        } else {
            if ((*putc)(c) == -1)
                return -1;
            ++charcount;
        }
    }
    return charcount;
}

/* 0x9a462a atan — mathtrans SPAtan (LVO -0x1e via FfpCallMathTrans). */
FFP Aztec_atan(FFP x)
{
    return SPAtan(x);
}

/* 0x9a4632 ftoa(value, buf, prec, type) — float to text for %e (type 0), %f (1), %g (2). Every step is the
 * binary's FFP call (FfpTst/Neg/Cmp/Mul/Div/Add/Fix/Flt/Sub) on the DATA constants. The game never prints floats. */
void Aztec_ftoa(FFP number, char *buffer, short maxwidth, short flag)
{
    short i;
    short exp, digit, decpos, ndig;

    ndig = (short)(maxwidth + 1);
    exp = 0;
    if (FfpTst(number) < 0) {                   /* number < 0.0 */
        number = FfpNeg(number);
        *buffer++ = '-';
    }
    if (FfpTst(number) > 0) {                   /* number > 0.0 */
        while (FfpCmp(number, FTOA_ROUND[0]) < 0) {   /* number < 1.0 */
            number = FfpMul(number, FTOA_TEN);
            --exp;
        }
        while (FfpCmp(number, FTOA_TEN) >= 0) {
            number = FfpDiv(number, FTOA_TEN);
            ++exp;
        }
    }

    if (flag == 2) {                            /* 'g' format */
        ndig = maxwidth;
        if (exp < -4 || exp > maxwidth)
            flag = 0;                           /* switch to 'e' format */
    } else if (flag == 1)                       /* 'f' format */
        ndig += exp;

    if (ndig >= 0) {
        if (FfpCmp(number = FfpAdd(number, FTOA_ROUND[ndig > MAXDIGITS ? MAXDIGITS : ndig]), FTOA_TEN) >= 0) {
            number = FTOA_ROUND[0];             /* 1.0 */
            ++exp;
            if (flag)
                ++ndig;
        }
    }

    if (flag) {
        if (exp < 0) {
            *buffer++ = '0';
            *buffer++ = '.';
            i = (short)(-exp - 1);
            if (ndig <= 0)
                i = maxwidth;
            while (i--)
                *buffer++ = '0';
            decpos = 0;
        } else {
            decpos = (short)(exp + 1);
        }
    } else {
        decpos = 1;
    }

    if (ndig > 0) {
        for (i = 0;; ++i) {
            if (i < MAXDIGITS) {
                digit = (short)FfpFix(number);
                *buffer++ = (char)(digit + '0');
                number = FfpMul(FfpSub(number, FfpFlt((long)digit)), FTOA_TEN);
            } else
                *buffer++ = '0';
            if (--ndig == 0)
                break;
            if (decpos && --decpos == 0)
                *buffer++ = '.';
        }
    }

    if (!flag) {
        *buffer++ = 'e';
        if (exp < 0) {
            exp = (short)-exp;
            *buffer++ = '-';
        } else
            *buffer++ = '+';
        if (exp >= 100) {
            *buffer++ = (char)(exp / 100 + '0');
            exp %= 100;
        }
        *buffer++ = (char)(exp / 10 + '0');
        *buffer++ = (char)(exp % 10 + '0');
    }
    *buffer = 0;
}

/* The FFP thunks: register order (d0, d1), the order an Aztec caller loads them
 * (`move.l X,D1; move.l Y,D0; jsr FfpSub` -> FfpSub(Y, X) = Y - X).
 * was: jsr (mathBase, LVO) through FfpCallMathLib. */

/* 0x9a488e FfpAdd — D0 + D1 (mathffp LVO -0x42). */
FFP FfpAdd(FFP a, FFP b) { return SPAdd(a, b); }
/* 0x9a4898 FfpCmp — compares D0 with D1 (LVO -0x2a); returns the CCR sense: -1 (D0 < D1), 0, +1 (D0 > D1). */
long FfpCmp(FFP a, FFP b) { return SPCmp(a, b); }
/* 0x9a48a2 FfpNeg — -D0 (LVO -0x3c). */
FFP FfpNeg(FFP a) { return SPNeg(a); }
/* 0x9a48ac FfpTst — sign of D1 (LVO -0x30; callers load the value into D1): -1 / 0 / +1. */
long FfpTst(FFP a) { return SPTst(a); }
/* 0x9a48b6 FfpFix — float -> long, truncating, saturating (LVO -0x1e). */
long FfpFix(FFP a) { return SPFix(a); }
/* 0x9a48c0 FfpSub — D0 - D1 (LVO -0x48). */
FFP FfpSub(FFP a, FFP b) { return SPSub(a, b); }
/* 0x9a48ca FfpDiv — D0 / D1 (LVO -0x54). Division by 0 traps (abort). */
FFP FfpDiv(FFP a, FFP b) { return SPDiv(a, b); }
/* 0x9a48d4 FfpFlt — long -> float (LVO -0x24). */
FFP FfpFlt(long i) { return SPFlt(i); }
/* 0x9a48de FfpMul — D0 * D1 (LVO -0x4e). */
FFP FfpMul(FFP a, FFP b) { return SPMul(a, b); }

/* 0x9a48e8 FfpCallMathLib — opens mathffp.library on first use (mathBase 0x9a89f2; prints an error and exits if
 * it fails) and jumps to the LVO pushed by the thunk.
 * was: exec_OpenLibrary("mathffp.library", 0) + jsr (mathBase, LVO). The library is the model above. */

/* 0x9a4958 sqrt — mathtrans SPSqrt (LVO -0x60). A negative argument gives sqrt(|x|). */
FFP Aztec_sqrt(FFP x)
{
    return SPSqrt(x);
}

/* 0x9a4960 FfpCallMathTrans — opens mathtrans.library on first use ("No MathTrans Library!!" and exit on
 * failure), loads D0/D1 from the stack and jumps to the LVO pushed by atan/sqrt.
 * was: exec_OpenLibrary("mathtrans.library", 0) + jsr (mathTransBase, LVO). */

/* 0x9a4a42 rand (pseudorandom_generate) — seed = seed * 0x41c64e6d + 0x3039 (mod 2^32, _mulu32);
 * returns (seed >> 16) & 0x7fff. */
short Aztec_rand(void)
{
    randSeed = randSeed * 0x41c64e6dUL + 0x3039;
    return (short)((unsigned short)(randSeed >> 16) & 0x7fff);
}

/* 0x9a4a76 srand(unsigned short seed) — seed zero-extended from 16 bits. */
void Aztec_srand(unsigned short seed)
{
    randSeed = seed;
}

/* 0x9a4f28 movmem(src, dst, n) — overlap-safe copy of n bytes: backwards when dst is above src. */
void movmem(const void *src, void *dst, unsigned short n)
{
    const char *s = src;
    char *d = dst;

    if ((uintptr_t)d == (uintptr_t)s)
        return;
    if ((uintptr_t)d > (uintptr_t)s) {
        s += n;
        d += n;
        while (n--)
            *--d = *--s;
    } else {
        while (n--)
            *d++ = *s++;
    }
}
