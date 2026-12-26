/*
 * events.c: the special events and small effects (main 0x99ab50-0x99d84a).
 * The per-frame movement handlers of the special events (defectors, the human and cow catapults, the stork, the
 * L-5 colony, the earthquake) and of two plain actions (missile ready, defense deploy), the in-place mirror of
 * small-tiles frames, the synthesized sounds (triangle ping, noise click), the winner's bounce at the end of the
 * game, and the slow palette fades.
 *
 * The movement handlers are called by Map_ShowMovements once per frame with frame = 0, 1, ... 799. They fill the
 * moveSprite0* / moveSprite1* commands (slot 0 and slot 1); at frame 0 they also set up the sprite slots and save
 * the background under them.
 */
#include "globals.h"
#include "data.h"
#include "constants.h"
#include "types.h"
#include "events.h"
#include "ai.h"
#include "attacks.h"
#include "core.h"
#include "gamesound.h"
#include "../engine/draw.h"
#include "../engine/screen.h"
#include "../engine/timing.h"
#include "../engine/aztec.h"

/* Small-tiles frames (SPRITE_OFFSETS indices) used by the event handlers. */
#define FRAME_SILO_DOOR_FIRST   0xa8
#define FRAME_SILO_DOOR_LAST    0xab
#define FRAME_STORK_FIRST       0x48    /* 32x16, every second index */
#define FRAME_STORK_LAST        0x4c
#define FRAME_BUNDLE_FIRST      0xcb
#define FRAME_BUNDLE_LAST       0xce
#define FRAME_DEFECTOR_FIRST    0xf0    /* 16x18 */
#define FRAME_DEFECTOR_LAST     0xf9
#define FRAME_HUMAN_FIRST       0xfa    /* 16x16 tumbling person */
#define FRAME_HUMAN_LAST        0xfe
#define FRAME_COW_FIRST         0xff    /* 16x16 tumbling cow */
#define FRAME_COW_LAST          0x103
#define FRAME_CATAPULT_FIRST    0x118   /* 32x32, every second index */
#define FRAME_CATAPULT_LAST     0x11c
#define FRAME_CATAPULT_THROWN   0x11e   /* eventAnimFrame value after the last arm step */
#define FRAME_QUAKE_CRACK_FIRST 0x14a   /* 32x16, every second index */
#define FRAME_QUAKE_CRACK_LAST  0x150
#define FRAME_DEFENSE_FIRST     0x35
#define FRAME_DEFENSE_LAST      0x3b
/* Animation frame values above 1000 are drawn (value / 1000) rows lower: frame % 1000 at row offset value / 1000. */
#define FRAME_STORK_ANIM_FIRST  0x430   /* 1000 + FRAME_STORK_FIRST */
#define FRAME_STORK_ANIM_LAST   0x434   /* 1000 + FRAME_STORK_LAST */
#define FRAME_L5_FLAME          0x10a4  /* 4 * 1000 + 0x104: the exhaust flame (16x8, big tiles sheet) */
/* Big-tiles frames. */
#define BIG_FRAME_MISSILE       0xf0
#define BIG_FRAME_WINNER_BODY   0x3c    /* 0x3c, 0x41, 0x46: 80x52, one per 6 pixels of lift */

/* 0x99ae72 */
static char STR_DefectorsLeave[] = "Defectors leave %s for %s.";
/* 0x99b304 */
static char STR_LeftistLiberals[] = "%s launches leftist liberals laterally.";
/* 0x99b32c */
static char STR_ExpelsUndesirables[] = "%s expels undesirables par avion.";
/* 0x99b34e */
static char STR_FiresHumanCatapult[] = "%s fires the human catapult.";
/* 0x99b36b */
static char STR_FlyingLesson[] = "%s gives a flying lesson.";
/* 0x99b860 */
static char STR_MooMissile[] = "%s fires the Moo Missile at %s.";
/* 0x99b880 */
static char STR_BovineBomb[] = "%s Drops the Bovine Bomb on %s.";
/* 0x99b8a0 */
static char STR_Cattletech[] = "%s uses Cattletech against %s.";
/* 0x99b8bf */
static char STR_CattleCannon[] = "%s shoots the Cattle Cannon at %s.";
/* 0x99be1a */
static char STR_ProcreateProfusely[] = "%s's people procreate profusely.";
/* 0x99be3b */
static char STR_StorkDelivery[] = "Mr. Stork makes a delivery to %s.";
/* 0x99be5d */
static char STR_BabyBoom[] = "%s has a baby boom.";
/* 0x99be71 */
static char STR_FertilityDrug[] = "%s's fertility drug works!";
/* 0x99c310 */
static char STR_LoosesCityToL5[] = "%s looses a city to the L-5 Colony.";
/* 0x99c334 */
static char STR_CityRisesAbove[] = "%s's city rises above it all.";
/* 0x99c352 */
static char STR_CityLostToSpace[] = "%s's city is lost to space.";
/* 0x99c36e */
static char STR_CityGoesHigh[] = "%s's city goes real high.";
/* 0x99c7a2 */
static char STR_SuffersEarthquake[] = "%s suffers an earthquake.";
/* 0x99c7bc */
static char STR_SeismicCatastrophy[] = "%s has a seismic catastrophy!";
/* 0x99c7da */
static char STR_HitByBigOne[] = "%s is hit by the big one.";
/* 0x99c7f4 */
static char STR_ShakesRattlesRolls[] = "%s shakes rattles and rolls.";
/* 0x99caec */
static char STR_ReadiesLoneMissile[] = "%s readies a lone missile.";
/* 0x99cb07 */
static char STR_PreparesMissileLaunch[] = "%s prepares a missile for launch.";
/* 0x99cb29 */
static char STR_MissileOnLaunchPad[] = "%s puts a missile on the launch pad.";
/* 0x99cb4e */
static char STR_PreparesMissileStrike[] = "%s prepares a missile strike.";
/* 0x99cdaa */
static char STR_DeploysDefense[] = "%s deploys a defense system.";
/* 0x99cdc7 */
static char STR_DefensivePosture[] = "%s Assumes a defensive posture.";
/* 0x99cde7 */
static char STR_PreparesForImpact[] = "%s Prepares for impact.";
/* 0x99cdff */
static char STR_StrategicDefense[] = "%s initiates a strategic defense.";

/* 0x99ab50 Move_StepInDirection — move a point 1 pixel in a MoveDir (switch at 0x99abb4). */
void Move_StepInDirection(short *x, short *y, short dir)
{
    switch (dir) {
    case DIR_N:
        (*y)--;
        break;
    case DIR_NE:
        (*y)--;
        (*x)++;
        break;
    case DIR_E:
        (*x)++;
        break;
    case DIR_SE:
        (*x)++;
        (*y)++;
        break;
    case DIR_S:
        (*y)++;
        break;
    case DIR_SW:
        (*y)++;
        (*x)--;
        break;
    case DIR_W:
        (*x)--;
        break;
    case DIR_NW:
        (*y)--;
        (*x)--;
        break;
    }
}

/* 0x99abdc Event_Defectors — action 8: a walking group goes from the leader to the target player's city. */
void Event_Defectors(short player, short frame)
{
    short facingRight;

    if (frame == 0) {
        sprintf(messageBuffer, STR_DefectorsLeave, playerNames[player],
                playerNames[players[player].actionTargetPlayer]);
        if (moveShowMessages != 0)
            StatusBar_Print(messageBuffer);
        eventMoveDir = DIR_E;
        eventX = LAUNCH_SITE_X[player];
        eventY = LAUNCH_SITE_Y[player];
        eventDestX = players[players[player].actionTargetPlayer].cityX[players[player].actionTargetCity];
        eventDestY = players[players[player].actionTargetPlayer].cityY[players[player].actionTargetCity];
        spriteScreenOffset[0] = screenOffset(eventX, eventY);
        moveSpriteImpactDone[0] = 0;
        spriteFrame[0] = FRAME_DEFECTOR_FIRST;
        spriteLoopFrame[0] = FRAME_DEFECTOR_FIRST;
        spriteLastFrame[0] = FRAME_DEFECTOR_LAST;
        spriteFramePeriod[0] = 3;
        spriteFrameTimer[0] = 3;
        facingRight = eventX < eventDestX;
        spritePrevShift[0] = eventX;
        spriteStartY[0] = eventY;
        spritePrevScreenOffset[0] = spriteScreenOffset[0];
        spritePrev2ScreenOffset[0] = spriteScreenOffset[0];
        spritePrev2Shift[0] = eventX;
        if (facingRight != defectorFramesFlipped) {
            eventStepCounter = FRAME_DEFECTOR_FIRST;
            do {
                Gfx_FlipFrameHorizontal(SPRITE_OFFSETS[eventStepCounter], 16, 18);
                eventStepCounter++;
            } while (eventStepCounter < FRAME_DEFECTOR_LAST + 1);
            defectorFramesFlipped = facingRight;
        }
        eventStepTimer = 5;
        eventStepCounter = 0;
    }
    if (frame < MOVE_FRAMES) {
        moveSprite0Frame = FRAMECMD_KEEP_ANIM;
        moveSprite0X = eventX;
        moveSprite0Y = eventY;
        moveSprite0Width = 16;
        moveSprite0Height = 18;
        /* one pixel step every 4 frames (the first after 5) */
        eventStepTimer--;
        if (eventStepTimer == 0) {
            eventStepTimer = 4;
            eventStepCounter++;
            /* UNCERTAIN: the counter is never read (a walk cycle that was not finished?) */
            if (eventStepCounter > 9)
                eventStepCounter = 1;
            eventMoveDir = Direction_Toward(eventX, eventY, eventDestX, eventDestY);
            if (eventMoveDir == DIR_NONE)
                moveSprite0X |= MOVE_ARRIVAL_BIT;
            else
                Move_StepInDirection(&eventX, &eventY, eventMoveDir);
        }
    } else {
        /* ORIGINAL BUG: Map_ShowMovements stops before frame 800 (0x98ec08), so this arrival (0x99adfc) never
           fires. Defectors still walking at the end of the move (target more than about 199 pixels away) never
           arrive: no population moves and no "gains" message is shown. */
        if (frame == MOVE_FRAMES)
            moveSprite0X |= MOVE_ARRIVAL_BIT;
        moveSprite0Frame = FRAMECMD_FINISHED;
    }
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
        moveEffectCode = EFFECT_DEFECTORS;
    }
}

/* 0x99ae8e Event_HumanCatapult — action 0xe: a catapult at the leader throws people to the target city. */
void Event_HumanCatapult(short player, short frame)
{
    short roll;
    short facingRight;

    if (frame == 0) {
        humanCatapultLaunched = 0;
        roll = rand() % 4 + 1;
        switch (roll) {
        case 1:
            sprintf(messageBuffer, STR_LeftistLiberals, playerNames[player]);
            break;
        case 2:
            sprintf(messageBuffer, STR_ExpelsUndesirables, playerNames[player]);
            break;
        case 3:
            sprintf(messageBuffer, STR_FiresHumanCatapult, playerNames[player]);
            break;
        case 4:
            sprintf(messageBuffer, STR_FlyingLesson, playerNames[player]);
            break;
        }
        if (moveShowMessages != 0)
            StatusBar_Print(messageBuffer);
        /* mode 1: set up the flight arc toward the target city */
        Attack_MissileFlight(player, 0, 1);
        eventX = LAUNCH_SITE_X[player] - 4;
        eventY = LAUNCH_SITE_Y[player] - 4;
        eventDestX = players[players[player].actionTargetPlayer].cityX[players[player].actionTargetCity] + 8;
        eventDestY = players[players[player].actionTargetPlayer].cityY[players[player].actionTargetCity] - 16;
        facingRight = eventX < eventDestX;
        if (facingRight != catapultFramesFlipped) {
            eventStepCounter = FRAME_CATAPULT_FIRST;
            do {
                Gfx_FlipFrameHorizontal(SPRITE_OFFSETS[eventStepCounter], 32, 32);
                eventStepCounter += 2;
            } while (eventStepCounter < FRAME_CATAPULT_THROWN);
        }
        if (facingRight != humanFramesFlipped) {
            eventStepCounter = FRAME_HUMAN_FIRST;
            do {
                Gfx_FlipFrameHorizontal(SPRITE_OFFSETS[eventStepCounter], 16, 16);
                eventStepCounter++;
            } while (eventStepCounter < FRAME_HUMAN_LAST + 1);
        }
        spriteStartY[0] = eventY;
        spritePrevShift[0] = eventX;
        spritePrev2Shift[0] = eventX;
        spriteScreenOffset[0] = screenOffset(eventX, eventY);
        moveSpriteImpactDone[0] = 0;
        spriteStartY[1] = eventY;
        spritePrevShift[1] = eventX;
        spritePrev2Shift[1] = eventX;
        spriteScreenOffset[1] = screenOffset(eventX, eventY);
        moveSpriteImpactDone[1] = 0;
        spriteFramePeriod[0] = 0;
        spriteFrameTimer[0] = 0;
        spriteLastFrame[0] = 0;
        spriteFrame[0] = 0;
        spriteLoopFrame[0] = 0;
        spriteFrame[1] = 0;
        spriteLoopFrame[1] = 0;
        spriteLastFrame[1] = 0;
        spriteFramePeriod[1] = 0;
        spriteFrameTimer[1] = 0;
        eventStepTimer = 40;
        eventStepCounter = 0;
        eventAnimFrame = FRAME_CATAPULT_FIRST;
        spritePrevScreenOffset[0] = spriteScreenOffset[0];
        spritePrevScreenOffset[1] = spriteScreenOffset[1];
        spritePrev2ScreenOffset[0] = spriteScreenOffset[0];
        spritePrev2ScreenOffset[1] = spriteScreenOffset[1];
        catapultFramesFlipped = facingRight;
        humanFramesFlipped = facingRight;
    }
    if (frame < MOVE_FRAMES) {
        moveSprite1Frame = eventAnimFrame;
        moveSprite1X = eventX;
        moveSprite1Y = eventY;
        moveSprite1Width = 32;
        moveSprite1Height = 32;
        moveSprite0Frame = 0;
        moveSprite0X = eventX;
        moveSprite0Y = eventY;
        moveSprite0Width = 16;
        moveSprite0Height = 16;
        /* the first arm step after 40 frames, then one every 20 */
        eventStepTimer--;
        if (eventStepTimer == 0) {
            eventStepTimer = 20;
            if (eventAnimFrame < FRAME_CATAPULT_LAST + 1)
                eventAnimFrame += 2;
            if (eventAnimFrame == FRAME_CATAPULT_THROWN)
                humanCatapultLaunched = 1;
        }
    }
    if (humanCatapultLaunched != 0) {
        moveSprite1Frame = eventAnimFrame - 2;
        /* mode 2: fly the arc; sets moveSprite0Frame = FRAMECMD_IMPACT at the end */
        Attack_MissileFlight(player, frame, 2);
        if (moveSprite0Frame == FRAMECMD_IMPACT) {
            moveSprite0X |= MOVE_ARRIVAL_BIT;
            moveSprite0Frame = 0;
        } else {
            moveSprite0Frame = frame / 150 + FRAME_HUMAN_FIRST;
        }
    }
    if ((short)(moveSprite0Height + moveSprite0Y) > STATUS_BAR_TOP)
        moveSprite0Height = STATUS_BAR_TOP - moveSprite0Y;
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
        spritePrevSheet[1] = SHEET_SMALL_TILES;
        spriteSheet[1] = SHEET_SMALL_TILES;
        spritePrevWidth[1] = moveSprite1Width;
        spriteWidth[1] = moveSprite1Width;
        spritePrev2Width[1] = moveSprite1Width;
        spritePrevHeight[1] = moveSprite1Height;
        spriteHeight[1] = moveSprite1Height;
        spritePrev2Height[1] = moveSprite1Height;
        /* was: OwnBlitter() */
        Blit_SaveRect(spritePrevScreenOffset[1], 1, moveSprite1Width, moveSprite1Height);
        /* was: DisownBlitter() */
        moveEffectCode = EFFECT_IMMIGRANTS;
    }
}

/* 0x99b386 Event_CowCatapult — action 0xd: the catapult throws a cow at the target city. */
void Event_CowCatapult(short player, short frame)
{
    short roll;
    short facingRight;

    if (frame == 0) {
        cowCatapultLaunched = 0;
        roll = rand() % 4 + 1;
        switch (roll) {
        case 1:
            sprintf(messageBuffer, STR_MooMissile, playerNames[player],
                    playerNames[players[player].actionTargetPlayer]);
            break;
        case 2:
            sprintf(messageBuffer, STR_BovineBomb, playerNames[player],
                    playerNames[players[player].actionTargetPlayer]);
            break;
        case 3:
            sprintf(messageBuffer, STR_Cattletech, playerNames[player],
                    playerNames[players[player].actionTargetPlayer]);
            break;
        case 4:
            sprintf(messageBuffer, STR_CattleCannon, playerNames[player],
                    playerNames[players[player].actionTargetPlayer]);
            break;
        }
        if (moveShowMessages != 0)
            StatusBar_Print(messageBuffer);
        /* mode 1: set up the flight arc toward the target city */
        Attack_MissileFlight(player, 0, 1);
        eventX = LAUNCH_SITE_X[player] - 4;
        eventY = LAUNCH_SITE_Y[player] - 4;
        eventDestX = players[players[player].actionTargetPlayer].cityX[players[player].actionTargetCity] + 8;
        eventDestY = players[players[player].actionTargetPlayer].cityY[players[player].actionTargetCity] - 16;
        facingRight = eventX < eventDestX;
        if (facingRight != catapultFramesFlipped) {
            eventStepCounter = FRAME_CATAPULT_FIRST;
            do {
                Gfx_FlipFrameHorizontal(SPRITE_OFFSETS[eventStepCounter], 32, 32);
                eventStepCounter += 2;
            } while (eventStepCounter < FRAME_CATAPULT_THROWN);
            /* ORIGINAL BUG: the cow frames are flipped under the catapult's flag (catapultFramesFlipped) and keep
               no flag of their own, so after mixed human and cow catapult events the cows can fly backwards. */
            eventStepCounter = FRAME_COW_FIRST;
            do {
                Gfx_FlipFrameHorizontal(SPRITE_OFFSETS[eventStepCounter], 16, 16);
                eventStepCounter++;
            } while (eventStepCounter < FRAME_COW_LAST + 1);
            catapultFramesFlipped = facingRight;
        }
        spriteStartY[0] = eventY;
        spritePrevShift[0] = eventX;
        spritePrev2Shift[0] = eventX;
        spriteScreenOffset[0] = screenOffset(eventX, eventY);
        moveSpriteImpactDone[0] = 0;
        spriteStartY[1] = eventY;
        spritePrevShift[1] = eventX;
        spritePrev2Shift[1] = eventX;
        spriteScreenOffset[1] = screenOffset(eventX, eventY);
        moveSpriteImpactDone[1] = 0;
        spriteFramePeriod[0] = 0;
        spriteFrameTimer[0] = 0;
        spriteLastFrame[0] = 0;
        spriteFrame[0] = 0;
        spriteLoopFrame[0] = 0;
        spriteFrame[1] = 0;
        spriteLoopFrame[1] = 0;
        spriteLastFrame[1] = 0;
        spriteFramePeriod[1] = 0;
        spriteFrameTimer[1] = 0;
        eventStepTimer = 40;
        eventStepCounter = 0;
        eventAnimFrame = FRAME_CATAPULT_FIRST;
        spritePrevScreenOffset[0] = spriteScreenOffset[0];
        spritePrevScreenOffset[1] = spriteScreenOffset[1];
        spritePrev2ScreenOffset[0] = spriteScreenOffset[0];
        spritePrev2ScreenOffset[1] = spriteScreenOffset[1];
    }
    if (frame < MOVE_FRAMES) {
        moveSprite1Frame = eventAnimFrame;
        moveSprite1X = eventX;
        moveSprite1Y = eventY;
        moveSprite1Width = 32;
        moveSprite1Height = 32;
        moveSprite0Frame = 0;
        moveSprite0X = eventX;
        moveSprite0Y = eventY;
        moveSprite0Width = 16;
        moveSprite0Height = 16;
        /* the first arm step after 40 frames, then one every 20 */
        eventStepTimer--;
        if (eventStepTimer == 0) {
            eventStepTimer = 20;
            if (eventAnimFrame < FRAME_CATAPULT_LAST + 1)
                eventAnimFrame += 2;
            if (eventAnimFrame == FRAME_CATAPULT_THROWN)
                cowCatapultLaunched = 1;
        }
    }
    /* (the height clip comes before the flight here; Event_HumanCatapult does it after) */
    if ((short)(moveSprite0Height + moveSprite0Y) > STATUS_BAR_TOP)
        moveSprite0Height = STATUS_BAR_TOP - moveSprite0Y;
    if (cowCatapultLaunched != 0) {
        moveSprite1Frame = eventAnimFrame - 2;
        /* mode 2: fly the arc; sets moveSprite0Frame = FRAMECMD_IMPACT at the end */
        Attack_MissileFlight(player, frame, 2);
        if (moveSprite0Frame == FRAMECMD_IMPACT) {
            moveSprite0X |= MOVE_ARRIVAL_BIT;
            moveSprite0Frame = 0;
        } else {
            moveSprite0Frame = frame / 150 + FRAME_COW_FIRST;
        }
    }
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
        spritePrevSheet[1] = SHEET_SMALL_TILES;
        spriteSheet[1] = SHEET_SMALL_TILES;
        spritePrevWidth[1] = moveSprite1Width;
        spriteWidth[1] = moveSprite1Width;
        spritePrev2Width[1] = moveSprite1Width;
        spritePrevHeight[1] = moveSprite1Height;
        spriteHeight[1] = moveSprite1Height;
        spritePrev2Height[1] = moveSprite1Height;
        /* was: OwnBlitter() */
        Blit_SaveRect(spritePrevScreenOffset[1], 1, moveSprite1Width, moveSprite1Height);
        /* was: DisownBlitter() */
        players[player].actionAmount = (rand() % 5 + 1) * 5;
        moveEffectCode = EFFECT_COW_STAMPEDE;
    }
}

/* 0x99b8e2 Event_StorkBabyBoom — action 9: a stork flies in from the screen edge and drops a bundle on the city. */
void Event_StorkBabyBoom(short player, short frame)
{
    short gone;
    short bundleY;

    if (frame == 0) {
        storkArrived = 0;
        switch (rand() % 4) {
        case 0:
            sprintf(messageBuffer, STR_ProcreateProfusely, playerNames[player]);
            break;
        case 1:
            sprintf(messageBuffer, STR_StorkDelivery, playerNames[player]);
            break;
        case 2:
            sprintf(messageBuffer, STR_BabyBoom, playerNames[player]);
            break;
        case 3:
            sprintf(messageBuffer, STR_FertilityDrug, playerNames[player]);
            break;
        }
        if (moveShowMessages != 0)
            StatusBar_Print(messageBuffer);
        storkDropOffset = 0;
        eventX = 290;
        eventDestX = players[players[player].actionTargetPlayer].cityX[players[player].actionTargetCity] - 4;
        eventDestY = players[players[player].actionTargetPlayer].cityY[players[player].actionTargetCity] - 24;
        if (eventDestX < 4)
            eventDestX = 4;
        if (eventDestY < 1)
            eventDestY = 1;
        /* ORIGINAL BUG: the drop distance is destY - cityY, which is negative (-24 normally), so the test
           storkDropOffset >= storkDropDistance below is true on the first drop step and the bundle vanishes at
           once instead of falling. */
        storkDropDistance = eventDestY
            - players[players[player].actionTargetPlayer].cityY[players[player].actionTargetCity];
        eventY = eventDestY;
        /* target in the right half: fly in from the left */
        storkFacingRight = eventDestX > 160;
        if (storkFacingRight != storkFramesFlipped) {
            eventStepCounter = FRAME_STORK_FIRST;
            do {
                Gfx_FlipFrameHorizontal(SPRITE_OFFSETS[eventStepCounter], 32, 16);
                eventStepCounter += 2;
            } while (eventStepCounter < FRAME_STORK_LAST + 1);
            eventStepCounter = FRAME_BUNDLE_FIRST;
            do {
                Gfx_FlipFrameHorizontal(SPRITE_OFFSETS[eventStepCounter], 16, 16);
                eventStepCounter++;
            } while (eventStepCounter < FRAME_BUNDLE_LAST + 1);
            storkFramesFlipped = storkFacingRight;
        }
        if (storkFacingRight == 0)
            eventX = 290;
        else
            eventX = 0;
        spriteStartY[0] = eventY;
        spriteScreenOffset[0] = screenOffset(eventX, eventY);
        moveSpriteImpactDone[0] = 0;
        spriteStartY[1] = eventY + 10;
        /* (the slot-1 shift is +10 facing right, the bundle x below +11) */
        spritePrevShift[1] = eventX + (storkFacingRight == 0 ? 6 : 10);
        spriteScreenOffset[1] = screenOffset(eventX, eventY);
        moveSpriteImpactDone[1] = 0;
        spriteFrame[0] = FRAME_STORK_ANIM_FIRST;
        spriteLoopFrame[0] = FRAME_STORK_ANIM_FIRST;
        spriteLastFrame[0] = FRAME_STORK_ANIM_LAST;
        spriteFramePeriod[0] = 6;
        spriteFrameTimer[0] = 6;
        spriteFrame[1] = FRAME_BUNDLE_FIRST;
        spriteLoopFrame[1] = FRAME_BUNDLE_FIRST;
        spriteLastFrame[1] = FRAME_BUNDLE_LAST;
        spriteFramePeriod[1] = 10;
        spriteFrameTimer[1] = 10;
        eventStepTimer = 2;
        eventStepCounter = 0;
        spritePrevShift[0] = eventX;
        spritePrevScreenOffset[0] = spriteScreenOffset[0];
        spritePrevScreenOffset[1] = spriteScreenOffset[1];
        spritePrev2ScreenOffset[0] = spriteScreenOffset[0];
        spritePrev2ScreenOffset[1] = spriteScreenOffset[1];
        spritePrev2Shift[0] = eventX;
        spritePrev2Shift[1] = spritePrevShift[1];
    }
    if (frame < MOVE_FRAMES) {
        moveSprite0X = eventX;
        if (storkFacingRight == 0)
            gone = eventX < 1;
        else
            gone = eventX > 291;
        if (gone) {
            moveSprite0Frame = 0;
            if (storkArrived == 0) {
                moveSprite0X = eventX | MOVE_ARRIVAL_BIT;
                storkArrived = 1;
            }
        } else {
            moveSprite0Frame = FRAMECMD_KEEP_ANIM;
        }
        moveSprite0Y = eventY;
        moveSprite0Width = 32;
        moveSprite0Height = 16;
        if (storkDropOffset == 0) {
            moveSprite1Frame = FRAMECMD_KEEP_ANIM;
            moveSprite1X = eventX + (storkFacingRight == 0 ? 6 : 11);
            bundleY = eventY;
        } else {
            if (storkDropOffset < storkDropDistance) {
                moveSprite1Frame = FRAMECMD_KEEP_ANIM;
            } else {
                moveSprite1Frame = 0;
                if (storkArrived == 0) {
                    moveSprite0X |= MOVE_ARRIVAL_BIT;
                    storkArrived = 1;
                }
            }
            moveSprite1X = eventDestX + (storkFacingRight == 0 ? 6 : 11);
            bundleY = storkDropOffset + eventY;
        }
        moveSprite1Y = bundleY + 10;
        moveSprite1Width = 16;
        moveSprite1Height = 16;
        /* one pixel every 2 frames; the drop starts when the bird reaches destX */
        eventStepTimer--;
        if (eventStepTimer == 0) {
            if (storkDropOffset != 0)
                storkDropOffset++;
            eventStepTimer = 2;
            if (storkFacingRight == 0) {
                eventX--;
                if (eventX <= eventDestX)
                    storkDropOffset = 1;
            } else {
                eventX++;
                if (eventDestX <= eventX)
                    storkDropOffset = 1;
            }
        }
    } else {
        moveSprite0Frame = FRAMECMD_CLEAR;
        moveSprite1Frame = 0;
    }
    if (moveSprite0Y < 0)
        moveSprite0Y = 0;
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
        spriteSheet[1] = SHEET_SMALL_TILES;
        spritePrevSheet[1] = SHEET_SMALL_TILES;
        spritePrevWidth[1] = moveSprite1Width;
        spriteWidth[1] = moveSprite1Width;
        spritePrev2Width[1] = moveSprite1Width;
        spritePrevHeight[1] = moveSprite1Height;
        spriteHeight[1] = moveSprite1Height;
        spritePrev2Height[1] = moveSprite1Height;
        /* was: OwnBlitter() */
        Blit_SaveRect(spritePrevScreenOffset[1], 1, moveSprite1Width, moveSprite1Height);
        /* was: DisownBlitter() */
        players[player].actionAmount = (rand() % 5 + 1) * 5;
        moveEffectCode = EFFECT_STORK;
    }
}

/* 0x99be8c Event_L5ColonyLaunch — action 0xb: the player's first living city lifts off into space. */
void Event_L5ColonyLaunch(short player, short frame)
{
    short city;
    short population;
    short riseDelay;

    if (frame == 0) {
        switch (rand() % 4) {
        case 0:
            sprintf(messageBuffer, STR_LoosesCityToL5, playerNames[player]);
            break;
        case 1:
            sprintf(messageBuffer, STR_CityRisesAbove, playerNames[player]);
            break;
        case 2:
            sprintf(messageBuffer, STR_CityLostToSpace, playerNames[player]);
            break;
        case 3:
            sprintf(messageBuffer, STR_CityGoesHigh, playerNames[player]);
            break;
        }
        if (moveShowMessages != 0)
            StatusBar_Print(messageBuffer);
        city = 0;
        do {
            if (players[player].cityPopulation[city] != 0)
                break;
            city++;
        } while (city < CITIES_PER_PLAYER);
        /* ORIGINAL BUG: with no living city, city = 5 and every [city] access below reads or writes one past the
           arrays. In the packed 0x7a-byte Player record cityX[5] is cityY[0], cityY[5] is cityPopulation[0] and
           cityPopulation[5] is the first word of pad_4a, which is what these accesses then hit. Presumably
           unreachable: a player without cities does not act. */
        l5CityIndex = city;
        players[player].actionAmount = players[player].cityPopulation[city];
        players[player].actionTargetCity = city;
        /* city icon by population; the town threshold is 21 here (the map's city redraw uses 20) */
        population = players[player].cityPopulation[city];
        if (population >= 60)
            l5CityIconFrame = FRAME_CITY_DOME;
        else if (population >= 30)
            l5CityIconFrame = FRAME_CITY_TOWER;
        else if (population >= 21)
            l5CityIconFrame = FRAME_CITY_TOWN;
        else if (population >= 10)
            l5CityIconFrame = FRAME_CITY_HOUSE;
        else if (population >= 5)
            l5CityIconFrame = FRAME_CITY_HUT;
        else if (population == 0)
            l5CityIconFrame = FRAME_CITY_RUINS;
        else
            l5CityIconFrame = FRAME_CITY_TENT;
        eventX = players[player].cityX[l5CityIndex];
        eventY = players[player].cityY[l5CityIndex];
        eventDestY = 0;
        spriteScreenOffset[0] = screenOffset(eventX, eventY);
        moveSpriteImpactDone[0] = 0;
        /* the exhaust flame sits just under the city icon */
        spriteStartY[1] = eventY + 15;
        if (l5CityIconFrame == FRAME_CITY_HUT)
            spriteStartY[1] = eventY + 10;
        if (l5CityIconFrame == FRAME_CITY_HOUSE)
            spriteStartY[1] = spriteStartY[1] - 3;
        spriteScreenOffset[1] = screenOffset(eventX, eventY);
        moveSpriteImpactDone[1] = 0;
        spriteFrame[0] = l5CityIconFrame;
        spriteLoopFrame[0] = l5CityIconFrame;
        spriteLastFrame[0] = l5CityIconFrame;
        spriteFramePeriod[0] = 1;
        spriteFrameTimer[0] = 1;
        spriteFrame[1] = FRAME_L5_FLAME;
        spriteLoopFrame[1] = FRAME_L5_FLAME;
        spriteLastFrame[1] = FRAME_L5_FLAME;
        spriteFramePeriod[1] = 1;
        spriteFrameTimer[1] = 1;
        /* the city rises 1 pixel per eventStepCounter frames, starting at 12 and speeding up to 2 */
        eventStepTimer = 12;
        eventStepCounter = 12;
        eventDestX = eventX;
        spritePrevShift[0] = eventX;
        spritePrevShift[1] = eventX;
        spriteStartY[0] = eventY;
        spritePrevScreenOffset[0] = spriteScreenOffset[0];
        spritePrevScreenOffset[1] = spriteScreenOffset[1];
        spritePrev2ScreenOffset[0] = spriteScreenOffset[0];
        spritePrev2ScreenOffset[1] = spriteScreenOffset[1];
        spritePrev2Shift[0] = eventX;
        spritePrev2Shift[1] = eventX;
    }
    riseDelay = eventStepCounter;
    if (frame < MOVE_FRAMES) {
        moveSprite0Frame = FRAMECMD_KEEP_ANIM;
        moveSprite0X = eventX;
        moveSprite0Y = eventY;
        moveSprite0Width = 16;
        moveSprite0Height = 16;
        moveSprite1Frame = FRAMECMD_KEEP_ANIM;
        moveSprite1X = eventX + 4;
        moveSprite1Y = eventY + 15;
        if (l5CityIconFrame == FRAME_CITY_HUT)
            moveSprite1Y = eventY + 10;
        if (l5CityIconFrame == FRAME_CITY_HOUSE)
            moveSprite1Y = moveSprite1Y - 3;
        moveSprite1Width = 16;
        moveSprite1Height = 8;
        eventStepTimer--;
        if (eventStepTimer == 0) {
            eventY--;
            if (eventY < 2) {
                /* the step timer is not reloaded here; it runs on below zero until frame 800 */
                moveSprite1Frame = 0;
                moveSprite0Frame = 0;
                moveSprite0X = eventX | MOVE_ARRIVAL_BIT;
            } else {
                if (eventStepCounter > 2)
                    eventStepCounter--;
                eventStepTimer = riseDelay;
            }
        }
    } else {
        moveSprite0Frame = FRAMECMD_CLEAR;
        moveSprite1Frame = 0;
    }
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
        spritePrevSheet[1] = SHEET_BIG_TILES;
        spriteSheet[1] = SHEET_BIG_TILES;
        spritePrevWidth[1] = moveSprite1Width;
        spriteWidth[1] = moveSprite1Width;
        spritePrev2Width[1] = moveSprite1Width;
        spritePrevHeight[1] = moveSprite1Height;
        spriteHeight[1] = moveSprite1Height;
        spritePrev2Height[1] = moveSprite1Height;
        /* was: OwnBlitter() */
        Blit_SaveRect(spritePrevScreenOffset[1], 1, moveSprite1Width, moveSprite1Height);
        /* was: DisownBlitter() */
        players[player].cityPopulation[l5CityIndex] = 0;
        spriteCount = 2;
        cityRedrawIndex = l5CityIndex;
        cityRedrawPlayer = player;
        cityRedrawPending = 1;
        moveEffectCode = EFFECT_L5_COLONY;
    }
}

/* 0x99c388 Event_Earthquake — action 0x56: a crack opens under the player's city and the city sinks into it. */
void Event_Earthquake(short player, short frame)
{
    short population;

    if (frame == 0) {
        switch (rand() % 4) {
        case 0:
            sprintf(messageBuffer, STR_SuffersEarthquake, playerNames[player]);
            break;
        case 1:
            sprintf(messageBuffer, STR_SeismicCatastrophy, playerNames[player]);
            break;
        case 2:
            sprintf(messageBuffer, STR_HitByBigOne, playerNames[player]);
            break;
        case 3:
            sprintf(messageBuffer, STR_ShakesRattlesRolls, playerNames[player]);
            break;
        }
        if (moveShowMessages != 0)
            StatusBar_Print(messageBuffer);
        /* city icon by population; the town threshold is 21 here (the map's city redraw uses 20) */
        population = players[player].cityPopulation[players[player].actionTargetCity];
        if (population >= 60)
            quakeCityIconFrame = FRAME_CITY_DOME;
        else if (population >= 30)
            quakeCityIconFrame = FRAME_CITY_TOWER;
        else if (population >= 21)
            quakeCityIconFrame = FRAME_CITY_TOWN;
        else if (population >= 10)
            quakeCityIconFrame = FRAME_CITY_HOUSE;
        else if (population >= 5)
            quakeCityIconFrame = FRAME_CITY_HUT;
        else if (population == 0)
            quakeCityIconFrame = FRAME_CITY_RUINS;
        else
            quakeCityIconFrame = FRAME_CITY_TENT;
        eventX = players[player].cityX[players[player].actionTargetCity];
        eventY = players[player].cityY[players[player].actionTargetCity];
        spriteScreenOffset[0] = screenOffset(eventX, eventY);
        moveSpriteImpactDone[0] = 0;
        spriteStartY[1] = eventY + 16;
        spriteScreenOffset[1] = screenOffset(eventX, eventY);
        moveSpriteImpactDone[1] = 0;
        quakeCityHeight = 16;
        eventAnimFrame = FRAME_QUAKE_CRACK_FIRST;
        quakeTimer = 16;
        spritePrevShift[0] = eventX;
        spritePrevShift[1] = eventX;
        spriteStartY[0] = eventY;
        spritePrevScreenOffset[0] = spriteScreenOffset[0];
        spritePrevScreenOffset[1] = spriteScreenOffset[1];
        spritePrev2ScreenOffset[0] = spriteScreenOffset[0];
        spritePrev2ScreenOffset[1] = spriteScreenOffset[1];
        spritePrev2Shift[0] = eventX;
        spritePrev2Shift[1] = eventX;
    }
    if (frame < MOVE_FRAMES) {
        moveSprite0Frame = quakeCityIconFrame;
        moveSprite0X = eventX;
        moveSprite0Y = (eventY + 16) - quakeCityHeight;
        moveSprite0Width = 16;
        /* ORIGINAL BUG: quakeCityHeight stops at 1 (below), so this branch and its arrival bit never happen and
           the EFFECT_EARTHQUAKE messages of Map_ShowMovements are never shown. The city is still emptied at
           frame 0. */
        if (quakeCityHeight == 0) {
            moveSprite0Frame = 0;
            moveSprite0Height = 1;
            moveSprite0X = eventX | MOVE_ARRIVAL_BIT;
        } else {
            moveSprite0Height = quakeCityHeight;
        }
        moveSprite1Frame = eventAnimFrame;
        moveSprite1X = eventX - 8;
        moveSprite1Y = eventY + 9;
        moveSprite1Width = 32;
        moveSprite1Height = 16;
        /* 16 frames per crack frame, then the city sinks 1 row every 10 frames */
        quakeTimer--;
        if (quakeTimer == 0) {
            if (eventAnimFrame < FRAME_QUAKE_CRACK_LAST - 1) {
                eventAnimFrame += 2;
                quakeTimer = 16;
            }
            if (eventAnimFrame == FRAME_QUAKE_CRACK_LAST) {
                if (quakeCityHeight > 1)
                    quakeCityHeight--;
                quakeTimer = 10;
            }
        }
    } else {
        moveSprite0Frame = FRAMECMD_CLEAR;
        moveSprite1Frame = FRAMECMD_CLEAR;
    }
    /* keep the crack on screen */
    if (moveSprite1X < 0)
        moveSprite1X = 0;
    if ((short)(moveSprite1X + 32) > SCREEN_WIDTH - 1)
        moveSprite1X = SCREEN_WIDTH - 1 - 32;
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
        spritePrevSheet[1] = SHEET_SMALL_TILES;
        spriteSheet[1] = SHEET_SMALL_TILES;
        spritePrevWidth[1] = moveSprite1Width;
        spriteWidth[1] = moveSprite1Width;
        spritePrev2Width[1] = moveSprite1Width;
        spritePrevHeight[1] = moveSprite1Height;
        spriteHeight[1] = moveSprite1Height;
        spritePrev2Height[1] = moveSprite1Height;
        /* was: OwnBlitter() */
        Blit_SaveRect(spritePrevScreenOffset[1], 1, moveSprite1Width, moveSprite1Height);
        /* was: DisownBlitter() */
        players[player].cityPopulation[players[player].actionTargetCity] = 0;
        cityRedrawPlayer = player;
        cityRedrawIndex = players[player].actionTargetCity;
        cityRedrawPending = 1;
    }
    moveEffectCode = EFFECT_EARTHQUAKE;
}

/* 0x99c812 Anim_MissileReady — action 2: silo doors open at the leader and a missile rises out. */
void Anim_MissileReady(short player, short frame)
{
    if (frame == 0) {
        switch (rand() % 4) {
        case 0:
            sprintf(messageBuffer, STR_ReadiesLoneMissile, playerNames[player]);
            break;
        case 1:
            sprintf(messageBuffer, STR_PreparesMissileLaunch, playerNames[player]);
            break;
        case 2:
            sprintf(messageBuffer, STR_MissileOnLaunchPad, playerNames[player]);
            break;
        case 3:
            sprintf(messageBuffer, STR_PreparesMissileStrike, playerNames[player]);
            break;
        }
        if (moveShowMessages != 0)
            StatusBar_Print(messageBuffer);
        eventAnimFrame = FRAME_SILO_DOOR_FIRST;
        eventX = LAUNCH_SITE_X[player];
        eventY = LAUNCH_SITE_Y[player] + 8;
        spriteScreenOffset[0] = screenOffset(eventX, eventY);
        moveSpriteImpactDone[0] = 0;
        spriteScreenOffset[1] = screenOffset(eventX, eventY);
        moveSpriteImpactDone[1] = 0;
        missileRaiseHeight = 0;
        spritePrevShift[0] = eventX;
        spritePrevShift[1] = eventX;
        spriteStartY[0] = eventY;
        spriteStartY[1] = eventY;
        spritePrevScreenOffset[0] = spriteScreenOffset[0];
        spritePrevScreenOffset[1] = spriteScreenOffset[1];
        spritePrev2ScreenOffset[0] = spriteScreenOffset[0];
        spritePrev2ScreenOffset[1] = spriteScreenOffset[1];
        spritePrev2Shift[0] = eventX;
        spritePrev2Shift[1] = eventX;
    }
    if (frame < MOVE_FRAMES) {
        if (missileRaiseHeight == 0)
            moveSprite0Frame = 0;
        else
            moveSprite0Frame = BIG_FRAME_MISSILE;
        moveSprite0X = eventX;
        moveSprite0Y = (eventY + 1) - missileRaiseHeight;
        moveSprite0Width = 16;
        if (missileRaiseHeight == 0)
            moveSprite0Height = 1;
        else
            moveSprite0Height = missileRaiseHeight;
        moveSprite1Frame = eventAnimFrame;
        moveSprite1X = eventX - 4;
        moveSprite1Y = eventY;
        moveSprite1Width = 16;
        moveSprite1Height = 16;
        /* 8 frames on, 8 frames off: the doors open and the missile rises 16 rows */
        if ((frame & 8) != 0) {
            if (eventAnimFrame < FRAME_SILO_DOOR_LAST)
                eventAnimFrame++;
            if (missileRaiseHeight < 16)
                missileRaiseHeight++;
        }
    } else {
        moveSprite0Frame = FRAMECMD_CLEAR;
        moveSprite1Frame = FRAMECMD_CLEAR;
    }
    if (frame == 0) {
        spritePrevSheet[0] = SHEET_BIG_TILES;
        spriteSheet[0] = SHEET_BIG_TILES;
        spritePrevWidth[0] = moveSprite0Width;
        spriteWidth[0] = moveSprite0Width;
        spritePrev2Width[0] = moveSprite0Width;
        spritePrevHeight[0] = moveSprite0Height;
        spriteHeight[0] = moveSprite0Height;
        spritePrev2Height[0] = moveSprite0Height;
        /* was: OwnBlitter() */
        Blit_SaveRect(spritePrevScreenOffset[0], 0, moveSprite0Width, moveSprite0Height);
        /* was: DisownBlitter() */
        spritePrevSheet[1] = SHEET_SMALL_TILES;
        spriteSheet[1] = SHEET_SMALL_TILES;
        spritePrevWidth[1] = moveSprite1Width;
        spriteWidth[1] = moveSprite1Width;
        spritePrev2Width[1] = moveSprite1Width;
        spritePrevHeight[1] = moveSprite1Height;
        spriteHeight[1] = moveSprite1Height;
        spritePrev2Height[1] = moveSprite1Height;
        /* was: OwnBlitter() */
        Blit_SaveRect(spritePrevScreenOffset[1], 1, moveSprite1Width, moveSprite1Height);
        /* was: DisownBlitter() */
    }
    /* UNCERTAIN: 0x10 is EFFECT_STORK's value; harmless because this handler never sets the arrival bit. */
    moveEffectCode = 0x10;
}

/* 0x99cb6c Anim_DefenseDeploy — action 7: the defense icon at the leader pulses through frames 0x35..0x3b. */
void Anim_DefenseDeploy(short player, short frame)
{
    short expired;

    if (frame == 0) {
        AI_ReactToAction(player, AIEV_DEFENSE, player, 0);
        switch (rand() % 4) {
        case 0:
            sprintf(messageBuffer, STR_DeploysDefense, playerNames[player]);
            break;
        case 1:
            sprintf(messageBuffer, STR_DefensivePosture, playerNames[player]);
            break;
        case 2:
            sprintf(messageBuffer, STR_PreparesForImpact, playerNames[player]);
            break;
        case 3:
            sprintf(messageBuffer, STR_StrategicDefense, playerNames[player]);
            break;
        }
        if (moveShowMessages != 0)
            StatusBar_Print(messageBuffer);
        moveSpriteImpactDone[0] = 0;
        eventX = LAUNCH_SITE_X[player];
        eventY = LAUNCH_SITE_Y[player];
        spriteScreenOffset[0] = screenOffset(eventX, eventY);
        eventAnimFrame = FRAME_DEFENSE_FIRST;
        eventStepCounter = 10;
        eventMoveDir = 1;   /* (used as the frame step, +1 / -1) */
        spritePrevShift[0] = eventX;
        spriteStartY[0] = eventY;
        spritePrevScreenOffset[0] = spriteScreenOffset[0];
        spritePrev2ScreenOffset[0] = spriteScreenOffset[0];
        spritePrev2Shift[0] = eventX;
    }
    /* (no frame >= 800 branch: the last command stays in the block) */
    if (frame < MOVE_FRAMES) {
        moveSprite0Frame = eventAnimFrame;
        moveSprite0X = LAUNCH_SITE_X[player];
        moveSprite0Y = LAUNCH_SITE_Y[player];
        moveSprite0Height = 16;
        moveSprite0Width = 16;
        /* each frame shows for 11 calls: the counter is tested before its decrement */
        expired = eventStepCounter == 0;
        eventStepCounter--;
        if (expired) {
            eventAnimFrame = eventMoveDir + eventAnimFrame;
            if (eventAnimFrame == FRAME_DEFENSE_LAST)
                eventMoveDir = -1;
            if (eventAnimFrame == FRAME_DEFENSE_FIRST)
                eventMoveDir = 1;
            eventStepCounter = 10;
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

/* port: chunky replacement for the per-plane bit reversal of 0x99ce22: mirror `width` pixels of row y in place. */
static void Gfx_MirrorRow(Bitmap *bm, short x0, short y, short width)
{
    unsigned char *a;
    unsigned char *b;
    unsigned char t;

    if (bm == 0 || y < 0 || y >= bm->height || x0 < 0 || x0 + width > bm->width)
        return;
    a = bm->pixels + (long)y * bm->width + x0;
    b = a + width - 1;
    while (a < b) {
        t = *a;
        *a = *b;
        *b = t;
        a++;
        b--;
    }
}

/* 0x99ce22 Gfx_FlipFrameHorizontal — mirror a 16- or 32-pixel-wide frame of the small-tiles sheet in place
   (5 planes + mask). sheetOffset is the frame's byte offset in the 40-byte-per-row sheet (SPRITE_OFFSETS value). */
void Gfx_FlipFrameHorizontal(short sheetOffset, short width, short height)
{
    short row;
    short x0;
    short y;

    /* was: per row, for the 5 planes of smallTilesBitMap and then the smallTilesMask plane, bit-reverse the word
       (width 16) or the long (width 32) at plane + offset, then offset += 0x28. On chunky bitmaps the 5 planes
       are one pixel row, so each row is mirrored once in the tiles and once in the mask. Any other width: nothing. */
    x0 = (sheetOffset % SCREEN_ROW_BYTES) * 8;
    y = sheetOffset / SCREEN_ROW_BYTES;
    if (width == 16) {
        for (row = 0; row < height; row++) {
            Gfx_MirrorRow(smallTilesBitMap, x0, y, 16);
            Gfx_MirrorRow(smallTilesMask, x0, y, 16);
            y++;
        }
    }
    if (width == 32) {
        for (row = 0; row < height; row++) {
            Gfx_MirrorRow(smallTilesBitMap, x0, y, 32);
            Gfx_MirrorRow(smallTilesMask, x0, y, 32);
            y++;
        }
    }
}

/* 0x99cf2e Synth_PlayBuffer — play the synthBuffer waveform on the shared audio request (stops the previous
   sound). */
void Synth_PlayBuffer(short cycles, short period, short volume)
{
    if (audioIORequest != 0)
        Sound_Stop(audioIORequest);
    audioIORequest = Sound_Play((char *)synthBuffer, synthBufferLength, cycles, period, volume, 0);
}

/* 0x99cf70 Synth_PlayClick — build a 506-byte triangle ping and play it at period 700 + periodAdd. */
void Synth_PlayClick(short periodAdd)
{
    short amplitude;

    /* +a, -a pairs with a rising 1..126, then falling 127..1 */
    synthBufferLength = 0;
    amplitude = 1;
    do {
        synthBuffer[synthBufferLength++] = (signed char)amplitude;
        synthBuffer[synthBufferLength++] = (signed char)-amplitude;
        amplitude++;
    } while (amplitude < 127);
    amplitude = 127;
    do {
        synthBuffer[synthBufferLength++] = (signed char)amplitude;
        synthBuffer[synthBufferLength++] = (signed char)-amplitude;
        amplitude--;
    } while (amplitude > 0);
    Synth_PlayBuffer(1, periodAdd + 700, 14);
}

/* 0x99d008 Synth_PlayTriangleUnused — the same 506-byte ping at period 900, volume 32 (no callers). */
void Synth_PlayTriangleUnused(void)
{
    short amplitude;

    synthBufferLength = 0;
    amplitude = 1;
    do {
        synthBuffer[synthBufferLength++] = (signed char)amplitude;
        synthBuffer[synthBufferLength++] = (signed char)-amplitude;
        amplitude++;
    } while (amplitude < 127);
    amplitude = 127;
    do {
        synthBuffer[synthBufferLength++] = (signed char)amplitude;
        synthBuffer[synthBufferLength++] = (signed char)-amplitude;
        amplitude--;
    } while (amplitude > 0);
    Synth_PlayBuffer(1, 900, 32);
}

/* 0x99d09a Synth_PlayNoiseBurst — 128 bytes of decaying noise (the typing click); level 0 or 1 sets pitch and
   volume. */
void Synth_PlayNoiseBurst(short level)
{
    short range;
    short value;

    synthBufferLength = 0;
    range = 255;
    do {
        value = (rand() % range + 1) - range / 2;
        synthBuffer[synthBufferLength++] = (signed char)value;
        range -= 2;
    } while (range > 0);
    Synth_PlayBuffer(1, level * 450 + 127, level * 2 + 10);
}

/* 0x99d17a EndGame_LeaderBounce — the winning leader jumps up and down four times behind the podium. */
void EndGame_LeaderBounce(short player)
{
    short portrait;
    short bounce;
    short lift;
    short bodyFrame;
    short n;
    Bitmap *target;

    portrait = LEADER_PORTRAIT_INDEX[playerLeader[player]];
    Display_ShowBuffer();
    bounce = 4;
    while (bounce-- != 0) {
        if (audioIORequest != 0)
            Sound_Stop(audioIORequest);
        /* the "iwon" sample loaded into the sndDoor buffer */
        if (sndDoor != 0)
            audioIORequest = Sound_Play((char *)sndDoor, 0x1719, 1, 370, 32, 0);
        /* up: 1 frame per step for the first 6 pixels, then 2, then 3 (slowing at the top) */
        lift = 0;
        do {
            target = displayBitMap;
            if (blitTargetIsDisplay != 0)
                target = backgroundBitMap;
            /* was: BltBitMap(&panelBitMap, 148, 73, target, 148, 73, 80, 74, 0xc0, 0xff, NULL) */
            blit(panelBitMap, 148, 73, target, 148, 73, 80, 74, 0);
            bodyFrame = (lift / 6) * 5 + BIG_FRAME_WINNER_BODY;
            /* was: OwnBlitter() */
            Blit_DrawMasked(SPRITE_OFFSETS[bodyFrame], screenOffset(148, 93 - lift), 148, 80, 0, 52,
                            SHEET_BIG_TILES);
            /* was: DisownBlitter() */
            /* was: OwnBlitter() */
            Blit_DrawMasked(SPRITE_OFFSETS[portrait * 2], screenOffset(171, 85 - lift), 171, 32, 0, 32,
                            SHEET_BIG_TILES);
            /* was: DisownBlitter() */
            blitTargetIsDisplay = 1 - blitTargetIsDisplay;
            Display_ShowBuffer();
            for (n = lift / 6 + 1; n > 0; n--)
                waitFrames(1);  /* was: WaitTOF() */
            lift++;
        } while (lift < 16);
        /* down: the restore starts 3 rows higher */
        lift = 15;
        do {
            bodyFrame = (lift / 6) * 5 + BIG_FRAME_WINNER_BODY;
            target = displayBitMap;
            if (blitTargetIsDisplay != 0)
                target = backgroundBitMap;
            /* was: BltBitMap(&panelBitMap, 148, 70, target, 148, 70, 80, 77, 0xc0, 0xff, NULL) */
            blit(panelBitMap, 148, 70, target, 148, 70, 80, 77, 0);
            /* was: OwnBlitter() */
            Blit_DrawMasked(SPRITE_OFFSETS[bodyFrame], screenOffset(148, 93 - lift), 148, 80, 0, 52,
                            SHEET_BIG_TILES);
            /* was: DisownBlitter() */
            /* was: OwnBlitter() */
            Blit_DrawMasked(SPRITE_OFFSETS[portrait * 2], screenOffset(171, 85 - lift), 171, 32, 0, 32,
                            SHEET_BIG_TILES);
            /* was: DisownBlitter() */
            blitTargetIsDisplay = 1 - blitTargetIsDisplay;
            Display_ShowBuffer();
            for (n = lift / 6 + 1; n > 0; n--)
                waitFrames(1);  /* was: WaitTOF() */
            lift--;
        } while (lift >= 0);
    }
    /* clear the leader from both buffers */
    target = displayBitMap;
    if (blitTargetIsDisplay != 0)
        target = backgroundBitMap;
    /* was: BltBitMap(&panelBitMap, 148, 73, target, 148, 73, 80, 74, 0xc0, 0xff, NULL) */
    blit(panelBitMap, 148, 73, target, 148, 73, 80, 74, 0);
    blitTargetIsDisplay = 1 - blitTargetIsDisplay;
    Display_ShowBuffer();
    waitFrames(1);  /* was: WaitTOF() */
    target = displayBitMap;
    if (blitTargetIsDisplay != 0)
        target = backgroundBitMap;
    /* was: BltBitMap(&panelBitMap, 148, 73, target, 148, 73, 80, 74, 0xc0, 0xff, NULL) */
    blit(panelBitMap, 148, 73, target, 148, 73, 80, 74, 0);
    blitTargetIsDisplay = 1;
    Display_ShowBuffer();
    waitFrames(1);  /* was: WaitTOF() */
}

/* 0x99d586 Palette_SlowFadeIn — raise each colour nibble by 1 toward the target every 8 frames until equal. */
void Palette_SlowFadeIn(unsigned short *targetColors)
{
    short i;
    short n;
    short done;
    unsigned short want;
    unsigned short cur;
    unsigned short b;
    unsigned short g;
    unsigned short r;

    /* ORIGINAL BUG: nibbles are only ever incremented, so a target darker than currentPalette in any nibble never
       compares equal and this loops forever. */
    for (;;) {
        i = 0;
        do {
            want = targetColors[i];
            cur = currentPalette[i];
            b = cur & 0xf;
            g = (cur >> 4) & 0xf;
            r = (cur >> 8) & 0xf;
            if (b < (want & 0xf))
                b++;
            if (r < ((want >> 8) & 0xf))
                r++;
            if (g < ((want >> 4) & 0xf))
                g++;
            currentPalette[i] = b | (r << 8) | (g << 4);
            setColor(i, (r << 8) | (g << 4) | b);  /* was: SetRGB4(mainViewPort, i, r, g, b) */
            i++;
        } while (i < 32);
        done = 1;
        i = 0;
        do {
            if ((short)currentPalette[i] != (short)targetColors[i])
                done = 0;
            i++;
        } while (i < 32);
        if (done)
            break;
        n = 0;
        do {
            waitFrames(1);  /* was: WaitTOF() */
            n++;
        } while (n < 8);
    }
}

/* 0x99d700 Palette_SlowFadeOut — copy startColors to currentPalette, then lower every nibble by 1 each 8 frames
   down to black. */
void Palette_SlowFadeOut(unsigned short *startColors)
{
    short i;
    short n;
    short done;
    unsigned short cur;
    unsigned short b;
    unsigned short g;
    unsigned short r;

    i = 0;
    do {
        currentPalette[i] = startColors[i];
        i++;
    } while (i < 32);
    for (;;) {
        i = 0;
        do {
            cur = currentPalette[i];
            b = cur & 0xf;
            g = (cur >> 4) & 0xf;
            r = (cur >> 8) & 0xf;
            if ((currentPalette[i] & 0xf) != 0)
                b--;
            if (r != 0)
                r--;
            if (g != 0)
                g--;
            setColor(i, (r << 8) | (g << 4) | b);  /* was: SetRGB4(mainViewPort, i, r, g, b) */
            currentPalette[i] = b | (r << 8) | (g << 4);
            i++;
        } while (i < 32);
        done = 1;
        i = 0;
        do {
            if ((short)currentPalette[i] != 0)
                done = 0;
            i++;
        } while (i < 32);
        if (done)
            break;
        n = 0;
        do {
            waitFrames(1);  /* was: WaitTOF() */
            n++;
        } while (n < 8);
    }
}
