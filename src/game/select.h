/* select.h: the select functions of the game, in address order. */
#ifndef NW_SELECT_H
#define NW_SELECT_H

#include "globals.h"

/* 0x9902c6 User_SelectMovement — the human turn on the select screen; returns 0 (turn done), 1 (restart) or 2 (quit). */
short User_SelectMovement(void);

#endif
