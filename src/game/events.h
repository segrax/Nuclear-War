/* events.h: the events functions of the game, in address order. */
#ifndef NW_EVENTS_H
#define NW_EVENTS_H

#include "globals.h"

/* 0x99ab50 Move_StepInDirection — move a point 1 pixel in a MoveDir (switch at 0x99abb4), through x and y */
void Move_StepInDirection(short *x, short *y, short dir);
/* 0x99abdc Event_Defectors — action 8: a walking group goes from the leader to the target player's city */
void Event_Defectors(short player, short frame);
/* 0x99ae8e Event_HumanCatapult — action 0xe: a catapult at the leader throws people to the target city */
void Event_HumanCatapult(short player, short frame);
/* 0x99b386 Event_CowCatapult — action 0xd: the catapult throws a cow at the target city */
void Event_CowCatapult(short player, short frame);
/* 0x99b8e2 Event_StorkBabyBoom — action 9: a stork flies in from the screen edge and drops a bundle on the city */
void Event_StorkBabyBoom(short player, short frame);
/* 0x99be8c Event_L5ColonyLaunch — action 0xb: the player's first living city lifts off into space */
void Event_L5ColonyLaunch(short player, short frame);
/* 0x99c388 Event_Earthquake — action 0x56: a crack opens under the player's city and the city sinks into it */
void Event_Earthquake(short player, short frame);
/* 0x99c812 Anim_MissileReady — action 2: silo doors open at the leader and a missile rises out */
void Anim_MissileReady(short player, short frame);
/* 0x99cb6c Anim_DefenseDeploy — action 7: the defense icon at the leader pulses through frames 0x35..0x3b */
void Anim_DefenseDeploy(short player, short frame);
/* 0x99ce22 Gfx_FlipFrameHorizontal — mirror a 16- or 32-pixel-wide frame of the small-tiles sheet in place
   (5 planes + mask) */
void Gfx_FlipFrameHorizontal(short sheetOffset, short width, short height);
/* 0x99cf2e Synth_PlayBuffer — play the synthBuffer waveform on the shared audio request (stops the previous sound) */
void Synth_PlayBuffer(short cycles, short period, short volume);
/* 0x99cf70 Synth_PlayClick — build a 506-byte triangle ping and play it at period 700 + periodAdd */
void Synth_PlayClick(short periodAdd);
/* 0x99d008 Synth_PlayTriangleUnused — same 506-byte ping at period 900, volume 32 (no callers) */
void Synth_PlayTriangleUnused(void);
/* 0x99d09a Synth_PlayNoiseBurst — 128 bytes of decaying noise (the typing click); level 0 or 1 sets pitch/volume */
void Synth_PlayNoiseBurst(short level);
/* 0x99d17a EndGame_LeaderBounce — the winning leader jumps up and down four times behind the podium */
void EndGame_LeaderBounce(short player);
/* 0x99d586 Palette_SlowFadeIn — raise each colour nibble by 1 toward target every 8 frames until equal */
void Palette_SlowFadeIn(unsigned short *targetColors);
/* 0x99d700 Palette_SlowFadeOut — copy `from` to currentPalette, then lower every nibble by 1 each 8 frames to black */
void Palette_SlowFadeOut(unsigned short *startColors);

#endif
