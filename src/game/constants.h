/*
 * constants.h: named constants shared by more than one game module.
 *
 * The original C used literal numbers (or #defines that did not survive compilation); the names here are ours.
 * A constant used by one module only stays in that module. Add new shared ones in the matching section, with the
 * evidence for the name (what the asm does with it, or which atlas frame it shows).
 */
#ifndef NW_CONSTANTS_H
#define NW_CONSTANTS_H

/* ------------------------------------------------------------------------------------------------ screen layout */
/* Bytes per row of one 320-pixel bitplane (the `* 0x28` / `* 40` in every screen byte offset). */
#define SCREEN_ROW_BYTES 40
/* Bytes of one 320x200 bitplane (the CopyMemQuick / AllocMem size 8000). */
#define SCREEN_PLANE_BYTES 8000

/*
 * Byte offset of pixel (x, y) in a 40-byte-per-row plane: y * 40 + (x >> 3), wrapped to a 16-bit int like the
 * original's short arithmetic. This is the `dstOff` / sprite-slot `ScreenOffset` value the Blit_* routines take.
 */
static inline short screenOffset(short x, short y) { return (short)(y * SCREEN_ROW_BYTES + (x >> 3)); }

/*
 * Screen position of zoomed-map point (ZOOM_ORIGIN_X[p], ZOOM_ORIGIN_Y[p]) for the icons, sprites and city gadgets
 * drawn over the centre window: screen = map - ZOOM_ORIGIN + ZOOM_VIEW. The window's picture itself is blitted to
 * (100, 58), 124x80 (CenterWindow_Open), so ZOOM_VIEW_Y is one row above its top (the `+ 0x39` in select, messages,
 * ai).
 */
#define ZOOM_VIEW_X 100
#define ZOOM_VIEW_Y 57

/* ------------------------------------------------------------------------------------------------ tile sheets */
/* `sheet` argument of the Blit_* routines and spriteSheet[] values. */
#define SHEET_BIG_TILES 0
#define SHEET_SMALL_TILES 1

/* ------------------------------------------------------------------------------------------------ sprite frames */
/* Frame numbers stored in spriteFrame/spriteLoopFrame/spriteLastFrame and passed to the animator: an index into
 * SPRITE_OFFSETS, or f >= 1000 for SPRITE_OFFSETS[f % 1000] moved down f / 1000 rows. Keep this list sorted by value. */
/*
 * City icons by population, small sheet, 16x16 (core Anim_ExceptionHandler city redraw, ai cityIconTile, events
 * cityIconFrame): ruins (population 0), then tent, hut, house, town, tower blocks, domed city (largest).
 */
#define FRAME_CITY_RUINS 0x96
#define FRAME_CITY_DOME  0x97
#define FRAME_CITY_TENT  0xdc
#define FRAME_CITY_HUT   0xdd
#define FRAME_CITY_HOUSE 0xde
#define FRAME_CITY_TOWN  0xdf
#define FRAME_CITY_TOWER 0xe0
/*
 * Target crosshair, small sheet, 16x16 (select spriteFrame[0], ping-ponged by Select_AnimationTick): four yellow
 * corner arrows (0xe3) closing in on a red cross (0xe8).
 */
#define FRAME_CROSSHAIR_FIRST 0xe3
#define FRAME_CROSSHAIR_LAST  0xe8
/*
 * The red arrow drawn in place of the viewing player's own hatred number, small sheet, 16x16 (messages
 * spriteFrame[9] = 320, ping-ponged by Select_AnimationTick).
 */
#define FRAME_VIEWER_ARROW_FIRST 0x140
#define FRAME_VIEWER_ARROW_LAST  0x147

/* ------------------------------------------------------------------------------------------------ game rules */
/* Number of players (players[0..4]): four computer leaders and the human. */
#define PLAYER_COUNT 5
/* Player index of the human (Player_CountLivingCities(4) before User_SelectMovement; players 0..3 are the AI). */
#define HUMAN_PLAYER 4
/* Cities per player (Player.cityPopulation[5]). */
#define CITIES_PER_PLAYER 5

/* ------------------------------------------------------------------------------------------------ sounds */
/* Sound_Play length of the explosion sample (0x1386; sndExplosion is a 5000-byte buffer, init). */
#define SND_EXPLOSION_LENGTH 4998
/*
 * Sound_Play lengths of the other move samples (resolve runActionHandler). Each equals the sample's buffer size
 * in init (its local SND_*_BYTES), except sndOoo: played as 0x2274 (resolve, ai) from a 0x3268-byte buffer.
 */
#define SND_PROP_LENGTH        5399   /* 0x1517 */
#define SND_ENGINE_LENGTH      7818   /* 0x1e8a */
#define SND_MISSILE_LENGTH     6467   /* 0x1943 */
#define SND_FEET_LENGTH        5060   /* 0x13c4 */
#define SND_MOO_LENGTH         11861  /* 0x2e55 */
#define SND_SIXTEEN_TON_LENGTH 5405   /* 0x151d */
#define SND_BUILD_LENGTH       20031  /* 0x4e3f */
#define SND_OOO_LENGTH         8820   /* 0x2274 */

/* ------------------------------------------------------------------------------------------------ move animation */
/*
 * Frames per move in Map_ShowMovements (0x320): the action handlers animate for frames 0..799. The loop ends when the
 * frame reaches 800 (asm 0x98ec08), so no handler is ever called with frame 800; the `frame == MOVE_FRAMES` branches
 * in the handlers are dead code in the original too.
 */
#define MOVE_FRAMES 800
/*
 * Arrival trigger in moveSprite0X / moveSprite1X (`bset #2` on the high byte): the handler asks Map_ShowMovements to
 * apply the move's effect now; resolve tests and clears it (attacks, events set it).
 */
#define MOVE_ARRIVAL_BIT 0x400
/*
 * First row of the status bar (RectFill rows 190..198, attacks); move sprites are clipped to end above it
 * (`if (y + height > 0xbe) height = 0xbe - y` in attacks and events).
 */
#define STATUS_BAR_TOP 190

#endif
