/* messages.h: the messages functions of the game, in address order. */
#ifndef NW_MESSAGES_H
#define NW_MESSAGES_H

#include "globals.h"

/* 0x997912 MessageWindow_Add — print text as a new line of the message window (scrolls first) */
void MessageWindow_Add(const char *text);
/* 0x997924 MessageWindow_Append — continue the current message line without scrolling */
void MessageWindow_Append(const char *text);
/* 0x997938 MessageWindow_Print — typewriter output into the message window, one character per frame */
void MessageWindow_Print(const char *text, short continueLine);
/* 0x997c1e Players_DrawHatredNumbers — 2-digit hatred of each living computer leader toward `viewer` by its face icon */
void Players_DrawHatredNumbers(short viewer);
/* 0x997eea CenterWindow_Close — 40-frame shutter wipe restoring the clean background into the centre window */
void CenterWindow_Close(void);
/* 0x998078 CenterWindow_Open — 40-frame iris wipe opening `src` (srcX, srcY, 124x80) in the centre window */
void CenterWindow_Open(Bitmap *src, short srcX, short srcY);
/* 0x99825e CenterWindow_StartActionAnim — set up sprite slot 1 with the animation of players[player].action */
void CenterWindow_StartActionAnim(short player);
/* 0x9987de Players_DrawFaceIcons — the 16x16 face icon of each living computer leader in the screen corners */
void Players_DrawFaceIcons(short viewer);
/* 0x998928 Blit_SelectTargetPlanes — choose the bitmap the core masked-blit helpers draw into */
void Blit_SelectTargetPlanes(void);
/* 0x998974 Display_ShowBackgroundBitMap — show backgroundBitMap and point the text pen at it (no callers) */
void Display_ShowBackgroundBitMap(void);
/* 0x9989e8 Leader_ShowSpeechBubble — erase all bubbles, then draw `fmt` in a bubble by leader `speaker` */
void Leader_ShowSpeechBubble(short speaker, const char *fmt);
/* 0x998f64 Leader_EraseSpeechBubbles — restore the background under every shown speech bubble */
void Leader_EraseSpeechBubbles(short ignored);
/* 0x999052 Leader_SayRandomTaunt — the leader who just acted says a random taunt */
void Leader_SayRandomTaunt(void);
/* 0x9990da Leader_SayEventLine — player's leader says line `lineNo` (1..107) when the human looks at its territory */
void Leader_SayEventLine(short player, short lineNo);

#endif
