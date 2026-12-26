/* attacks.h: the attacks functions of the game, in address order. */
#ifndef NW_ATTACKS_H
#define NW_ATTACKS_H

#include "globals.h"

/* 0x9a0218 StatusBar_Clear — fill the status-bar strip (x 1..318, y 190..198) with pen 14 */
void StatusBar_Clear(void);
/* 0x9a0276 StatusBar_Print — clear the status-bar strip and print one line of text in pen 10 at (4, 197) */
void StatusBar_Print(char *text);
/* 0x9a032a Direction_Toward — MoveDir (1..8, 0 = same point) of the step from (x1, y1) toward (x2, y2) */
short Direction_Toward(short x1, short y1, short x2, short y2);
/* 0x9a03fa Attack_BomberStrike — action 1: a bomber flies from the home base to the target city and back */
void Attack_BomberStrike(short player, short frame);
/* 0x9a0914 Attack_DeployBomber — action 4: a bomber circles an octagon above the home base */
void Attack_DeployBomber(short player, short frame);
/* 0x9a0ba2 Attack_Propaganda — action 3: animated propaganda icon at the home base; resolves at frame 400 */
void Attack_Propaganda(short player, short frame);
/* 0x9a0eb8 Event_Meltdown — action 15: 32×32 meltdown animation at the home base; resolves when the image passes 299 */
void Event_Meltdown(short player, short frame);
/* 0x9a11b8 Action_BuildWeapons — action 6: factory animation at the home base (no resolution) */
void Action_BuildWeapons(short player, short frame);
/* 0x9a1494 Attack_MissileFlight — action 2: a missile flies an arc from the home base to the target city
   (mode 1 restarts the flight every frame and draws a 16×16 sprite) */
void Attack_MissileFlight(short player, short frame, short mode);
/* 0x9a1b40 Event_SixteenTonWeight — action 12: a weight falls (accelerating) onto the player's first populated city */
void Event_SixteenTonWeight(short player, short frame);
/* 0x9a1e66 Event_SpaceAliensLand — action 16: a saucer comes down from the top of the map to the home base */
void Event_SpaceAliensLand(short player, short frame);
/* 0x9a2f34 Palette_FadeInToGame — raise every color one step per component per pass until currentPalette == GAME_PALETTE */
void Palette_FadeInToGame(void);

#endif
