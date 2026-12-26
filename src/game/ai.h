/* ai.h: the ai functions of the game, in address order. */
#ifndef NW_AI_H
#define NW_AI_H

#include "globals.h"

/* 0x994b8a AI_EventDelta — hatred change for an event kind, scaled by personality, hatred level and magnitude */
short AI_EventDelta(short personality, short level, short kind, short mult);
/* 0x994ccc AI_HostilityLevel5 — players[p].hatred[other] as -2..2 (|h| > 9000 / > 18000) */
short AI_HostilityLevel5(short p, short other);
/* 0x994d3c AI_HostilityLevel3 — players[p].hatred[other] as 0 friendly / 1 neutral / 2 hostile (±9000) */
short AI_HostilityLevel3(short p, short other);
/* 0x994d8c AI_ReactToAction — every other AI updates its hatred of actor after an event (AIEV_*) against victim */
void AI_ReactToAction(short actor, short eventType, short victim, short mult);
/* 0x994f0a AI_DriftDelta — per-turn hatred drift from the hatred level, the other's face mood and personality */
short AI_DriftDelta(short level, short prevMood, short personality);
/* 0x994fca AI_UpdateMoodsPerTurn — apply the hatred drift of every AI, then recompute the AI face moods */
void AI_UpdateMoodsPerTurn(void);
/* 0x995134 AI_ChooseTarget — pick aiTarget[p] (most hated living player, ties / runner-up by chance); returns AI_HostilityLevel5 toward the best */
short AI_ChooseTarget(short p);
/* 0x99540a AI_RollChoice — roll the action class from the personality tables: 1 propaganda, 2 weapons */
short AI_RollChoice(short row, short personality);
/* 0x99548c Player_CountLivingCities — number of cities of p with population > 0 */
short Player_CountLivingCities(short p);
/* 0x9954cc AI_ChooseTargetCity — pick a living city of victim by p's personality; -1 if none */
short AI_ChooseTargetCity(short p, short victim);
/* 0x99569a AI_PlanPropaganda — set up a propaganda action of strength 1..10 against a city of victim */
void AI_PlanPropaganda(short p, short victim);
/* 0x99572e AI_PlanWeaponAction — continue a deployed missile/bomber, or deploy the best missile or bomber, or build */
void AI_PlanWeaponAction(short p, short victim);
/* 0x995c7c AI_DispatchChoice — run the chosen action class: 1 propaganda, 2 weapons, 3 build */
void AI_DispatchChoice(short p, short choice, short personality);
/* 0x995cde AI_TryDefend — deploy a defense against the most threatening attacker; returns 1 if one was deployed */
short AI_TryDefend(short p);
/* 0x995eb4 AI_TakeTurns — plan the action of the 4 computer players */
void AI_TakeTurns(void);
/* 0x995fca AI_FinalRetaliation — a player whose cities are all dead fires its best weapon at the rank-th most hated living player; returns 1 if it did */
short AI_FinalRetaliation(short p, short rank);
/* 0x9963fe AI_InitPlayers — reset all players, roll the city populations and give the starting weapons */
void AI_InitPlayers(void);
/* 0x996936 Player_BestBomberType — highest bomber type p owns (1 GR-2, 0 NP-1), -1 if none */
short Player_BestBomberType(short p);
/* 0x99697c Player_BestMissileType — highest missile type p owns, -1 if none */
short Player_BestMissileType(short p);
/* 0x9969c2 Player_BestWarheadUpTo — highest warhead type p owns with at most maxMT megatons, -1 if none */
short Player_BestWarheadUpTo(short p, short maxMT);
/* 0x996a18 Player_BestWarheadType — highest warhead type p owns, -1 if none */
short Player_BestWarheadType(short p);
/* 0x996a5e Weapon_WarheadDamage — damage rating of a warhead type: 2/5/10/25, 0 otherwise */
short Weapon_WarheadDamage(short type);
/* 0x996a96 Weapon_Megatons — megatons of a weapon type: 10/20/50/100, 0 otherwise */
short Weapon_Megatons(short type);
/* 0x996ace City_DrawZoomedIcons — draw p's 5 city icons in the zoomed map view */
void City_DrawZoomedIcons(short p);
/* 0x996c1a City_DrawAllIcons — draw the city icons of all 5 players on the world map */
void City_DrawAllIcons(void);
/* 0x996d46 Player_FactoryProduce — random production run (living cities + 1 items); lists it for the human */
void Player_FactoryProduce(short p);
/* 0x997358 Leaders_UpdateFaces — set the corner face sprites (slots 5..8) to each AI's mood toward the human; draw a tombstone for dead players */
void Leaders_UpdateFaces(void);
/* 0x99770e Hud_DrawHumanInventoryLights — redraw the human's stock lights (missiles, warheads, bombers, defenses) */
void Hud_DrawHumanInventoryLights(void);

#endif
