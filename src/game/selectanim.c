/*
 * selectanim.c: Select_AnimationTick, the per-frame animator of the human player's action selection screen
 * (weapon scenes in the centre window, the viewer arrow, the target crosshair, the action markers and the four
 * leader portraits).
 *
 * User_SelectMovement installs the interrupt server VBlank_SignalMainTask, which signals the main task once per
 * frame while animFrameRequest != 0; the task exception (Anim_AltExceptionTrampoline) then calls this function.
 * It does not test or clear animFrameRequest itself.
 *
 * Sprite slots on this screen: 0 crosshair (save slot 0), 1 and 2 looping action markers, 3 the bomber scene,
 * 4 the warhead / missile / defence scene (spriteFrame[4] = SCENE_*), 5..8 the leader portraits, 9 the red arrow
 * by the viewed country's hatred number. Every weapon scene saves its background in save slot 2.
 */
#include "globals.h"
#include "data.h"
#include "constants.h"
#include "selectanim.h"
#include "core.h"
#include "../engine/aztec.h"

/* 0x993764 Select_AnimationTick — per-frame animator of the select screen: weapon scenes, viewer arrow, crosshair,
   markers, leader portraits */
void Select_AnimationTick(void)
{
    short first;
    short step;

    /* was: SaveRegsGetA4(); animExecBasePtr = 4; animExecBase = *(ExecBase **)4;
       animSavedSigWait = animExecBase->ThisTask->tc_SigWait; OwnBlitter(); Forbid() */

    /* Defence scene: the defence system swings through poses 0..6 (DEFENCE_ANIM_FRAMES, big sheet), one every
       11 frames, over a blank night-sky panel. */
    if (spriteFrame[4] == SCENE_DEFENSE) {
        if (weaponSceneState == 0) {
            sceneRevealHeight = 0;
            spriteFrameTimer[4] = 10;
            weaponSceneState = 1;
            sceneFrame = 0;
            sceneFrameDir = 1;
            sceneX = DEFENCE_ANIM_X[0] - 1;
            sceneY = 0x49;
            spritePrevScreenOffset[4] = (sceneX >> 3) + 0xb68;
            /* the first pose is drawn 64 x 64, not DEFENCE_ANIM_WIDTHS[0] x 61 like the later ones */
            Blit_DrawMasked(SPRITE_OFFSETS[DEFENCE_ANIM_FRAMES[0]], spritePrevScreenOffset[4], sceneX,
                            0x40, 0x40, 0x40, SHEET_BIG_TILES);
        } else if (weaponSceneState == 1 && spriteFrameTimer[4]-- == 0) {
            spriteFrameTimer[4] = 10;
            sceneFrame = sceneFrameDir + sceneFrame;
            /* clear the 96 x 61 panel at (116, 74) with the blank cell 381, then draw the new pose */
            spritePrevScreenOffset[4] = 0xb9e;
            Blit_DrawMasked(SPRITE_OFFSETS[381], 0xb9e, 0x74, 0x60, 0x3d, 0x3d, SHEET_BIG_TILES);
            sceneX = DEFENCE_ANIM_X[sceneFrame] - 1;
            spritePrevScreenOffset[4] = (sceneX >> 3) + sceneY * 0x28;
            Blit_DrawMasked(SPRITE_OFFSETS[DEFENCE_ANIM_FRAMES[sceneFrame]], spritePrevScreenOffset[4], sceneX,
                            DEFENCE_ANIM_WIDTHS[sceneFrame], 0x3d, 0x3d, SHEET_BIG_TILES);
            if (sceneFrame == 6)
                sceneFrameDir = -1;
            if (sceneFrame == 0)
                sceneFrameDir = 1;
        }
    }

    /* The red arrow at the viewer's hatred number (slot 9, set by Players_DrawHatredNumbers): ping-pong
       0x140..0x147, a step every 3 frames; spriteLastFrame holds the direction. */
    if (spriteFrame[9] != 0) {
        Blit_DrawMasked16(SPRITE_OFFSETS[spriteFrame[9]], spritePrevScreenOffset[9], spritePrevShift[9]);
        if (spriteFrameTimer[9] == 0) {
            spriteFrame[9] = spriteLastFrame[9] + spriteFrame[9];
            if (spriteFrame[9] == FRAME_VIEWER_ARROW_FIRST)
                spriteLastFrame[9] = 1;
            if (spriteFrame[9] == FRAME_VIEWER_ARROW_LAST)
                spriteLastFrame[9] = -1;
            spriteFrameTimer[9] = 2;
        } else {
            spriteFrameTimer[9]--;
        }
    }

    /* The target crosshair (slot 0), over the background saved in save slot 0: ping-pong 0xe3..0xe8, a step
       every 2 frames. */
    if (spriteFrame[0] != 0) {
        Blit_DrawMasked16OverSaved(SPRITE_OFFSETS[spriteFrame[0]], spritePrevScreenOffset[0], spritePrevShift[0], 0,
                                   SHEET_SMALL_TILES);
        if (spriteFrameTimer[0] == 0) {
            spriteFrame[0] = spriteLastFrame[0] + spriteFrame[0];
            if (spriteFrame[0] == FRAME_CROSSHAIR_FIRST)
                spriteLastFrame[0] = 1;
            if (spriteFrame[0] == FRAME_CROSSHAIR_LAST)
                spriteLastFrame[0] = -1;
            spriteFrameTimer[0] = 1;
        } else {
            spriteFrameTimer[0]--;
        }
    }

    /* The action marker (slot 1, set by CenterWindow_StartActionAnim): loops spriteLoopFrame..spriteLastFrame. */
    if (spriteFrame[1] != 0) {
        Blit_DrawMasked16OverSaved(SPRITE_OFFSETS[spriteFrame[1]], spritePrevScreenOffset[1], spritePrevShift[1], 1,
                                   spritePrevSheet[1]);
        spriteFrameTimer[1]--;
        if (spriteFrameTimer[1] == 0) {
            spriteFrameTimer[1] = spriteFramePeriod[1];
            spriteFrame[1]++;
            if (spriteLastFrame[1] < spriteFrame[1])
                spriteFrame[1] = spriteLoopFrame[1];
        }
    }

    /* A second looping marker (slot 2), always the small sheet. */
    if (spriteFrame[2] != 0) {
        Blit_DrawMasked16OverSaved(SPRITE_OFFSETS[spriteFrame[2]], spritePrevScreenOffset[2], spritePrevShift[2], 2,
                                   SHEET_SMALL_TILES);
        spriteFrameTimer[2]--;
        if (spriteFrameTimer[2] == 0) {
            spriteFrameTimer[2] = spriteFramePeriod[2];
            spriteFrame[2]++;
            if (spriteLastFrame[2] < spriteFrame[2])
                spriteFrame[2] = spriteLoopFrame[2];
        }
    }

    /* Bomber scene (spriteFrame[3] != 0): the bomber (CELL32 0..6, big sheet) rises diagonally out of its hangar,
       revealed line by line, turns to face right, waits, then accelerates off to the right. */
    if (spriteFrame[3] != 0) {
        switch (weaponSceneState) {
        case 0:
            sceneRevealHeight = 0;
            spriteFrameTimer[3] = 5;
            sceneX = 0xa0;
            sceneY = 0x8b;
            weaponSceneState = 1;
            sceneFrame = 0;
            spritePrevScreenOffset[3] = 0x15cc;
            Blit_SaveRect(0x15cc, 2, 0x20, 0x20);
            break;
        case 1:                                         /* climb, one pixel diagonally every 6 frames */
            if (spriteFrameTimer[3]-- == 0) {
                spriteFrameTimer[3] = 5;
                if (sceneRevealHeight != 0)
                    Blit_RestoreRect(spritePrevScreenOffset[3], 2, 0x20, sceneRevealHeight);
                sceneX--;
                sceneY--;
                if (sceneX == 0x5c) {
                    weaponSceneState = 2;
                    spriteFrameTimer[3] = 0xb;
                }
                spritePrevScreenOffset[3] = (sceneX >> 3) + sceneY * 0x28;
                if (sceneRevealHeight < 0x20)
                    sceneRevealHeight++;
                Blit_SaveRect(spritePrevScreenOffset[3], 2, 0x20, sceneRevealHeight);
                Blit_DrawMasked(CELL32_OFFSETS[sceneFrame], spritePrevScreenOffset[3], sceneX, 0x20, 0x20,
                                sceneRevealHeight, SHEET_BIG_TILES);
            }
            break;
        case 2:                                         /* turn: a frame every 12 frames */
            if (spriteFrameTimer[3]-- == 0) {
                spriteFrameTimer[3] = 0xb;
                Blit_RestoreRect(spritePrevScreenOffset[3], 2, 0x20, 0x20);
                sceneFrame++;
                if (sceneFrame == 6)
                    weaponSceneState = 3;
                spritePrevScreenOffset[3] = (sceneX >> 3) + sceneY * 0x28;
                Blit_SaveRect(spritePrevScreenOffset[3], 2, 0x20, 0x20);
                Blit_DrawMasked(CELL32_OFFSETS[sceneFrame], spritePrevScreenOffset[3], sceneX, 0x20, 0x20, 0x20,
                                SHEET_BIG_TILES);
            }
            break;
        case 3:
            spriteFrameTimer[3] = 0x14;
            weaponSceneState = 4;
            break;
        case 4:                                         /* wait 20 frames */
            spriteFrameTimer[3]--;
            if (spriteFrameTimer[3] == 0) {
                weaponSceneState = 5;
                spriteFrameTimer[3] = 1;
                sceneSpeed = 0x2c;
            }
            break;
        case 5:                                         /* fly off to the right, ever faster */
            if (spriteFrameTimer[3]-- == 0) {
                if (sceneSpeed < 1)
                    spriteFrameTimer[3] = 1;
                else
                    spriteFrameTimer[3] = sceneSpeed / 4;
                sceneSpeed--;
                /* was: a fifth argument 0 is pushed here (clr.w, lea 0xa); Blit_RestoreRect takes four */
                Blit_RestoreRect(spritePrevScreenOffset[3], 2, 0x20, 0x20);
                if (sceneSpeed < 0)
                    step = -sceneSpeed;
                else
                    step = 1;
                sceneX = step + sceneX;
                if (0xbf < sceneX)
                    weaponSceneState = 6;
                spritePrevScreenOffset[3] = (sceneX >> 3) + sceneY * 0x28;
                Blit_SaveRect(spritePrevScreenOffset[3], 2, 0x20, 0x20);
                Blit_DrawMasked(CELL32_OFFSETS[sceneFrame], spritePrevScreenOffset[3], sceneX, 0x20, 0x20, 0x20,
                                SHEET_BIG_TILES);
            }
            break;
        case 6:                                         /* gone: restore the background once; state 7 is idle */
            Blit_RestoreRect(spritePrevScreenOffset[3], 2, 0x20, 0x20);
            weaponSceneState = 7;
            break;
        }
    }

    /* Warhead scene: a hand (CELL32 10, pressed 13, big sheet) rises over the silo one line per frame, presses
       once, and sinks back. The whole 96 x 64 area is saved at sceneSaveOffset and restored before every redraw. */
    if (spriteFrame[4] == SCENE_WARHEAD) {
        switch (weaponSceneState) {
        case 0:
            sceneRevealHeight = 0;
            spriteFrameTimer[4] = 0;
            sceneX = 100;
            sceneY = 0x89;
            weaponSceneState = 1;
            sceneFrame = 10;
            spritePrevScreenOffset[4] = 0x1574;
            sceneSaveOffset = 0xb74;
            Blit_SaveRect(0xb74, 2, 0x60, 0x40);
            break;
        case 1:                                         /* rise until y == 73 */
            if (spriteFrameTimer[4]-- == 0) {
                spriteFrameTimer[4] = 0;
                Blit_RestoreRect(sceneSaveOffset, 2, 0x60, 0x40);
                sceneY--;
                if (sceneY == 0x49) {
                    weaponSceneState = 2;
                    spriteFrameTimer[4] = 0xb;
                }
                spritePrevScreenOffset[4] = (sceneX >> 3) + sceneY * 0x28;
                Blit_DrawMasked(CELL32_OFFSETS[sceneFrame], spritePrevScreenOffset[4], sceneX, 0x60, 0x40,
                                sceneRevealHeight, SHEET_BIG_TILES);
                if (sceneRevealHeight < 0x40)
                    sceneRevealHeight++;
            }
            break;
        case 2:                                         /* after 12 frames show the press once, held 17 frames */
            sceneFrame = 0xd;                           /* QUIRK: set on every frame of the wait */
            if (spriteFrameTimer[4]-- == 0) {
                spriteFrameTimer[4] = 0;
                Blit_RestoreRect(sceneSaveOffset, 2, 0x60, 0x40);
                spritePrevScreenOffset[4] = (sceneX >> 3) + sceneY * 0x28;
                Blit_DrawMasked(CELL32_OFFSETS[sceneFrame], spritePrevScreenOffset[4], sceneX, 0x60, 0x40,
                                sceneRevealHeight, SHEET_BIG_TILES);
                spriteFrameTimer[4] = 0x10;
                weaponSceneState = 3;
                sceneFrame = 10;
            }
            break;
        case 3:                                         /* sink back one line per frame */
            if (spriteFrameTimer[4]-- == 0) {
                spriteFrameTimer[4] = 0;
                Blit_RestoreRect(sceneSaveOffset, 2, 0x60, 0x40);
                if (sceneRevealHeight == 0) {
                    weaponSceneState = 4;
                    spriteFrameTimer[4] = 0xb;          /* never read: state 4 is idle */
                }
                spritePrevScreenOffset[4] = (sceneX >> 3) + sceneY * 0x28;
                Blit_DrawMasked(CELL32_OFFSETS[sceneFrame], spritePrevScreenOffset[4], sceneX, 0x60, 0x40,
                                sceneRevealHeight, SHEET_BIG_TILES);
                sceneY++;
                if (sceneRevealHeight != 0)
                    sceneRevealHeight--;
            }
            break;
        }
    }

    /* Missile scene: nothing is restored, each strip is drawn over the previous one. The silo hatch opens with
       64x16 strips 0x78, 0x7c, 0x80, 0x90, 0x94 (big sheet, one every 6 frames; QUIRK: 0x8c is never drawn),
       then the 64x32 launch smoke cells CELL32 0x2a, 0x2c, 0x34, 0x36 loop, one every 7 frames. */
    if (spriteFrame[4] == SCENE_MISSILE) {
        if (weaponSceneState == 0) {
            sceneRevealHeight = 0;
            spriteFrameTimer[4] = 5;
            sceneX = 0x6e;
            sceneY = 0x74;
            weaponSceneState = 1;
            sceneFrame = 0x78;
            spritePrevScreenOffset[4] = 0x122d;
            Blit_DrawMasked(SPRITE_OFFSETS[0x78], 0x122d, 0x6e, 0x40, 0x10, 0x10, SHEET_BIG_TILES);
        } else if (weaponSceneState == 1) {
            if (spriteFrameTimer[4]-- == 0) {
                spriteFrameTimer[4] = 5;
                sceneFrame += 4;
                spritePrevScreenOffset[4] = (sceneX >> 3) + sceneY * 0x28;
                Blit_DrawMasked(SPRITE_OFFSETS[sceneFrame], spritePrevScreenOffset[4], sceneX, 0x40, 0x10, 0x10,
                                SHEET_BIG_TILES);
                if (sceneFrame == 0x80)
                    sceneFrame = 0x8c;
                if (sceneFrame == 0x94) {
                    weaponSceneState = 2;
                    spriteFrameTimer[4] = 5;
                    sceneFrame = 0x28;                  /* pre-incremented by 2 before each draw */
                    sceneX = 0x88;
                    sceneY = 99;
                    spritePrevScreenOffset[4] = 0xf89;
                }
            }
        } else if (weaponSceneState == 2 && spriteFrameTimer[4]-- == 0) {
            spriteFrameTimer[4] = 6;
            sceneFrame += 2;
            spritePrevScreenOffset[4] = (sceneX >> 3) + sceneY * 0x28;
            Blit_DrawMasked(CELL32_OFFSETS[sceneFrame], spritePrevScreenOffset[4], sceneX, 0x40, 0x20, 0x20,
                            SHEET_BIG_TILES);
            if (sceneFrame == 0x2c)
                sceneFrame = 0x32;
            if (0x35 < sceneFrame) {
                spriteFrameTimer[4] = 6;
                sceneFrame = 0x28;
            }
        }
    }

    /* Leader portraits (slots 5..8, set by Leaders_UpdateFaces; CELL32 cells of the small sheet):
       spriteFramePeriod = direction (+1/-1), spriteLoopFrame = end pose, spriteLastFrame = start pose. A step every
       13 frames; the end pose is held rand()%150 + rand()%150 + 2 frames, the start pose 12. The loop counter is
       the global leaderSlotIndex. */
    leaderSlotIndex = 5;
    do {
        if (spriteFrame[leaderSlotIndex] != -1) {
            Blit_DrawMasked(CELL32_OFFSETS[spriteFrame[leaderSlotIndex]], spritePrevScreenOffset[leaderSlotIndex],
                            spritePrevShift[leaderSlotIndex], 0x20, 0x20, 0x20, SHEET_SMALL_TILES);
            if (spriteFrameTimer[leaderSlotIndex] == 0) {
                spriteFrame[leaderSlotIndex] = spriteFramePeriod[leaderSlotIndex] + spriteFrame[leaderSlotIndex];
                spriteFrameTimer[leaderSlotIndex] = 0xc;
                if (spriteFrame[leaderSlotIndex] == spriteLoopFrame[leaderSlotIndex]) {
                    if (spriteFramePeriod[leaderSlotIndex] == 1)
                        spriteFramePeriod[leaderSlotIndex] = -1;
                    else if (spriteFramePeriod[leaderSlotIndex] == -1)
                        spriteFramePeriod[leaderSlotIndex] = 1;
                    first = rand() % 0x96;               /* the first rand() call */
                    spriteFrameTimer[leaderSlotIndex] = rand() % 0x96 + first + 2;
                }
                if (spriteFrame[leaderSlotIndex] == spriteLastFrame[leaderSlotIndex]) {
                    if (spriteFramePeriod[leaderSlotIndex] == 1)
                        spriteFramePeriod[leaderSlotIndex] = -1;
                    else if (spriteFramePeriod[leaderSlotIndex] == -1)
                        spriteFramePeriod[leaderSlotIndex] = 1;
                    spriteFrameTimer[leaderSlotIndex] = 0xc;
                }
            } else {
                spriteFrameTimer[leaderSlotIndex]--;
            }
        }
        leaderSlotIndex++;
    } while (leaderSlotIndex < 9);

    /* was: DisownBlitter(); animExecBase->ThisTask->tc_SigWait = animSavedSigWait; Permit(); RestoreRegs() */
}
