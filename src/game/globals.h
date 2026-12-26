/* globals.h: the game's global variables (quick nuclear war).
 * Names, addresses and types from the IDA database of the original executable; maintained by hand from here on
 * (keep the address comments). Initial values are the original DATA hunk; BSS starts at zero.
 * Original int is 16-bit: those globals are short here.
 */
#ifndef NW_GLOBALS_H
#define NW_GLOBALS_H

#include "../engine/engine.h"
#include "types.h"

/* The audio request of a playing game sound (defined in gamesound.h: what of struct IOAudio the port needs). */
typedef struct IOAudio IOAudio;

/* 0x9a603c short */
extern short copyProtectionFailed;
/* 0x9a604e char * */
extern char *keyDiskName;
/* 0x9a641e short */
extern short cityRedrawIndex;
/* 0x9a6420 short */
extern short cityRedrawPlayer;
/* 0x9a6422 short */
extern short cityRedrawPending;
/* 0x9a6424 char *[5] */
extern char *playerNames[5];
/* 0x9a668a short */
extern short protectionWordChecked;
/* 0x9a668c short */
extern short copyProtectionPassed;
/* 0x9a6dde struct IOAudio * — the current game sound: a handle from Sound_Play, or 0/NULL (owner: gamesound) */
extern IOAudio *audioIORequest;
/* 0x9a6de2 short */
extern short messageCursorX;
/* 0x9a6de4 short */
extern short messageCursorY;
/* 0x9a6de6 short */
extern short messageCursorOffset;
/* 0x9a6de8 short[5] */
extern short speechBubbleLength[5];
/* 0x9a6df2 short */
extern short speechBubbleDrawX;
/* 0x9a6df4 short */
extern short speechBubbleDrawY;
/* 0x9a72e6 char *[10] */
extern char *highScoreNames[10];
/* 0x9a730e short[10] */
extern short highScorePopLeft[10];
/* 0x9a7322 short[10] */
extern short highScoreCities[10];
/* 0x9a7336 short[10] */
extern short highScoreScore[10];
/* 0x9a7474 short[10] */
extern short leaderSelected[10];
/* 0x9a770e short */
extern short keyDiskDeviceOpen;
/* 0x9a7a44 short */
extern short sceneX;
/* 0x9a7a46 short */
extern short sceneY;
/* 0x9a7a48 short */
extern short sceneFrame;
/* 0x9a7a4a short */
extern short sceneSpeed;
/* 0x9a7a4c short */
extern short sceneRevealHeight;
/* 0x9a7a4e short */
extern short sceneSaveOffset;
/* 0x9a7a56 short */
extern short leaderSlotIndex;
/* 0x9a7a58 short */
extern short sceneFrameDir;
/* 0x9a7a5a short */
extern short eventAnimFrame;
/* 0x9a7a5c short */
extern short eventMoveDir;
/* 0x9a7a60 short */
extern short eventStepCounter;
/* 0x9a7a62 short */
extern short eventStepTimer;
/* 0x9a7a64 short */
extern short eventX;
/* 0x9a7a66 short */
extern short eventY;
/* 0x9a7a68 short */
extern short eventDestX;
/* 0x9a7a6a short */
extern short eventDestY;
/* 0x9a7a6c short */
extern short humanCatapultLaunched;
/* 0x9a7a6e short */
extern short cowCatapultLaunched;
/* 0x9a7a70 short */
extern short storkDropOffset;
/* 0x9a7a72 short */
extern short storkFacingRight;
/* 0x9a7a74 short */
extern short storkArrived;
/* 0x9a7a76 short */
extern short storkDropDistance;
/* 0x9a7a78 short */
extern short l5CityIconFrame;
/* 0x9a7a7a short */
extern short l5CityIndex;
/* 0x9a7a7c short */
extern short quakeCityHeight;
/* 0x9a7a7e short */
extern short quakeTimer;
/* 0x9a7a80 short */
extern short quakeCityIconFrame;
/* 0x9a7a82 short */
extern short missileRaiseHeight;
/* 0x9a7a86 short */
extern short attackTurnTimer;
/* 0x9a7a88 short */
extern short attackTurnDir;
/* 0x9a7a8a short */
extern short attackCcwSteps;
/* 0x9a7a8c short */
extern short attackCwSteps;
/* 0x9a7a8e short */
extern short attackImage;
/* 0x9a7a90 short */
extern short attackDesiredHeading;
/* 0x9a7a92 short */
extern short attackHeading;
/* 0x9a7a94 short */
extern short attackAnimTimer;
/* 0x9a7a96 short */
extern short attackStepTimer;
/* 0x9a7a98 short */
extern short attackX;
/* 0x9a7a9a short */
extern short attackY;
/* 0x9a7a9c short */
extern short attackTargetX;
/* 0x9a7a9e short */
extern short attackTargetY;
/* 0x9a7aa0 short */
extern short attackReturning;
/* 0x9a7aa2 short */
extern short attackSavedHeading;
/* 0x9a7aa4 short */
extern short missileImpacted;
/* 0x9a7aa6 short — cleared by Attack_MissileFlight, never read */
extern short missileFlagAA6;
/* 0x9a7aa8 short — cleared by Attack_MissileFlight, never read */
extern short missileFlagAA8;
/* 0x9a7aaa short */
extern short missileStartX;
/* 0x9a7aac short */
extern short missileStartY;
/* 0x9a7aae short */
extern short missileGoingRight;
/* 0x9a7ab0 short */
extern short missileX;
/* 0x9a7ab2 short */
extern short missileBaseY;
/* 0x9a7ab4 FFP */
extern FFP missileXFfp;
/* 0x9a7ab8 short */
extern short missileLongRange;
/* 0x9a7aba short */
extern short missileImage;
/* 0x9a7abc short */
extern short missileDirFlag;
/* 0x9a7abe short */
extern short missileHeight;
/* 0x9a7ac0 short */
extern short missileWidth;
/* 0x9a7ac2 FFP */
extern FFP missileCoefA;
/* 0x9a7ac6 FFP */
extern FFP missileCoefB;
/* 0x9a7aca short */
extern short missileRotation;
/* 0x9a7acc short */
extern short missileTrajStep;
/* 0x9a7ad0 short * */
extern short *missileFrameTable;
/* 0x9a7ad4 short * */
extern short *missileWidthTable;
/* 0x9a7ad8 short * */
extern short *missileHeightTable;
/* 0x9a7adc short * */
extern short *missileOffsetTableA;
/* 0x9a7ae0 short * */
extern short *missileOffsetTableB;
/* 0x9a7aec short */
extern short lowMemory;
/* 0x9a7aee short */
extern short gameFlagAEE;
/* 0x9a7af0 short[5] */
extern short gameArrayAF0[5];
/* 0x9a7afe struct BitMap */
extern Bitmap *backgroundBitMap;
/* 0x9a7b26 void *[10] */
extern void *saveBufPlane0[10];
/* 0x9a7b4e void *[10] */
extern void *saveBufPlane1[10];
/* 0x9a7b76 void *[10] */
extern void *saveBufPlane2[10];
/* 0x9a7b9e void *[10] */
extern void *saveBufPlane3[10];
/* 0x9a7bc6 void *[10] */
extern void *saveBufPlane4[10];
/* 0x9a7c3a signed char * (array) */
extern signed char *sndDoor;
/* 0x9a7c3e signed char * */
extern signed char *sndBuild;
/* 0x9a7c42 signed char * */
extern signed char *sndMissile;
/* 0x9a7c46 signed char * */
extern signed char *sndEngine;
/* 0x9a7c4a signed char * */
extern signed char *sndFeet;
/* 0x9a7c4e signed char * */
extern signed char *sndExplosion;
/* 0x9a7c52 signed char * */
extern signed char *sndProp;
/* 0x9a7c56 signed char * */
extern signed char *sndSixteenTon;
/* 0x9a7c5a signed char * */
extern signed char *sndMoo;
/* 0x9a7c5e signed char * */
extern signed char *sndOoo;
/* 0x9a7c76 short */
extern short animFrameRequest;
/* 0x9a7c7c long */
extern long exceptSignalBit;
/* 0x9a7c80 long */
extern long exceptSignalMask;
/* 0x9a7c84 short */
extern short demoMode;
/* 0x9a7c86 struct BitMap * */
extern Bitmap *displayBitMap;
/* 0x9a7c8a Player[5] */
extern Player players[5];
/* players[4] (0x9a7e72) is the human. The original also reaches some of its fields through
   absolute addresses, which IDA names separately; they are the same storage. */
/* 0x9a7e74 players[4].action */
#define lastEventCode    (players[4].action)
/* 0x9a7e76 players[4].actionTargetPlayer */
#define lastEventPlayer  (players[4].actionTargetPlayer)
/* 0x9a7e8e players[4].mood — the face the human shows toward each player */
#define humanFaceToward  (players[4].mood)
/* 0x9a7e94 players[4].hatred — the human's (always zero) hatred */
#define selfHatredDummy  (players[4].hatred)
/* 0x9a7f04 struct BitMap */
extern Bitmap *panelBitMap;
/* 0x9a7f3c struct BitMap */
extern Bitmap *bigTilesBitMap;
/* 0x9a7f64 struct BitMap */
extern Bitmap *smallTilesBitMap;
/* 0x9a83f0 short */
extern short spriteCount;
/* 0x9a83f2 short[10] */
extern short spritePrevSheet[10];
/* 0x9a8406 short[10] */
extern short spritePrevHeight[10];
/* 0x9a841a short[10] */
extern short spritePrevWidth[10];
/* 0x9a842e short[10] */
extern short spriteSheet[10];
/* 0x9a8442 short[10] */
extern short spriteHeight[10];
/* 0x9a8456 short[10] */
extern short spriteWidth[10];
/* 0x9a846a short[10] */
extern short spriteShift[10];
/* 0x9a847e short[10] */
extern short spriteScreenOffset[10];
/* 0x9a8492 short[10] */
extern short spritePrevShift[10];
/* 0x9a84a6 short[10] — written by the event handlers, never read */
extern short spriteStartY[10];
/* 0x9a84ba short[10] */
extern short spriteFrame[10];
/* 0x9a84ce short[10] */
extern short spritePrevScreenOffset[10];
/* 0x9a84e2 short[10] */
extern short spriteFramePeriod[10];
/* 0x9a84f6 short[10] */
extern short spriteLoopFrame[10];
/* 0x9a850a short[10] */
extern short spriteFrameTimer[10];
/* 0x9a851e short[10] */
extern short spriteLastFrame[10];
/* 0x9a855a short[10] */
extern short spritePrev2Height[10];
/* 0x9a856e short[10] */
extern short spritePrev2Width[10];
/* 0x9a8582 short[10] */
extern short spritePrev2ScreenOffset[10];
/* 0x9a8596 short[10] */
extern short spritePrev2Shift[10];
/* 0x9a85aa short */
extern short blitTargetIsDisplay;
/* 0x9a85f0 short */
extern short moveDamagePending;
/* 0x9a8614 short */
extern short animFrameCounter;
/* 0x9a8616 short */
extern short moveEffectCode;
/* 0x9a8618 short */
extern short moveSprite1Height;
/* 0x9a861a short */
extern short moveSprite1Width;
/* 0x9a861c short */
extern short moveSprite1X;
/* 0x9a861e short */
extern short moveSprite1Y;
/* 0x9a8620 short */
extern short moveSprite1Frame;
/* 0x9a8622 short */
extern short moveSprite0Height;
/* 0x9a8624 short */
extern short moveSprite0Width;
/* 0x9a8626 short */
extern short moveSprite0X;
/* 0x9a8628 short */
extern short moveSprite0Y;
/* 0x9a862a short */
extern short moveSprite0Frame;
/* 0x9a862c short */
extern short moveSprite0Rotation;
/* 0x9a862e short */
extern short moveShowMessages;
/* 0x9a8630 short[5] */
extern short retaliationDone[5];
/* 0x9a863a char[80] — text buffer: a C string (buf = sprintf(...)) */
extern char messageBuffer[80];
/* 0x9a868a short[2] */
extern short moveSpriteImpactDone[2];
/* 0x9a86a2 short[5] */
extern short aiDeliveryCapacity[5];
/* 0x9a86ae short[4] */
extern short leaderQuipSeed[4];
/* 0x9a86b8 short */
extern short deliveryMegatonsLeft;
/* 0x9a86ba short */
extern short selectedWeaponIndex;
/* 0x9a86bc short */
extern short selectedMegatons;
/* 0x9a86be short */
extern short speechBubbleTimer;
/* 0x9a86c0 short */
extern short messageLineCount;
/* 0x9a86c2 short */
extern short firstTurnPending;
/* 0x9a86c4 short */
extern short weaponSceneState;
/* 0x9a86dc short[5] */
extern short aiTarget[5];
/* 0x9a86e6 short[5] */
extern short playerLeader[5];
/* 0x9a86f0 short[5] */
extern short initialTotalPopulation[5];
/* 0x9a86fa short[5] */
extern short speechBubbleX[5];
/* 0x9a8704 short[5] */
extern short speechBubbleY[5];
/* 0x9a870e short */
extern short storkFramesFlipped;
/* 0x9a8710 short */
extern short defectorFramesFlipped;
/* 0x9a8712 short */
extern short catapultFramesFlipped;
/* 0x9a8714 short */
extern short humanFramesFlipped;
/* 0x9a8718 short */
extern short synthBufferLength;
/* 0x9a871a signed char[600] */
extern signed char synthBuffer[600];
/* 0x9a8972 short */
extern short hallOfFameHighlightRow;
/* 0x9a8974 unsigned short[32] */
extern unsigned short currentPalette[32];
/* 0x9a89c2 unsigned char * */
extern unsigned char *keyDiskTrackBuf;
/* 0x9a89c6 unsigned char * */
extern unsigned char *keyDiskAligned;
/* 0x9a89ca unsigned char * */
extern unsigned char *keyDiskPrevBytes;
/* 0x9a89ce char * */
extern char *keyDiskVolumeName;
/* 0x9a7c36 struct TextFont * — engine Font of "ld.font" 8 (built by init) */
extern Font *ldFont;
/* 0x9a7eec struct RastPort * — engine TextPen on the drawn bitmap with ldFont (built by init); .bitmap
   follows the RastPort's BitMap (Display_* functions retarget it) */
extern TextPen *mainRastPort;
/* 0x9a85b4 PLANEPTR[5] — the plane set as one engine Bitmap: the background (hidden) buffer */
extern Bitmap *backgroundPlanes;
/* 0x9a85c8 PLANEPTR[5] — the plane set as one engine Bitmap: the displayed buffer */
extern Bitmap *displayPlanes;
/* 0x9a85dc PLANEPTR[5] — the Bitmap the Blit_* routines draw into (Blit_SelectTargetPlanes picks display or
   background) */
extern Bitmap *blitTargetPlanes;
/* 0x9a7b06 PLANEPTR[5] — backing store of backgroundBitMap: the same engine Bitmap */
extern Bitmap *backgroundPlaneMem;
/* 0x9a7bf2 PLANEPTR[5] — planes of panelBitMap: the same engine Bitmap */
extern Bitmap *panelPlanes;
/* 0x9a7c0a PLANEPTR[5] — planes of bigTilesBitMap: the same engine Bitmap */
extern Bitmap *bigTilesPlanes;
/* 0x9a7c1e PLANEPTR[5] — planes of smallTilesBitMap: the same engine Bitmap */
extern Bitmap *smallTilesPlanes;
/* 0x9a7c06 PLANEPTR — big tiles mask plane: engine Bitmap with 0/1 pixels planeToMask) */
extern Bitmap *bigTilesMask;
/* 0x9a7bee PLANEPTR — small tiles mask plane: engine Bitmap with 0/1 pixels */
extern Bitmap *smallTilesMask;
/* 0x9a668e Gadget[28]: Intuition gadgets as hit-test objects for engine setGadgets (NDK field names — pointer
   fields are all NULL). Memory order; the chain runs backwards (NextGadget of [i] = [i-1]) and the code passes
   &selectGadgets[27] (0x9a6b32) as the first gadget, and setGadgets(first, count)
   follows that chain. Flags 3 = GADGHNONE, Activation 2 = GADGIMMEDIATE, GadgetType 1 = BOOLGADGET. UserData =
   sub-index. Mutable. */
extern struct Gadget selectGadgets[28];
/* 0x9a74f6 Gadget[10]: Intuition gadgets as hit-test objects for engine setGadgets (NDK field names — pointer
   fields are all NULL). Memory order; the chain runs backwards (NextGadget of [i] = [i-1]) and the code passes
   &leaderGadgets[9] (0x9a7682) as the first gadget, and setGadgets(first, count)
   follows that chain. Flags 3 = GADGHNONE, Activation 2 = GADGIMMEDIATE, GadgetType 1 = BOOLGADGET. UserData =
   sub-index. Mutable. */
extern struct Gadget leaderGadgets[10];

/* port: not in the original. Non-zero (the default) turns on the fixes marked FIXED BUG, for bugs of the original
   that corrupt the game state; the --original-bugs option sets it to 0 for the 1989 behaviour. */
extern short fixOriginalBugs;

#endif
