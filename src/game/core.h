/* core.h: the core functions of the game, in address order. */
#ifndef NW_CORE_H
#define NW_CORE_H

#include "globals.h"

/* 0x989b56 Game_CleanupAndExit — stop the sound, free everything, close the screen and exit (msg is unused). */
void Game_CleanupAndExit(char *msg);
/* 0x98a092 Game_Loop — start-up, then the opponent menu → turns → end-game cycle until the player quits. */
void Game_Loop(void);
/* 0x98a542 Blit_InitPlanePointers — the background planes are the background memory, the display planes the screen's. */
void Blit_InitPlanePointers(void);
/* 0x98a59a Blit_SaveRect — copy the target rectangle at screenOff ((width>>4)+1 words × height) into save slot `slot`. */
void Blit_SaveRect(short screenOff, short slot, short width, short height);
/* 0x98a7a2 Blit_SaveRect32x16 — Blit_SaveRect for a fixed 2-word × 16-row rectangle (modulo 0x24). */
void Blit_SaveRect32x16(short screenOff, short slot);
/* 0x98a986 Blit_RestoreRect — copy save slot `slot` back to the target rectangle at screenOff. */
void Blit_RestoreRect(short screenOff, short slot, short width, short height);
/* 0x98ab8e Blit_RestoreRect32x16 — Blit_RestoreRect for the fixed 2-word × 16-row rectangle. */
void Blit_RestoreRect32x16(short screenOff, short slot);
/* 0x98ad7a Blit_CopySheetRect — copy a sheet rectangle (no mask) shifted by xShift into the target at dstOff. */
void Blit_CopySheetRect(short srcOff, short dstOff, short xShift, short width, short unused, short height, short sheet);
/* 0x98b05a Blit_DrawMaskedOverBackground — draw a masked sheet image at dstOff; outside the mask, the background shows. */
void Blit_DrawMaskedOverBackground(short srcOff, short dstOff, short xShift, short width, short unused, short height, short sheet);
/* 0x98b3f6 Blit_DrawMasked — draw a masked sheet image (cookie cut) into the target at dstOff. */
void Blit_DrawMasked(short srcOff, short dstOff, short xShift, short width, short unused, short height, short sheet);
/* 0x98b756 Blit_DrawMasked16 — draw a masked 16×16 small-tiles image into the target at dstOff. */
void Blit_DrawMasked16(short srcOff, short dstOff, short xShift);
/* 0x98b9dc Blit_DrawMasked16OverSaved — draw a masked 16×16 image over the 32×16 saved rectangle of `slot`. */
void Blit_DrawMasked16OverSaved(short srcOff, short dstOff, short xShift, short slot, short sheet);
/* 0x98bd2e Anim_ExceptionHandler — one animation frame: erase, city redraw, save, draw, advance; returns the mask. */
unsigned long Anim_ExceptionHandler(unsigned long sigMask);
/* 0x98c2ce Anim_CopperServer — interrupt server: signal the main task when a frame is requested; count frames. */
long Anim_CopperServer(void);
/* 0x98c2fe Anim_InstallInterrupt — set the exception code for the server and add it as the frame interrupt server. */
void Anim_InstallInterrupt(long (*serverCode)(void));
/* 0x98c38a Anim_RemoveInterrupt — stop frame requests, let the last frames run, remove the server. */
void Anim_RemoveInterrupt(void);
/* 0x99374e Anim_IsExceptSignalFree — 1 when no exception signal is allocated. */
short Anim_IsExceptSignalFree(void);
/* 0x994390 VBlank_SignalMainTask — interrupt server: signal the main task when a frame is requested. */
long VBlank_SignalMainTask(void);
/* 0x99ef66 Display_ShowBuffer — flip: show one buffer (text goes there too), blit into the other. */
void Display_ShowBuffer(void);
/* 0x9a017c Display_SetDrawPlanesToShown_Unused — blit into the shown buffer (never called). */
void Display_SetDrawPlanesToShown_Unused(void);
/* 0x9a2b3c Anim_AltExceptionTrampoline — exception code for the VBlank server: one selection-screen animation tick. */
unsigned long Anim_AltExceptionTrampoline(unsigned long sigMask);

#endif
