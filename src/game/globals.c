/* globals.c: definitions of the globals declared in globals.h (see there). */
#include "globals.h"

short copyProtectionFailed;
char *keyDiskName = "Nuclear Key Disk:";
short cityRedrawIndex;
short cityRedrawPlayer;
short cityRedrawPending;
char *playerNames[5] = { NULL, NULL, NULL, NULL, "Your Country" };
short protectionWordChecked;
short copyProtectionPassed;
IOAudio *audioIORequest;
short messageCursorX = 78;
short messageCursorY = 182;
short messageCursorOffset;
short speechBubbleLength[5];
short speechBubbleDrawX;
short speechBubbleDrawY;
/* the names are written in place (name entry, HighScores_Insert/Load): writable 11-byte buffers */
char *highScoreNames[10] = { (char[11]){ "Eric+Jacy " }, (char[11]){ "Mark      " }, (char[11]){ "Jon       " }, (char[11]){ "Ron       " }, (char[11]){ "Nicholas  " }, (char[11]){ "Ben       " }, (char[11]){ "Allen     " }, (char[11]){ "Rob+Jamie " }, (char[11]){ "Johnno    " }, (char[11]){ "Irene     " } };
short highScorePopLeft[10];
short highScoreCities[10];
short highScoreScore[10];
short leaderSelected[10];
short keyDiskDeviceOpen;
short sceneX;
short sceneY;
short sceneFrame;
short sceneSpeed;
short sceneRevealHeight;
short sceneSaveOffset;
short leaderSlotIndex;
short sceneFrameDir;
short eventAnimFrame;
short eventMoveDir;
short eventStepCounter;
short eventStepTimer;
short eventX;
short eventY;
short eventDestX;
short eventDestY;
short humanCatapultLaunched;
short cowCatapultLaunched;
short storkDropOffset;
short storkFacingRight;
short storkArrived;
short storkDropDistance;
short l5CityIconFrame;
short l5CityIndex;
short quakeCityHeight;
short quakeTimer;
short quakeCityIconFrame;
short missileRaiseHeight;
short attackTurnTimer;
short attackTurnDir;
short attackCcwSteps;
short attackCwSteps;
short attackImage;
short attackDesiredHeading;
short attackHeading;
short attackAnimTimer;
short attackStepTimer;
short attackX;
short attackY;
short attackTargetX;
short attackTargetY;
short attackReturning;
short attackSavedHeading;
short missileImpacted;
short missileFlagAA6;
short missileFlagAA8;
short missileStartX;
short missileStartY;
short missileGoingRight;
short missileX;
short missileBaseY;
FFP missileXFfp;
short missileLongRange;
short missileImage;
short missileDirFlag;
short missileHeight;
short missileWidth;
FFP missileCoefA;
FFP missileCoefB;
short missileRotation;
short missileTrajStep;
short *missileFrameTable;
short *missileWidthTable;
short *missileHeightTable;
short *missileOffsetTableA;
short *missileOffsetTableB;
short lowMemory;
short gameFlagAEE;
short gameArrayAF0[5];
Bitmap *backgroundBitMap;
void *saveBufPlane0[10];
void *saveBufPlane1[10];
void *saveBufPlane2[10];
void *saveBufPlane3[10];
void *saveBufPlane4[10];
signed char *sndDoor;
signed char *sndBuild;
signed char *sndMissile;
signed char *sndEngine;
signed char *sndFeet;
signed char *sndExplosion;
signed char *sndProp;
signed char *sndSixteenTon;
signed char *sndMoo;
signed char *sndOoo;
short animFrameRequest;
long exceptSignalBit;
long exceptSignalMask;
short demoMode;
Bitmap *displayBitMap;
Player players[5];   /* lastEventCode/lastEventPlayer/humanFaceToward/selfHatredDummy alias players[4] (globals.h) */
Bitmap *panelBitMap;
Bitmap *bigTilesBitMap;
Bitmap *smallTilesBitMap;
short spriteCount;
short spritePrevSheet[10];
short spritePrevHeight[10];
short spritePrevWidth[10];
short spriteSheet[10];
short spriteHeight[10];
short spriteWidth[10];
short spriteShift[10];
short spriteScreenOffset[10];
short spritePrevShift[10];
short spriteStartY[10];
short spriteFrame[10];
short spritePrevScreenOffset[10];
short spriteFramePeriod[10];
short spriteLoopFrame[10];
short spriteFrameTimer[10];
short spriteLastFrame[10];
short spritePrev2Height[10];
short spritePrev2Width[10];
short spritePrev2ScreenOffset[10];
short spritePrev2Shift[10];
short blitTargetIsDisplay;
short moveDamagePending;
short animFrameCounter;
short moveEffectCode;
short moveSprite1Height;
short moveSprite1Width;
short moveSprite1X;
short moveSprite1Y;
short moveSprite1Frame;
short moveSprite0Height;
short moveSprite0Width;
short moveSprite0X;
short moveSprite0Y;
short moveSprite0Frame;
short moveSprite0Rotation;
short moveShowMessages;
short retaliationDone[5];
char messageBuffer[80];
short moveSpriteImpactDone[2];
short aiDeliveryCapacity[5];
short leaderQuipSeed[4];
short deliveryMegatonsLeft;
short selectedWeaponIndex;
short selectedMegatons;
short speechBubbleTimer;
short messageLineCount;
short firstTurnPending;
short weaponSceneState;
short aiTarget[5];
short playerLeader[5];
short initialTotalPopulation[5];
short speechBubbleX[5];
short speechBubbleY[5];
short storkFramesFlipped;
short defectorFramesFlipped;
short catapultFramesFlipped;
short humanFramesFlipped;
short synthBufferLength;
signed char synthBuffer[600];
short hallOfFameHighlightRow;
unsigned short currentPalette[32];
unsigned char *keyDiskTrackBuf;
unsigned char *keyDiskAligned;
unsigned char *keyDiskPrevBytes;
char *keyDiskVolumeName;
Font *ldFont;
TextPen *mainRastPort;
Bitmap *backgroundPlanes;
Bitmap *displayPlanes;
Bitmap *blitTargetPlanes;
Bitmap *backgroundPlaneMem;
Bitmap *panelPlanes;
Bitmap *bigTilesPlanes;
Bitmap *smallTilesPlanes;
Bitmap *bigTilesMask;
Bitmap *smallTilesMask;
struct Gadget selectGadgets[28] = {
    { NULL, 0, 100, 59, 42, 3, 2, 1, 119, 0 },   /* [0] */
    { &selectGadgets[0], 59, 104, 35, 9, 3, 2, 1, 119, 1 },   /* [1] */
    { &selectGadgets[1], 59, 113, 35, 9, 3, 2, 1, 119, 2 },   /* [2] */
    { &selectGadgets[2], 59, 122, 35, 9, 3, 2, 1, 119, 3 },   /* [3] */
    { &selectGadgets[3], 59, 131, 35, 9, 3, 2, 1, 119, 4 },   /* [4] */
    { &selectGadgets[4], 70, 7, 32, 34, 3, 2, 1, 115, 0 },   /* [5] */
    { &selectGadgets[5], 217, 7, 32, 34, 3, 2, 1, 112, 0 },   /* [6] */
    { &selectGadgets[6], 0, 51, 59, 42, 3, 2, 1, 109, 0 },   /* [7] */
    { &selectGadgets[7], 59, 55, 35, 9, 3, 2, 1, 109, 1 },   /* [8] */
    { &selectGadgets[8], 59, 64, 35, 9, 3, 2, 1, 109, 2 },   /* [9] */
    { &selectGadgets[9], 59, 73, 35, 9, 3, 2, 1, 109, 3 },   /* [10] */
    { &selectGadgets[10], 59, 82, 35, 9, 3, 2, 1, 109, 4 },   /* [11] */
    { &selectGadgets[11], 261, 51, 59, 42, 3, 2, 1, 122, 0 },   /* [12] */
    { &selectGadgets[12], 232, 58, 29, 9, 3, 2, 1, 122, 1 },   /* [13] */
    { &selectGadgets[13], 232, 76, 29, 9, 3, 2, 1, 122, 2 },   /* [14] */
    { &selectGadgets[14], 261, 100, 59, 42, 3, 2, 1, 108, 0 },   /* [15] */
    { &selectGadgets[15], 232, 106, 29, 9, 3, 2, 1, 108, 1 },   /* [16] */
    { &selectGadgets[16], 232, 124, 29, 9, 3, 2, 1, 108, 2 },   /* [17] */
    { &selectGadgets[17], 104, 5, 110, 45, 3, 2, 1, 113, 0 },   /* [18] */
    { &selectGadgets[18], 45, 5, 16, 16, 3, 2, 1, 97, 0 },   /* [19] */
    { &selectGadgets[19], 45, 154, 16, 16, 3, 2, 1, 98, 0 },   /* [20] */
    { &selectGadgets[20], 296, 5, 16, 16, 3, 2, 1, 99, 0 },   /* [21] */
    { &selectGadgets[21], 296, 154, 16, 16, 3, 2, 1, 100, 0 },   /* [22] */
    { &selectGadgets[22], 0, 0, 16, 16, 3, 2, 1, 48, 0 },   /* [23] */
    { &selectGadgets[23], 0, 0, 16, 16, 3, 2, 1, 49, 0 },   /* [24] */
    { &selectGadgets[24], 0, 0, 16, 16, 3, 2, 1, 50, 0 },   /* [25] */
    { &selectGadgets[25], 0, 0, 16, 16, 3, 2, 1, 51, 0 },   /* [26] */
    { &selectGadgets[26], 0, 0, 16, 16, 3, 2, 1, 52, 0 },   /* [27] */
};
struct Gadget leaderGadgets[10] = {
    { NULL, 0, 50, 68, 50, 3, 2, 1, 48, 0 },   /* [0] */
    { &leaderGadgets[0], 252, 50, 68, 50, 3, 2, 1, 49, 0 },   /* [1] */
    { &leaderGadgets[1], 0, 100, 68, 50, 3, 2, 1, 50, 0 },   /* [2] */
    { &leaderGadgets[2], 0, 150, 68, 50, 3, 2, 1, 51, 0 },   /* [3] */
    { &leaderGadgets[3], 84, 100, 68, 50, 3, 2, 1, 52, 0 },   /* [4] */
    { &leaderGadgets[4], 84, 150, 68, 50, 3, 2, 1, 53, 0 },   /* [5] */
    { &leaderGadgets[5], 168, 100, 68, 50, 3, 2, 1, 54, 0 },   /* [6] */
    { &leaderGadgets[6], 168, 150, 68, 50, 3, 2, 1, 55, 0 },   /* [7] */
    { &leaderGadgets[7], 252, 100, 68, 50, 3, 2, 1, 56, 0 },   /* [8] */
    { &leaderGadgets[8], 252, 150, 68, 50, 3, 2, 1, 57, 0 },   /* [9] */
};

short fixOriginalBugs = 1;   /* port: see globals.h */
