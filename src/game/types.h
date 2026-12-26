/* types.h: enums and structures of the game (from the IDA/Ghidra type database of the
 * original executable). Field offsets are those of the Amiga original
 * (68000 alignment, pragma pack 2). Enum constants are used as values; fields keep their original 16-bit types.
 */
#ifndef NW_TYPES_H
#define NW_TYPES_H

/* ======================================================================= */
/* Enums                                                                     */
/* ======================================================================= */

/* Player.personality, AI strategy = LEADER_PERSONALITY[playerLeader[p]] (Menu_SelectOpponents).
 * Starting city populations from AI_InitPlayers; behaviour from AI_ChooseTargetCity. */
typedef enum PersonalityType {
    PERSONALITY_0 = 0,      /* pop rand%26+10; targets the last living city; mostly weapons */
    PERSONALITY_1 = 1,      /* pop rand%16+15; targets the largest city; almost always weapons */
    PERSONALITY_2 = 2,      /* pop rand%16+20; targets the smallest city; mostly propaganda */
    PERSONALITY_3 = 3,      /* pop rand%50+1; random city; 2 random factory runs; erratic hatred drift (Game_Loop) */
    PERSONALITY_4 = 4       /* pop rand%36+5; random city; face mood inverted (also used by the human) */
} PersonalityType;

/* Player.action. 1..7 are chosen by the player/AI; 8..0x10 are random events that replace a
 * propaganda move; 0x11..0x16, 0x56 and 0x58 are written by the resolution
 * (Map_ShowMovements effects) and only select the report text in User_SelectMovement. */
typedef enum PlayerAction {
    ACTION_NONE                 = 0x00, /* nothing / dead */
    ACTION_MISSILE_STRIKE       = 0x01, /* Attack_MissileFlight 9a1494: warhead fired from a deployed missile */
    ACTION_DEPLOY_MISSILE       = 0x02, /* Anim_MissileReady 99c812: missile armed, warhead loaded next turn */
    ACTION_PROPAGANDA           = 0x03, /* Attack_Propaganda 9a0ba2; 29% chance to become a random event */
    ACTION_DEPLOY_BOMBER        = 0x04, /* Attack_DeployBomber 9a0914 */
    ACTION_BOMBER_STRIKE        = 0x05, /* Attack_BomberStrike 9a03fa: drops one warhead per move */
    ACTION_BUILD                = 0x06, /* Action_BuildWeapons 9a11b8; Player_FactoryProduce at the end */
    ACTION_DEPLOY_DEFENSE       = 0x07, /* Anim_DefenseDeploy 99cb6c; actionAmount = defense type */
    ACTION_EVENT_DEFECTORS      = 0x08, /* Event_Defectors 99abdc ("Your propaganda strike failed") */
    ACTION_EVENT_STORK          = 0x09, /* Event_StorkBabyBoom 99b8e2 */
    ACTION_UNUSED_0A            = 0x0a, /* no handler */
    ACTION_EVENT_L5_COLONY      = 0x0b, /* Event_L5ColonyLaunch 99be8c */
    ACTION_EVENT_SIXTEEN_TON    = 0x0c, /* Event_SixteenTonWeight 9a1b40 */
    ACTION_EVENT_COW_CATAPULT   = 0x0d, /* Event_CowCatapult 99b386 */
    ACTION_EVENT_HUMAN_CATAPULT = 0x0e, /* Event_HumanCatapult 99ae8e */
    ACTION_EVENT_MELTDOWN       = 0x0f, /* Event_Meltdown 9a0eb8 */
    ACTION_EVENT_SPACE_ALIENS   = 0x10, /* Event_SpaceAliensLand 9a1e66 (report text for 0x10 is the stork line) */
    ACTION_DONE_L5_COLONY       = 0x11, /* "%d million space cadets joined the L-5" */
    ACTION_DONE_SIXTEEN_TON     = 0x12, /* "A 16 ton weight from Hell" */
    ACTION_DONE_COW_STAMPEDE    = 0x13, /* "The flying cows of CattleTech" */
    ACTION_DONE_IMMIGRANTS      = 0x14, /* "Your Human Catapult ejected" */
    ACTION_DONE_MELTDOWN        = 0x15, /* "radiation from a nuclear meltdown" */
    ACTION_DONE_ALIENS          = 0x16, /* "%d million Alien Immigrants Landed" (largest city doubles) */
    ACTION_EARTHQUAKE           = 0x56, /* Event_Earthquake 99c388; also written by the quake effect */
    ACTION_BOMBER_CRASHED       = 0x58  /* written by Outcome_BomberCrash; stops the bomber animation */
} PlayerAction;

/* moveEffectCode (9a8616). (a) attack outcome rolled by the missile/bomber handler, read at
 * impact (FRAMECMD_IMPACT) through JT_AttackOutcome 98e7b6, values 2..0xd; (b) event effect
 * applied once when bit 0x400 appears in a sprite x. Both share one global. */
typedef enum MoveEffectCode {
    EFFECT_UNSET             = -1,   /* reset per player turn */
    EFFECT_NONE              = 0x00,
    OUTCOME_BOMBER_CRASH     = 0x02, /* Outcome_BomberCrash 98e174 */
    OUTCOME_DUD              = 0x03, /* Outcome_DudWarhead 98e210 */
    OUTCOME_SHELTERS         = 0x04, /* Outcome_BombShelters 98e224: amount-2 */
    OUTCOME_FIREBALL         = 0x05, /* Outcome_FirewallEngulfsCity 98e2da: amount+1 */
    OUTCOME_NUCLEAR_A        = 0x06, /* 98e372: amount */
    OUTCOME_NUCLEAR_B        = 0x07, /* 98e372: amount */
    OUTCOME_FALLOUT          = 0x08, /* 98e406: amount+2 */
    OUTCOME_BETA             = 0x09, /* 98e49e: amount+5 */
    OUTCOME_GAMMA            = 0x0a, /* 98e536: amount+10 */
    OUTCOME_DIRTY            = 0x0b, /* 98e5d0: amount*2 */
    OUTCOME_STOCKPILE        = 0x0c, /* 98e670: amount*3 (whole city first if bigWarhead) */
    OUTCOME_SHOT_DOWN        = 0x0d, /* 98e732, forced by an active defense */
    EFFECT_PROPAGANDA_DEFECT = 0x0d, /* 98d388 (same value, arrival-bit use) */
    EFFECT_DEFECTORS         = 0x0f, /* 98d522: population moves from player's city to target city */
    EFFECT_STORK             = 0x10, /* 98d63a: +amount to own city */
    EFFECT_L5_COLONY         = 0x11, /* 98d6dc: city population -> 0 */
    EFFECT_SIXTEEN_TON       = 0x12, /* 98d882 */
    EFFECT_COW_STAMPEDE      = 0x13, /* 98d9be: -amount from target city */
    EFFECT_IMMIGRANTS        = 0x14, /* 98db48: +amount to target city */
    EFFECT_MELTDOWN          = 0x15, /* 98dc28: radiation, 1..5 million per own city */
    EFFECT_TWO_SPRITES_19    = 0x19, /* only tested for "two sprite layers"; setter unknown */
    EFFECT_POP_DOUBLES       = 0x45, /* 98dda6: largest city doubles (space aliens) */
    EFFECT_EARTHQUAKE        = 0x56, /* 98d7da: message only (never fires, see m6 notes) */
    EFFECT_NO_ARRIVAL        = 0xff  /* written by Anim_DefenseDeploy, Attack_DeployBomber, Action_BuildWeapons */
} MoveEffectCode;

/* MoveSpriteCmd.frame (moveSprite0Frame / moveSprite1Frame). Any other value v < 21000
 * (and != -1) is a static sprite frame (0 = hidden). */
typedef enum SpriteFrameCmd {
    FRAMECMD_KEEP_ANIM = -1,     /* leave the engine-driven frame animation alone */
    FRAMECMD_IMPACT    = 21000,  /* 0x5208: resolve hit, start explosion in slot 1 */
    FRAMECMD_FINISHED  = 22000,  /* 0x55f0: skip the rest of this layer's processing */
    FRAMECMD_GAINS_MSG = 23000,  /* 0x59d8: "%s gains %d Million people." + sparkle, reverse at frame 799 */
    FRAMECMD_CLEAR     = 24000   /* 0x5dc0: spriteFrame[0] = spriteFrame[1] = 0 */
} SpriteFrameCmd;

/* Direction codes of Move_StepInDirection (99ab50) and Direction_Toward (9a032a).
 * Screen y grows downward. */
typedef enum MoveDir {
    DIR_NONE = 0,   /* already at the target */
    DIR_N    = 1,   /* y-- */
    DIR_NE   = 2,   /* x++, y-- */
    DIR_E    = 3,   /* x++ */
    DIR_SE   = 4,   /* x++, y++ */
    DIR_S    = 5,   /* y++ */
    DIR_SW   = 6,   /* x--, y++ */
    DIR_W    = 7,   /* x-- */
    DIR_NW   = 8    /* x--, y-- */
} MoveDir;

/* Weapon size index of Player.missiles[] / warheads[] */
typedef enum WeaponType {
    WPN_10MT  = 0,
    WPN_20MT  = 1,
    WPN_50MT  = 2,
    WPN_100MT = 3
} WeaponType;

/* eventType argument of AI_ReactToAction (994d8c). Internally kind = eventType + 1 for the
 * victim of a nuke or propaganda. */
typedef enum AiEventType {
    AIEV_NUKE         = 0,  /* actor nuked victim, mult = casualties */
    AIEV_NUKED        = 1,  /* (kind only) seen by the victim of AIEV_NUKE */
    AIEV_PROPAGANDA   = 2,  /* actor ran propaganda on victim, mult = people converted */
    AIEV_PROPAGANDIZED= 3,  /* (kind only) seen by the victim of AIEV_PROPAGANDA */
    AIEV_DEFENSE      = 4,  /* actor deployed a defense */
    AIEV_BUILD        = 5   /* actor built weapons */
} AiEventType;

/* Leader identity: index into LEADER_NAMES (9a7488), value of playerLeader[] (9a86e6) */
typedef enum LeaderId {
    LEADER_RON_RAYGUN  = 0,
    LEADER_PM_SATCHER  = 1,
    LEADER_INFIDEL     = 2,
    LEADER_JIMI_FARMER = 3,
    LEADER_KHADAFFY    = 4,
    LEADER_TRICKY_DICK = 5,
    LEADER_KOOKAMAMIE  = 6,
    LEADER_GORBACHEF   = 7,
    LEADER_MAO_THE_PUN = 8,
    LEADER_GHANJI      = 9
} LeaderId;

/* Gadget.GadgetID of the select screen gadgets (selectGadgets 9a668e) */
typedef enum SelectGadgetId {
    GID_CITY0       = '0',  /* .. '4' city icons on the map viewport */
    GID_FACE0       = 'a',  /* .. 'd' opponent mood faces */
    GID_DEFENSE     = 'l',
    GID_MISSILE     = 'm',
    GID_PROPAGANDA  = 'p',
    GID_END_TURN    = 'q',  /* the "Nuclear War" logo panel */
    GID_BUILD       = 's',
    GID_WARHEAD     = 'w',
    GID_BOMBER      = 'z'
} SelectGadgetId;

/* Weapon scene played by Select_AnimationTick in the right-hand panel (spriteFrame[4]) */
typedef enum WeaponScene {
    SCENE_NONE    = 0,
    SCENE_WARHEAD = 1,
    SCENE_MISSILE = 2,
    SCENE_DEFENSE = 3
} WeaponScene;

/* EndGame_Main() result */
typedef enum EndGameResult {
    ENDGAME_RESTART = 1,
    ENDGAME_QUIT    = 2
} EndGameResult;

/* Menu_SelectOpponents() result */
typedef enum SelectResult {
    SELECT_START_GAME = 0,
    SELECT_QUIT       = 2
} SelectResult;

#pragma pack(push, 2)

/* ======================================================================= */
/* Game structures                                                           */
/* ======================================================================= */

/* players[5] at 9a7c8a, stride 0x7a. 0..3 = computer opponents, 4 = human (9a7e72).
 * Every offset is checked against AI_InitPlayers (9963fe), which clears or sets each field. */
typedef struct Player {
    short personality;              /* 0x00  PersonalityType 0..4; the last strike of a dead
                                             player temporarily sets 1 or 2 (995fca) */
    short action;                   /* 0x02  PlayerAction; human: written by User_SelectMovement at exit */
    short actionTargetPlayer;       /* 0x04  victim player (gaining player for defectors/propaganda); -1 = none */
    short actionTargetCity;         /* 0x06  victim city 0..4 (own city for self events) */
    long pad_08[5];                 /* 0x08  cleared (clr.l) by AI_InitPlayers; no other access */
    signed char mood[5];            /* 0x1c  face mood toward player j, -2..2 (AI_UpdateMoodsPerTurn:
                                             AI_HostilityLevel3 - 2); human: cycled by the face gadgets */
    char pad_21;                    /* 0x21 */
    short hatred[5];                /* 0x22  hatred toward player j, clamped -0x7fff..0x7fff; max = preferred
                                             target; hatred[4] (0x2a) = hatred of the human */
    short cityX[5];                 /* 0x2c  city icon x (map pixels), from CITY_X */
    short cityY[5];                 /* 0x36  city icon y, from CITY_Y */
    short cityPopulation[5];        /* 0x40  millions; player alive iff any > 0 */
    char pad_4a[20];                /* 0x4a  never referenced (read out of bounds by missiles[-1] and
                                             cityPopulation[5] quirks) */
    short missiles[4];              /* 0x5e  missile stock by WeaponType; -- on ACTION_DEPLOY_MISSILE */
    short warheads[4];              /* 0x66  warhead stock by WeaponType (10/20/50/100 Mt); -- on strikes */
    short bombers[2];               /* 0x6e  [0] NP-1 (50 Mt capacity), [1] GR-2 (100 Mt); -- on deploy */
    short defenses[2];              /* 0x72  [0] L.N.D.S. (missiles), [1] MegaCannon (missiles+bombers) */
    short actionAmount;             /* 0x76  propaganda strength 1..10, warhead damage 2/5/10/25, missile
                                             deploy 2, defense type 0/1, or millions moved by an event */
    short totalPopulation;          /* 0x78  sum of the starting city populations */
} Player;                           /* sizeof 0x7a */

/* One per-move sprite command, written every frame by an action handler. */
typedef struct MoveSpriteCmd {
    short height;                   /* 0x00 */
    short width;                    /* 0x02 */
    short x;                        /* 0x04  bit 0x400 = arrival trigger (cleared by Map_ShowMovements) */
    short y;                        /* 0x06 */
    short frame;                    /* 0x08  SpriteFrameCmd or static frame */
} MoveSpriteCmd;                    /* sizeof 0x0a */

/* Sprite command block at 9a8618 (globals moveSprite1Height..moveSprite0Frame), consumed by
 * Map_ShowMovements, which copies it into sprite slots 1 and 0. moveSprite0Sheet (9a862c)
 * follows it but is only ever written (Attack_MissileFlight), so it is not part of the block. */
typedef struct MoveSpriteCmdBlock {
    struct MoveSpriteCmd sprite1;   /* 0x00  9a8618 */
    struct MoveSpriteCmd sprite0;   /* 0x0a  9a8622 */
} MoveSpriteCmdBlock;               /* sizeof 0x14 */

/* Shared work variables of the event handlers at 9a7a5a (globals eventAnimFrame ..
 * missileRaiseHeight). Only one event runs at a time, so they are reused. */
typedef struct EventWork {
    short animFrame;                /* 0x00  9a7a5a  catapult / silo / defense / quake dust frame */
    short moveDir;                  /* 0x02  9a7a5c  defectors: MoveDir; defense: ping-pong step +1/-1 */
    short pad_04;                   /* 0x04  9a7a5e  unused */
    short stepCounter;              /* 0x06  9a7a60  loop index / step counter / defense timer */
    short stepTimer;                /* 0x08  9a7a62  frames until the next step */
    short x;                        /* 0x0a  9a7a64 */
    short y;                        /* 0x0c  9a7a66 */
    short destX;                    /* 0x0e  9a7a68 */
    short destY;                    /* 0x10  9a7a6a */
    short humanCatapultLaunched;    /* 0x12  9a7a6c */
    short cowCatapultLaunched;      /* 0x14  9a7a6e */
    short storkDropOffset;          /* 0x16  9a7a70  0 = still flying, >= 1 = pixels dropped */
    short storkFacingRight;         /* 0x18  9a7a72  1 = target x > 160 */
    short storkArrived;             /* 0x1a  9a7a74  arrival bit already set */
    short storkDropDistance;        /* 0x1c  9a7a76  destY - cityY */
    short l5CityIconFrame;          /* 0x1e  9a7a78 */
    short l5CityIndex;              /* 0x20  9a7a7a */
    short quakeCityHeight;          /* 0x22  9a7a7c  16 -> 1 */
    short quakeTimer;               /* 0x24  9a7a7e */
    short quakeCityIconFrame;       /* 0x26  9a7a80 */
    short missileRaiseHeight;       /* 0x28  9a7a82  0..16 */
} EventWork;                        /* sizeof 0x2a */

/* One record of the file "Nuclear War 2:HighScores": 10 packed records = 170 bytes, written
 * and read field by field (HighScores_Save / HighScores_Load). In memory the fields live in
 * the parallel arrays highScoreNames / highScoreScore / highScorePopLeft / highScoreCities. */
#pragma pack(push, 1)
typedef struct HighScoreRecord {
    char name[11];                  /* 0x00  NUL-terminated, space-padded to 10 chars */
    unsigned short score;           /* 0x0b  EndGame_ComputeFinalScore() */
    unsigned short popLeft;         /* 0x0d  sum of the winner's city populations ("% Left") */
    unsigned short cities;          /* 0x0f  winner's cities with population > 0 */
} HighScoreRecord;                  /* sizeof 0x11 */
#pragma pack(pop)

/* Raw sound file "Nuclear war 2:data/<name>" (door.snd, exp, iwon, ...). Sound_Load reads this
 * header into locals; only the length signed 8-bit PCM samples that follow go into the
 * caller's buffer (sndDoor .. sndOoo). */
typedef struct RawSoundHeader {
    unsigned long length;           /* 0x00  number of PCM bytes (file size - 6) */
    unsigned short rate;            /* 0x04  sample rate in Hz (returned, ignored by the game) */
} RawSoundHeader;                   /* sizeof 0x06 */

/* IFF 8SVX VHDR chunk body, read by Sound_Load8SVX (no shipped file uses it) */
typedef struct Voice8Header {
    unsigned long oneShotHiSamples; /* 0x00 */
    unsigned long repeatHiSamples;  /* 0x04 */
    unsigned long samplesPerHiCycle;/* 0x08 */
    unsigned short samplesPerSec;   /* 0x0c  returned by Sound_Load8SVX */
    unsigned char ctOctave;         /* 0x0e */
    unsigned char sCompression;     /* 0x0f */
    long volume;                    /* 0x10  Fixed 16.16 */
} Voice8Header;                     /* sizeof 0x14 */

/* The 0x30-byte bit-aligned raw-track window keyDiskAligned (9a89c6) after
 * KeyDisk_ReadRawTrack. Each data byte is an MFM byte pair (Mfm_DecodeByte). */
typedef struct KeyDiskWindow {
    unsigned char sync[4];          /* 0x00  0x44 0x89 0x44 0x89 */
    unsigned char sigMfm[6];        /* 0x04  decodes to 'M','J','G' */
    unsigned char wordMfm[4];       /* 0x0a  decodes to the big-endian word 0x0003 */
    unsigned char sig2Mfm[6];       /* 0x0e  decodes to 'M','J','G' */
    unsigned char pad_14[0x18];     /* 0x14  not checked */
    unsigned char weakBits[4];      /* 0x2c  raw bytes compared across 5 re-reads (weak-bit area) */
} KeyDiskWindow;                    /* sizeof 0x30 */

#pragma pack(pop)

#endif
