/*
 * aztec.h: included LAST by game and intro sources (after the C library headers) so the original names
 * call the Aztec versions the binary was linked with: sprintf, rand, srand, sqrt, atan, ftoa, format.
 * Engine and platform code never include this file.
 */
#ifndef NW_AZTEC_H
#define NW_AZTEC_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "runtime.h"

#undef sprintf
#undef rand
#undef srand
#undef sqrt
#undef atan
#define sprintf Aztec_sprintf
#define rand    Aztec_rand
#define srand   Aztec_srand
#define sqrt    Aztec_sqrt
#define atan    Aztec_atan
#define ftoa    Aztec_ftoa
#define format  Aztec_format

#endif
