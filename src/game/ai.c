/*
 * ai.c: the computer opponents (main 0x994b8a-0x99770e, AI part).
 * Hatred bookkeeping (event deltas, per-turn drift, face moods), target / city / action choice, the final
 * retaliation of a dying player, the start-of-game setup and factory production, weapon helpers, and the
 * city icon / leader face / human inventory light drawing.
 *
 * Every rand() call of the original is kept in the same order (also those whose result is unused).
 * Players 0..3 are the computer opponents, player 4 (HUMAN_PLAYER) is the human.
 */
#include "globals.h"
#include "data.h"
#include "constants.h"
#include "types.h"
#include "ai.h"
#include "core.h"
#include "messages.h"
#include "gamesound.h"
#include "../engine/timing.h"
#include "../engine/aztec.h"

/* 0x99729a .. 0x99734e: strings of Player_FactoryProduce */
static char STR_FactoriesProduced[] = "Your factories produced:";    /* 0x99729a */
static char STR_FactoriesProduced2[] = "Your factories produced:";   /* 0x9972b3 */
static char STR_CitizensMade[] = "Your citizens made:";              /* 0x9972cc */
static const char STR_FmtMissileLine[] = "%2.2d %3dMT Missile%c";    /* 0x9972e0 */
static const char STR_FmtWarheadLine[] = "%2.2d %3dMT Warhead%c";    /* 0x9972f6 */
static const char STR_FmtBomberLine[] = "%2.2d  %s-%d Bomber%c";     /* 0x99730c */
static char STR_BomberNP[] = "NP";                                   /* 0x997322 */
static char STR_BomberGR[] = "GR";                                   /* 0x997325 */
static const char STR_FmtDefenseLine[] = "%2.2d  %s%s";              /* 0x997328 */
static char STR_MegaCannon[] = "MegaCannon";                         /* 0x997334 */
static char STR_Lnds[] = "L.N.D.S.";                                 /* 0x99733f */
static char STR_PluralApostropheS[] = "'s";                          /* 0x997348 */
static char STR_TwoSpaces[] = "  ";                                  /* 0x99734b */
static char STR_Nothing[] = "Nothing!";                              /* 0x99734e */

/* 0x994b8a AI_EventDelta — hatred change for an event kind, scaled by personality, hatred level and magnitude. */
short AI_EventDelta(short personality, short level, short kind, short mult)
{
    short delta = 0;   /* UNCERTAIN: kinds outside 0..5 return an uninitialised local; no caller passes one */

    switch (kind) {
    case AIEV_NUKE:
        delta = (short)((long)(short)(AI_DELTA_OTHER_STRUCK[level * 5 + personality] * 100) * mult);
        break;
    case AIEV_NUKED:
        delta = (short)((long)(short)(AI_DELTA_VICTIM_STRUCK[level * 5 + personality] * 100) * mult);
        break;
    case AIEV_PROPAGANDA:
        delta = (short)((long)(short)(AI_DELTA_OTHER_PROPAGANDA[level * 5 + personality] * 100) * mult);
        break;
    case AIEV_PROPAGANDIZED:
        delta = (short)((long)(short)(AI_DELTA_VICTIM_PROPAGANDA[level * 5 + personality] * 100) * mult);
        break;
    case AIEV_DEFENSE:
        delta = (short)(AI_DELTA_DEFENSE[level * 5 + personality] * 10);
        break;
    case AIEV_BUILD:
        delta = (short)(AI_DELTA_BUILD[level * 5 + personality] * 100);
        break;
    }
    return delta;
}

/* 0x994ccc AI_HostilityLevel5 — players[p].hatred[other] as -2..2 (|h| > 9000 / > 18000). */
short AI_HostilityLevel5(short p, short other)
{
    short hatred;
    short level;

    hatred = players[p].hatred[other];
    level = 0;
    if (hatred < 1) {
        if (hatred < -18000)
            level = -2;
        else if (hatred < -9000)
            level = -1;
    } else if (hatred < 18001) {
        if (hatred > 9000)
            level = 1;
    } else {
        level = 2;
    }
    return level;
}

/* 0x994d3c AI_HostilityLevel3 — players[p].hatred[other] as 0 friendly / 1 neutral / 2 hostile (±9000). */
short AI_HostilityLevel3(short p, short other)
{
    short hatred;
    short level;

    hatred = players[p].hatred[other];
    level = 1;
    if (hatred < 1) {
        if (hatred < -9000)
            level = 0;
    } else if (hatred > 9000) {
        level = 2;
    }
    return level;
}

/* 0x994d8c AI_ReactToAction — every other AI updates its hatred of actor after an event (AIEV_*) against victim. */
void AI_ReactToAction(short actor, short eventType, short victim, short mult)
{
    short i;
    short isVictim;
    short personality;
    short level;
    long value;

    for (i = 0; i < 4; i++) {
        if (i == actor)
            continue;
        /* The victim of a nuke / propaganda sees the next kind (AIEV_NUKED / AIEV_PROPAGANDIZED). */
        if (victim == i && (eventType == AIEV_NUKE || eventType == AIEV_PROPAGANDA))
            isVictim = 1;
        else
            isVictim = 0;
        personality = players[i].personality;
        level = AI_HostilityLevel3(i, actor);
        if (((short)(isVictim + eventType) == AIEV_NUKED || (short)(isVictim + eventType) == AIEV_PROPAGANDIZED) &&
            players[i].hatred[actor] < -9000) {
            /* A friend that strikes us turns the friendship into the same amount of hatred. */
            players[i].hatred[actor] = (short)-players[i].hatred[actor];
        } else {
            value = (long)AI_EventDelta(personality, level, (short)(isVictim + eventType), mult) +
                    players[i].hatred[actor];
            if ((short)(isVictim + eventType) == AIEV_NUKED || (short)(isVictim + eventType) == AIEV_PROPAGANDIZED)
                value += 9000;   /* one hostility step on top of the delta */
            if (value < -0x7fff)
                value = -0x7fff;
            if (value > 0x7fff)
                value = 0x7fff;
            players[i].hatred[actor] = (short)value;
        }
    }
}

/* 0x994f0a AI_DriftDelta — per-turn hatred drift from the hatred level, the other's face mood and personality. */
short AI_DriftDelta(short level, short prevMood, short personality)
{
    short delta;
    short scale;

    prevMood += 2;
    delta = 0;
    switch (level) {
    case 0:
        delta = AI_DRIFT_FRIENDLY[prevMood * 5 + personality];
        break;
    case 1:
        delta = AI_DRIFT_NEUTRAL[prevMood * 5 + personality];
        break;
    case 2:
        delta = AI_DRIFT_HOSTILE[prevMood * 5 + personality];
        break;
        /* ORIGINAL BUG: dead code at 0x994f7c (AI_DriftDelta_deadRandomize), no case label leads here. */
        if (delta >= 1000) {
            scale = (short)(delta / 100);
            delta = (short)((short)(rand() % scale) * 2 + 2);
            delta -= (short)(scale + 1);
        }
        break;
    }
    return delta;
}

/* 0x994fca AI_UpdateMoodsPerTurn — apply the hatred drift of every AI, then recompute the AI face moods. */
void AI_UpdateMoodsPerTurn(void)
{
    short i;
    short j;
    short personality;
    short level = 0;   /* one function-wide local in the original, shared by both loops */
    long value;

    for (i = 0; i < 4; i++) {
        personality = players[i].personality;
        for (j = 0; j < 5; j++) {
            if (j != i) {
                level = AI_HostilityLevel3(i, j);
                /* players[4].mood is the face the human shows toward each AI (-2..2, set by the face gadgets):
                   with personality 4 and a -2/+2 face the 2000 table entries give 200000, truncated to 3392. */
                value = (long)(short)(AI_DriftDelta(level, players[j].mood[i], personality) * 100) +
                        players[i].hatred[j];
                if (value < -0x7fff)
                    value = -0x7fff;
                if (value > 0x7fff)
                    value = 0x7fff;
                players[i].hatred[j] = (short)value;
            }
        }
    }
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 5; j++) {
            /* ORIGINAL BUG: the level is recomputed only for j == i (self hatred, normally 0 -> level 1); every
               other mood of player i gets that value (or the level left from before), so AI moods are almost
               always -1. */
            if (j == i)
                level = AI_HostilityLevel3(i, j);
            players[i].mood[j] = (signed char)(level - 2);
        }
    }
}

/* 0x995134 AI_ChooseTarget — pick aiTarget[p] (most hated living player, ties / runner-up by chance); returns
   AI_HostilityLevel5 toward the best. */
short AI_ChooseTarget(short p)
{
    short best;
    short j;
    short bestHatred;
    short ties;
    short hatred;
    short second;
    short secondHatred;
    long gap;

    aiTarget[p] = HUMAN_PLAYER;
    best = p;
    bestHatred = -0x7fff;
    for (j = 0; j < 5; j++) {
        if (j != p) {
            if (Player_CountLivingCities(j) != 0 && bestHatred <= (hatred = players[p].hatred[j])) {
                if (Player_CountLivingCities(j) != 0) {
                    best = j;
                    aiTarget[p] = j;
                    bestHatred = hatred;
                }
            }
        }
    }
    ties = 0;
    for (j = 0; j < 5; j++) {
        if (Player_CountLivingCities(j) != 0 && j != p && players[p].hatred[j] == bestHatred)
            ties++;
    }
    if (ties < 2) {
        second = -1;
        secondHatred = -0x7fff;
        for (j = 0; j < 5; j++) {
            if (Player_CountLivingCities(j) != 0 && j != p && players[p].hatred[j] != bestHatred &&
                secondHatred <= players[p].hatred[j]) {
                second = j;
                secondHatred = players[p].hatred[j];
            }
        }
        if (second == -1) {
            aiTarget[p] = best;
        } else {
            gap = ((long)bestHatred + 0x7fff) - ((long)secondHatred + 0x7fff);
            (void)(gap / 834);   /* ORIGINAL BUG: the quotient (gap scaled to 0..78) is discarded; the raw gap is used */
            if (gap >= 50)
                gap = 50;
            j = (short)gap;
            if ((short)(rand() % 100 + 1) > (short)(j + 50))
                aiTarget[p] = second;
            else
                aiTarget[p] = best;
        }
    } else {
        ties = (short)(rand() % ties + 1);
        for (j = 0; j < 5; j++) {
            if (Player_CountLivingCities(j) != 0 && j != p) {
                if (players[p].hatred[j] == bestHatred)
                    ties--;
                if (ties == 0)
                    break;
            }
        }
        aiTarget[p] = j;
    }
    return AI_HostilityLevel5(p, best);
}

/* 0x99540a AI_RollChoice — roll the action class from the personality tables: 1 propaganda, 2 weapons. */
short AI_RollChoice(short row, short personality)
{
    short propagandaPct;
    short weaponPct;
    short roll;
    short choice = 0;   /* UNCERTAIN: uninitialised local; unreachable since every table pair sums to 100 */

    propagandaPct = AI_PROPAGANDA_PCT[row * 5 + personality];
    weaponPct = AI_WEAPON_PCT[row * 5 + personality];
    roll = (short)(rand() % 100 + 1);
    if (roll <= propagandaPct)
        choice = 1;
    else if (roll <= (short)(propagandaPct + weaponPct))
        choice = 2;
    return choice;
}

/* 0x99548c Player_CountLivingCities — number of cities of p with population > 0. */
short Player_CountLivingCities(short p)
{
    short count;
    short k;

    count = 0;
    for (k = 0; k < 5; k++) {
        if (players[p].cityPopulation[k] > 0)
            count++;
    }
    return count;
}

/* 0x9954cc AI_ChooseTargetCity — pick a living city of victim by p's personality; -1 if none. */
short AI_ChooseTargetCity(short p, short victim)
{
    short city;
    short value;
    short k;

    city = -1;
    value = 0;
    switch (players[p].personality) {
    case PERSONALITY_0:   /* the last living city */
        for (k = 0; k < 5; k++) {
            if (players[victim].cityPopulation[k] > 0)
                city = k;
        }
        break;
    case PERSONALITY_1:   /* the largest city */
        for (k = 0; k < 5; k++) {
            if (players[victim].cityPopulation[k] > value) {
                value = players[victim].cityPopulation[k];
                city = k;
            }
        }
        break;
    case PERSONALITY_2:   /* the smallest living city */
        city = 0;
        value = 255;
        for (k = 0; k < 5; k++) {
            if (players[victim].cityPopulation[k] <= value && players[victim].cityPopulation[k] > 0) {
                value = players[victim].cityPopulation[k];
                city = k;
            }
        }
        break;
    case PERSONALITY_3:
    case PERSONALITY_4:   /* the n-th living city, n = rand()%5+1, counting round the 5 cities */
        value = (short)(rand() % 5 + 1);
        k = 0;
        /* ORIGINAL BUG: never ends when victim has no living city (callers make sure it has one). */
        while (value > 0 && (players[victim].cityPopulation[k] < 1 || --value != 0)) {
            k++;
            if (k > 4)
                k = 0;
        }
        city = k;
        break;
    }
    return city;
}

/* 0x99569a AI_PlanPropaganda — set up a propaganda action of strength 1..10 against a city of victim. */
void AI_PlanPropaganda(short p, short victim)
{
    short city;

    city = AI_ChooseTargetCity(p, victim);
    if (city != -1) {
        players[p].action = ACTION_PROPAGANDA;
        players[p].actionTargetPlayer = victim;
        players[p].actionTargetCity = city;
        rand();   /* result unused in the original */
        players[p].actionAmount = (short)(rand() % 10 + 1);
    }
}

/* 0x99572e AI_PlanWeaponAction — continue a deployed missile/bomber, or deploy the best missile or bomber, or
   build. */
void AI_PlanWeaponAction(short p, short victim)
{
    short city;
    short warhead;
    short choice;
    short warheadMegatons;
    short missile;
    short missileMegatons;
    short bomber;
    short warheadCount;
    short missileCount;
    short bomberCount;
    /* UNCERTAIN: the payload capacity (A5-0x12) is read uninitialised in the third test when the first test did
       not set it (bomber >= 0, no missiles, 3..4 warheads); kept static as the value the previous call left in
       that stack slot. */
    static short bomberCapacity;

    if (Player_CountLivingCities(p) == 0) {
        /* p itself has no living city: pick a random other player and city (the victim may be dead). */
        do {
            victim = (short)(rand() % 5);
        } while (victim == p);
        city = (short)(rand() % 5);
    } else {
        city = AI_ChooseTargetCity(p, victim);
    }

    if (players[p].action == ACTION_BOMBER_STRIKE || players[p].action == ACTION_DEPLOY_MISSILE ||
        players[p].action == ACTION_DEPLOY_BOMBER) {
        if (players[p].action == ACTION_DEPLOY_MISSILE) {
            /* The deployed missile fires the best warhead it can carry. */
            players[p].action = ACTION_MISSILE_STRIKE;
            players[p].actionTargetPlayer = victim;
            players[p].actionTargetCity = city;
            warhead = Player_BestWarheadUpTo(p, aiDeliveryCapacity[p]);
            if (warhead != -1)
                players[p].warheads[warhead]--;
            players[p].actionAmount = Weapon_WarheadDamage(warhead);
        } else {
            /* ORIGINAL BUG: was Player_BestWarheadType(p, aiDeliveryCapacity[p]); the function takes only p, so
               the capacity is ignored and a 50 Mt bomber can drop a 100 Mt warhead; and the capacity is only
               checked for < 0, so the last drop can overrun it. */
            warhead = Player_BestWarheadType(p);
            if (warhead == -1) {
                if (Player_CountLivingCities(p) == 0)
                    players[p].action = ACTION_NONE;
                else
                    players[p].action = ACTION_BUILD;
            } else if (aiDeliveryCapacity[p] < 0) {
                if (Player_CountLivingCities(p) == 0)
                    players[p].action = ACTION_NONE;
                else
                    players[p].action = ACTION_BUILD;
            } else {
                players[p].action = ACTION_BOMBER_STRIKE;
                players[p].actionTargetPlayer = victim;
                players[p].actionTargetCity = city;
                players[p].actionAmount = Weapon_WarheadDamage(warhead);
                if (warhead != -1)
                    players[p].warheads[warhead]--;
                aiDeliveryCapacity[p] -= Weapon_Megatons(warhead);
            }
        }
        return;
    }

    choice = 3;
    warhead = Player_BestWarheadType(p);
    warheadMegatons = Weapon_Megatons(warhead);
    missile = Player_BestMissileType(p);
    missileMegatons = Weapon_Megatons(warhead);   /* ORIGINAL BUG: the warhead type, not the missile type */
    bomber = Player_BestBomberType(p);
    warheadCount = (short)(players[p].warheads[0] + players[p].warheads[1] + players[p].warheads[2] +
                           players[p].warheads[3]);
    missileCount = (short)(players[p].missiles[0] + players[p].missiles[1] + players[p].missiles[2] +
                           players[p].missiles[3]);
    bomberCount = (short)(players[p].bombers[0] + players[p].bombers[1]);

    if ((short)(missileCount + bomberCount) < 3 || warheadCount < 3) {
        choice = 3;
    } else if (choice == 3 && bomber >= 0 && warheadCount >= 5) {
        if (bomber != 0)
            bomberCapacity = 100;   /* GR-2 */
        else
            bomberCapacity = 50;    /* NP-1 */
        if (bomberCapacity >= warheadMegatons)
            choice = 2;
    }
    if ((short)(missileCount + bomberCount) < 3 || warheadCount < 3) {
        choice = 3;
    } else if (choice == 3 && missile >= 0) {
        if (missileMegatons >= warheadMegatons)   /* always true: both are Weapon_Megatons(warhead) */
            choice = 1;
        /* ORIGINAL BUG: "> 0" skips warhead type 0 (10 Mt); the call has no side effect either way. */
        if (Player_BestWarheadUpTo(p, missileMegatons) > 0)
            choice = 1;
    }
    if ((short)(missileCount + bomberCount) < 3 || warheadCount < 3) {
        choice = 3;
    } else if (choice == 3 && bomber >= 0 && Player_BestWarheadUpTo(p, bomberCapacity) > 0) {
        choice = 2;
    }

    switch (choice) {
    case 1:
        players[p].action = ACTION_DEPLOY_MISSILE;
        players[p].missiles[missile]--;
        aiDeliveryCapacity[p] = missileMegatons;
        break;
    case 2:
        players[p].action = ACTION_DEPLOY_BOMBER;
        players[p].bombers[bomber]--;
        aiDeliveryCapacity[p] = bomberCapacity;
        break;
    case 3:
        if (Player_CountLivingCities(p) == 0)
            players[p].action = ACTION_NONE;
        else
            players[p].action = ACTION_BUILD;
        break;
    }
}

/* 0x995c7c AI_DispatchChoice — run the chosen action class: 1 propaganda, 2 weapons, 3 build. */
void AI_DispatchChoice(short p, short choice, short personality)
{
    (void)personality;   /* passed by the caller, never read */
    switch (choice) {
    case 1:
        AI_PlanPropaganda(p, aiTarget[p]);
        break;
    case 2:
        AI_PlanWeaponAction(p, aiTarget[p]);
        break;
    case 3:
        players[p].action = ACTION_BUILD;
        break;
    }
}

/* 0x995cde AI_TryDefend — deploy a defense against the most threatening attacker; returns 1 if one was deployed. */
short AI_TryDefend(short p)
{
    short defense;        /* 1 L.N.D.S., 2 MegaCannon, 0 none */
    short threatHatred;
    short threat;
    short i;
    short threatAction;

    defense = 0;
    threat = aiTarget[p];
    threatHatred = players[threat].hatred[p];
    if (threat != HUMAN_PLAYER) {
        for (i = 0; i < 4; i++) {
            if (Player_CountLivingCities(i) != 0 && i != p && threatHatred < players[i].hatred[p]) {
                threatHatred = players[i].hatred[p];
                threat = i;
            }
        }
    }
    threatAction = players[threat].action;
    if (threat < p || threat == HUMAN_PLAYER) {
        /* The threat has already moved this turn: its strike is coming. */
        if (threatAction == ACTION_BOMBER_STRIKE && players[p].defenses[1] != 0)
            defense = 2;
        if (threatAction == ACTION_MISSILE_STRIKE) {
            if (players[p].defenses[0] != 0)
                defense = 1;
            else if (players[p].defenses[1] != 0)
                defense = 2;
        }
    } else {
        /* The threat moves later this turn: its deployed weapon will strike. */
        if (threatAction == ACTION_DEPLOY_BOMBER && players[p].defenses[1] != 0)
            defense = 2;
        if (threatAction == ACTION_DEPLOY_MISSILE) {
            if (players[p].defenses[0] != 0)
                defense = 1;
            else if (players[p].defenses[1] != 0)
                defense = 2;
        }
    }
    if (defense != 0) {
        players[p].defenses[(short)(defense - 1)]--;
        players[p].action = ACTION_DEPLOY_DEFENSE;
        players[p].actionAmount = (short)(defense - 1);
    }
    return defense != 0;
}

/* 0x995eb4 AI_TakeTurns — plan the action of the 4 computer players. */
void AI_TakeTurns(void)
{
    short choice;   /* holds first the AI_TryDefend result, then the action class */
    short level;
    short personality;
    short p;

    for (p = 0; p < 4; p++) {
        choice = 0;
        level = AI_ChooseTarget(p);
        personality = players[p].personality;
        if (players[p].defenses[0] != 0 || players[p].defenses[1] != 0)
            choice = AI_TryDefend(p);
        if (choice == 0) {
            if (players[p].action == ACTION_DEPLOY_BOMBER || players[p].action == ACTION_BOMBER_STRIKE ||
                players[p].action == ACTION_DEPLOY_MISSILE)
                choice = 2;   /* a missile or bomber is under way */
            else
                choice = AI_RollChoice((short)(level + 2), personality);
            if (playerLeader[p] == LEADER_GHANJI)
                choice = 1;
            AI_DispatchChoice(p, choice, personality);
        }
        Player_CountLivingCities(p);   /* result unused in the original */
    }
}

/* 0x995fca AI_FinalRetaliation — a player whose cities are all dead fires its best weapon at the rank-th most
   hated living player; returns 1 if it did. */
short AI_FinalRetaliation(short p, short rank)
{
    short dead;
    short warhead;
    short missile;
    short city;
    short j;
    short count;
    short n;
    /* UNCERTAIN: the loop index (A5-0xa) is read as a playerLeader index before it is set (evidently meant
       playerLeader[p]), and with no candidate at all the victim list (A5-0x18) is never written; both are kept
       static as the values the previous call left in those stack slots. */
    static short i;
    static short list[4];

    if (playerLeader[i] == LEADER_GHANJI)
        return 0;

    count = 0;
    i = 0;
    do {
        if (count == 4)
            break;
        if (i != p && Player_CountLivingCities(i) != 0)
            list[count++] = i;
        i++;
    } while (i < 5);
    n = count;
    /* Sort by hatred, most hated first. */
    for (i = 0; i < n; i++) {
        for (j = i; j < n; j++) {
            if (players[p].hatred[list[j]] > players[p].hatred[list[i]] && Player_CountLivingCities(list[j]) != 0) {
                count = list[i];
                list[i] = list[j];
                list[j] = count;
            }
        }
    }
    /* Fewer than 4 candidates: repeat the list from the start. */
    if (n != 4) {
        for (i = 0; n < 4; n++)
            list[n] = list[i++];
    }

    rank = list[rank];
    if (Player_CountLivingCities(rank) == 0)
        return 0;
    dead = 0;   /* never read */
    (void)dead;
    warhead = Player_BestWarheadType(p);
    if (warhead == -1)
        return 0;
    while (warhead >= 0) {
        if (players[p].warheads[warhead] == 0) {
            warhead--;
            continue;
        }
        /* The smallest missile type that can carry this warhead. */
        missile = 0;
        do {
            if (players[p].missiles[missile] != 0 && missile >= warhead)
                break;
            missile++;
        } while (missile <= 3);
        if (missile <= 3) {
            players[p].actionTargetPlayer = rank;
            if (warhead <= WPN_20MT)
                players[p].personality = PERSONALITY_2;   /* smallest living city */
            else
                players[p].personality = PERSONALITY_1;   /* largest city */
            city = AI_ChooseTargetCity(p, rank);
            players[p].action = ACTION_MISSILE_STRIKE;
            players[p].actionTargetCity = city;
            players[p].actionAmount = Weapon_WarheadDamage(warhead);
            players[p].missiles[missile]--;
            players[p].warheads[warhead]--;
            return 1;
        }
        missile = -1;   /* dead store in the original */
        (void)missile;
        /* An NP-1 carries up to 50 Mt, a GR-2 anything. */
        if ((warhead <= WPN_50MT && players[p].bombers[0] != 0) || players[p].bombers[1] != 0) {
            players[p].actionTargetPlayer = rank;
            if (warhead <= WPN_20MT)
                players[p].personality = PERSONALITY_2;
            else
                players[p].personality = PERSONALITY_1;
            city = AI_ChooseTargetCity(p, rank);
            players[p].action = ACTION_BOMBER_STRIKE;
            players[p].actionTargetCity = city;
            players[p].actionAmount = Weapon_WarheadDamage(warhead);
            if (warhead <= WPN_50MT && players[p].bombers[0] != 0)
                players[p].bombers[0]--;
            else
                players[p].bombers[1]--;
            players[p].warheads[warhead]--;
            return 1;
        }
        warhead--;
    }
    return 0;
}

/* 0x9963fe AI_InitPlayers — reset all players, roll the city populations and give the starting weapons. */
void AI_InitPlayers(void)
{
    short p;
    short k;
    short city;
    short population = 0;   /* UNCERTAIN: uninitialised local; stays from the previous city if the personality is not 0..4 */

    for (p = 0; p < 5; p++) {
        players[p].actionTargetPlayer = 0;
        players[p].actionTargetPlayer = 0;   /* cleared twice in the original */
        players[p].actionTargetCity = 0;
        players[p].actionAmount = 0;
        players[p].totalPopulation = 0;
        retaliationDone[p] = 0;
        for (k = 0; k < 4; k++) {
            players[p].missiles[k] = 0;
            players[p].warheads[k] = 0;
        }
        for (k = 0; k < 2; k++) {
            players[p].bombers[k] = 0;
            players[p].defenses[k] = 0;
        }
        initialTotalPopulation[p] = 0;
        for (city = 0; city < 5; city++) {
            players[p].pad_08[city] = 0;
            players[p].mood[city] = 0;
            players[p].hatred[city] = 0;
        }
        for (city = 0; city < 5; city++) {
            if (p != HUMAN_PLAYER) {
                switch (players[p].personality) {
                case PERSONALITY_0:
                    population = (short)(rand() % 26 + 10);   /* 10..35 */
                    break;
                case PERSONALITY_1:
                    population = (short)(rand() % 16 + 15);   /* 15..30 */
                    break;
                case PERSONALITY_2:
                    population = (short)(rand() % 16 + 20);   /* 20..35 */
                    break;
                case PERSONALITY_3:
                    population = (short)(rand() % 50 + 1);    /* 1..50 */
                    break;
                case PERSONALITY_4:
                    population = (short)(rand() % 36 + 5);    /* 5..40 */
                    break;
                }
            }
            if (p == HUMAN_PLAYER) {
                if (demoMode == 0)
                    population = (short)(rand() % 26 + 10);
                else
                    population = 0;
            }
            players[p].cityX[city] = CITY_X[p * 5 + city];
            players[p].cityY[city] = CITY_Y[p * 5 + city];
            players[p].cityPopulation[city] = population;
            initialTotalPopulation[p] += population;
            players[p].totalPopulation += population;
        }
        if (p != HUMAN_PLAYER) {
            /* Starting stock by personality. */
            switch (players[p].personality) {
            case PERSONALITY_0:
                players[p].warheads[WPN_10MT] = 1;
                players[p].warheads[WPN_20MT] = 3;
                players[p].missiles[WPN_10MT] = 1;
                players[p].missiles[WPN_20MT] = 3;
                players[p].defenses[0] = 1;
                break;
            case PERSONALITY_1:
                players[p].warheads[WPN_10MT] = 1;
                players[p].warheads[WPN_20MT] = 2;
                players[p].missiles[WPN_50MT] = 1;
                players[p].missiles[WPN_10MT] = 1;
                players[p].warheads[WPN_50MT] = 2;
                players[p].missiles[WPN_20MT] = 1;
                players[p].bombers[0] = 1;
                break;
            case PERSONALITY_2:
                if (playerLeader[p] != LEADER_GHANJI) {
                    players[p].missiles[WPN_10MT] = 3;
                    players[p].warheads[WPN_10MT] = 3;
                }
                players[p].defenses[0] = 1;
                players[p].defenses[1] = 1;
                break;
            case PERSONALITY_3:
                Player_FactoryProduce(p);
                Player_FactoryProduce(p);
                break;
            case PERSONALITY_4:
                players[p].warheads[WPN_10MT] = 2;
                players[p].missiles[WPN_10MT] = 2;
                players[p].warheads[WPN_20MT] = 2;
                players[p].missiles[WPN_20MT] = 2;
                break;
            }
        }
        if (p == HUMAN_PLAYER && demoMode == 0) {
            players[HUMAN_PLAYER].warheads[WPN_10MT] = 1;
            players[HUMAN_PLAYER].missiles[WPN_10MT] = 1;
            players[HUMAN_PLAYER].defenses[0] = 1;
        }
        players[p].action = ACTION_NONE;
    }
}

/* 0x996936 Player_BestBomberType — highest bomber type p owns (1 GR-2, 0 NP-1), -1 if none. */
short Player_BestBomberType(short p)
{
    short best;
    short type;

    best = -1;
    for (type = 1; type >= 0; type--) {
        if (players[p].bombers[type] != 0) {
            best = type;
            break;
        }
    }
    return best;
}

/* 0x99697c Player_BestMissileType — highest missile type p owns, -1 if none. */
short Player_BestMissileType(short p)
{
    short best;
    short type;

    best = -1;
    for (type = 3; type >= 0; type--) {
        if (players[p].missiles[type] != 0) {
            best = type;
            break;
        }
    }
    return best;
}

/* 0x9969c2 Player_BestWarheadUpTo — highest warhead type p owns with at most maxMT megatons, -1 if none. */
short Player_BestWarheadUpTo(short p, short maxMT)
{
    short type;

    for (type = 3; type >= 0; type--) {
        if (Weapon_Megatons(type) <= maxMT && players[p].warheads[type] != 0)
            return type;
    }
    return -1;
}

/* 0x996a18 Player_BestWarheadType — highest warhead type p owns, -1 if none. */
short Player_BestWarheadType(short p)
{
    short best;
    short type;

    best = -1;
    for (type = 3; type >= 0; type--) {
        if (players[p].warheads[type] != 0) {
            best = type;
            break;
        }
    }
    return best;
}

/* 0x996a5e Weapon_WarheadDamage — damage rating of a warhead type: 2/5/10/25, 0 otherwise. */
short Weapon_WarheadDamage(short type)
{
    if (type == WPN_10MT)
        return 2;
    else if (type == WPN_20MT)
        return 5;
    else if (type == WPN_50MT)
        return 10;
    else if (type == WPN_100MT)
        return 25;
    else
        return 0;
}

/* 0x996a96 Weapon_Megatons — megatons of a weapon type: 10/20/50/100, 0 otherwise. */
short Weapon_Megatons(short type)
{
    if (type == WPN_10MT)
        return 10;
    else if (type == WPN_20MT)
        return 20;
    else if (type == WPN_50MT)
        return 50;
    else if (type == WPN_100MT)
        return 100;
    else
        return 0;
}

/* 0x996ace City_DrawZoomedIcons — draw p's 5 city icons in the zoomed map view. */
void City_DrawZoomedIcons(short p)
{
    short k;
    short population;
    short tile;
    short x;
    short y;

    /* was: OwnBlitter() */
    for (k = 0; k < 5; k++) {
        population = players[p].cityPopulation[k];
        if (population >= 60)
            tile = FRAME_CITY_DOME;
        else if (population >= 30)
            tile = FRAME_CITY_TOWER;
        else if (population >= 20)
            tile = FRAME_CITY_TOWN;
        else if (population >= 10)
            tile = FRAME_CITY_HOUSE;
        else if (population >= 5)
            tile = FRAME_CITY_HUT;
        else if (population == 0)
            tile = FRAME_CITY_RUINS;
        else
            tile = FRAME_CITY_TENT;
        x = (short)(players[p].cityX[k] - ZOOM_ORIGIN_X[p] + ZOOM_VIEW_X);
        y = (short)(players[p].cityY[k] - ZOOM_ORIGIN_Y[p] + ZOOM_VIEW_Y);
        Blit_DrawMasked16(SPRITE_OFFSETS[tile], screenOffset(x, y), x);
    }
    /* was: DisownBlitter() */
}

/* 0x996c1a City_DrawAllIcons — draw the city icons of all 5 players on the world map. */
void City_DrawAllIcons(void)
{
    short p;
    short k;
    short population;
    short tile;
    short x;
    short y;

    for (p = 0; p < 5; p++) {
        for (k = 0; k < 5; k++) {
            population = players[p].cityPopulation[k];
            if (population >= 60)
                tile = FRAME_CITY_DOME;
            else if (population >= 30)
                tile = FRAME_CITY_TOWER;
            else if (population >= 20)
                tile = FRAME_CITY_TOWN;
            else if (population >= 10)
                tile = FRAME_CITY_HOUSE;
            else if (population >= 5)
                tile = FRAME_CITY_HUT;
            else if (population == 0)
                tile = FRAME_CITY_RUINS;
            else
                tile = FRAME_CITY_TENT;
            x = players[p].cityX[k];
            y = players[p].cityY[k];
            /* was: OwnBlitter() */
            Blit_DrawMasked16(SPRITE_OFFSETS[tile], screenOffset(x, y), x);
            /* was: DisownBlitter() */
        }
    }
}

/* 0x996d46 Player_FactoryProduce — random production run (living cities + 1 items); lists it for the human. */
void Player_FactoryProduce(short p)
{
    short runs;
    short roll;
    short madeWarheads[4];
    short madeMissiles[4];
    short madeBombers[4];
    short madeDefenses[4];
    short megatons;
    short heading;
    short type;
    short run;

    runs = (short)(Player_CountLivingCities(p) + 1);
    for (type = 0; type < 4; type++) {
        madeDefenses[type] = 0;
        madeBombers[type] = 0;
        madeMissiles[type] = 0;
        madeWarheads[type] = 0;
    }
    if (p == HUMAN_PLAYER) {
        heading = (short)(rand() % 3 + 1);
        switch (heading) {
        case 1:
            MessageWindow_Add(STR_FactoriesProduced);
            break;
        case 2:
            MessageWindow_Add(STR_FactoriesProduced2);
            break;
        case 3:
            MessageWindow_Add(STR_CitizensMade);
            break;
        }
        delayTicks(30);   /* was: Delay(30) */
    }
    for (run = 0; run < runs; run++) {
        roll = (short)(rand() % 100 + 1);
        if (roll <= 55) {
            type = (short)(rand() % 100 + 1);
            if (type <= 25)
                type = 0;
            else if (type <= 65)
                type = 1;
            else if (type <= 90)
                type = 2;
            else
                type = 3;
            players[p].warheads[type]++;
            madeWarheads[type]++;
        } else if (roll <= 80) {
            type = (short)(rand() % 4);   /* overwritten at once in the original */
            type = (short)(rand() % 100 + 1);
            if (type <= 20)
                type = 0;
            else if (type <= 55)
                type = 1;
            else if (type <= 85)
                type = 2;
            else
                type = 3;
            players[p].missiles[type]++;
            madeMissiles[type]++;
        } else if (roll <= 95) {
            type = (short)(rand() % 100 + 1);
            if (type <= 60)
                type = 0;   /* NP-1 */
            else
                type = 1;   /* GR-2 */
            players[p].bombers[type]++;
            madeBombers[type]++;
        } else {
            type = (short)(rand() % 100 + 1);
            if (type <= 60)
                type = 0;   /* L.N.D.S. */
            else
                type = 1;   /* MegaCannon */
            players[p].defenses[type]++;
            madeDefenses[type]++;
        }
    }
    if (p == HUMAN_PLAYER) {
        for (type = 0; type < 4; type++) {
            megatons = 10;
            if (type == 1)
                megatons = 20;
            if (type == 2)
                megatons = 50;
            if (type == 3)
                megatons = 100;
            if (madeMissiles[type] != 0) {
                sprintf(messageBuffer, STR_FmtMissileLine, madeMissiles[type], megatons,
                        madeMissiles[type] > 1 ? 's' : ' ');
                MessageWindow_Add(messageBuffer);
                delayTicks(20);   /* was: Delay(20) */
            }
            if (madeWarheads[type] != 0) {
                sprintf(messageBuffer, STR_FmtWarheadLine, madeWarheads[type], megatons,
                        madeWarheads[type] > 1 ? 's' : ' ');
                MessageWindow_Add(messageBuffer);
                if (type == 3 && lowMemory == 0) {
                    if (audioIORequest != 0)
                        Sound_Stop(audioIORequest);
                    audioIORequest = Sound_Play((char *)sndOoo, SND_OOO_LENGTH, 1, 0x2cb, 24, 0);
                    delayTicks(90);   /* was: Delay(90) */
                }
                delayTicks(20);   /* was: Delay(20) */
            }
            if (type < 2) {   /* bombers[] and defenses[] have 2 types */
                if (madeBombers[type] != 0) {
                    sprintf(messageBuffer, STR_FmtBomberLine, madeBombers[type],
                            type == 0 ? STR_BomberNP : STR_BomberGR, type + 1,
                            madeBombers[type] > 1 ? 's' : ' ');
                    MessageWindow_Add(messageBuffer);
                    delayTicks(20);   /* was: Delay(20) */
                }
                if (madeDefenses[type] != 0) {
                    sprintf(messageBuffer, STR_FmtDefenseLine, madeDefenses[type],
                            type != 0 ? STR_MegaCannon : STR_Lnds,
                            madeDefenses[type] > 1 ? STR_PluralApostropheS : STR_TwoSpaces);
                    MessageWindow_Add(messageBuffer);
                    delayTicks(20);   /* was: Delay(20) */
                }
            }
        }
    }
    if (runs == 0)
        MessageWindow_Add(STR_Nothing);   /* unreachable: runs >= 1 */
    if (p == HUMAN_PLAYER)
        Hud_DrawHumanInventoryLights();
}

/* 0x997358 Leaders_UpdateFaces — set the corner face sprites (slots 5..8) to each AI's mood toward the human;
   draw a tombstone for dead players. */
void Leaders_UpdateFaces(void)
{
    short i;
    short mood;
    short x;
    short y;
    short offset;
    short baseFrame;
    short first;

    animFrameRequest = 0;
    waitFrames(1);   /* was: WaitTOF() */
    /* was: OwnBlitter() */
    for (i = 0; i < 4; i++) {
        if (Player_CountLivingCities(i) == 0) {
            /* Ruin portrait (64x48, big sheet) over the dead player's corner. */
            x = i < 2 ? 4 : 255;
            y = (i & 1) != 0 ? 152 : 3;
            offset = (short)(y * 40 + (x >> 3));
            Blit_DrawMasked(SPRITE_OFFSETS[lowMemory != 0 ? 0x78 : 0x1c5], offset, x, 0x40, 0x30, 0x30,
                            SHEET_BIG_TILES);
            spritePrevScreenOffset[(short)(i + 5)] = -1;
            spriteFrame[(short)(i + 5)] = -1;
        } else {
            if (players[i].personality == PERSONALITY_4)
                mood = (short)-AI_HostilityLevel5(i, HUMAN_PLAYER);
            else
                mood = AI_HostilityLevel5(i, HUMAN_PLAYER);
            /* 32x32 portrait cell of slot i at mood 0; moods -2..2 are the cells baseFrame-2..baseFrame+2. */
            baseFrame = (short)(i * 10 + 2);
            x = i < 2 ? 13 : 264;
            y = (i & 1) == 0 ? 5 : 154;
            if (mood == 0) {
                spritePrevShift[(short)(i + 5)] = x;
                spriteFrame[(short)(i + 5)] = baseFrame;
                spriteLoopFrame[(short)(i + 5)] = baseFrame;
                spriteLastFrame[(short)(i + 5)] = baseFrame;
                spriteFramePeriod[(short)(i + 5)] = 0;
                first = (short)(rand() % 150);   /* the left rand() of the sum is called first */
                spriteFrameTimer[(short)(i + 5)] = (short)(rand() % 150 + first + 2);
                spritePrevScreenOffset[(short)(i + 5)] = (short)((x >> 3) + y * 40);
            } else if (mood < 1) {
                spriteFrame[(short)(i + 5)] = (short)(baseFrame + mood);
                spriteLoopFrame[(short)(i + 5)] = (short)(baseFrame + mood);
                spriteLastFrame[(short)(i + 5)] = baseFrame;
                spriteFramePeriod[(short)(i + 5)] = 1;
                spriteFrameTimer[(short)(i + 5)] = 1;
                spritePrevShift[(short)(i + 5)] = x;
                spritePrevScreenOffset[(short)(i + 5)] = (short)((x >> 3) + y * 40);
            } else {
                spriteFrame[(short)(i + 5)] = (short)(mood + baseFrame);
                spriteLoopFrame[(short)(i + 5)] = (short)(mood + baseFrame);
                spriteLastFrame[(short)(i + 5)] = baseFrame;
                spriteFramePeriod[(short)(i + 5)] = -1;
                first = (short)(rand() % 150);   /* the left rand() of the sum is called first */
                spriteFrameTimer[(short)(i + 5)] = (short)(rand() % 150 + first + 2);
                spritePrevShift[(short)(i + 5)] = x;
                spritePrevScreenOffset[(short)(i + 5)] = (short)((x >> 3) + y * 40);
            }
        }
    }
    /* was: DisownBlitter() */
    animFrameRequest = 1;
}

/* 0x99770e Hud_DrawHumanInventoryLights — redraw the human's stock lights (missiles, warheads, bombers,
   defenses). Red lamp (tile 225) when the stock is empty, green (226) otherwise. */
void Hud_DrawHumanInventoryLights(void)
{
    short saved;
    short i;
    short y;

    saved = animFrameRequest;
    animFrameRequest = 0;
    waitFrames(1);   /* was: WaitTOF() */
    /* was: OwnBlitter() */
    for (i = 0; i < 4; i++) {
        y = (short)(i * 9 + 57);
        if (players[HUMAN_PLAYER].missiles[i] == 0)
            Blit_DrawMasked16(SPRITE_OFFSETS[225], screenOffset(60, y), 60);
        else
            Blit_DrawMasked16(SPRITE_OFFSETS[226], screenOffset(60, y), 60);
        y = (short)(i * 9 + 106);
        if (players[HUMAN_PLAYER].warheads[i] == 0)
            Blit_DrawMasked16(SPRITE_OFFSETS[225], screenOffset(60, y), 60);
        else
            Blit_DrawMasked16(SPRITE_OFFSETS[226], screenOffset(60, y), 60);
        if (i < 2) {   /* bombers[] and defenses[] have 2 types */
            y = i == 0 ? 60 : 78;
            if (players[HUMAN_PLAYER].bombers[i] == 0)
                Blit_DrawMasked16(SPRITE_OFFSETS[225], screenOffset(255, y), 255);
            else
                Blit_DrawMasked16(SPRITE_OFFSETS[226], screenOffset(255, y), 255);
            y = i == 0 ? 108 : 126;
            if (players[HUMAN_PLAYER].defenses[i] == 0)
                Blit_DrawMasked16(SPRITE_OFFSETS[225], screenOffset(255, y), 255);
            else
                Blit_DrawMasked16(SPRITE_OFFSETS[226], screenOffset(255, y), 255);
        }
    }
    /* was: DisownBlitter() */
    animFrameRequest = saved;
}
