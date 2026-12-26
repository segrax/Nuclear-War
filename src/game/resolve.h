/* resolve.h: the resolve functions of the game, in address order. */
#ifndef NW_RESOLVE_H
#define NW_RESOLVE_H

#include "globals.h"

/* 0x98c3d8 Map_ShowMovements — animate and resolve every player's move of the turn; returns 1 if aborted (demo click) */
short Map_ShowMovements(void);

#endif
