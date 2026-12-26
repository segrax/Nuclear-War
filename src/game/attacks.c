/*
 * attacks.c: the status-bar line, the per-frame move handlers of the attacks and of some events (bomber strike,
 * bomber deployment, propaganda, meltdown, weapon building, missile flight, 16 ton weight, space aliens) and
 * the palette fade-in to the game colors (main 0x9a0218-0x9a2f34).
 *
 * Every move handler is called once per frame with frame = 0..799 (MOVE_FRAMES) and drives sprite slot 0 through
 * the moveSprite0* command block, which Map_ShowMovements copies into the slot. On frame 0 a handler sets up
 * the slot (position, size, sheet, save of the background under the sprite) and sets moveEffectCode, the effect
 * applied when the handler sets MOVE_ARRIVAL_BIT in moveSprite0X or shows FRAMECMD_IMPACT.
 */
#include <string.h>
#include "globals.h"
#include "data.h"
#include "constants.h"
#include "attacks.h"
#include "ai.h"
#include "core.h"
#include "events.h"
#include "missilearc.h"
#include "../engine/aztec.h"

/* 0x9a0218 StatusBar_Clear — fill the status-bar strip (x 1..318, y 190..198) with pen 14 */
void StatusBar_Clear(void)
{
    short pending;

    pending = animFrameRequest;
    animFrameRequest = 0;
    if (pending)
        waitFrames(1);   /* was: WaitTOF() */
    mainRastPort->fgPen = 14;   /* was: SetAPen(mainRastPort, 14) */
    /* was: Forbid() */
    fillRect(mainRastPort->bitmap, 1, STATUS_BAR_TOP, 318, 198, mainRastPort->fgPen);   /* was: RectFill */
    /* was: Permit() */
}

/* 0x9a0276 StatusBar_Print — clear the status-bar strip and print one line of text in pen 10 at (4, 197) */
void StatusBar_Print(char *text)
{
    short pending;

    pending = animFrameRequest;
    animFrameRequest = 0;
    if (pending)
        waitFrames(1);   /* was: WaitTOF() */
    mainRastPort->drawMode = JAM1;   /* was: SetDrMd(mainRastPort, 0) */
    mainRastPort->fgPen = 14;        /* was: SetAPen(mainRastPort, 14) */
    /* was: Forbid() */
    fillRect(mainRastPort->bitmap, 1, STATUS_BAR_TOP, 318, 198, mainRastPort->fgPen);   /* was: RectFill */
    penMoveTo(mainRastPort, 4, 197);   /* was: Move(mainRastPort, 4, 197) */
    mainRastPort->fgPen = 10;          /* was: SetAPen(mainRastPort, 10) */
    drawText(mainRastPort, text, (short)strlen(text));   /* was: Text() */
    /* was: Permit() */
}

/* 0x9a032a Direction_Toward — MoveDir (1..8, 0 = same point) of the step from (x1, y1) toward (x2, y2) */
short Direction_Toward(short x1, short y1, short x2, short y2)
{
    short direction;

    if (x1 == x2) {
        if (y1 < y2)
            direction = DIR_S;
        else
            direction = DIR_N;
    }
    if (y1 == y2) {
        if (x1 < x2)
            direction = DIR_E;
        else
            direction = DIR_W;
    }
    if (y1 < y2 && x1 < x2)
        direction = DIR_SE;
    if (y1 > y2 && x1 > x2)
        direction = DIR_NW;
    if (y1 > y2 && x1 < x2)
        direction = DIR_NE;
    if (y1 < y2 && x1 > x2)
        direction = DIR_SW;
    if (x1 == x2 && y1 == y2)
        direction = DIR_NONE;
    return direction;
}

/* 0x9a08aa */
static char STR_BomberMsg1[] = "%s Drops the Bomb on %s!";
/* 0x9a08c3 */
static char STR_BomberMsg2[] = "%s sends a warhead to %s!";
/* 0x9a08dd */
static char STR_BomberMsg3[] = "%s delivers death to %s!";
/* 0x9a08f6 */
static char STR_BomberMsg4[] = "%s rains flaming death on %s!";

/* 0x9a03fa Attack_BomberStrike — action 1: a bomber flies from the home base to the target city and back */
void Attack_BomberStrike(short player, short frame)
{
    short probe;     /* heading probed by the turn-direction search */
    short count;
    short message;

    if (frame == 0) {
        do {
            moveEffectCode = (short)(rand() % 6 + rand() % 6 + 2);   /* two dice 2..12, rerolled on 7 (the outcome code, types.h) */
        } while (moveEffectCode == 7);
        message = (short)(rand() % 4 + 1);
        switch (message) {
        case 1:
            sprintf(messageBuffer, STR_BomberMsg1, playerNames[player],
                    playerNames[players[player].actionTargetPlayer]);
            break;
        case 2:
            sprintf(messageBuffer, STR_BomberMsg2, playerNames[player],
                    playerNames[players[player].actionTargetPlayer]);
            break;
        case 3:
            sprintf(messageBuffer, STR_BomberMsg3, playerNames[player],
                    playerNames[players[player].actionTargetPlayer]);
            break;
        case 4:
            sprintf(messageBuffer, STR_BomberMsg4, playerNames[player],
                    playerNames[players[player].actionTargetPlayer]);
            break;
        }
        if (moveShowMessages)
            StatusBar_Print(messageBuffer);
        attackReturning = 0;
        attackTurnTimer = 8;
        attackHeading = DIR_E;
        attackDesiredHeading = DIR_E;
        attackX = LAUNCH_SITE_X[player];
        attackY = LAUNCH_SITE_Y[player];
        attackTargetX = players[players[player].actionTargetPlayer].cityX[players[player].actionTargetCity];
        attackTargetY = players[players[player].actionTargetPlayer].cityY[players[player].actionTargetCity];
        spriteStartY[0] = attackY;
        spritePrevShift[0] = attackX;
        spritePrev2Shift[0] = attackX;
        spritePrevScreenOffset[0] = spritePrev2ScreenOffset[0] = spriteScreenOffset[0] = screenOffset(attackX, attackY);
        moveSpriteImpactDone[0] = 0;
        attackStepTimer = 1;
    }
    if (frame < MOVE_FRAMES) {
        if (attackHeading) {
            moveSprite0Frame = (short)(attackHeading + 0xce);
        } else {
            if (attackReturning)
                return;
            /* over the target: drop the bomb, then fly home on the heading it had */
            moveSprite0Frame = FRAMECMD_IMPACT;
            moveSprite0X = attackX;
            moveSprite0Y = attackY;
            moveSprite0Width = 16;
            moveSprite0Height = 16;
            attackTargetX = LAUNCH_SITE_X[player];
            attackTargetY = LAUNCH_SITE_Y[player];
            attackReturning = 1;
            attackHeading = attackSavedHeading;
        }
        moveSprite0X = attackX;
        moveSprite0Y = attackY;
        moveSprite0Width = 16;
        moveSprite0Height = 16;
        if (--attackStepTimer == 0) {
            attackStepTimer = 1;
            if (--attackTurnTimer == 0) {
                attackDesiredHeading = Direction_Toward(attackX, attackY, attackTargetX, attackTargetY);
                if (attackDesiredHeading) {
                    attackCwSteps = 0;
                    attackCcwSteps = 0;
                    probe = attackHeading;
                    count = 0;
                    do {
                        probe--;
                        if (probe < 1)
                            probe = 8;
                        attackCcwSteps++;
                        if (probe == attackDesiredHeading)
                            break;
                        count++;
                    } while (count < 8);
                    probe = attackHeading;
                    count = 0;
                    do {
                        probe++;
                        if (probe > 8)
                            probe = 1;
                        attackCwSteps++;
                        if (probe == attackDesiredHeading)
                            break;
                        count++;
                    } while (count < 8);
                    attackTurnDir = (short)(attackCwSteps < attackCcwSteps ? 1 : -1);
                    if (attackDesiredHeading != attackHeading) {
                        attackHeading += attackTurnDir;
                        if (attackHeading > 8)
                            attackHeading = 1;
                        if (attackHeading < 1)
                            attackHeading += 8;
                        attackTurnTimer = 8;
                    } else {
                        attackTurnTimer = 1;
                    }
                } else {
                    attackSavedHeading = attackHeading;
                    attackHeading = DIR_NONE;
                    attackTurnTimer = 8;
                }
                /* ORIGINAL BUG: meant as "near the target, steer every step"; the x test is true unless
                   attackX == attackTargetX - 8 and the y test compares attackY with attackY - 8, so the
                   turn timer is 1 almost always. */
                if ((attackX > (short)(attackTargetX - 8) || attackX < (short)(attackTargetX - 8))
                    && (attackY > (short)(attackY - 8) || attackY < (short)(attackTargetY + 8)))
                    attackTurnTimer = 1;
            }
            Move_StepInDirection(&attackX, &attackY, attackHeading);
        }
    }
    if (frame == 0) {
        spritePrevSheet[0] = SHEET_SMALL_TILES;
        spritePrevWidth[0] = moveSprite0Width;
        spriteWidth[0] = moveSprite0Width;
        spritePrev2Width[0] = moveSprite0Width;
        spritePrevHeight[0] = moveSprite0Height;
        spriteHeight[0] = moveSprite0Height;
        spritePrev2Height[0] = moveSprite0Height;
        spriteSheet[0] = SHEET_SMALL_TILES;
        /* was: OwnBlitter() */
        Blit_SaveRect(spritePrevScreenOffset[0], 0, moveSprite0Width, moveSprite0Height);
        /* was: DisownBlitter() */
    }
}

/* 0x9a0b40 */
static char STR_DeployBomberMsg1[] = "%s Deploys a bomber.";
/* 0x9a0b55 */
static char STR_DeployBomberMsg2[] = "%s puts a bomber on the runway.";
/* 0x9a0b75 */
static char STR_DeployBomberMsg3[] = "%s fuels up a bomber.";
/* 0x9a0b8b */
static char STR_DeployBomberMsg4[] = "%s scrambles a bomber.";

/* 0x9a0914 Attack_DeployBomber — action 4: a bomber circles an octagon above the home base */
void Attack_DeployBomber(short player, short frame)
{
    short message;

    if (frame == 0) {
        message = (short)(rand() % 4 + 1);
        switch (message) {
        case 1:
            sprintf(messageBuffer, STR_DeployBomberMsg1, playerNames[player]);
            break;
        case 2:
            sprintf(messageBuffer, STR_DeployBomberMsg2, playerNames[player]);
            break;
        case 3:
            sprintf(messageBuffer, STR_DeployBomberMsg3, playerNames[player]);
            break;
        case 4:
            sprintf(messageBuffer, STR_DeployBomberMsg4, playerNames[player]);
            break;
        }
        if (moveShowMessages)
            StatusBar_Print(messageBuffer);
        attackImage = 0xd1;
        attackX = LAUNCH_SITE_X[player];
        attackY = (short)(LAUNCH_SITE_Y[player] - 0x20);
        spriteStartY[0] = attackY;
        spritePrevShift[0] = attackX;
        spritePrev2Shift[0] = attackX;
        spritePrevScreenOffset[0] = spritePrev2ScreenOffset[0] = spriteScreenOffset[0] = screenOffset(attackX, attackY);
        attackAnimTimer = 0x10;
        attackStepTimer = 1;
    }
    if (frame < MOVE_FRAMES) {
        moveSprite0Frame = attackImage;
        moveSprite0X = attackX;
        moveSprite0Y = attackY;
        moveSprite0Width = 16;
        moveSprite0Height = 16;
        if (attackStepTimer-- == 0) {
            attackStepTimer = 1;
            if (attackAnimTimer-- == 0) {
                if (++attackImage == 0xd7)
                    attackImage = 0xcf;
                attackAnimTimer = 0x10;
            }
            /* images 0xcf..0xd6 are the bomber facing MoveDir 1..8 */
            Move_StepInDirection(&attackX, &attackY, (short)(attackImage - 0xce));
        }
    }
    if (frame == 0) {
        spritePrevSheet[0] = SHEET_SMALL_TILES;
        spritePrevWidth[0] = moveSprite0Width;
        spriteWidth[0] = moveSprite0Width;
        spritePrev2Width[0] = moveSprite0Width;
        spritePrevHeight[0] = moveSprite0Height;
        spriteHeight[0] = moveSprite0Height;
        spritePrev2Height[0] = moveSprite0Height;
        spriteSheet[0] = SHEET_SMALL_TILES;
        /* was: OwnBlitter() */
        Blit_SaveRect(spritePrevScreenOffset[0], 0, moveSprite0Width, moveSprite0Height);
        /* was: DisownBlitter() */
        moveEffectCode = EFFECT_NO_ARRIVAL;
    }
}

/* 0x9a0e30 */
static char STR_PropagandaMsg1[] = "%s conducts propoganda towards %s.";
/* 0x9a0e53 */
static char STR_PropagandaMsg2[] = "%s blitzs %s's people with lies.";
/* 0x9a0e74 */
static char STR_PropagandaMsg3[] = "%s invites %s's people to a BBQ.";
/* 0x9a0e95 */
static char STR_PropagandaMsg4[] = "%s has a concert for %s's people.";

/* 0x9a0ba2 Attack_Propaganda — action 3: animated propaganda icon at the home base; resolves at frame 400 */
void Attack_Propaganda(short player, short frame)
{
    short message;

    if (frame == 0) {
        message = (short)(rand() % 4 + 1);
        switch (message) {
        case 1:
            sprintf(messageBuffer, STR_PropagandaMsg1, playerNames[player],
                    playerNames[players[player].actionTargetPlayer]);
            break;
        case 2:
            sprintf(messageBuffer, STR_PropagandaMsg2, playerNames[player],
                    playerNames[players[player].actionTargetPlayer]);
            break;
        case 3:
            sprintf(messageBuffer, STR_PropagandaMsg3, playerNames[player],
                    playerNames[players[player].actionTargetPlayer]);
            break;
        case 4:
            sprintf(messageBuffer, STR_PropagandaMsg4, playerNames[player],
                    playerNames[players[player].actionTargetPlayer]);
            break;
        }
        if (moveShowMessages)
            StatusBar_Print(messageBuffer);
        attackImage = 10;
        moveSpriteImpactDone[0] = 0;
        attackX = LAUNCH_SITE_X[player];
        attackY = LAUNCH_SITE_Y[player];
        spriteStartY[0] = attackY;
        spritePrevShift[0] = attackX;
        spritePrev2Shift[0] = attackX;
        spritePrevScreenOffset[0] = spritePrev2ScreenOffset[0] = spriteScreenOffset[0] = screenOffset(attackX, attackY);
        attackAnimTimer = 7;
    }
    if (frame < MOVE_FRAMES) {
        moveSprite0Frame = attackImage;
        moveSprite0X = LAUNCH_SITE_X[player];
        moveSprite0Y = LAUNCH_SITE_Y[player];
        moveSprite0Height = 0x15;
        moveSprite0Width = 0x10;
        if (frame == 400)
            moveSprite0X |= MOVE_ARRIVAL_BIT;
        if (attackAnimTimer-- == 0) {
            if (++attackImage == 0x10)
                attackImage = 10;
            attackAnimTimer = 7;
        }
    }
    if (frame == 0) {
        spritePrevSheet[0] = SHEET_SMALL_TILES;
        spritePrevWidth[0] = moveSprite0Width;
        spriteWidth[0] = moveSprite0Width;
        spritePrev2Width[0] = moveSprite0Width;
        spritePrevHeight[0] = moveSprite0Height;
        spriteHeight[0] = moveSprite0Height;
        spritePrev2Height[0] = moveSprite0Height;
        spriteSheet[0] = SHEET_SMALL_TILES;
        /* was: OwnBlitter() */
        Blit_SaveRect(spritePrevScreenOffset[0], 0, moveSprite0Width, moveSprite0Height);
        /* was: DisownBlitter() */
        moveEffectCode = EFFECT_PROPAGANDA_DEFECT;
    }
}

/* 0x9a111a */
static char STR_MeltdownMsg1[] = "%s suffers from a nuclear meltdown.";
/* 0x9a113e */
static char STR_MeltdownMsg2[] = "%s opens the Chernobyl Theme Park.";
/* 0x9a1161 */
static char STR_MeltdownMsg3[] = "%s re-enacts the pepse syndrome.";
/* 0x9a1182 */
static char STR_MeltdownMsgUnused4[] = "%s has a nuclear disaster.";
/* 0x9a119d */
static char STR_MeltdownMsgUnused5[] = "%s has an Atomic accident.";

/* 0x9a0eb8 Event_Meltdown — action 15: 32×32 meltdown animation at the home base; resolves when the image passes 299 */
void Event_Meltdown(short player, short frame)
{
    short message;

    if (frame == 0) {
        attackImage = 0x11e;
        message = (short)(rand() % 3 + 1);
        /* ORIGINAL BUG: the jump table JT_MeltdownMessage (0x9a0fa0) has 5 messages but only 1..3 are drawn,
           so cases 4 and 5 are dead. */
        switch (message) {
        case 1:
            sprintf(messageBuffer, STR_MeltdownMsg1, playerNames[player]);
            break;
        case 2:
            sprintf(messageBuffer, STR_MeltdownMsg2, playerNames[player]);
            break;
        case 3:
            sprintf(messageBuffer, STR_MeltdownMsg3, playerNames[player]);
            break;
        case 4:
            sprintf(messageBuffer, STR_MeltdownMsgUnused4, playerNames[player]);
            break;
        case 5:
            sprintf(messageBuffer, STR_MeltdownMsgUnused5, playerNames[player]);
            break;
        }
        if (moveShowMessages)
            StatusBar_Print(messageBuffer);
        frame = 0;   /* the original stores 0 into the (already 0) frame argument here */
        moveSpriteImpactDone[0] = 0;
        /* ORIGINAL BUG: the saved background is taken 8 pixels up and left of the base, but the sprite is drawn
           at the base itself (moveSprite0X/Y below). */
        attackX = (short)(LAUNCH_SITE_X[player] - 8);
        attackY = (short)(LAUNCH_SITE_Y[player] - 8);
        spriteStartY[0] = attackY;
        spritePrevShift[0] = attackX;
        spritePrev2Shift[0] = attackX;
        spritePrevScreenOffset[0] = spritePrev2ScreenOffset[0] = spriteScreenOffset[0] = screenOffset(attackX, attackY);
        attackAnimTimer = 0x2d;
    }
    if (frame < MOVE_FRAMES) {
        moveSprite0Frame = attackImage;
        moveSprite0X = LAUNCH_SITE_X[player];
        moveSprite0Y = LAUNCH_SITE_Y[player];
        moveSprite0Height = 0x20;
        moveSprite0Width = 0x20;
        if (attackAnimTimer-- == 0) {
            attackImage += 2;
            if (attackImage >= 300) {
                moveSprite0Frame = 0x12a;
                moveSprite0X |= MOVE_ARRIVAL_BIT;
            }
            attackAnimTimer = 0x2d;
        }
    }
    if ((short)(moveSprite0Y + moveSprite0Height) > STATUS_BAR_TOP)
        moveSprite0Height = (short)(STATUS_BAR_TOP - moveSprite0Y);
    if (frame == 0) {
        spritePrevSheet[0] = SHEET_SMALL_TILES;
        spritePrevWidth[0] = moveSprite0Width;
        spriteWidth[0] = moveSprite0Width;
        spritePrev2Width[0] = moveSprite0Width;
        spritePrevHeight[0] = moveSprite0Height;
        spriteHeight[0] = moveSprite0Height;
        spritePrev2Height[0] = moveSprite0Height;
        spriteSheet[0] = SHEET_SMALL_TILES;
        /* was: OwnBlitter() */
        Blit_SaveRect(spritePrevScreenOffset[0], 0, moveSprite0Width, moveSprite0Height);
        /* was: DisownBlitter() */
        moveEffectCode = EFFECT_MELTDOWN;
    }
}

/* 0x9a1408 */
static char STR_BuildMsg1[] = "%s prepares for war.";
/* 0x9a141d */
static char STR_BuildMsg2[] = "%s produces weapons.";
/* 0x9a1432 */
static char STR_BuildMsg3[] = "%s creates instruments of destruction.";
/* 0x9a1459 */
static char STR_BuildMsg4[] = "%s builds nuclear toys.";
/* 0x9a1471 */
static char STR_BuildMsg5[] = "%s's people add to their arsenal.";

/* 0x9a11b8 Action_BuildWeapons — action 6: factory animation at the home base (no resolution) */
void Action_BuildWeapons(short player, short frame)
{
    short message;

    if (frame == 0) {
        attackImage = 0xa0;
        AI_ReactToAction(player, AIEV_BUILD, player, 0);
        message = (short)(rand() % 5 + 1);
        switch (message) {
        case 1:
            sprintf(messageBuffer, STR_BuildMsg1, playerNames[player]);
            break;
        case 2:
            sprintf(messageBuffer, STR_BuildMsg2, playerNames[player]);
            break;
        case 3:
            sprintf(messageBuffer, STR_BuildMsg3, playerNames[player]);
            break;
        case 4:
            sprintf(messageBuffer, STR_BuildMsg4, playerNames[player]);
            break;
        case 5:
            sprintf(messageBuffer, STR_BuildMsg5, playerNames[player]);
            break;
        }
        if (moveShowMessages)
            StatusBar_Print(messageBuffer);
        frame = 0;   /* the original stores 0 into the (already 0) frame argument here */
        moveSpriteImpactDone[0] = 0;
        attackX = LAUNCH_SITE_X[player];
        attackY = LAUNCH_SITE_Y[player];
        spriteStartY[0] = attackY;
        spritePrevShift[0] = attackX;
        spritePrev2Shift[0] = attackX;
        spritePrevScreenOffset[0] = spritePrev2ScreenOffset[0] = spriteScreenOffset[0] = screenOffset(attackX, attackY);
        attackAnimTimer = 9;
    }
    if (frame < MOVE_FRAMES) {
        moveSprite0Frame = attackImage;
        moveSprite0X = LAUNCH_SITE_X[player];
        moveSprite0Y = LAUNCH_SITE_Y[player];
        moveSprite0Height = 0x10;
        moveSprite0Width = 0x10;
        if (attackAnimTimer-- == 0) {
            if (++attackImage == 0xa6)
                attackImage = 0xa0;
            attackAnimTimer = 9;
        }
    }
    if (frame == 0) {
        spritePrevSheet[0] = SHEET_SMALL_TILES;
        spritePrevWidth[0] = moveSprite0Width;
        spriteWidth[0] = moveSprite0Width;
        spritePrev2Width[0] = moveSprite0Width;
        spritePrevHeight[0] = moveSprite0Height;
        spriteHeight[0] = moveSprite0Height;
        spritePrev2Height[0] = moveSprite0Height;
        spriteSheet[0] = SHEET_SMALL_TILES;
        /* was: OwnBlitter() */
        Blit_SaveRect(spritePrevScreenOffset[0], 0, moveSprite0Width, moveSprite0Height);
        /* was: DisownBlitter() */
        moveEffectCode = EFFECT_NO_ARRIVAL;
    }
}

/* 0x9a1ae2 */
static char STR_MissileMsg1[] = "%s Launches a missile at %s.";
/* 0x9a1aff */
static char STR_MissileMsg2[] = "%s delivers a nuclear blow to %s.";
/* 0x9a1b21 */
static char STR_MissileMsg3[] = "%s targets %s for destruction.";

/* 0x9a1494 Attack_MissileFlight — action 2: a missile flies an arc from the home base to the target city
   (mode 1 restarts the flight every frame and draws a 16×16 sprite) */
void Attack_MissileFlight(short player, short frame, short mode)
{
    short message;

    if (frame == 0 || mode == 1) {
        missileImpacted = 0;
        if (mode == 0) {
            do {
                moveEffectCode = (short)(rand() % 6 + rand() % 6 + 2);   /* two dice 2..12, rerolled on 7 (the outcome code, types.h) */
            } while (moveEffectCode == 7);
            message = (short)(rand() % 3 + 1);
            switch (message) {
            case 1:
                sprintf(messageBuffer, STR_MissileMsg1, playerNames[player],
                        playerNames[players[player].actionTargetPlayer]);
                break;
            case 2:
                sprintf(messageBuffer, STR_MissileMsg2, playerNames[player],
                        playerNames[players[player].actionTargetPlayer]);
                break;
            case 3:
                sprintf(messageBuffer, STR_MissileMsg3, playerNames[player],
                        playerNames[players[player].actionTargetPlayer]);
                break;
            }
            if (moveShowMessages)
                StatusBar_Print(messageBuffer);
        }
        missileStartX = LAUNCH_SITE_X[player];
        missileStartY = LAUNCH_SITE_Y[player];
        attackTargetX = (short)(players[players[player].actionTargetPlayer].cityX[players[player].actionTargetCity] + 8);
        attackTargetY = (short)(players[players[player].actionTargetPlayer].cityY[players[player].actionTargetCity] - 16);
        missileGoingRight = missileStartX < attackTargetX;
        missileLongRange = (short)(missileGoingRight ? attackTargetX - missileStartX
                                                     : missileStartX - attackTargetX) > 50;
        attackY = missileStartY;
        attackX = missileStartX;
        missileDirFlag = missileGoingRight;
        spriteStartY[0] = attackY;
        spriteLoopFrame[0] = 0xf0;
        spriteFrame[0] = 0xf0;
        spriteLastFrame[0] = 0xf0;
        spritePrevShift[0] = attackX;
        spritePrev2Shift[0] = attackX;
        spritePrevScreenOffset[0] = spritePrev2ScreenOffset[0] = spriteScreenOffset[0] = screenOffset(attackX, attackY);
        spriteFramePeriod[0] = 7;
        spriteFrameTimer[0] = 7;
        Missile_ComputeArc(missileStartX, missileStartY, attackTargetX, attackTargetY, &missileCoefA, &missileCoefB);
        missileFlagAA8 = 0;
        missileX = attackX;
        missileXFfp = FfpFlt((long)attackX);
        missileBaseY = attackY;
        missileFlagAA6 = 0;
        if (missileGoingRight) {
            missileFrameTable = (short *)MISSILE_ARC_IMG_RIGHT_RISE;
            missileHeightTable = (short *)MISSILE_ARC_H_RIGHT_RISE;
            missileWidthTable = (short *)MISSILE_ARC_W_RIGHT_RISE;
            missileOffsetTableA = (short *)MISSILE_ARC_DX_RIGHT_RISE;
            missileOffsetTableB = (short *)MISSILE_ARC_DY_RIGHT_RISE;
        } else {
            missileFrameTable = (short *)MISSILE_ARC_IMG_LEFT_RISE;
            missileHeightTable = (short *)MISSILE_ARC_H_LEFT_RISE;
            missileWidthTable = (short *)MISSILE_ARC_W_LEFT_RISE;
            missileOffsetTableA = (short *)MISSILE_ARC_DX_LEFT_RISE;
            missileOffsetTableB = (short *)MISSILE_ARC_DY_LEFT_RISE;
        }
    }
    if (!missileLongRange) {
        /* short range: integer x steps */
        moveSpriteImpactDone[0] = 0;
        attackX = missileX;
        attackY = attackY;   /* the original assigns attackY to itself */
        if (!missileImpacted)
            attackY = Missile_ArcPointI(&attackX, missileCoefA, missileCoefB, &missileImage, missileDirFlag,
                                        &missileTrajStep, &missileHeight, &missileWidth, &missileRotation, mode);
        if (!(missileGoingRight ? missileX <= attackTargetX : missileX >= attackTargetX)) {
            if (!missileImpacted)
                missileImage = FRAMECMD_IMPACT;
            else
                missileImage = 0;
            missileImpacted = 1;
        }
        moveSprite0Rotation = missileRotation;
        moveSprite0Frame = missileImage;
        moveSprite0X = attackX;
        moveSprite0Y = attackY;
        if (mode == 0) {
            moveSprite0Width = missileWidth;
            moveSprite0Height = missileHeight;
        } else {
            moveSprite0Width = 0x10;
            moveSprite0Height = 0x10;
        }
        if (missileGoingRight ? missileX <= attackTargetX : missileX >= attackTargetX) {
            if (missileGoingRight)
                missileX++;
            else
                missileX--;
        }
    } else {
        /* long range: x kept as an FFP value, rounded to the pixel */
        moveSpriteImpactDone[0] = 0;
        missileX = (short)FfpFix(FfpAdd(FfpFlt((long)(short)FfpFix(missileXFfp)), FFP_HALF));
        attackX = missileX;
        attackY = attackY;   /* the original assigns attackY to itself */
        if (!missileImpacted)
            attackY = Missile_ArcPointF(missileXFfp, &attackX, missileCoefA, missileCoefB, &missileImage,
                                        missileDirFlag, &missileTrajStep, &missileHeight, &missileWidth,
                                        &missileRotation, mode);
        if (!(missileGoingRight ? missileX <= attackTargetX : missileX >= attackTargetX)) {
            if (!missileImpacted)
                missileImage = FRAMECMD_IMPACT;
            else
                missileImage = 0;
            missileImpacted = 1;
        }
        moveSprite0Rotation = missileRotation;
        moveSprite0Frame = missileImage;
        moveSprite0X = attackX;
        moveSprite0Y = attackY;
        if (mode == 0) {
            moveSprite0Width = missileWidth;
            moveSprite0Height = missileHeight;
        } else {
            moveSprite0Width = 0x10;
            moveSprite0Height = 0x10;
        }
        if (missileGoingRight ? missileX <= attackTargetX : missileX >= attackTargetX) {
            if (missileGoingRight)
                missileXFfp = FfpAdd(missileXFfp, FFP_ONE);
            else
                missileXFfp = FfpSub(missileXFfp, FFP_ONE);
        }
    }
    if (moveSprite0X < 0)
        moveSprite0X = 0;
    if ((short)(moveSprite0X + moveSprite0Width) > 319)
        moveSprite0X = (short)(319 - moveSprite0Width);
    if ((short)(moveSprite0Y + moveSprite0Height) > STATUS_BAR_TOP)
        moveSprite0Height = (short)(STATUS_BAR_TOP - moveSprite0Y);
    if (frame == 0) {
        attackX = moveSprite0X;
        attackY = moveSprite0Y;
        spriteFrame[0] = moveSprite0Frame;
        spritePrevShift[0] = attackX;
        spritePrev2Shift[0] = attackX;
        spritePrevScreenOffset[0] = spritePrev2ScreenOffset[0] = spriteScreenOffset[0] = screenOffset(attackX, attackY);
        spritePrevSheet[0] = SHEET_BIG_TILES;
        spritePrevWidth[0] = moveSprite0Width;
        spriteWidth[0] = moveSprite0Width;
        spritePrev2Width[0] = moveSprite0Width;
        spritePrevHeight[0] = moveSprite0Height;
        spriteHeight[0] = moveSprite0Height;
        spritePrev2Height[0] = moveSprite0Height;
        spriteSheet[0] = SHEET_BIG_TILES;
        /* was: OwnBlitter() */
        Blit_SaveRect(spritePrevScreenOffset[0], 0, moveSprite0Width, moveSprite0Height);
        /* was: DisownBlitter() */
    }
}

/* 0x9a1df4 */
static char STR_SixteenTonMsg1[] = "A 16 Ton Weight crushes %s's city.";
/* 0x9a1e17 */
static char STR_SixteenTonMsg2[] = "%s's city is flattened by a 16 Ton Weight.";
/* 0x9a1e42 */
static char STR_SixteenTonMsg3[] = "16 tons of doom destroy %s's city.";

/* 0x9a1b40 Event_SixteenTonWeight — action 12: a weight falls (accelerating) onto the player's first populated city */
void Event_SixteenTonWeight(short player, short frame)
{
    short city;      /* also the message number */
    short savedCity;

    if (frame == 0) {
        city = (short)(rand() % 3 + 1);
        switch (city) {
        case 1:
            sprintf(messageBuffer, STR_SixteenTonMsg1, playerNames[player]);
            break;
        case 2:
            sprintf(messageBuffer, STR_SixteenTonMsg2, playerNames[player]);
            break;
        case 3:
            sprintf(messageBuffer, STR_SixteenTonMsg3, playerNames[player]);
            break;
        }
        if (moveShowMessages)
            StatusBar_Print(messageBuffer);
        city = 0;
        do {
            if (players[player].cityPopulation[city] != 0)
                break;
            city++;
        } while (city < 5);
        savedCity = city;
        /* ORIGINAL BUG: with no populated city the search ends at city 5, one past the 5-entry arrays, and the
           reads below hit the next field of the Player struct: cityPopulation[5] is the first word of pad_4a
           (always 0), cityX[5] is cityY[0] and cityY[5] is cityPopulation[0]. */
        players[player].actionAmount = city < 5 ? players[player].cityPopulation[city]
                                                : (short)(((unsigned char)players[player].pad_4a[0] << 8)
                                                          | (unsigned char)players[player].pad_4a[1]);
        players[player].actionTargetCity = city;
        attackX = savedCity < 5 ? players[player].cityX[savedCity] : players[player].cityY[0];
        attackTargetY = savedCity < 5 ? players[player].cityY[savedCity] : players[player].cityPopulation[0];
        attackY = 10;
        spriteStartY[0] = attackY;
        spritePrevShift[0] = attackX;
        spritePrev2Shift[0] = attackX;
        spritePrev2Shift[0] = attackX;   /* stored twice by the original */
        spritePrevScreenOffset[0] = spritePrev2ScreenOffset[0] = spriteScreenOffset[0] = screenOffset(attackX, attackY);
        moveSpriteImpactDone[0] = 0;
        spriteFrame[0] = 0x83;
        spriteLoopFrame[0] = 0x83;
        spriteLastFrame[0] = 0x83;
        spriteFramePeriod[0] = 1;
        spriteFrameTimer[0] = 1;
        attackStepTimer = 12;
        attackAnimTimer = 12;
    }
    if (frame < MOVE_FRAMES) {
        moveSprite0Frame = FRAMECMD_KEEP_ANIM;
        moveSprite0X = attackX;
        moveSprite0Y = attackY;
        moveSprite0Width = 0x10;
        moveSprite0Height = 0x10;
        if (--attackStepTimer == 0) {
            if (attackAnimTimer > 1)
                attackY++;
            else
                attackY += 2;
            attackY++;
            if (attackY >= attackTargetY) {
                attackY--;
                moveSprite0X |= MOVE_ARRIVAL_BIT;
                moveSprite0Frame = FRAMECMD_CLEAR;
            }
            /* the step delay shrinks from 12 to 2 frames: the weight accelerates */
            attackStepTimer = attackAnimTimer > 2 ? attackAnimTimer-- : attackAnimTimer;
        }
    }
    if ((short)(moveSprite0Y + moveSprite0Height) > STATUS_BAR_TOP)
        moveSprite0Height = (short)(STATUS_BAR_TOP - moveSprite0Y);
    if (frame == 0) {
        spritePrevSheet[0] = SHEET_SMALL_TILES;
        spriteSheet[0] = SHEET_SMALL_TILES;
        spritePrevWidth[0] = moveSprite0Width;
        spriteWidth[0] = moveSprite0Width;
        spritePrev2Width[0] = moveSprite0Width;
        spritePrevHeight[0] = moveSprite0Height;
        spriteHeight[0] = moveSprite0Height;
        spritePrev2Height[0] = moveSprite0Height;
        /* was: OwnBlitter() */
        Blit_SaveRect(spritePrevScreenOffset[0], 0, moveSprite0Width, moveSprite0Height);
        /* was: DisownBlitter() */
        spriteCount = 1;
        moveEffectCode = EFFECT_SIXTEEN_TON;
    }
}

/* 0x9a2098 */
static char STR_SpaceAliensMsg[] = "Space Aliens land on %s.";

/* 0x9a1e66 Event_SpaceAliensLand — action 16: a saucer comes down from the top of the map to the home base */
void Event_SpaceAliensLand(short player, short frame)
{
    short message;

    if (frame == 0) {
        message = (short)(rand() % 2 + 1);
        (void)message;   /* ORIGINAL BUG: a message number is drawn but there is only one message */
        sprintf(messageBuffer, STR_SpaceAliensMsg, playerNames[player]);
        if (moveShowMessages)
            StatusBar_Print(messageBuffer);
        players[player].actionAmount = (short)(rand() % 10 + 1);
        attackX = (short)(rand() % 200 + 51);
        attackY = 0;
        attackTargetX = LAUNCH_SITE_X[player];
        attackTargetY = LAUNCH_SITE_Y[player];
        spriteStartY[0] = attackY;
        spritePrevShift[0] = attackX;
        spritePrev2Shift[0] = attackX;
        spritePrev2Shift[0] = attackX;   /* stored twice by the original */
        spritePrevScreenOffset[0] = spritePrev2ScreenOffset[0] = spriteScreenOffset[0] = screenOffset(attackX, attackY);
        moveSpriteImpactDone[0] = 0;
        spriteFrame[0] = 0;
        spriteLoopFrame[0] = 0;
        spriteLastFrame[0] = 0;
        spriteFramePeriod[0] = 0;
        spriteFrameTimer[0] = 0;
        attackImage = 0x104;
        attackStepTimer = 4;
        attackAnimTimer = 2;
    }
    if (frame < MOVE_FRAMES) {
        /* frame + 2000: a frame of the big-tiles sheet */
        moveSprite0Frame = (short)(attackImage + 2000);
        moveSprite0X = attackX;
        moveSprite0Y = attackY;
        moveSprite0Width = 0x20;
        moveSprite0Height = 10;
        if (--attackStepTimer == 0) {
            attackImage += 2;
            if (attackImage == 0x114)
                attackImage = 0x104;
            attackStepTimer = 4;
        }
        if (--attackAnimTimer == 0) {
            attackAnimTimer = 2;
            attackDesiredHeading = Direction_Toward(attackX, attackY, attackTargetX, attackTargetY);
            if (attackDesiredHeading)
                Move_StepInDirection(&attackX, &attackY, attackDesiredHeading);
            if (!attackDesiredHeading)
                moveSprite0X |= MOVE_ARRIVAL_BIT;
        }
    }
    if ((short)(moveSprite0Y + moveSprite0Height) > STATUS_BAR_TOP)
        moveSprite0Height = (short)(STATUS_BAR_TOP - moveSprite0Y);
    if (frame == 0) {
        spritePrevSheet[0] = SHEET_SMALL_TILES;
        spriteSheet[0] = SHEET_SMALL_TILES;
        spritePrevWidth[0] = moveSprite0Width;
        spriteWidth[0] = moveSprite0Width;
        spritePrev2Width[0] = moveSprite0Width;
        spritePrevHeight[0] = moveSprite0Height;
        spriteHeight[0] = moveSprite0Height;
        spritePrev2Height[0] = moveSprite0Height;
        /* was: OwnBlitter() */
        Blit_SaveRect(spritePrevScreenOffset[0], 0, moveSprite0Width, moveSprite0Height);
        /* was: DisownBlitter() */
        spriteCount = 1;
        moveEffectCode = EFFECT_POP_DOUBLES;
    }
}

/* 0x9a2f34 Palette_FadeInToGame — raise every color one step per component per pass until currentPalette == GAME_PALETTE */
void Palette_FadeInToGame(void)
{
    short waitThisPass;
    short value;     /* the new color, then the "all colors reached" flag */
    long i;
    long targetB, targetG, targetR;
    long curB, curG, curR;

    waitThisPass = 1;
    for (;;) {
        for (i = 0; i < 32; i++) {
            targetB = GAME_PALETTE[(short)i];
            targetG = targetB >> 4;
            targetR = targetG >> 4;
            targetB &= 0xf;
            targetG &= 0xf;
            targetR &= 0xf;
            curB = currentPalette[(short)i];
            curG = curB >> 4;
            curR = curG >> 4;
            curB &= 0xf;
            curG &= 0xf;
            curR &= 0xf;
            /* ORIGINAL BUG: components are only raised, never lowered; a color with a component above its
               target never matches and the fade never ends. */
            if (curB < targetB)
                curB++;
            if (curR < targetR)
                curR++;
            if (curG < targetG)
                curG++;
            value = (short)((curG << 4) | (curR << 8) | curB);
            currentPalette[(short)i] = (unsigned short)value;
            setColor((int)i, (unsigned short)((curR << 8) | (curG << 4) | curB));   /* was: SetRGB4(mainViewPort, i, curR, curG, curB) */
        }
        value = 1;
        for (i = 0; i < 32; i++) {
            if (currentPalette[(short)i] != GAME_PALETTE[(short)i])
                value = 0;
        }
        if (value)
            break;
        if (waitThisPass)
            waitFrames(1);   /* was: WaitTOF() */
        waitThisPass = (short)(1 - waitThisPass);
    }
}
