/*
 * resolve.c: the turn resolution of the original, Map_ShowMovements (0x98c3d8). Every living player's move is
 * animated on the world map (one action handler call per frame, frames 0..799) and its result is applied: the
 * arrival bit of a move sprite applies an event effect, the impact command rolls the attack outcome and starts
 * the explosion. A second pass lets the players that died this turn retaliate (AI_FinalRetaliation).
 * The copper server (Anim_CopperServer) draws a frame whenever animFrameRequest is set and then clears it.
 * Also: the strings of the function (0x98ee9e..0x98f4d3) and one port helper that paces the frames the
 * original ran without waiting for the copper server.
 */
#include "globals.h"
#include "data.h"
#include "constants.h"
#include "resolve.h"
#include "ai.h"
#include "attacks.h"
#include "core.h"
#include "events.h"
#include "gamesound.h"
#include "../engine/aztec.h"

/* Intuition IDCMP classes and codes the click test uses */
#define IDCMP_MOUSEBUTTONS 0x00000008L
#define IDCMP_MENUVERIFY   0x00002000L
#define SELECTDOWN 0x68
#define SELECTUP   0xe8
#define MENUCANCEL 2

static char STR_MillionLeaveFor[] = "%d Million leave %s for %s.";                       /* 0x98ee9e */
static char STR_NoOneLeavesFor[] = "No one leaves %s for %s.";                           /* 0x98eeba */
static char STR_GainsMillionDefect[] = "%s gains %d Million.";                           /* 0x98eed3 */
static char STR_GainsMillionStork[] = "%s gains %d Million.";                            /* 0x98eee8 */
static char STR_L5LostToStars[] = "%d million people are lost to the stars!";            /* 0x98eefd */
static char STR_L5EnterOrbit[] = "%d million people enter orbit.";                       /* 0x98ef26 */
static char STR_L5SpaceCadets[] = "%d million space cadets fly away.";                   /* 0x98ef45 */
static char STR_QuakeSquashed[] = "%d million people squashed: CITY OBLITERATED!";       /* 0x98ef67 */
static char STR_QuakeSucked[] = "%d million sucked into the ground: CITY PULVERIZED!";   /* 0x98ef95 */
static char STR_QuakeCrushed[] = "%d million people crushed: CITY DESTROYED!";           /* 0x98efc9 */
static char STR_WeightSquashed[] = "%d million people squashed: CITY OBLITERATED!";      /* 0x98eff4 */
static char STR_WeightFlattened[] = "%d million people flattened: CITY PULVERIZED!";     /* 0x98f022 */
static char STR_WeightCrushed[] = "%d million people crushed: CITY DESTROYED!";          /* 0x98f050 */
static char STR_CowsCrazed[] = "%d million people killed by crazed cows.";               /* 0x98f07b */
static char STR_CowsStampede[] = "STAMPEDE! %d crushed by cows.";                        /* 0x98f0a4 */
static char STR_CowsCruising[] = "Cruising cows kill %d million people.";                /* 0x98f0c2 */
static char STR_CowsHeinousHeifer[] = "The Heinous Heifer kills %d million people.";     /* 0x98f0e8 */
static char STR_CowsCattletech[] = "CattleTech claims another %d million lives.";        /* 0x98f114 */
static char STR_ReceivesImmigrants[] = "%s receives %d million immigrants.";             /* 0x98f140 */
static char STR_KilledByRadiation[] = "%d million killed by radiation.";                 /* 0x98f163 */
static char STR_PopulationIncreases[] = "Population increases by %d million!";           /* 0x98f183 */
static char STR_BomberCrashes[] = "Bomber crashes enroute. City is safe!";               /* 0x98f1a7 */
static char STR_MissileOffTarget[] = "Missile Explodes off target. City is safe!";       /* 0x98f1cd */
static char STR_DudWarhead[] = "Dud warhead saves the city!";                            /* 0x98f1f8 */
static char STR_SheltersOnlyKilled[] = "Bomb shelters in use. only %d million killed.";  /* 0x98f214 */
static char STR_SheltersFruitless[] = "Bomb shelters prove fruitless. CITY DESTROYED!";  /* 0x98f242 */
static char STR_SheltersSaveEveryone[] = "Bomb shelters save everyone!";                 /* 0x98f271 */
static char STR_FireballKills[] = "Fireball engulfs city: %d million killed.";           /* 0x98f28e */
static char STR_FireballDestroyed[] = "Fireball engulfs city: CITY DESTROYED";           /* 0x98f2b8 */
static char STR_NukeKills[] = "Nuclear explosion kills %d million.";                     /* 0x98f2de */
static char STR_NukeDestroys[] = "Nuclear explosion destroys city";                      /* 0x98f302 */
static char STR_FalloutKills[] = "Radioactive fallout kills %d million.";                /* 0x98f322 */
static char STR_FalloutDestroys[] = "Radioactive fallout destroys city";                 /* 0x98f348 */
static char STR_BetaKills[] = "Radioactive Beta-Rays kills %d million.";                 /* 0x98f36a */
static char STR_BetaDestroys[] = "Radioactive Beta-Rays destroy city";                   /* 0x98f392 */
static char STR_GammaKills[] = "Lethal Gamma-Rays kills %d million.";                    /* 0x98f3b5 */
static char STR_GammaDestroys[] = "Lethal Gamma-Rays destroys city";                     /* 0x98f3d9 */
static char STR_DirtyKills[] = "Dirty bomb kills %d million.";                           /* 0x98f3f9 */
static char STR_DirtyDestroys[] = "Dirty bomb destroys city";                            /* 0x98f416 */
static char STR_StockpileKills[] = "Stockpile Explodes! %d million killed.";             /* 0x98f42f */
static char STR_StockpileDestroyed[] = "STOCKPILE EXPLODES! CITY DESTROYED!";            /* 0x98f456 */
static char STR_BomberShotDown[] = "Bomber Shot down. City is safe!";                    /* 0x98f47a */
static char STR_MissileDestroyedAbm[] = "Missile Destroyed by ABM. City is safe!";       /* 0x98f49a */
/* port: 17 bytes in the original; sized to the message buffer because Outcome_NoEffect sprintf()s a player
   name into it (see there). In the original the overflow ran into STR_GainsMillionPeople. */
static char STR_DoesNothing[80] = "%s does nothing.";                                    /* 0x98f4c2 */
static char STR_GainsMillionPeople[] = "%s gains %d Million people.";                    /* 0x98f4d3 */

/*
 * UNCERTAIN: animation frames the 68000 got through per field when Map_ShowMovements did not wait for the copper
 * server because the human was dead (demo mode). Its speed was then bound by the handlers on a 7 MHz CPU (FFP
 * arcs, blits); 4 is an estimate (a demo move takes about 4 s), not a measurement.
 */
#define UNWAITED_FRAMES_PER_FIELD 4
static short unwaitedFrames;

/*
 * port: Map_PaceUnwaitedFrame — not in the original. With the human dead the original never spins on
 * animFrameRequest, so it only advanced as fast as the CPU could compute a frame; the port would run hundreds of
 * frames per field. Those frames are paced to UNWAITED_FRAMES_PER_FIELD per field; frames that were waited for
 * (and the frames after a click, skipWaits: the player asked to skip) only yield.
 */
static void Map_PaceUnwaitedFrame(short humanAlive)
{
    if (!humanAlive) {
        if (++unwaitedFrames >= UNWAITED_FRAMES_PER_FIELD) {
            unwaitedFrames = 0;
            waitFrames(1);
            return;
        }
    }
    yieldIfNeeded();
}

/* 0x98c3d8 Map_ShowMovements — animate and resolve every player's move of the turn; returns 1 if aborted (demo click) */
short Map_ShowMovements(void)
{
    short msgIdx;               /* -0x2 */
    short srcCity = 0;             /* -0x4  human catapult: the city the people leave */
    short bigWarhead;           /* -0x6  actionAmount == 25 (100 MT) at the start of the move */
    short revengeHappened;      /* -0x8 */
    short humanAlive;           /* -0xa */
    short target = 0;              /* -0xc */
    short city = 0;                /* -0xe */
    short tempCity;             /* -0x12 also the saved animFrameRequest */
    short reverse;              /* -0x14 the frame counts down */
    short savedFrame = 0;          /* -0x16 port: initialised; set at the gains message before the
                                       frame-0x31f reverse reads it, so the value is never used */
    short savedPersonality;     /* -0x18 */
    int msg;                    /* -0x1c was: struct IntuiMessage *msg */
    long msgClass;              /* -0x20 */
    unsigned short code;        /* -0x22 */
    struct Gadget *iaddress;    /* -0x26 read, never used */
    short abort;                /* -0x32 */
    short x;                    /* -0x3a */
    short y;                    /* -0x3c */
    short layer;                /* -0x8e also the living-city sum */
    short unused90;             /* -0x90 set, never read */
    short unused92;             /* -0x92 set, never read */
    short unused94;             /* -0x94 set, never read */
    short frame = 0;               /* -0xf0 also a player counter */
    short layersRemaining;      /* -0xf2 */
    short skipWaits;            /* -0xf4 */
    short amount;               /* -0xf6 */
    short p;                    /* -0x148 */
    short eventDone;            /* -0x14a */
    short pass;                 /* -0x14c */
    short rank;                 /* -0x14e */
    unsigned long secs;         /* -0x152 */
    unsigned long micros;       /* -0x156 */
    InputEvent ev;              /* port: the engine event behind msg */

    abort = 0;
    spritePrev2Width[0] = 0x10;
    spriteWidth[0] = 0x10;
    spritePrevWidth[0] = 0x10;
    spritePrev2Width[1] = 0x10;
    spriteWidth[1] = 0x10;
    spritePrevWidth[1] = 0x10;
    spritePrev2Height[0] = 0x10;
    spriteHeight[0] = 0x10;
    spritePrevHeight[0] = 0x10;
    spritePrev2Height[1] = 0x10;
    spriteHeight[1] = 0x10;
    spritePrevHeight[1] = 0x10;
    spritePrev2ScreenOffset[0] = 0;
    spriteScreenOffset[0] = 0;
    spritePrevScreenOffset[0] = 0;
    spritePrev2ScreenOffset[1] = 0;
    spriteScreenOffset[1] = 0;
    spritePrevScreenOffset[1] = 0;
    humanAlive = Player_CountLivingCities(HUMAN_PLAYER);
    eventDone = 0;
    layer = 0;
    skipWaits = 0;
    unused94 = 200;
    unused90 = 0x14;
    unused92 = 0xb4;
    (void)unused94; /* port: silences the unused warnings */
    (void)unused90;
    (void)unused92;
    msgClass = 0;
    moveEffectCode = EFFECT_UNSET;
    reverse = 0;
    currentTime(&secs, &micros); /* was: CurrentTime(&secs, &micros) */
    srand((unsigned short)micros); /* srand(low word of micros) */
    if (Player_CountLivingCities(HUMAN_PLAYER)) {
        /* was: CopyMemQuick(backgroundPlaneMem[p], displayBitMap->Planes[p], 8000) for p = 0..4 */
        blit(backgroundPlaneMem, 0, 0, displayBitMap, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, NULL);
        City_DrawAllIcons();
    }
    Blit_SaveRect(spritePrevScreenOffset[0], 0, 0x10, 0x10);
    Blit_SaveRect(spritePrevScreenOffset[1], 1, 0x10, 0x10);
    pass = 0;

MSM_PassLoop:
    if (pass > 1)
        goto MSM_Exit;
    StatusBar_Clear();

MSM_SweepPlayers:
    layer = 0;
    for (frame = 0; frame < 5; frame++)
        layer += Player_CountLivingCities(frame);
    if (!layer)
        goto MSM_PassEnd;
    revengeHappened = 0;
    p = 0;

MSM_PlayerLoop:
    if (players[p].actionAmount == 0x19)
        bigWarhead = 1;
    else
        bigWarhead = 0;
    if (audioIORequest)
        Sound_Stop(audioIORequest);
    audioIORequest = NULL;
    moveShowMessages = 1;
    layer = 0;
    for (frame = 0; frame < 5; frame++)
        layer += Player_CountLivingCities(frame);
    if (!layer) {
        revengeHappened = 0;
        pass = 1;
        goto MSM_SweepEnd;
    }
    if (!pass && !Player_CountLivingCities(p))
        goto MSM_NextPlayer;
    if (pass && (retaliationDone[p] || Player_CountLivingCities(p)))
        goto MSM_NextPlayer;
    if (pass)
        rank = 0;
    else
        rank = 4;

MSM_RetaliationLoop:
    layer = 0;
    for (frame = 0; frame < 5; frame++)
        layer += Player_CountLivingCities(frame);
    if (!layer) {
        revengeHappened = 0;
        pass = 1;
        rank = 4;
        retaliationDone[p] = 1;
        goto MSM_RankDone;
    }
    if (!Player_CountLivingCities(p))
        players[p].action = ACTION_NONE;
    if (pass) {
        if (!AI_FinalRetaliation(p, rank)) {
            rank = 4;
            retaliationDone[p] = 1;
            goto MSM_RankDone;
        }
        revengeHappened = 1;
    }
    skipWaits = 0;
    moveEffectCode = EFFECT_UNSET;

    /* a propaganda move becomes a random event 29% of the time */
    if (players[p].action == ACTION_PROPAGANDA && rand() % 100 + 1 < 30) {
        frame = rand() % 100 + 1;
        if (frame <= 4) {
            players[p].action = ACTION_EVENT_L5_COLONY;
        } else if (frame <= 6) {
            players[p].action = ACTION_EVENT_SIXTEEN_TON;
        } else if (frame <= 8) {
            players[p].action = ACTION_EVENT_SPACE_ALIENS;
        } else if (frame <= 0xd) {
            players[p].action = ACTION_EVENT_STORK;
        } else if (frame <= 0x12) {
            players[p].action = ACTION_EVENT_COW_CATAPULT;
        } else if (frame <= 0x14) {
            players[p].action = ACTION_EARTHQUAKE;
            savedPersonality = players[p].personality;
            tempCity = rand() % 5;
            while (players[p].cityPopulation[tempCity] == 0) {
                tempCity++;
                if (tempCity == 5)
                    tempCity = 0;
            }
            players[p].actionTargetCity = tempCity;
            players[p].actionTargetPlayer = p;
            players[p].actionAmount = players[p].cityPopulation[tempCity];
        } else if (frame <= 0x17) {
            players[p].action = ACTION_EVENT_MELTDOWN;
        } else if (frame <= 0x19) {
            savedPersonality = players[p].personality;
            players[p].personality = PERSONALITY_1;
            /* ORIGINAL BUG: tempCity = AI_ChooseTargetCity(p, frame) with frame = 24 or 25, a player index past
               players[4]; it reads memory behind the players and its result is overwritten below. port: not
               called (out of bounds in C; with personality 1 it has no side effects). */
            players[p].personality = savedPersonality;
            tempCity = AI_ChooseTargetCity(p, p);
            players[p].actionAmount = rand() % players[p].cityPopulation[tempCity] + 1;
            amount = players[p].actionAmount;
            players[p].cityPopulation[tempCity] -= amount;
            srcCity = tempCity;
            players[p].action = ACTION_EVENT_HUMAN_CATAPULT;
            frame = p;
            while (frame == p)
                frame = rand() % 5;
            while (!Player_CountLivingCities(frame)) {
                frame++;
                if (frame > 4)
                    frame = 0;
            }
            players[p].actionTargetPlayer = frame;
            savedPersonality = players[p].personality;
            players[p].personality = PERSONALITY_1;
            tempCity = AI_ChooseTargetCity(p, frame);
            players[p].personality = savedPersonality;
            players[p].actionTargetCity = tempCity;
            city = tempCity;
            target = frame;
        } else if (frame <= 100) {
            players[p].action = ACTION_EVENT_DEFECTORS;
        }
    }
    /* ORIGINAL BUG: the last test compares actionTargetPlayer (0..4) with 0xb instead of action; never true. */
    if (players[p].action == ACTION_PROPAGANDA || players[p].action == ACTION_EVENT_DEFECTORS ||
        players[p].action == ACTION_EVENT_STORK || players[p].action == ACTION_UNUSED_0A ||
        players[p].actionTargetPlayer == 0xb)
        animFrameRequest = 1;
    Anim_InstallInterrupt(Anim_CopperServer);
    frame = 0;
    amount = players[p].actionAmount;
    /* ORIGINAL BUG: moveEffectCode is still -1 here, so reverse is never cleared: it keeps the value of the
       previous move until the frame-0 test below (which also keeps it for the codes -1..2). */
    if (moveEffectCode != 0 && moveEffectCode != 1 && moveEffectCode != 2 && moveEffectCode != EFFECT_UNSET)
        reverse = 0;
    eventDone = 0;

    do {
        /* MSM_FrameLoop: the action handler draws frame `frame` of the move */
        switch (players[p].action) {
        case ACTION_NONE:
            break;
        case ACTION_EARTHQUAKE:
            Event_Earthquake(p, frame);
            if (!frame) {
                if (audioIORequest)
                    Sound_Stop(audioIORequest);
                if (sndExplosion)
                    audioIORequest = Sound_Play((char *)sndExplosion, SND_EXPLOSION_LENGTH, 2, 0x514, 0xc, 0);
            }
            break;
        case ACTION_MISSILE_STRIKE:
            Attack_MissileFlight(p, frame, 0);
            if (!frame) {
                if (audioIORequest)
                    Sound_Stop(audioIORequest);
                if (sndExplosion)
                    audioIORequest = Sound_Play((char *)sndExplosion, SND_EXPLOSION_LENGTH, 1, 0xc8, 0x12, 0);
            }
            break;
        case ACTION_DEPLOY_MISSILE:
            Anim_MissileReady(p, frame);
            if (frame == 10) {
                if (audioIORequest)
                    Sound_Stop(audioIORequest);
                if (sndMissile)
                    audioIORequest = Sound_Play((char *)sndMissile, SND_MISSILE_LENGTH, 1, 0x2cb, 0xc, 0);
            }
            break;
        case ACTION_BUILD:
            Action_BuildWeapons(p, frame);
            if (frame == 1) {
                if (audioIORequest)
                    Sound_Stop(audioIORequest);
                if (sndBuild)
                    audioIORequest = Sound_Play((char *)sndBuild, SND_BUILD_LENGTH, 0, 0x82, 0x16, 0);
            }
            break;
        case ACTION_DEPLOY_BOMBER:
            Attack_DeployBomber(p, frame);
            if (!frame) {
                if (audioIORequest)
                    Sound_Stop(audioIORequest);
                if (sndEngine)
                    audioIORequest = Sound_Play((char *)sndEngine, SND_ENGINE_LENGTH, 0, 600, 0xe, 0);
            }
            break;
        case ACTION_BOMBER_STRIKE:
            Attack_BomberStrike(p, frame);
            if (!frame) {
                if (audioIORequest)
                    Sound_Stop(audioIORequest);
                if (sndEngine)
                    audioIORequest = Sound_Play((char *)sndEngine, SND_ENGINE_LENGTH, 0, 0x1a4, 0x10, 0);
            }
            break;
        case ACTION_DEPLOY_DEFENSE:
            Anim_DefenseDeploy(p, frame);
            if (!frame) {
                if (audioIORequest)
                    Sound_Stop(audioIORequest);
                if (sndDoor)
                    audioIORequest = Sound_Play((char *)sndDoor, 10000, 0, 0x7c, 0xc, 0);
            }
            break;
        case ACTION_EVENT_DEFECTORS:
            Event_Defectors(p, frame);
            if (!frame) {
                if (audioIORequest)
                    Sound_Stop(audioIORequest);
                if (sndFeet)
                    audioIORequest = Sound_Play((char *)sndFeet, SND_FEET_LENGTH, 0, 700, 9, 0);
            }
            break;
        case ACTION_EVENT_STORK:
            if (!frame) {
                players[p].actionTargetCity = AI_ChooseTargetCity(p, p);
                players[p].actionTargetPlayer = p;
            }
            Event_StorkBabyBoom(p, frame);
            if (!(frame & 0x7f)) {
                if (audioIORequest)
                    Sound_Stop(audioIORequest);
                if (sndOoo)
                    audioIORequest = Sound_Play((char *)sndOoo, SND_OOO_LENGTH, 1, 0x7c, 0x18, 0);
            }
            break;
        case ACTION_EVENT_MELTDOWN:
            Event_Meltdown(p, frame);
            if (!frame) {
                if (audioIORequest)
                    Sound_Stop(audioIORequest);
                if (sndOoo)
                    audioIORequest = Sound_Play((char *)sndOoo, SND_OOO_LENGTH, 1, 0x513, 0x18, 0);
            }
            break;
        case ACTION_EVENT_SPACE_ALIENS:
            Event_SpaceAliensLand(p, frame);
            if (!frame) {
                if (audioIORequest)
                    Sound_Stop(audioIORequest);
                if (sndProp)
                    audioIORequest = Sound_Play((char *)sndProp, SND_PROP_LENGTH, 0, 300, 0x14, 0);
            }
            break;
        case ACTION_EVENT_HUMAN_CATAPULT:
            Event_HumanCatapult(p, frame);
            if (frame == 0x46) {
                if (audioIORequest)
                    Sound_Stop(audioIORequest);
                if (sndOoo)
                    audioIORequest = Sound_Play((char *)sndOoo, SND_OOO_LENGTH, 1, 0x12c, 0x18, 0);
            }
            break;
        case ACTION_EVENT_COW_CATAPULT:
            Event_CowCatapult(p, frame);
            if (!frame) {
                if (audioIORequest)
                    Sound_Stop(audioIORequest);
                if (sndMoo)
                    audioIORequest = Sound_Play((char *)sndMoo, SND_MOO_LENGTH, 1, 0x2cb, 0x1e, 0);
            }
            break;
        case ACTION_EVENT_SIXTEEN_TON:
            Event_SixteenTonWeight(p, frame);
            break;
        case ACTION_EVENT_L5_COLONY:
            Event_L5ColonyLaunch(p, frame);
            if (!frame) {
                if (audioIORequest)
                    Sound_Stop(audioIORequest);
                if (sndEngine)
                    audioIORequest = Sound_Play((char *)sndEngine, SND_ENGINE_LENGTH, 0, 600, 0xe, 0);
            }
            break;
        case ACTION_PROPAGANDA:
            Attack_Propaganda(p, frame);
            if (!frame) {
                if (audioIORequest)
                    Sound_Stop(audioIORequest);
                if (sndProp)
                    audioIORequest = Sound_Play((char *)sndProp, SND_PROP_LENGTH, 5, 0x3e7, 0x14, 0);
            }
            break;
        }

        /* MSM_FrameZeroSetup */
        if (!frame) {
            if (moveEffectCode == EFFECT_EARTHQUAKE || moveEffectCode == EFFECT_TWO_SPRITES_19 ||
                moveEffectCode == EFFECT_STORK || moveEffectCode == EFFECT_L5_COLONY ||
                moveEffectCode == EFFECT_COW_STAMPEDE || moveEffectCode == EFFECT_IMMIGRANTS)
                spriteCount = 2;
            else
                spriteCount = 1;
            target = players[p].actionTargetPlayer;
            city = players[p].actionTargetCity;
            amount = players[p].actionAmount;
            if (moveEffectCode != 0 && moveEffectCode != 1 && moveEffectCode != 2 && moveEffectCode != EFFECT_UNSET)
                reverse = 0;
        }
        layersRemaining = 2;
        if (!skipWaits && humanAlive)
            while (animFrameRequest)
                waitTick();
        /* was: msg = GetMsg(mainWindow->UserPort) */
        msg = nextEvent(&ev);
        if (msg) {
            /* port: the engine event as the IntuiMessage Class / Code / IAddress. A right press opens the menus,
               which Intuition announces with MENUVERIFY. */
            msgClass = 0;
            code = 0;
            if (ev.type == EV_DOWN) {
                if (ev.button == BUTTON_RIGHT) {
                    msgClass = IDCMP_MENUVERIFY;
                } else {
                    msgClass = IDCMP_MOUSEBUTTONS;
                    code = SELECTDOWN;
                }
            } else if (ev.type == EV_UP && ev.button == BUTTON_LEFT) {
                msgClass = IDCMP_MOUSEBUTTONS;
                code = SELECTUP;
            }
            iaddress = ev.gadget;
            (void)iaddress;
            if (msgClass == IDCMP_MENUVERIFY)
                cancelMenu(); /* was: msg->Code = MENUCANCEL */
            /* was: ReplyMsg(msg) */
            if (msgClass == IDCMP_MOUSEBUTTONS && code == SELECTDOWN && frame) {
                if (demoMode)
                    abort = 1;
                skipWaits = 1;
            }
        }

        for (layer = 0; layer < (moveEffectCode == EFFECT_TWO_SPRITES_19 || moveEffectCode == EFFECT_EARTHQUAKE ||
                                 moveEffectCode == EFFECT_STORK || moveEffectCode == EFFECT_COW_STAMPEDE ||
                                 moveEffectCode == EFFECT_L5_COLONY || moveEffectCode == EFFECT_IMMIGRANTS ? 2 : 1);
             layer++) {
            /* MSM_LayerLoop */
            if (!layer) {
                x = moveSprite0X;
                y = moveSprite0Y;
            } else {
                x = moveSprite1X;
                y = moveSprite1Y;
            }

            /* MSM_ApplyPendingDamage: the explosion in slot 1 reached frame 0xc4 */
            if (moveDamagePending && spriteFrame[1] == 0xc4) {
                moveDamagePending = 0;
                amount = players[p].actionAmount;
                cityRedrawIndex = city;
                cityRedrawPlayer = target;
                if (amount > players[target].cityPopulation[city]) {
                    amount = players[target].cityPopulation[city];
                    players[p].actionAmount = amount;
                }
                players[target].cityPopulation[city] -= amount;
                cityRedrawPending = 1;
                animFrameRequest = 1;
                while (animFrameRequest)
                    waitTick();
                AI_ReactToAction(p, AIEV_NUKE, target, amount);
            }

            /* MSM_CheckArrivalBit: the handler asks for the move's effect */
            if (x & MOVE_ARRIVAL_BIT) {
                x -= MOVE_ARRIVAL_BIT;
                if (!eventDone) {
                    eventDone = 1;
                    amount = players[p].actionAmount;
                    switch (moveEffectCode) {
                    case EFFECT_PROPAGANDA_DEFECT:
                        /* 0x98d388 Effect_PropagandaDefect */
                        cityRedrawIndex = city;
                        cityRedrawPlayer = target;
                        if (amount > players[target].cityPopulation[city]) {
                            amount = players[target].cityPopulation[city];
                            players[p].actionAmount = amount;
                        }
                        AI_ReactToAction(p, AIEV_PROPAGANDA, target, amount);
                        if (amount)
                            sprintf(messageBuffer, STR_MillionLeaveFor, amount, playerNames[target], playerNames[p]);
                        else
                            sprintf(messageBuffer, STR_NoOneLeavesFor, playerNames[target], playerNames[p]);
                        StatusBar_Print(messageBuffer);
                        players[target].cityPopulation[city] -= amount;
                        cityRedrawPending = 1;
                        animFrameRequest = 1;
                        while (animFrameRequest)
                            waitTick();
                        if (p == HUMAN_PLAYER) {
                            savedPersonality = players[HUMAN_PLAYER].personality;
                            players[HUMAN_PLAYER].personality = PERSONALITY_2;
                        }
                        tempCity = AI_ChooseTargetCity(p, p);
                        /* ORIGINAL BUG: the human's personality is cleared to 0, not restored from savedPersonality. */
                        if (p == HUMAN_PLAYER)
                            players[HUMAN_PLAYER].personality = PERSONALITY_0;
                        players[p].cityPopulation[tempCity] += amount;
                        cityRedrawIndex = tempCity;
                        cityRedrawPlayer = p;
                        cityRedrawPending = 1;
                        animFrameRequest = 1;
                        while (animFrameRequest)
                            waitTick();
                        skipWaits = 0;
                        break;
                    case EFFECT_DEFECTORS:
                        /* 0x98d522 Effect_Defectors */
                        tempCity = AI_ChooseTargetCity(p, p);
                        cityRedrawIndex = tempCity;
                        cityRedrawPlayer = p;
                        if (amount > players[p].cityPopulation[cityRedrawIndex]) {
                            amount = players[p].cityPopulation[cityRedrawIndex];
                            players[p].actionAmount = amount;
                        }
                        players[p].cityPopulation[tempCity] -= amount;
                        sprintf(messageBuffer, STR_GainsMillionDefect, playerNames[target], amount);
                        cityRedrawPending = 1;
                        animFrameRequest = 1;
                        while (animFrameRequest)
                            waitTick();
                        cityRedrawIndex = city;
                        cityRedrawPlayer = target;
                        players[target].cityPopulation[city] += amount;
                        cityRedrawPending = 1;
                        animFrameRequest = 1;
                        while (animFrameRequest)
                            waitTick();
                        StatusBar_Print(messageBuffer);
                        skipWaits = 0;
                        break;
                    case EFFECT_STORK:
                        /* 0x98d63a Effect_StorkGain */
                        amount = players[p].actionAmount;
                        target = p;
                        city = players[p].actionTargetCity;
                        sprintf(messageBuffer, STR_GainsMillionStork, playerNames[target], amount);
                        players[target].cityPopulation[city] += amount;
                        cityRedrawIndex = city;
                        cityRedrawPlayer = target;
                        cityRedrawPending = 1;
                        animFrameRequest = 1;
                        while (animFrameRequest)
                            waitTick();
                        StatusBar_Print(messageBuffer);
                        skipWaits = 0;
                        break;
                    case EFFECT_L5_COLONY:
                        /* 0x98d6dc Effect_L5ColonyLaunch */
                        amount = players[p].actionAmount;
                        players[p].action = ACTION_DONE_L5_COLONY;
                        target = p;
                        city = players[p].actionTargetCity;
                        msgIdx = rand() % 3 + 1;
                        switch (msgIdx) {
                        case 1:
                            sprintf(messageBuffer, STR_L5LostToStars, amount);
                            break;
                        case 2:
                            cityRedrawIndex = city;
                            sprintf(messageBuffer, STR_L5EnterOrbit, amount);
                            break;
                        case 3:
                            sprintf(messageBuffer, STR_L5SpaceCadets, amount);
                            break;
                        }
                        cityRedrawIndex = city;
                        cityRedrawPlayer = target;
                        players[target].cityPopulation[city] = 0;
                        cityRedrawPending = 1;
                        /* ORIGINAL BUG: the request is cleared instead of set, so the wait below returns at once and
                           the city is redrawn with the next frame. */
                        animFrameRequest = 0;
                        while (animFrameRequest)
                            waitTick();
                        StatusBar_Print(messageBuffer);
                        skipWaits = 0;
                        break;
                    case EFFECT_EARTHQUAKE:
                        /* 0x98d7da Effect_Earthquake: message only */
                        amount = players[p].actionAmount;
                        players[p].action = ACTION_EARTHQUAKE;
                        msgIdx = rand() % 3 + 1;
                        switch (msgIdx) {
                        case 1:
                            sprintf(messageBuffer, STR_QuakeSquashed, amount);
                            break;
                        case 2:
                            sprintf(messageBuffer, STR_QuakeSucked, amount);
                            break;
                        case 3:
                            sprintf(messageBuffer, STR_QuakeCrushed, amount);
                            break;
                        }
                        StatusBar_Print(messageBuffer);
                        skipWaits = 0;
                        break;
                    case EFFECT_SIXTEEN_TON:
                        /* 0x98d882 Effect_SixteenTonWeight */
                        if (!lowMemory) {
                            if (audioIORequest)
                                Sound_Stop(audioIORequest);
                            if (sndSixteenTon)
                                audioIORequest = Sound_Play((char *)sndSixteenTon, SND_SIXTEEN_TON_LENGTH, 1, 0x2cb,
                                                            0x40, 0);
                        }
                        amount = players[p].actionAmount;
                        players[p].action = ACTION_DONE_SIXTEEN_TON;
                        target = p;
                        city = players[p].actionTargetCity;
                        msgIdx = rand() % 3 + 1;
                        switch (msgIdx) {
                        case 1:
                            sprintf(messageBuffer, STR_WeightSquashed, amount);
                            break;
                        case 2:
                            sprintf(messageBuffer, STR_WeightFlattened, amount);
                            break;
                        case 3:
                            sprintf(messageBuffer, STR_WeightCrushed, amount);
                            break;
                        }
                        cityRedrawIndex = city;
                        cityRedrawPlayer = target;
                        players[target].cityPopulation[city] = 0;
                        cityRedrawPending = 1;
                        animFrameRequest = 1;
                        while (animFrameRequest)
                            waitTick();
                        StatusBar_Print(messageBuffer);
                        skipWaits = 0;
                        break;
                    case EFFECT_COW_STAMPEDE:
                        /* 0x98d9be Effect_CowStampede */
                        amount = players[p].actionAmount;
                        players[p].action = ACTION_DONE_COW_STAMPEDE;
                        target = players[p].actionTargetPlayer;
                        city = players[p].actionTargetCity;
                        if (amount > players[target].cityPopulation[city])
                            amount = players[target].cityPopulation[city];
                        msgIdx = rand() % 5 + 1;
                        switch (msgIdx) {
                        case 1:
                            sprintf(messageBuffer, STR_CowsCrazed, amount);
                            break;
                        case 2:
                            sprintf(messageBuffer, STR_CowsStampede, amount);
                            break;
                        case 3:
                            sprintf(messageBuffer, STR_CowsCruising, amount);
                            break;
                        case 4:
                            sprintf(messageBuffer, STR_CowsHeinousHeifer, amount);
                            break;
                        case 5:
                            sprintf(messageBuffer, STR_CowsCattletech, amount);
                            break;
                        }
                        /* Effect_CowStampede_Apply */
                        players[target].cityPopulation[city] -= amount;
                        cityRedrawIndex = city;
                        cityRedrawPlayer = target;
                        cityRedrawPending = 1;
                        animFrameRequest = 1;
                        while (animFrameRequest)
                            waitTick();
                        StatusBar_Print(messageBuffer);
                        skipWaits = 0;
                        break;
                    case EFFECT_IMMIGRANTS:
                        /* 0x98db48 Effect_HumanCatapultImmigrants */
                        amount = players[p].actionAmount;
                        players[p].action = ACTION_DONE_IMMIGRANTS;
                        target = players[p].actionTargetPlayer;
                        city = players[p].actionTargetCity;
                        sprintf(messageBuffer, STR_ReceivesImmigrants, playerNames[target], amount);
                        players[target].cityPopulation[city] += amount;
                        cityRedrawIndex = srcCity;
                        cityRedrawPlayer = p;
                        cityRedrawPending = 1;
                        animFrameRequest = 1;
                        while (animFrameRequest)
                            waitTick();
                        cityRedrawIndex = city;
                        cityRedrawPlayer = target;
                        cityRedrawPending = 1;
                        animFrameRequest = 1;
                        while (animFrameRequest)
                            waitTick();
                        StatusBar_Print(messageBuffer);
                        skipWaits = 0;
                        break;
                    case EFFECT_MELTDOWN:
                        /* 0x98dc28 Effect_Radiation: 1..5 million from every own city */
                        players[p].actionAmount = 0;
                        amount = rand() % 5 + 1;
                        players[p].action = ACTION_DONE_MELTDOWN;
                        for (tempCity = 0; tempCity <= 4; tempCity++) {
                            if (players[p].cityPopulation[tempCity]) {
                                if (amount > players[p].cityPopulation[tempCity]) {
                                    players[p].actionAmount += players[p].cityPopulation[tempCity];
                                    players[p].cityPopulation[tempCity] = 0;
                                } else {
                                    players[p].cityPopulation[tempCity] -= amount;
                                    players[p].actionAmount += amount;
                                }
                                cityRedrawIndex = tempCity;
                                cityRedrawPlayer = p;
                                cityRedrawPending = 1;
                                animFrameRequest = 1;
                                while (animFrameRequest)
                                    waitTick();
                            }
                        }
                        amount = players[p].actionAmount;
                        target = players[p].actionTargetPlayer;
                        city = players[p].actionTargetCity;
                        sprintf(messageBuffer, STR_KilledByRadiation, amount);
                        StatusBar_Print(messageBuffer);
                        skipWaits = 0;
                        break;
                    case EFFECT_POP_DOUBLES:
                        /* 0x98dda6 Effect_PopulationDoubles: the largest own city doubles */
                        players[p].actionAmount = 0;
                        players[p].action = ACTION_DONE_ALIENS;
                        amount = 0;
                        city = 0;
                        for (tempCity = 0; tempCity <= 4; tempCity++) {
                            if (players[p].cityPopulation[tempCity] > amount) {
                                amount = players[p].cityPopulation[tempCity];
                                city = tempCity;
                            }
                        }
                        players[p].cityPopulation[city] += amount;
                        players[p].actionAmount = amount;
                        cityRedrawIndex = city;
                        cityRedrawPlayer = p;
                        cityRedrawPending = 1;
                        animFrameRequest = 1;
                        while (animFrameRequest)
                            waitTick();
                        players[p].actionAmount = amount;
                        target = p;
                        sprintf(messageBuffer, STR_PopulationIncreases, amount);
                        StatusBar_Print(messageBuffer);
                        skipWaits = 0;
                        break;
                    }
                }
            }

            /* MSM_SpriteCommand: moveSprite0Frame / moveSprite1Frame */
            if ((layer ? moveSprite1Frame : moveSprite0Frame) == FRAMECMD_FINISHED)
                goto MSM_FrameEnd;
            if ((layer ? moveSprite1Frame : moveSprite0Frame) == FRAMECMD_IMPACT) {
                /* MSM_ImpactCommand: resolve the hit and start the explosion in slot 1 */
                layersRemaining--;
                if (layer >= 5)
                    goto MSM_ClearSlotDead; /* never: layer is 0 or 1 */
                if (moveSpriteImpactDone[layer])
                    continue;
                tempCity = animFrameRequest;
                animFrameRequest = 0;
                /* ORIGINAL BUG: tests the request just cleared instead of the saved copy; never waits. */
                if (animFrameRequest)
                    waitFrames(1); /* was: WaitTOF() */
                moveDamagePending = 0xf;
                x = players[target].cityX[city];
                y = players[target].cityY[city];
                spritePrev2ScreenOffset[1] = (short)(y * 0x28 + (x >> 3));
                spritePrevScreenOffset[1] = spritePrev2ScreenOffset[1];
                spriteScreenOffset[1] = spritePrev2ScreenOffset[1];
                spritePrev2Shift[1] = x;
                spritePrevShift[1] = x;
                spriteShift[1] = x;
                spriteLoopFrame[1] = 0;
                spriteLastFrame[1] = 0xca;
                spriteFrame[1] = 0xb4;
                spriteFrameTimer[1] = 4;
                spriteFramePeriod[1] = 4;
                spriteWidth[1] = 0x10;
                spritePrev2Width[1] = 0x10;
                spritePrevWidth[1] = 0x10;
                spriteHeight[1] = 0x10;
                spritePrev2Height[1] = 0x10;
                spritePrevHeight[1] = 0x10;
                spriteSheet[1] = 1;
                moveSpriteImpactDone[0] = 1; /* always slot 0, whichever layer hit */
                spriteFrame[0] = 0;
                spriteCount = 2;
                /* was: OwnBlitter() */
                Blit_SaveRect(spritePrevScreenOffset[1], 1, 0x10, 0x10);
                /* was: DisownBlitter() */
                animFrameRequest = tempCity;
                if (moveEffectCode == EFFECT_UNSET || moveEffectCode == EFFECT_NONE)
                    goto Outcome_NoEffect;
                StatusBar_Clear();
                players[p].actionAmount += rand() % 6 + 1;
                amount = players[p].actionAmount;
                if (amount > players[target].cityPopulation[city])
                    amount = players[target].cityPopulation[city];
                /* an active defense of the target shoots the weapon down */
                if (players[target].action == ACTION_DEPLOY_DEFENSE) {
                    if (players[p].action == ACTION_BOMBER_STRIKE) {
                        if (players[target].actionAmount == 1)
                            moveEffectCode = OUTCOME_SHOT_DOWN;
                    } else {
                        if (players[target].actionAmount == 1)
                            moveEffectCode = OUTCOME_SHOT_DOWN;
                        if (players[target].actionAmount == 0)
                            moveEffectCode = OUTCOME_SHOT_DOWN;
                    }
                }
                if (audioIORequest)
                    Sound_Stop(audioIORequest);
                audioIORequest = NULL;
                switch (moveEffectCode) {
                case OUTCOME_BOMBER_CRASH:
                    /* 0x98e174 Outcome_BomberCrash */
                    if (players[p].action == ACTION_BOMBER_STRIKE) {
                        StatusBar_Print(STR_BomberCrashes);
                        aiDeliveryCapacity[p] = 0;
                        players[p].action = ACTION_BOMBER_CRASHED;
                        if (audioIORequest)
                            Sound_Stop(audioIORequest);
                        audioIORequest = NULL;
                        amount = 0;
                    } else if (players[p].action == ACTION_MISSILE_STRIKE) {
                        StatusBar_Print(STR_MissileOffTarget);
                        aiDeliveryCapacity[p] = 0;
                        amount = 0;
                    }
                    break;
                case OUTCOME_DUD:
                    /* 0x98e210 Outcome_DudWarhead */
                    StatusBar_Print(STR_DudWarhead);
                    amount = 0;
                    break;
                case OUTCOME_SHELTERS:
                    /* 0x98e224 Outcome_BombShelters */
                    amount -= 2;
                    if (amount < 0)
                        amount = 0;
                    if (amount > players[target].cityPopulation[city])
                        amount = players[target].cityPopulation[city];
                    if (amount) {
                        if (players[target].cityPopulation[city] != amount)
                            sprintf(messageBuffer, STR_SheltersOnlyKilled, amount);
                        else
                            sprintf(messageBuffer, STR_SheltersFruitless);
                        StatusBar_Print(messageBuffer);
                    } else {
                        StatusBar_Print(STR_SheltersSaveEveryone);
                    }
                    break;
                case OUTCOME_FIREBALL:
                    /* 0x98e2da Outcome_FirewallEngulfsCity */
                    amount++;
                    if (amount > players[target].cityPopulation[city])
                        amount = players[target].cityPopulation[city];
                    if (players[target].cityPopulation[city] != amount)
                        sprintf(messageBuffer, STR_FireballKills, amount);
                    else
                        sprintf(messageBuffer, STR_FireballDestroyed);
                    StatusBar_Print(messageBuffer);
                    break;
                case OUTCOME_NUCLEAR_A:
                case OUTCOME_NUCLEAR_B:
                    /* 0x98e372 Outcome_NuclearExplosion */
                    if (amount > players[target].cityPopulation[city])
                        amount = players[target].cityPopulation[city];
                    if (players[target].cityPopulation[city] != amount)
                        sprintf(messageBuffer, STR_NukeKills, amount);
                    else
                        sprintf(messageBuffer, STR_NukeDestroys);
                    StatusBar_Print(messageBuffer);
                    break;
                case OUTCOME_FALLOUT:
                    /* 0x98e406 Outcome_Fallout */
                    amount += 2;
                    if (amount > players[target].cityPopulation[city])
                        amount = players[target].cityPopulation[city];
                    if (players[target].cityPopulation[city] != amount)
                        sprintf(messageBuffer, STR_FalloutKills, amount);
                    else
                        sprintf(messageBuffer, STR_FalloutDestroys);
                    StatusBar_Print(messageBuffer);
                    break;
                case OUTCOME_BETA:
                    /* 0x98e49e Outcome_BetaRays */
                    amount += 5;
                    if (amount > players[target].cityPopulation[city])
                        amount = players[target].cityPopulation[city];
                    if (players[target].cityPopulation[city] != amount)
                        sprintf(messageBuffer, STR_BetaKills, amount);
                    else
                        sprintf(messageBuffer, STR_BetaDestroys);
                    StatusBar_Print(messageBuffer);
                    break;
                case OUTCOME_GAMMA:
                    /* 0x98e536 Outcome_GammaRays */
                    amount += 10;
                    if (amount > players[target].cityPopulation[city])
                        amount = players[target].cityPopulation[city];
                    if (players[target].cityPopulation[city] != amount)
                        sprintf(messageBuffer, STR_GammaKills, amount);
                    else
                        sprintf(messageBuffer, STR_GammaDestroys);
                    StatusBar_Print(messageBuffer);
                    break;
                case OUTCOME_DIRTY:
                    /* 0x98e5d0 Outcome_DirtyBomb */
                    amount = (short)(amount * 2);
                    if (amount > players[target].cityPopulation[city])
                        amount = players[target].cityPopulation[city];
                    if (players[target].cityPopulation[city] != amount)
                        sprintf(messageBuffer, STR_DirtyKills, amount);
                    else
                        sprintf(messageBuffer, STR_DirtyDestroys);
                    StatusBar_Print(messageBuffer);
                    break;
                case OUTCOME_STOCKPILE:
                    /* 0x98e670 Outcome_StockpileExplodes */
                    if (bigWarhead)
                        amount = players[target].cityPopulation[city];
                    amount = (short)(amount * 3);
                    if (amount > players[target].cityPopulation[city])
                        amount = players[target].cityPopulation[city];
                    if (players[target].cityPopulation[city] != amount)
                        sprintf(messageBuffer, STR_StockpileKills, amount);
                    else
                        sprintf(messageBuffer, STR_StockpileDestroyed);
                    StatusBar_Print(messageBuffer);
                    break;
                case OUTCOME_SHOT_DOWN:
                    /* 0x98e732 Outcome_ShotDown */
                    spriteCount = 1;
                    if (players[p].action == ACTION_BOMBER_STRIKE) {
                        StatusBar_Print(STR_BomberShotDown);
                        aiDeliveryCapacity[p] = 0;
                        players[p].action = ACTION_NONE;
                        amount = 0;
                    } else if (players[p].action == ACTION_MISSILE_STRIKE) {
                        StatusBar_Print(STR_MissileDestroyedAbm);
                        aiDeliveryCapacity[p] = 0;
                        amount = 0;
                    }
                    break;
                }
                /* Outcome_Commit */
                if (amount > players[target].cityPopulation[city])
                    amount = players[target].cityPopulation[city];
                if (amount < 0)
                    amount = 0;
                players[p].actionAmount = amount;
                skipWaits = 0;
                goto Outcome_PlayImpactSound;

            Outcome_NoEffect:
                if (players[p].action == ACTION_DEPLOY_BOMBER) {
                    /* ORIGINAL BUG: the format is passed as the buffer and the player name as the format, so the
                       name is written over STR_DoesNothing and the stale messageBuffer is printed. */
                    sprintf(STR_DoesNothing, playerNames[p]);
                    StatusBar_Print(messageBuffer);
                    amount = 0;
                    skipWaits = 0;
                    goto MSM_FrameEnd;
                }

            Outcome_PlayImpactSound:
                if (amount) {
                    if (audioIORequest)
                        Sound_Stop(audioIORequest);
                    if (sndExplosion)
                        /* the volume test adds 20, the volume itself 12 */
                        audioIORequest = Sound_Play((char *)sndExplosion, SND_EXPLOSION_LENGTH, 1, 0x28a,
                                                    (short)(amount + 0x14) > 0x40 ? 0x40 : (short)(amount + 0xc), 0);
                }
                continue;

            MSM_ClearSlotDead:
                spriteFrame[layer] = 0;
                spriteLastFrame[layer] = 0;
                spriteLoopFrame[layer] = 0;
                continue;
            }

            /* MSM_ClearCommand */
            if ((layer ? moveSprite1Frame : moveSprite0Frame) == FRAMECMD_CLEAR) {
                spriteFrame[0] = 0;
                spriteFrame[1] = 0;
            }
            if ((layer ? moveSprite1Frame : moveSprite0Frame) == FRAMECMD_GAINS_MSG) {
                if (!moveSpriteImpactDone[0]) {
                    tempCity = animFrameRequest;
                    animFrameRequest = 0;
                    if (tempCity)
                        waitFrames(1); /* was: WaitTOF() */
                    savedFrame = frame;
                    moveSpriteImpactDone[0] = 1;
                    sprintf(messageBuffer, STR_GainsMillionPeople, playerNames[target], amount);
                    StatusBar_Print(messageBuffer);
                    x = moveSprite0X + 0xc;
                    y = moveSprite0Y + 3;
                    spriteScreenOffset[1] = (short)(y * 0x28 + (x >> 3));
                    spritePrev2ScreenOffset[1] = spriteScreenOffset[1];
                    spritePrevScreenOffset[1] = spriteScreenOffset[1];
                    spritePrev2Shift[1] = x;
                    spritePrevShift[1] = x;
                    spriteShift[1] = x;
                    spriteLoopFrame[1] = 0x114;
                    spriteFrame[1] = 0x114;
                    spriteLastFrame[1] = 0x117;
                    spriteFramePeriod[1] = 2;
                    spriteFrameTimer[1] = 2;
                    spriteWidth[1] = 0x10;
                    spritePrev2Width[1] = 0x10;
                    spritePrevWidth[1] = 0x10;
                    spriteHeight[1] = 0x10;
                    spritePrev2Height[1] = 0x10;
                    spritePrevHeight[1] = 0x10;
                    spriteSheet[1] = 1;
                    spritePrevSheet[1] = 1;
                    spriteCount = 2;
                    /* was: OwnBlitter() */
                    Blit_SaveRect(spritePrevScreenOffset[1], 1, 0x10, 0x10);
                    /* was: DisownBlitter() */
                    animFrameRequest = tempCity;
                    skipWaits = 0;
                } else if (!reverse && frame == 0x31f) {
                    /* the last frame: play the move backwards from the message frame */
                    reverse = 1;
                    frame = savedFrame;
                    spriteCount = 1;
                    /* was: OwnBlitter() */
                    Blit_RestoreRect(spritePrev2ScreenOffset[1], 1, spritePrev2Width[1], spritePrev2Height[1]);
                    /* was: DisownBlitter() */
                    spriteCount = 1;
                }
            }
            if ((layer ? moveSprite1Frame : moveSprite0Frame) < FRAMECMD_IMPACT) {
                if ((layer ? moveSprite1Frame : moveSprite0Frame) != FRAMECMD_KEEP_ANIM) {
                    spriteFrame[layer] = layer ? moveSprite1Frame : moveSprite0Frame;
                    spriteLastFrame[layer] = spriteFrame[layer];
                    spriteLoopFrame[layer] = spriteFrame[layer];
                }
                spriteScreenOffset[layer] = (short)(y * 0x28 + (x >> 3));
                spriteShift[layer] = x;
                spriteWidth[layer] = layer ? moveSprite1Width : moveSprite0Width;
                spriteHeight[layer] = layer ? moveSprite1Height : moveSprite0Height;
            }
        }

    MSM_FrameEnd:
        if (!skipWaits)
            animFrameRequest = 1;
        if (reverse)
            frame--;
        else
            frame++;
        Map_PaceUnwaitedFrame(humanAlive); /* port: see there */
    } while (layersRemaining && frame < MOVE_FRAMES && frame != -1);

    /* MSM_AfterFrameLoop */
    while (animFrameRequest)
        waitTick();
    if (moveDamagePending) {
        moveDamagePending = 0;
        amount = players[p].actionAmount;
        cityRedrawIndex = city;
        cityRedrawPlayer = target;
        if (amount > players[target].cityPopulation[city]) {
            amount = players[target].cityPopulation[city];
            players[p].actionAmount = amount;
        }
        players[target].cityPopulation[city] -= amount;
        cityRedrawPending = 1;
        animFrameRequest = 1;
        while (animFrameRequest)
            waitTick();
        AI_ReactToAction(p, AIEV_NUKE, target, amount);
    }
    if (!skipWaits) {
        /* 80 more frames so the result can be read; a click skips them */
        for (layer = 0; layer < 0x50; layer++) {
            if (!skipWaits && humanAlive)
                while (animFrameRequest)
                    waitTick();
            animFrameRequest = 1;
            /* was: msg = GetMsg(mainWindow->UserPort) */
            msg = nextEvent(&ev);
            if (msg) {
                /* port: the engine event as the IntuiMessage Class / Code / IAddress (see the frame loop) */
                msgClass = 0;
                code = 0;
                if (ev.type == EV_DOWN) {
                    if (ev.button == BUTTON_RIGHT) {
                        msgClass = IDCMP_MENUVERIFY;
                    } else {
                        msgClass = IDCMP_MOUSEBUTTONS;
                        code = SELECTDOWN;
                    }
                } else if (ev.type == EV_UP && ev.button == BUTTON_LEFT) {
                    msgClass = IDCMP_MOUSEBUTTONS;
                    code = SELECTUP;
                }
                iaddress = ev.gadget;
                if (msgClass == IDCMP_MENUVERIFY)
                    cancelMenu(); /* was: msg->Code = MENUCANCEL */
                /* was: ReplyMsg(msg) */
                if (msgClass == IDCMP_MOUSEBUTTONS && code == SELECTDOWN) {
                    if (demoMode)
                        abort = 1;
                    skipWaits = 1;
                    break;
                }
            }
            Map_PaceUnwaitedFrame(humanAlive); /* port: see there */
        }
    }
    for (layer = 0; layer < 2; layer++)
        spriteFrame[layer] = 0;
    while (animFrameRequest)
        waitTick();
    animFrameRequest = 1;
    while (animFrameRequest)
        waitTick();
    Anim_RemoveInterrupt();
    waitFrames(1); /* was: WaitTOF() */
    if (!abort) {
        rank++;
        if (rank < 4)
            goto MSM_RetaliationLoop;
    }

MSM_RankDone:
    if (rank == 4)
        retaliationDone[p] = 1;
    if (abort)
        goto MSM_SweepEnd;

MSM_NextPlayer:
    p++;
    if (p < 5)
        goto MSM_PlayerLoop;

MSM_SweepEnd:
    if (!abort && revengeHappened)
        goto MSM_SweepPlayers;

MSM_PassEnd:
    if (!abort) {
        StatusBar_Clear();
        pass++;
        goto MSM_PassLoop;
    }

MSM_Exit:
    /* the computer players' factories */
    for (frame = 0; frame < 4; frame++) {
        if (Player_CountLivingCities(frame) && players[frame].action == ACTION_BUILD)
            Player_FactoryProduce(frame);
    }
    if (audioIORequest)
        Sound_Stop(audioIORequest);
    audioIORequest = NULL;
    return abort;
}
