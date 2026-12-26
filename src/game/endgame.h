/* endgame.h: the endgame functions of the game, in address order. */
#ifndef NW_ENDGAME_H
#define NW_ENDGAME_H

#include "globals.h"

/* 0x99d84a HighScores_ShowHallOfFame — print the Hall of Fame table (JAM1, over the current picture) */
void HighScores_ShowHallOfFame(void);
/* 0x99da60 EndGame_FindLastSurvivor — the highest-numbered player with a living city, or -1 if none */
short EndGame_FindLastSurvivor(void);
/* 0x99da98 EndGame_ComputeFinalScore — score = population left + 25 per living city after the first; sets *citiesLeft, *popLeft */
short EndGame_ComputeFinalScore(short player, short *citiesLeft, short *popLeft);
/* 0x99db24 HighScores_EnterName — let the human type a name (up to 10 chars) into Hall of Fame row `row` */
void HighScores_EnterName(short row);
/* 0x99def6 HighScores_Load — read the 10 high-score records from "Nuclear War 2:HighScores" if it exists */
void HighScores_Load(void);
/* 0x99dfe8 HighScores_Save — write the 10 high-score records to "Nuclear War 2:HighScores" */
void HighScores_Save(void);
/* 0x99e0da HighScores_Insert — put a score into the table, let the human type a name (a computer gets its first word), save */
void HighScores_Insert(short player, short score, short popLeft, short cities);
/* 0x99e2a6 EndGame_Main — the end picture, the Hall of Fame, then wait for Restart Game (ENDGAME_RESTART) or Quit (ENDGAME_QUIT) */
short EndGame_Main(void);

#endif
