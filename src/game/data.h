/* data.h: constant tables of the game.
 * Verbatim from the DATA hunk of the original executable (addresses in the comments).
 */
#ifndef NW_DATA_H
#define NW_DATA_H

#include <stddef.h>

/* 0x9a6c26 short[15] */
extern const short AI_DELTA_BUILD[15];

/* 0x9a6c08 short[15] */
extern const short AI_DELTA_DEFENSE[15];

/* 0x9a6bea short[15] */
extern const short AI_DELTA_OTHER_PROPAGANDA[15];

/* 0x9a6bae short[15] */
extern const short AI_DELTA_OTHER_STRUCK[15];

/* 0x9a6bcc short[15] */
extern const short AI_DELTA_VICTIM_PROPAGANDA[15];

/* 0x9a6b90 short[15] */
extern const short AI_DELTA_VICTIM_STRUCK[15];

/* 0x9a6c44 short[25] */
extern const short AI_DRIFT_FRIENDLY[25];

/* 0x9a6ca8 short[25] */
extern const short AI_DRIFT_HOSTILE[25];

/* 0x9a6c76 short[25] */
extern const short AI_DRIFT_NEUTRAL[25];

/* 0x9a6cda short[25] */
extern const short AI_PROPAGANDA_PCT[25];

/* 0x9a6d3e short[5] */
extern const short AI_UNUSED_PCT[5];

/* 0x9a6d0c short[25] */
extern const short AI_WEAPON_PCT[25];

/* 0x9a6b88 unsigned char[4] */
extern const unsigned char AUDIO_CHANNEL_MAP[4];

/* 0x9a6b8c unsigned char[4] */
extern const unsigned char AUDIO_CHANNEL_MAP_ALT[4];

/* 0x9a74d8 short[5] */
extern const short BIG512_CHUNK_SIZES[5];

/* 0x9a7442 short[5] */
extern const short BIGEXP_CHUNK_SIZES[5];

/* 0x9a74ce short[5] */
extern const short BIGTILES_CHUNK_SIZES[5];

/* 0x9a6668 char *[2] */
extern const char *const BOMBER_NAMES[2];

/* 0x9a7f8c short[60] */
extern short CELL32_OFFSETS[60];  /* BSS, filled by Game_Init */

/* 0x9a6d48 short[25] */
extern const short CITY_X[25];

/* 0x9a6d7a short[25] */
extern const short CITY_Y[25];

/* 0x9a77f0 unsigned char[130] */
extern const unsigned char CTYPE_TABLE[130];

/* 0x9a6b5e short[7] */
extern const short DEFENCE_ANIM_FRAMES[7];

/* 0x9a6b6c short[7] */
extern const short DEFENCE_ANIM_WIDTHS[7];

/* 0x9a6b7a short[7] */
extern const short DEFENCE_ANIM_X[7];

/* 0x9a6660 char *[2] */
extern const char *const DEFENCE_NAMES[2];

/* 0x9a7456 short[5] */
extern const short DESOLATEMAP_CHUNK_SIZES[5];

/* 0x9a738a unsigned short[32] */
extern const unsigned short DESOLATE_END_PALETTE[32];

/* 0x9a74ec short[5] */
extern const short DIP_CHUNK_SIZES[5];

/* 0x9a7424 short[10] */
extern const short END_EXPLOSION_HEIGHT[10];

/* 0x9a73d4 short[10] */
extern const short END_EXPLOSION_TILE[10];

/* 0x9a7410 short[10] */
extern const short END_EXPLOSION_WIDTH[10];

/* 0x9a73e8 short[10] */
extern const short END_EXPLOSION_X[10];

/* 0x9a73fc short[10] */
extern const short END_EXPLOSION_Y[10];

/* 0x9a744c short[5] */
extern const short EXPMAP_CHUNK_SIZES[5];

/* 0x9a6db6 short[5] */
extern const short FACE_ICON_X[5];

/* 0x9a6dc0 short[5] */
extern const short FACE_ICON_Y[5];

/* 0x9a77ba FopenMode[9] */
/* TODO: FOPEN_MODE_TABLE is defined by its owning module. */

/* 0x9a7772 long[17] */
extern const long FTOA_ROUND[17];

/* 0x9a776e long */
extern const long FTOA_TEN;

/* 0x9a771c unsigned short[32] */
extern const unsigned short GAME_PALETTE[32];

/* 0x9a775c char[17] */
extern const char HEX_DIGITS[17];

/* 0x9a72ba short[5] */
extern const short LAUNCH_SITE_X[5];

/* 0x9a72c4 short[5] */
extern const short LAUNCH_SITE_Y[5];

/* 0x9a6ee6 char *[101] */
extern const char *const LEADER_EVENT_LINES[101];

/* 0x9a70f2 char *[66] */
extern const char *const LEADER_GENERIC_TAUNTS[66];

/* 0x9a7488 char *[10] */
extern const char *const LEADER_NAMES[10];

/* 0x9a7460 short[10] */
extern const short LEADER_PERSONALITY[10];

/* 0x9a6df6 char *[60] */
extern const char *const LEADER_PERSONAL_LINES[60];

/* 0x9a707a char *[30] */
extern const char *const LEADER_PERSONAL_TAUNTS[30];

/* 0x9a72d2 short[10] */
extern const short LEADER_PORTRAIT_INDEX[10];

/* 0x9a6564 short[10] */
extern const short MISSILE_ARC_DX_LEFT_FALL[10];

/* 0x9a658c short[10] */
extern const short MISSILE_ARC_DX_LEFT_RISE[10];

/* 0x9a6578 short[10] */
extern const short MISSILE_ARC_DX_RIGHT_FALL[10];

/* 0x9a6550 short[10] */
extern const short MISSILE_ARC_DX_RIGHT_RISE[10];

/* 0x9a65b4 short[10] */
extern const short MISSILE_ARC_DY_LEFT_FALL[10];

/* 0x9a65dc short[10] */
extern const short MISSILE_ARC_DY_LEFT_RISE[10];

/* 0x9a65c8 short[10] */
extern const short MISSILE_ARC_DY_RIGHT_FALL[10];

/* 0x9a65a0 short[10] */
extern const short MISSILE_ARC_DY_RIGHT_RISE[10];

/* 0x9a649c short[10] */
extern const short MISSILE_ARC_H_LEFT_FALL[10];

/* 0x9a6514 short[10] */
extern const short MISSILE_ARC_H_LEFT_RISE[10];

/* 0x9a6488 short[10] */
extern const short MISSILE_ARC_H_RIGHT_FALL[10];

/* 0x9a6500 short[10] */
extern const short MISSILE_ARC_H_RIGHT_RISE[10];

/* 0x9a64c4 short[10] */
extern const short MISSILE_ARC_IMG_LEFT_FALL[10];

/* 0x9a6528 short[10] */
extern const short MISSILE_ARC_IMG_LEFT_RISE[10];

/* 0x9a64b0 short[10] */
extern const short MISSILE_ARC_IMG_RIGHT_FALL[10];

/* 0x9a653c short[10] */
extern const short MISSILE_ARC_IMG_RIGHT_RISE[10];

/* MISSILE_ARC_W_LEFT_FALL */
extern const short MISSILE_ARC_W_LEFT_FALL[10];

/* 0x9a64ec short[10] */
extern const short MISSILE_ARC_W_LEFT_RISE[10];

/* 0x9a6474 short[10] */
extern const short MISSILE_ARC_W_RIGHT_FALL[10];

/* 0x9a64d8 short[10] */
extern const short MISSILE_ARC_W_RIGHT_RISE[10];

/* 0x9a6670 char *[4] */
extern const char *const MISSILE_NAMES[4];

/* 0x9a6680 short[5] */
extern const short MOOD_TONE_PITCH[5];

/* 0x9a72ce char[4] */
extern const char NAME_ENTRY_SPINNER[5];

/* 0x9a65f0 char *[28] */
extern const char *const PROTECTION_WORDS[28];

/* 0x9a7438 short[5] */
extern const short SMALLEXP_CHUNK_SIZES[5];

/* 0x9a74c4 short[5] */
extern const short SMALLTILES_CHUNK_SIZES[5];

/* 0x9a73ca short[5] */
extern const short SPACEMAP_CHUNK_SIZES[5];

/* 0x9a734a unsigned short[32] */
extern const unsigned short SPACE_END_PALETTE[32];

/* 0x9a8004 short[500] */
extern short SPRITE_OFFSETS[500];  /* BSS, filled by Game_Init */

/* 0x9a74b0 short[5] */
extern const short START_CHUNK_SIZES[5];

/* 0x9a74ba short[5] */
extern const short UNUSED_CHUNK_SIZES[5];

/* 0x9a71fa char *[48] */
extern const char *const WELCOME_GREETINGS[48];

/* 0x9a74e2 short[5] */
extern const short WORLDMAP_CHUNK_SIZES[5];

/* 0x9a6dca short[5] */
extern const short ZOOM_ORIGIN_X[5];

/* 0x9a6dd4 short[5] */
extern const short ZOOM_ORIGIN_Y[5];

#endif
