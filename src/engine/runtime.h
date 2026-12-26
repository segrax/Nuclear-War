/*
 * runtime.h: the Aztec C runtime the game was linked with.
 *
 * Floating point: the game was compiled for Motorola Fast Floating Point (FFP). The compiler turned float
 * expressions into calls to FfpAdd/FfpMul/... (0x9a488e..) and the math functions into mathtrans.library calls.
 * The port keeps the values as their 32-bit FFP bit patterns (type FFP) and keeps those calls, bit-exact
 * (mantissa 24 bits, exponent excess-64, sign bit 7; 0 is all zero bits). Write the game's float code as the
 * call sequence the binary makes, e.g.   r = FfpAdd(FfpMul(a, b), FFP_ONE);
 *
 * Big-endian file data: peek / poke helpers.
 */
#ifndef NW_RUNTIME_H
#define NW_RUNTIME_H

#include <stdarg.h>

typedef unsigned long FFP;

_Static_assert(sizeof(long) == 4, "the port needs a 32-bit long (Aztec long, LLP64/ILP32)");
_Static_assert(sizeof(short) == 2, "the port needs a 16-bit short (Aztec int)");

#define FFP_ZERO 0x00000000UL
#define FFP_ONE  0x80000041UL
#define FFP_HALF 0x80000040UL
#define FFP_TWO  0x80000042UL

/* Compiler support (Aztec m.lib, 0x9a488e..): d0/d1 as in the binary. */
FFP  FfpAdd(FFP a, FFP b);      /* a + b */
FFP  FfpSub(FFP a, FFP b);      /* a - b */
FFP  FfpMul(FFP a, FFP b);
FFP  FfpDiv(FFP a, FFP b);      /* a / b */
long FfpCmp(FFP a, FFP b);      /* sign of a - b: -1, 0, 1 */
FFP  FfpNeg(FFP a);
long FfpTst(FFP a);             /* sign of a */
long FfpFix(FFP a);             /* truncate to integer */
FFP  FfpFlt(long i);
/* mathffp / mathtrans.library */
FFP  SPAbs(FFP a);
FFP  SPFloor(FFP a);
FFP  SPCeil(FFP a);
FFP  SPAtan(FFP a);
FFP  SPSqrt(FFP a);
FFP  SPSin(FFP a);
FFP  SPCos(FFP a);
/* Aztec libm wrappers sqrt() 0x9a4958 and atan() 0x9a462a (the pad argument dropped) */
FFP  Aztec_sqrt(FFP x);
FFP  Aztec_atan(FFP x);

/** Port helpers (not in the binary): exact conversions for constants / debugging. */
FFP    toFfp(double x);
double fromFfp(FFP f);

/* Aztec formatted output: format() 0x9a429c, FormatInteger 0x9a420e, ftoa 0x9a4632, sprintf 0x9a41c2.
 * Conversions as Aztec: %d %u %x %o %c %s, l modifier for long, width / '-' / '0' / precision.
 * %d without l is a 16-bit int (the argument is promoted; it is truncated to short as Aztec read 2 bytes).
 * %e %f %g take an FFP (unsigned long) argument. */
short Aztec_format(short (*putc)(short), const char *fmt, va_list args);
short Aztec_sprintf(char *buf, const char *fmt, ...);
void  Aztec_ftoa(FFP value, char *buf, short prec, short type);

/* Aztec rand() 0x9a4a.. (pseudorandom_generate, LCG) and srand() 0x9a4a76. */
extern unsigned long randSeed;
short Aztec_rand(void);
void  Aztec_srand(unsigned short seed);

/* Aztec string helpers whose behaviour differs from the C library, or that it lacks. */
void movmem(const void *src, void *dst, unsigned short n);   /* overlap-safe copy, src first */

/* Big-endian peek / poke into byte buffers. */
static inline unsigned char  peekU8(const unsigned char *b, long o)  { return b[o]; }
static inline signed char    peekS8(const unsigned char *b, long o)  { return (signed char)b[o]; }
static inline unsigned short peekU16(const unsigned char *b, long o) { return (unsigned short)(b[o] << 8 | b[o + 1]); }
static inline short          peekS16(const unsigned char *b, long o) { return (short)(b[o] << 8 | b[o + 1]); }
static inline unsigned long  peekU32(const unsigned char *b, long o)
{
    return (unsigned long)b[o] << 24 | (unsigned long)b[o + 1] << 16 | (unsigned long)b[o + 2] << 8 | b[o + 3];
}
static inline long peekS32(const unsigned char *b, long o) { return (long)peekU32(b, o); }
static inline void pokeU8(unsigned char *b, long o, unsigned v)  { b[o] = (unsigned char)v; }
static inline void pokeU16(unsigned char *b, long o, unsigned v) { b[o] = (unsigned char)(v >> 8); b[o + 1] = (unsigned char)v; }
static inline void pokeU32(unsigned char *b, long o, unsigned long v)
{
    b[o] = (unsigned char)(v >> 24); b[o + 1] = (unsigned char)(v >> 16); b[o + 2] = (unsigned char)(v >> 8); b[o + 3] = (unsigned char)v;
}

#endif
