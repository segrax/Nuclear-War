/*
 * messages.c: the scrolling three-line message window (typewriter text with cursor and click sounds), the
 * hatred numbers and face icons by the corner leaders, the 124x80 centre window wipes and the action animation
 * placed in it, and the leader speech bubbles (main 0x997912-0x99914c).
 *
 * Common pattern: saved = animFrameRequest; animFrameRequest = 0; WaitTOF; ...draw...; animFrameRequest = saved.
 * With animFrameRequest cleared the per-frame sprite animation does not draw while the function draws.
 * Text goes through mainRastPort (the "ld.font" 8 pen on the shown bitmap).
 */
#include <string.h>
#include "globals.h"
#include "data.h"
#include "constants.h"
#include "messages.h"
#include "core.h"
#include "gamesound.h"
#include "ai.h"
#include "events.h"
#include "../engine/aztec.h"

/* 0x997912 MessageWindow_Add — print text as a new line of the message window (scrolls first) */
void MessageWindow_Add(const char *text)
{
    MessageWindow_Print(text, 0);
}

/* 0x997924 MessageWindow_Append — continue the current message line without scrolling */
void MessageWindow_Append(const char *text)
{
    MessageWindow_Print(text, 1);
}

/* 0x997938 MessageWindow_Print — typewriter output into the message window, one character per frame */
void MessageWindow_Print(const char *text, short continueLine)
{
    char ch[2];
    short savedAnim;
    short i;

    ch[1] = 0;
    savedAnim = animFrameRequest;
    animFrameRequest = 0;
    waitFrames(1);                                      /* was: WaitTOF(mainViewPort); WaitBlit() */
    if (continueLine == 0) {
        /* The data values are exactly 78/182; after any output messageCursorY holds cp_y-8 = 174, so the
           new-line sound plays on every new line except the very first message. */
        if (messageCursorX != 0x4e || messageCursorY != 0xb6)
            Synth_PlayNoiseBurst(1);
        if (messageCursorOffset != 0) {
            /* was: OwnBlitter() */
            Blit_DrawMasked(SPRITE_OFFSETS[238], messageCursorOffset, messageCursorX, 0x10, 0x10, 0xe,
                            SHEET_SMALL_TILES);    /* erase the cursor */
            /* was: DisownBlitter() */
        }
        /* was: Forbid() */
        blit(displayBitMap, 0x4e, 0xa6, displayBitMap, 0x4e, 0x9d, 0xa3, 0x12, NULL);   /* was: BltBitMap(..., 0xc0, 0xff, 0) */
        mainRastPort->fgPen = 0xb;                      /* was: SetAPen(mainRastPort, 11) */
        mainRastPort->bgPen = 0xb;                      /* was: SetBPen(mainRastPort, 11) */
        fillRect(mainRastPort->bitmap, 0x4e, 0xb0, 0xf1, 0xb7, mainRastPort->fgPen);   /* was: RectFill */
        /* was: Permit() */
        penMoveTo(mainRastPort, 0x4e, 0xb6);            /* was: Move(mainRastPort, 78, 182) */
    }
    mainRastPort->fgPen = 0;                            /* was: SetAPen(mainRastPort, 0) */
    mainRastPort->drawMode = JAM1;                      /* was: SetDrMd(mainRastPort, 0) */
    for (i = 0; i < (short)strlen(text); i++) {
        ch[0] = text[i];
        waitFrames(1);                                  /* was: WaitTOF(mainViewPort) */
        messageCursorX = mainRastPort->x;
        messageCursorY = mainRastPort->y - 8;
        messageCursorOffset = (messageCursorX >> 3) + messageCursorY * 0x28;
        /* was: OwnBlitter() */
        Blit_DrawMasked(SPRITE_OFFSETS[238], messageCursorOffset, messageCursorX, 0x10, 0x10, 0xe, SHEET_SMALL_TILES);
        /* was: DisownBlitter() */
        drawText(mainRastPort, ch, 1);                  /* was: if (ch[0]) Forbid(); Text(mainRastPort, ch, 1); Permit() */
        messageCursorX = mainRastPort->x;
        messageCursorY = mainRastPort->y - 8;
        messageCursorOffset = (messageCursorX >> 3) + messageCursorY * 0x28;
        /* was: OwnBlitter() */
        Blit_DrawMasked(SPRITE_OFFSETS[239], messageCursorOffset, messageCursorX, 0x10, 0x10, 0xe, SHEET_SMALL_TILES);
        /* was: DisownBlitter() */
        if (ch[0] != ' ')
            Synth_PlayNoiseBurst(0);                    /* typing click */
    }
    if ((short)strlen(text) == 0) {                     /* empty line: still show the cursor */
        messageCursorX = mainRastPort->x;
        messageCursorY = mainRastPort->y - 8;
        messageCursorOffset = (messageCursorX >> 3) + messageCursorY * 0x28;
        /* was: OwnBlitter() */
        Blit_DrawMasked(SPRITE_OFFSETS[239], messageCursorOffset, messageCursorX, 0x10, 0x10, 0xe, SHEET_SMALL_TILES);
        /* was: DisownBlitter() */
    }
    if (messageLineCount != 4)
        messageLineCount++;
    animFrameRequest = savedAnim;
}

/* 0x997c1e Players_DrawHatredNumbers — 2-digit hatred of each living computer leader toward `viewer` by its face icon */
void Players_DrawHatredNumbers(short viewer)
{
    short x;
    short y;
    short savedAnim;
    long value;
    short i;

    savedAnim = animFrameRequest;
    animFrameRequest = 0;
    waitFrames(1);                                      /* was: WaitTOF(mainViewPort); WaitBlit() */
    i = 0;
    do {
        if (Player_CountLivingCities(i)) {
            /* selfHatredDummy is always 0; it is only read for i == viewer, where no number is shown. */
            if (viewer != i)
                value = players[i].hatred[viewer];
            else
                value = selfHatredDummy[viewer];
            value = (value + 0x7fff) / 0x295;           /* -32767..32767 -> 0..99 */
            /* UNCERTAIN: why personality-4 leaders are not inverted is unknown; ported as the code does it. */
            if (players[i].personality != PERSONALITY_4)
                value = 99 - value;
            if (value <= 9)
                sprintf(messageBuffer, "%2.2ld ", value);
            else
                sprintf(messageBuffer, "%2.2ld ", value);
            if (i < 2)
                x = 0x2e;
            else
                x = 0x129;
            if ((i & 1) == 0)
                y = 0x1f;
            else
                y = 0xb4;
            /* was: Forbid() */
            blit(panelBitMap, x, y - 10, displayBitMap, x, y - 10, 0x12, 0x14, NULL);   /* was: BltBitMap(&panelBitMap, ...) */
            if (viewer == i) {                          /* the viewer's own icon: the red arrow sprite */
                if (i < 2)
                    spritePrevScreenOffset[9] = (y - 10) * 0x28 + ((short)(x - 6) >> 3);
                else
                    spritePrevScreenOffset[9] = (y - 10) * 0x28 + ((short)(x - 6) >> 3);
                spriteFrame[9] = FRAME_VIEWER_ARROW_FIRST;
                spriteLastFrame[9] = 1;
                spriteFrameTimer[9] = 2;
                savedAnim = 1;                          /* the animation is switched on at exit */
                spritePrevShift[9] = x;
            } else {
                mainRastPort->drawMode = JAM1;          /* was: SetDrMd(mainRastPort, 0) */
                mainRastPort->fgPen = 0;                /* was: SetAPen(mainRastPort, 0) */
                penMoveTo(mainRastPort, x, y);          /* was: Move(mainRastPort, x, y) */
                /* was: Forbid() */
                drawText(mainRastPort, messageBuffer, (short)strlen(messageBuffer));   /* was: Text(): the shadow */
                mainRastPort->fgPen = 7;                /* was: SetAPen(mainRastPort, 7) */
                penMoveTo(mainRastPort, x + 1, y);      /* was: Move(mainRastPort, x + 1, y) */
                drawText(mainRastPort, messageBuffer, (short)strlen(messageBuffer));   /* was: Text() */
                /* was: Permit() */
            }
            /* was: Permit() */
        }
        i++;
    } while (i < 4);
    mainRastPort->drawMode = JAM1;                      /* was: SetDrMd(mainRastPort, 0) */
    animFrameRequest = savedAnim;
}

/* 0x997eea CenterWindow_Close — 40-frame shutter wipe restoring the clean background into the centre window */
void CenterWindow_Close(void)
{
    short savedAnim;
    short i;

    savedAnim = animFrameRequest;
    animFrameRequest = 0;
    waitFrames(1);                                      /* was: WaitTOF(mainViewPort); WaitBlit() */
    if (audioIORequest != NULL)
        Sound_Stop(audioIORequest);
    audioIORequest = Sound_Play((char *)sndDoor, 0x2274, 1, 0x19f, 0xc, 0);
    i = 0;
    do {
        waitFrames(1);                                  /* was: WaitBOVP(mainViewPort); Disable(); Forbid() */
        /* window rows 58..137: the clean rows by the middle (96 / 98) slide in from the top and bottom edges */
        blit(panelBitMap, 100, 0x60 - i, displayBitMap, 100, 0x3a, 0x7c, i + 1, NULL);   /* was: BltBitMap */
        blit(panelBitMap, 100, 0x62, displayBitMap, 100, 0x89 - i, 0x7c, i + 1, NULL);   /* was: BltBitMap */
        /* was: Permit(); Enable() */
        i++;
    } while (i < 0x27);
    waitFrames(1);                                      /* was: WaitBOVP(mainViewPort); Disable(); Forbid() */
    /* QUIRK: 79 rows, so the bottom row 137 keeps the last wipe step's copy of row 136. */
    blit(panelBitMap, 100, 0x3a, displayBitMap, 100, 0x3a, 0x7c, 0x4f, NULL);   /* was: BltBitMap */
    /* was: Permit(); Enable() */
    if (audioIORequest != NULL)
        Sound_Stop(audioIORequest);
    audioIORequest = NULL;
    animFrameRequest = savedAnim;
}

/* 0x998078 CenterWindow_Open — 40-frame iris wipe opening `src` (srcX, srcY, 124x80) in the centre window */
void CenterWindow_Open(Bitmap *src, short srcX, short srcY)
{
    short savedAnim;
    short i;

    savedAnim = animFrameRequest;
    animFrameRequest = 0;
    waitFrames(1);                                      /* was: WaitTOF(mainViewPort); WaitBlit() */
    if (audioIORequest != NULL)
        Sound_Stop(audioIORequest);
    audioIORequest = Sound_Play((char *)sndDoor, 0x2274, 1, 0x19f, 0xc, 0);
    i = 0;
    do {
        waitFrames(1);                                  /* was: WaitBOVP(mainViewPort); Disable(); Forbid() */
        /* overlapping copies inside the display: blit() handles the overlap like BltBitMap */
        blit(displayBitMap, 100, 0x3b, displayBitMap, 100, 0x3a, 0x7c, 0x27 - i, NULL);          /* upper half up */
        blit(displayBitMap, 100, i + 0x61, displayBitMap, 100, i + 0x62, 0x7c, 0x28 - i, NULL);  /* lower half down */
        blit(src, srcX, srcY - i + 0x26, displayBitMap, 100, 0x60 - i, 0x7c, (i + 1) * 2 + 1, NULL);   /* middle band */
        /* was: Permit(); Enable() */
        i++;
    } while (i < 0x27);
    /* was: Forbid() */
    blit(src, srcX, srcY, displayBitMap, 100, 0x3a, 0x7c, 0x50, NULL);   /* was: BltBitMap */
    /* was: Permit() */
    if (audioIORequest != NULL)
        Sound_Stop(audioIORequest);
    audioIORequest = NULL;
    animFrameRequest = savedAnim;
}

/* 0x99825e CenterWindow_StartActionAnim — set up sprite slot 1 with the animation of players[player].action */
void CenterWindow_StartActionAnim(short player)
{
    short x;
    short y;
    short col;

    /* Does not touch animFrameRequest. The window position of the player's launch site is computed in each case. */
    switch (players[player].action) {
    case ACTION_DEPLOY_MISSILE:                         /* missile lifting off, big sheet */
        x = LAUNCH_SITE_X[player] - ZOOM_ORIGIN_X[player];
        y = (LAUNCH_SITE_Y[player] - ZOOM_ORIGIN_Y[player]) + 0x39;
        /* was: OwnBlitter() */
        Blit_SaveRect32x16(y * 0x28 + ((short)(x + 0x67) >> 3), 1);
        /* was: DisownBlitter() */
        spritePrevScreenOffset[1] = y * 0x28 + ((short)(x + 0x67) >> 3);
        spritePrevShift[1] = x + 0x67;
        spriteFrame[1] = 0xf0;
        spriteLoopFrame[1] = 0xf0;
        spriteLastFrame[1] = 0xf0;
        spriteFrameTimer[1] = 1;
        spriteFramePeriod[1] = 1;
        spritePrevSheet[1] = SHEET_BIG_TILES;
        break;
    case ACTION_PROPAGANDA:                             /* broadcasting radio mast, 16x21 */
        x = (LAUNCH_SITE_X[player] - ZOOM_ORIGIN_X[player]) + 100;
        y = (LAUNCH_SITE_Y[player] - ZOOM_ORIGIN_Y[player]) + 0x39;
        /* was: OwnBlitter() */
        col = x >> 3;
        Blit_SaveRect32x16(col + y * 0x28, 1);
        /* was: DisownBlitter() */
        spritePrevScreenOffset[1] = col + y * 0x28;
        spriteFrame[1] = 10;
        spriteLoopFrame[1] = 10;
        spriteLastFrame[1] = 0xf;
        spriteFrameTimer[1] = 9;
        spriteFramePeriod[1] = 9;
        spriteWidth[1] = 0x10;
        spriteHeight[1] = 0x15;
        spritePrevWidth[1] = 0x10;
        spritePrev2Width[1] = 0x10;
        spritePrevHeight[1] = 0x15;
        spritePrev2Height[1] = 0x15;
        spriteSheet[1] = SHEET_SMALL_TILES;
        spritePrevSheet[1] = SHEET_SMALL_TILES;
        spritePrevShift[1] = x;
        /* was: OwnBlitter() */
        Blit_SaveRect(spritePrevScreenOffset[1], 1, 0x10, 0x15);
        /* was: DisownBlitter() */
        break;
    case ACTION_DEPLOY_BOMBER:                          /* bomber */
    case ACTION_BOMBER_STRIKE:
        spritePrevShift[1] = (LAUNCH_SITE_X[player] - ZOOM_ORIGIN_X[player]) + 100;
        spritePrevScreenOffset[1] = (spritePrevShift[1] >> 3) +
                                    ((LAUNCH_SITE_Y[player] - ZOOM_ORIGIN_Y[player]) + 0x39) * 0x28;
        spriteFrame[1] = 0xd1;
        spriteLoopFrame[1] = 0xd1;
        spriteLastFrame[1] = 0xd1;
        spriteFrameTimer[1] = 9;
        spriteFramePeriod[1] = 9;
        spriteWidth[1] = 0x10;
        spriteHeight[1] = 0x10;
        spritePrevWidth[1] = 0x10;
        spritePrev2Width[1] = 0x10;
        spritePrevHeight[1] = 0x10;
        spritePrev2Height[1] = 0x10;
        spriteSheet[1] = SHEET_SMALL_TILES;
        spritePrevSheet[1] = SHEET_SMALL_TILES;
        /* was: OwnBlitter() */
        Blit_SaveRect(spritePrevScreenOffset[1], 1, 0x10, 0x10);
        /* was: DisownBlitter() */
        break;
    case ACTION_BUILD:                                  /* factory being built */
        spritePrevShift[1] = (LAUNCH_SITE_X[player] - ZOOM_ORIGIN_X[player]) + 100;
        spritePrevScreenOffset[1] = (spritePrevShift[1] >> 3) +
                                    ((LAUNCH_SITE_Y[player] - ZOOM_ORIGIN_Y[player]) + 0x39) * 0x28;
        spriteFrame[1] = 0xa0;
        spriteLoopFrame[1] = 0xa0;
        spriteLastFrame[1] = 0xa7;
        spriteFrameTimer[1] = 9;
        spriteFramePeriod[1] = 9;
        spriteWidth[1] = 0x10;
        spriteHeight[1] = 0x10;
        spritePrevWidth[1] = 0x10;
        spritePrev2Width[1] = 0x10;
        spritePrevHeight[1] = 0x10;
        spritePrev2Height[1] = 0x10;
        spriteSheet[1] = SHEET_SMALL_TILES;
        spritePrevSheet[1] = SHEET_SMALL_TILES;
        /* was: OwnBlitter() */
        Blit_SaveRect(spritePrevScreenOffset[1], 1, 0x10, 0x10);
        /* was: DisownBlitter() */
        break;
    case ACTION_DEPLOY_DEFENSE:                         /* turning radar dish */
        spritePrevShift[1] = (LAUNCH_SITE_X[player] - ZOOM_ORIGIN_X[player]) + 100;
        spritePrevScreenOffset[1] = (spritePrevShift[1] >> 3) +
                                    ((LAUNCH_SITE_Y[player] - ZOOM_ORIGIN_Y[player]) + 0x39) * 0x28;
        spriteFrame[1] = 0x35;
        spriteLoopFrame[1] = 0x35;
        spriteLastFrame[1] = 0x3b;
        spriteFrameTimer[1] = 10;
        spriteFramePeriod[1] = 10;
        spriteWidth[1] = 0x10;
        spriteHeight[1] = 0x10;
        spritePrevWidth[1] = 0x10;
        spritePrev2Width[1] = 0x10;
        spritePrevHeight[1] = 0x10;
        spritePrev2Height[1] = 0x10;
        spriteSheet[1] = SHEET_SMALL_TILES;
        spritePrevSheet[1] = SHEET_SMALL_TILES;
        /* was: OwnBlitter() */
        Blit_SaveRect(spritePrevScreenOffset[1], 1, 0x10, 0x10);
        /* was: DisownBlitter() */
        break;
    case ACTION_EVENT_DEFECTORS:                        /* walking men, small sheet */
        x = (LAUNCH_SITE_X[player] - ZOOM_ORIGIN_X[player]) + 100;
        y = (LAUNCH_SITE_Y[player] - ZOOM_ORIGIN_Y[player]) + 0x39;
        /* was: OwnBlitter() */
        col = x >> 3;
        Blit_SaveRect32x16(col + y * 0x28, 1);
        /* was: DisownBlitter() */
        spritePrevScreenOffset[1] = col + y * 0x28;
        spriteFrame[1] = 0xf0;
        spriteLoopFrame[1] = 0xf0;
        spriteLastFrame[1] = 0xf9;
        spriteFrameTimer[1] = 6;
        spriteFramePeriod[1] = 6;
        spritePrevSheet[1] = SHEET_SMALL_TILES;
        spritePrevShift[1] = x;
        break;
    }
}

/* 0x9987de Players_DrawFaceIcons — the 16x16 face icon of each living computer leader in the screen corners */
void Players_DrawFaceIcons(short viewer)
{
    signed char face;
    short savedAnim;
    short tile;
    short i;

    savedAnim = animFrameRequest;
    animFrameRequest = 0;
    waitFrames(1);                                      /* was: WaitTOF(mainViewPort); WaitBlit() */
    i = 0;
    do {
        if (Player_CountLivingCities(i)) {
            /* Every caller passes 4: the icons show the face the human has chosen toward each leader. */
            if (viewer == HUMAN_PLAYER)
                face = humanFaceToward[i];
            else
                face = players[i].mood[viewer];
            if (viewer == i)
                face = humanFaceToward[i];
            tile = face;
            /* was: Forbid() */
            /* small-sheet tiles 233..237 for faces -2..+2, 20 tiles of 16x16 per sheet row */
            blit(smallTilesBitMap, (short)((short)(tile + 0xeb) % 0x14) * 0x10, (short)((short)(tile + 0xeb) / 0x14) * 0x10,
                 displayBitMap, FACE_ICON_X[i], FACE_ICON_Y[i], 0x10, 0x10, NULL);   /* was: BltBitMap(&smallTilesBitMap, ...) */
            /* was: Permit() */
        }
        i++;
    } while (i < 4);
    animFrameRequest = savedAnim;
}

/* 0x998928 Blit_SelectTargetPlanes — choose the bitmap the core masked-blit helpers draw into */
void Blit_SelectTargetPlanes(void)
{
    /* was: copy the five plane pointers of backgroundPlanes / displayPlanes into blitTargetPlanes[0..4] */
    if (blitTargetIsDisplay == 0)
        blitTargetPlanes = backgroundPlanes;
    else
        blitTargetPlanes = displayPlanes;
}

/* 0x998974 Display_ShowBackgroundBitMap — show backgroundBitMap and point the text pen at it (no callers) */
void Display_ShowBackgroundBitMap(void)
{
    /* was: Forbid(); Disable() */
    if (blitTargetIsDisplay != 0) {
        showBitmap(displayBitMap);                      /* was: the copper list pointers and RasInfo->BitMap = displayBitMap */
        mainRastPort->bitmap = displayBitMap;           /* was: mainRastPort->BitMap = displayBitMap */
    }
    /* ORIGINAL BUG: the branch above is overwritten at once; the background is always shown. */
    showBitmap(backgroundBitMap);                       /* was: the copper list pointers and RasInfo->BitMap = &backgroundBitMap */
    mainRastPort->bitmap = backgroundBitMap;            /* was: mainRastPort->BitMap = &backgroundBitMap */
    /* was: LoadView(mainView); Enable(); Permit() */
}

/* 0x9989e8 Leader_ShowSpeechBubble — erase all bubbles, then draw `fmt` in a bubble by leader `speaker` */
void Leader_ShowSpeechBubble(short speaker, const char *fmt)
{
    short target;
    short i;
    short savedAnim;
    short len;
    short width;

    target = speaker;
    /* ORIGINAL BUG: dead loop (target starts equal to speaker), so rand() is never called here. */
    while (target != speaker && target != 4)
        target = rand() % 5 + 1;
    savedAnim = animFrameRequest;
    animFrameRequest = 0;
    if (savedAnim != 0)
        waitFrames(1);                                  /* was: WaitTOF(mainViewPort) */
    Leader_EraseSpeechBubbles(speaker);
    speechBubbleTimer = 0x32;
    /* No table string contains '%', so this is a plain copy. A NULL fmt (LEADER_PERSONAL_TAUNTS[29]) read the
       format from address 0 on the Amiga.
       UNCERTAIN: address 0 normally holds 0 (an empty string) under AmigaOS; taken as "" (a bubble with end caps
       only). */
    sprintf(messageBuffer, fmt != NULL ? fmt : "", playerNames[target]);
    len = (short)strlen(messageBuffer);
    width = textWidth(mainRastPort->font, messageBuffer, len);   /* was: TextLength(mainRastPort, buf, len) */
    speechBubbleLength[speaker] = width / 0x10;         /* middle tiles (truncated) */
    switch (speaker) {
    case 0:                                             /* top left: the bubble grows rightwards */
        speechBubbleDrawX = 0x3f;
        speechBubbleX[speaker] = 0x3f;
        speechBubbleDrawY = 0x26;
        speechBubbleY[speaker] = 0x26;
        Blit_DrawMasked16(SPRITE_OFFSETS[218], speechBubbleDrawY * 0x28 + (speechBubbleDrawX >> 3), speechBubbleDrawX);
        for (i = 0; i < speechBubbleLength[speaker]; i++) {
            speechBubbleDrawX += 0x10;
            Blit_DrawMasked16(SPRITE_OFFSETS[217], speechBubbleDrawY * 0x28 + (speechBubbleDrawX >> 3), speechBubbleDrawX);
        }
        speechBubbleDrawX += 0x10;
        Blit_DrawMasked16(SPRITE_OFFSETS[216], speechBubbleDrawY * 0x28 + (speechBubbleDrawX >> 3), speechBubbleDrawX);
        speechBubbleDrawX = 0x47;
        speechBubbleDrawY += 0xc;
        mainRastPort->fgPen = 7;                        /* was: SetAPen(mainRastPort, 7); the draw mode is inherited */
        penMoveTo(mainRastPort, speechBubbleDrawX, speechBubbleDrawY);   /* was: Move() */
        drawText(mainRastPort, messageBuffer, len);     /* was: Text(mainRastPort, buf, len) */
        break;
    case 1:                                             /* bottom left: the bubble grows rightwards */
        speechBubbleDrawX = 0x3f;
        speechBubbleX[speaker] = 0x3f;
        speechBubbleDrawY = 0xb8;
        speechBubbleY[speaker] = 0xb8;
        Blit_DrawMasked16(SPRITE_OFFSETS[218], speechBubbleDrawY * 0x28 + (speechBubbleDrawX >> 3), speechBubbleDrawX);
        for (i = 0; i < speechBubbleLength[speaker]; i++) {
            speechBubbleDrawX += 0x10;
            Blit_DrawMasked16(SPRITE_OFFSETS[217], speechBubbleDrawY * 0x28 + (speechBubbleDrawX >> 3), speechBubbleDrawX);
        }
        speechBubbleDrawX += 0x10;
        Blit_DrawMasked16(SPRITE_OFFSETS[216], speechBubbleDrawY * 0x28 + (speechBubbleDrawX >> 3), speechBubbleDrawX);
        speechBubbleDrawX = 0x47;
        speechBubbleDrawY += 0xc;
        mainRastPort->fgPen = 7;                        /* was: SetAPen(mainRastPort, 7) */
        penMoveTo(mainRastPort, speechBubbleDrawX, speechBubbleDrawY);   /* was: Move() */
        drawText(mainRastPort, messageBuffer, len);     /* was: Text(mainRastPort, buf, len) */
        break;
    case 2:                                             /* top right: the bubble grows leftwards */
        speechBubbleDrawX = 0xf1;
        speechBubbleX[speaker] = 0xf1;
        speechBubbleDrawY = 0x26;
        speechBubbleY[speaker] = 0x26;
        Blit_DrawMasked16(SPRITE_OFFSETS[219], speechBubbleDrawY * 0x28 + (speechBubbleDrawX >> 3), speechBubbleDrawX);
        for (i = 0; i < speechBubbleLength[speaker]; i++) {
            speechBubbleDrawX -= 0x10;
            Blit_DrawMasked16(SPRITE_OFFSETS[217], speechBubbleDrawY * 0x28 + (speechBubbleDrawX >> 3), speechBubbleDrawX);
        }
        speechBubbleDrawX -= 0x10;
        Blit_DrawMasked16(SPRITE_OFFSETS[215], speechBubbleDrawY * 0x28 + (speechBubbleDrawX >> 3), speechBubbleDrawX);
        speechBubbleX[speaker] = speechBubbleDrawX;     /* left edge, for the erase */
        speechBubbleDrawX += 8;
        speechBubbleDrawY += 0xc;
        mainRastPort->fgPen = 7;                        /* was: SetAPen(mainRastPort, 7) */
        penMoveTo(mainRastPort, speechBubbleDrawX, speechBubbleDrawY);   /* was: Move() */
        drawText(mainRastPort, messageBuffer, len);     /* was: Text(mainRastPort, buf, len) */
        break;
    case 3:                                             /* bottom right: the bubble grows leftwards */
        speechBubbleDrawX = 0xf1;
        speechBubbleX[speaker] = 0xf1;
        speechBubbleDrawY = 0xb8;
        speechBubbleY[speaker] = 0xb8;
        Blit_DrawMasked16(SPRITE_OFFSETS[219], speechBubbleDrawY * 0x28 + (speechBubbleDrawX >> 3), speechBubbleDrawX);
        for (i = 0; i < speechBubbleLength[speaker]; i++) {
            speechBubbleDrawX -= 0x10;
            Blit_DrawMasked16(SPRITE_OFFSETS[217], speechBubbleDrawY * 0x28 + (speechBubbleDrawX >> 3), speechBubbleDrawX);
        }
        speechBubbleDrawX -= 0x10;
        Blit_DrawMasked16(SPRITE_OFFSETS[215], speechBubbleDrawY * 0x28 + (speechBubbleDrawX >> 3), speechBubbleDrawX);
        speechBubbleX[speaker] = speechBubbleDrawX;     /* left edge, for the erase */
        speechBubbleDrawX += 8;
        speechBubbleDrawY += 0xc;
        mainRastPort->fgPen = 7;                        /* was: SetAPen(mainRastPort, 7) */
        penMoveTo(mainRastPort, speechBubbleDrawX, speechBubbleDrawY);   /* was: Move() */
        drawText(mainRastPort, messageBuffer, len);     /* was: Text(mainRastPort, buf, len) */
        break;
    }
    /* speaker 4 (the human): nothing is drawn */
    animFrameRequest = savedAnim;
}

/* 0x998f64 Leader_EraseSpeechBubbles — restore the background under every shown speech bubble */
void Leader_EraseSpeechBubbles(short ignored)
{
    short savedAnim;

    savedAnim = animFrameRequest;
    animFrameRequest = 0;
    if (savedAnim != 0)
        waitFrames(1);                                  /* was: WaitTOF(mainViewPort) */
    /* the argument is reused as the loop counter */
    ignored = 0;
    do {
        if (speechBubbleLength[ignored] != 0) {
            /* tail + middle tiles + cap */
            blit(panelBitMap, speechBubbleX[ignored], speechBubbleY[ignored],
                 displayBitMap, speechBubbleX[ignored], speechBubbleY[ignored],
                 (short)((speechBubbleLength[ignored] + 2) * 0x10), 0x10, NULL);   /* was: BltBitMap(&panelBitMap, ...) */
            speechBubbleLength[ignored] = 0;
        }
        ignored++;
    } while (ignored < 4);
    /* ORIGINAL BUG: animFrameRequest is not restored (stays 0); the callers set it back later. */
}

/* 0x999052 Leader_SayRandomTaunt — the leader who just acted says a random taunt */
void Leader_SayRandomTaunt(void)
{
    short roll;
    short leader;

    roll = rand() % 0x45 + 1;                           /* 1..69 */
    leader = playerLeader[lastEventPlayer];
    if (roll > 3) {
        roll -= 4;
        Leader_ShowSpeechBubble(lastEventPlayer, LEADER_GENERIC_TAUNTS[roll]);
    } else {
        leader = leader * 3;
        roll += leader;
        roll--;
        /* LEADER_PERSONAL_TAUNTS[29] is NULL (see Leader_ShowSpeechBubble) */
        Leader_ShowSpeechBubble(lastEventPlayer, LEADER_PERSONAL_TAUNTS[roll]);
    }
}

/* 0x9990da Leader_SayEventLine — player's leader says line `lineNo` (1..107) when the human looks at its territory */
void Leader_SayEventLine(short player, short lineNo)
{
    short group;

    if (lineNo > 6) {
        lineNo -= 5;
        /* ORIGINAL BUG: lines 106 and 107 (index 101 and 102) read past the 101-entry table into the next
           pointer table in memory, LEADER_PERSONAL_TAUNTS[0] and [1]. */
        if (lineNo < 101)
            Leader_ShowSpeechBubble(player, LEADER_EVENT_LINES[lineNo]);
        else
            Leader_ShowSpeechBubble(player, LEADER_PERSONAL_TAUNTS[lineNo - 101]);
    } else {
        /* ORIGINAL BUG: the leader's line group is computed and then ignored; the index uses the player number,
           so only LEADER_PERSONAL_LINES[0..9] can appear (intended: leader * 6 + lineNo - 1). */
        group = playerLeader[player];
        group = group * 6;
        (void)group;
        lineNo += player;
        lineNo--;
        Leader_ShowSpeechBubble(player, LEADER_PERSONAL_LINES[lineNo]);
    }
}
