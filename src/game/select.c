/*
 * select.c: User_SelectMovement, the human player's turn on the action selection screen.
 *
 * It shows last turn's report, runs the copy-protection word prompt on the first turn, then runs the window's
 * IDCMP loop: the weapon / build / propaganda / end-turn gadgets, the opponent face gadgets, the city gadgets on
 * the map viewport and the four corner hotspots that switch the viewed country. The chosen action is committed
 * into players[4] at exit.
 *
 * The original is one 11 KB function and is kept as one function here: the class tests in order, the gadget
 * switch, `goto LAB_009910f8` (fetch the next message) and `goto LAB_009929e0` (end the turn) as in the asm. A
 * handler that sets cls = -1 skips the remaining class tests; one that sets cls = MOUSEBUTTONS / code = SELECTDOWN
 * with forcedView synthesises a click on the map that switches the view.
 *
 * The per-frame animation (Select_AnimationTick) runs while animFrameRequest != 0, after
 * Anim_InstallInterrupt(VBlank_SignalMainTask); this function only sets and clears animFrameRequest.
 */
#include <string.h>
#include "globals.h"
#include "data.h"
#include "constants.h"
#include "select.h"
#include "core.h"
#include "ai.h"
#include "messages.h"
#include "events.h"
#include "../engine/aztec.h"

/* Intuition IDCMP classes and MOUSEBUTTONS codes the loop tests */
#define IDCMP_MOUSEBUTTONS 0x00000008L
#define IDCMP_GADGETDOWN   0x00000020L
#define IDCMP_MENUPICK     0x00000100L
#define IDCMP_MENUVERIFY   0x00002000L
#define IDCMP_VANILLAKEY   0x00200000L
#define IDCMP_INTUITICKS   0x00400000L
#define SELECTDOWN         0x68
#define SELECTUP           0xe8

/* port: the fields of the Intuition IntuiMessage the game reads */
struct IntuiMessage {
    long Class;                     /* 0x14 */
    unsigned short Code;            /* 0x18 */
    struct Gadget *IAddress;        /* 0x1c */
    short MouseX;                   /* 0x20 */
    short MouseY;                   /* 0x22 */
};

/* port: frames between synthesised INTUITICKS messages (Intuition sends about 10 per second) */
#define INTUITICKS_FRAMES 6

/* port: frame of the last synthesised INTUITICKS */
static long lastIntuiTickFrame;

/*
 * port: part of 0x9902c6 (was: WaitPort(mainWindow->UserPort); msg = GetMsg(mainWindow->UserPort)).
 * Waits for the next engine input event and returns it as an IntuiMessage:
 * - EV_GADGETDOWN (a left press on an attached, enabled gadget) -> GADGETDOWN, IAddress = the gadget;
 * - a left EV_DOWN / EV_UP elsewhere -> MOUSEBUTTONS SELECTDOWN / SELECTUP;
 * - a right EV_DOWN -> MENUVERIFY (the menus open); the right release is the menus' business, and the pick
 *   arrives as EV_MENUPICK -> MENUPICK with Intuition's packed code, or MENUNULL;
 * - EV_KEY -> VANILLAKEY with the 8-bit character code;
 * - INTUITICKS is synthesised every INTUITICKS_FRAMES frames while no other event is queued.
 * The message is never NULL and needs no ReplyMsg.
 */
static struct IntuiMessage *Select_GetMsg(void)
{
    static struct IntuiMessage msg;
    InputEvent ev;

    for (;;) {
        if (nextEvent(&ev)) {
            msg.Code = 0;
            msg.IAddress = NULL;
            msg.MouseX = ev.x;
            msg.MouseY = ev.y;
            switch (ev.type) {
            case EV_GADGETDOWN:
                msg.Class = IDCMP_GADGETDOWN;
                msg.IAddress = ev.gadget;
                return &msg;
            case EV_DOWN:
                if (ev.button == BUTTON_RIGHT) {
                    msg.Class = IDCMP_MENUVERIFY;
                    return &msg;
                }
                msg.Class = IDCMP_MOUSEBUTTONS;
                msg.Code = SELECTDOWN;
                return &msg;
            case EV_UP:
                if (ev.button != BUTTON_LEFT)
                    break;
                msg.Class = IDCMP_MOUSEBUTTONS;
                msg.Code = SELECTUP;
                return &msg;
            case EV_MENUPICK:
                msg.Class = IDCMP_MENUPICK;
                msg.Code = ev.code;
                msg.MouseX = mouse.x;
                msg.MouseY = mouse.y;
                return &msg;
            case EV_KEY:
                msg.Class = IDCMP_VANILLAKEY;
                msg.Code = (unsigned char)ev.key;
                msg.MouseX = mouse.x;
                msg.MouseY = mouse.y;
                return &msg;
            }
            continue;
        }
        if (frameCount() - lastIntuiTickFrame >= INTUITICKS_FRAMES) {
            lastIntuiTickFrame = frameCount();
            msg.Class = IDCMP_INTUITICKS;
            msg.Code = 0;
            msg.IAddress = NULL;
            msg.MouseX = mouse.x;
            msg.MouseY = mouse.y;
            return &msg;
        }
        waitFrames(1);
    }
}

/* 0x9902c6 User_SelectMovement — the human turn on the select screen; returns 0 (turn done), 1 (restart) or 2 (quit) */
short User_SelectMovement(void)
{
    struct IntuiMessage *msg;
    struct Gadget *gadget;          /* -0x18 IAddress */
    long cls;                       /* -0x12 Class; -1 = handled, skip the remaining class tests */
    unsigned short code;            /* -0x14 Code */
    short mouseX;                   /* -0x1a MouseX */
    short mouseY;                   /* -0x1c MouseY; reused for the face index and the new view */
    short returnCode;               /* -0x4  0 turn done, 1 "Restart Game", 2 "Quit" */
    short forcedView;               /* -0x2  country of a synthesised map click, -1 = none */
    short pendingAction;            /* -0xc  PlayerAction chosen this turn */
    short tries;                    /* -0xe  copy protection tries */
    short viewedCountry;            /* -0x26 country whose map is shown; -1 while a weapon panel covers it */
    short targetCountry;            /* -0x36 country whose city is targeted, -1 = none */
    short displayedCountry;         /* (register) last country drawn in the viewport */
    short crossX = 0, crossY = 0;   /* -0x32 / -0x34 crosshair position (the city gadget's LeftEdge / TopEdge) */
    short i, j;                     /* -0x30 / -0x2c */
    short labelY;
    short savedAnim;
    short gadSize;
    short index;
    short prevWeaponIndex;          /* port: FIXED BUG in 'w', the selection before the click */
    short prevMegatons;
    short face;
    short page, column;

    i = 0;
    do {
        leaderQuipSeed[i] = rand() % 0x6b + 1;
        i++;
    } while (i < 4);
    pendingAction = ACTION_NONE;
    returnCode = 0;
    forcedView = -1;
    targetCountry = -1;
    speechBubbleTimer = 0;
    viewedCountry = HUMAN_PLAYER;
    messageLineCount = 1;
    /* was: blitTargetPlanes[0..4] = panelBitMap.Planes[0..4] */
    blitTargetPlanes = panelBitMap;
    animFrameRequest = 0;
    /* ORIGINAL BUG: tries (-0xe) is tested here before it is ever written. The stack word's value is unknown;
       the port assumes 0 (no extra WaitTOF). */
    tries = 0;
    if (tries != 0)
        waitFrames(1);              /* was: WaitTOF() */
    i = 0;
    do {
        spriteFrame[i] = 0;
        i++;
    } while (i < 10);
    i = 5;
    do {
        spriteFrame[i] = -1;
        i++;
    } while (i < 9);
    Anim_InstallInterrupt(VBlank_SignalMainTask);
    Leaders_UpdateFaces();
    animFrameRequest = 1;
    waitFrames(1);                  /* was: WaitTOF() */
    animFrameRequest = 0;
    waitFrames(1);                  /* was: WaitTOF() */
    Blit_SelectTargetPlanes();

    /* the five city gadgets on the human's cities (16x16, or 0x0 for a dead city) */
    i = 0;
    do {
        selectGadgets[23 + i].TopEdge =
            players[HUMAN_PLAYER].cityY[i] - ZOOM_ORIGIN_Y[HUMAN_PLAYER] + ZOOM_VIEW_Y;
        selectGadgets[23 + i].LeftEdge =
            players[HUMAN_PLAYER].cityX[i] - ZOOM_ORIGIN_X[HUMAN_PLAYER] + ZOOM_VIEW_X;
        if (players[HUMAN_PLAYER].cityPopulation[i] == 0) {
            selectGadgets[23 + i].Width = 0;
            selectGadgets[23 + i].Height = 0;
        } else {
            selectGadgets[23 + i].Width = 0x10;
            selectGadgets[23 + i].Height = 0x10;
        }
        i++;
    } while (i < 5);
    i = 0;
    do {
        selectGadgets[23 + i].Flags &= 0xfeff;      /* ~GFLG_DISABLED */
        i++;
    } while (i < 5);
    /* was: AddGList(mainWindow, &selectGadgets[27], -1, 0x1c, NULL) */
    setGadgets(&selectGadgets[27], 0x1c);
    /* was: CopyMemQuick(panelPlanes[p], displayBitMap->Planes[p], 8000) for p = 0..4 */
    blit(panelPlanes, 0, 0, displayBitMap, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, NULL);
    MessageWindow_Add("");
    Players_DrawHatredNumbers(viewedCountry);
    Hud_DrawHumanInventoryLights();
    mainRastPort->drawMode = JAM2;                  /* was: SetDrMd(mainRastPort, JAM2) */
    mainRastPort->fgPen = 0xb;                      /* was: SetAPen(mainRastPort, 0xb) */
    mainRastPort->bgPen = 0xb;                      /* was: SetBPen(mainRastPort, 0xb) */
    penMoveTo(mainRastPort, 0x4d, 0xa4);            /* was: Move(mainRastPort, 0x4d, 0xa4) */
    mainRastPort->fgPen = 0;                        /* was: SetAPen(mainRastPort, 0) */
    mainRastPort->drawMode = JAM1;                  /* was: SetDrMd(mainRastPort, JAM1) */
    CenterWindow_Open(backgroundBitMap, ZOOM_ORIGIN_X[HUMAN_PLAYER], ZOOM_ORIGIN_Y[HUMAN_PLAYER]);
    Players_DrawFaceIcons(HUMAN_PLAYER);
    animFrameRequest = 0;
    Leaders_UpdateFaces();
    animFrameRequest = 1;
    waitFrames(1);                  /* was: WaitTOF() */
    animFrameRequest = 0;
    waitFrames(1);                  /* was: WaitTOF() */
    City_DrawZoomedIcons(HUMAN_PLAYER);

    /* the population labels: pen 0 shadow, then pen 0x1f; right of the city, or left of it near the edge */
    i = 0;
    do {
        j = players[HUMAN_PLAYER].cityX[i] - ZOOM_ORIGIN_X[HUMAN_PLAYER] + 0x76;
        labelY = players[HUMAN_PLAYER].cityY[i] - ZOOM_ORIGIN_Y[HUMAN_PLAYER] + 0x46;
        if (0xc6 < j)
            j = players[HUMAN_PLAYER].cityX[i] - ZOOM_ORIGIN_X[HUMAN_PLAYER] + 0x5a;
        sprintf(messageBuffer, "%d", players[HUMAN_PLAYER].cityPopulation[i]);
        if (players[HUMAN_PLAYER].cityPopulation[i] != 0) {
            penMoveTo(mainRastPort, j - 1, labelY + 1);
            mainRastPort->fgPen = 0;                /* was: SetAPen(mainRastPort, 0) */
            /* was: Forbid() */
            drawText(mainRastPort, messageBuffer, strlen(messageBuffer));
            penMoveTo(mainRastPort, j, labelY);
            mainRastPort->fgPen = 0x1f;             /* was: SetAPen(mainRastPort, 0x1f) */
            drawText(mainRastPort, messageBuffer, strlen(messageBuffer));
            /* was: Permit() */
        }
        i++;
    } while (i < 5);
    CenterWindow_StartActionAnim(HUMAN_PLAYER);
    if (players[HUMAN_PLAYER].action == ACTION_BUILD)
        Player_FactoryProduce(HUMAN_PLAYER);

    /* last turn's report, keyed on players[4].action (independent tests).
       ORIGINAL BUG: selectedWeaponIndex -1 (a missile deployed with none in stock, see 'm') reads the pointer
       before MISSILE_NAMES, which is BOMBER_NAMES[1]. */
    if (players[HUMAN_PLAYER].action == ACTION_MISSILE_STRIKE) {
        sprintf(messageBuffer, "The %s missile",
                selectedWeaponIndex == -1 ? BOMBER_NAMES[1] : MISSILE_NAMES[selectedWeaponIndex]);
        MessageWindow_Add(messageBuffer);
        sprintf(messageBuffer, "exploded on %s", playerNames[players[HUMAN_PLAYER].actionTargetPlayer]);
        MessageWindow_Add(messageBuffer);
        if (players[HUMAN_PLAYER].actionAmount == 0)
            sprintf(messageBuffer, "No casualties.");
        else
            sprintf(messageBuffer, "%d million dead.", players[HUMAN_PLAYER].actionAmount);
        MessageWindow_Add(messageBuffer);
    }
    if (players[HUMAN_PLAYER].action == ACTION_DONE_ALIENS) {
        sprintf(messageBuffer, "%d million Alien", players[HUMAN_PLAYER].actionAmount);
        MessageWindow_Add(messageBuffer);
        MessageWindow_Add("Immigrants Landed");
        MessageWindow_Add("In your Fine Nation.");
    }
    if (players[HUMAN_PLAYER].action == ACTION_DONE_MELTDOWN) {
        sprintf(messageBuffer, "%d million killed by", players[HUMAN_PLAYER].actionAmount);
        MessageWindow_Add(messageBuffer);
        MessageWindow_Add("radiation from a");
        MessageWindow_Add("nuclear meltdown.");
    }
    if (players[HUMAN_PLAYER].action == ACTION_EVENT_SPACE_ALIENS) {     /* 0x10: the stork report */
        sprintf(messageBuffer, "%d million gained", players[HUMAN_PLAYER].actionAmount);
        MessageWindow_Add(messageBuffer);
        MessageWindow_Add("when Mr. Stork flew");
        MessageWindow_Add("over your city.");
    }
    if (players[HUMAN_PLAYER].action == ACTION_EARTHQUAKE) {
        sprintf(messageBuffer, "%d million killed by", players[HUMAN_PLAYER].actionAmount);
        MessageWindow_Add(messageBuffer);
        MessageWindow_Add("a savage earthquake");
        MessageWindow_Add("striking your nation");
    }
    if (players[HUMAN_PLAYER].action == ACTION_DEPLOY_DEFENSE) {
        MessageWindow_Add("You deployed a defense");
        MessageWindow_Add("system to protect");
        MessageWindow_Add("your population.");
    }
    if (players[HUMAN_PLAYER].action == ACTION_BOMBER_CRASHED) {
        MessageWindow_Add("Your bomber crashed");
        MessageWindow_Add("enroute to its target.");
        MessageWindow_Add("");
    }
    /* ORIGINAL BUG (harmless): two consecutive blocks for 0x14, so "ejected %d million / libelous liberals." is
       printed twice. */
    if (players[HUMAN_PLAYER].action == ACTION_DONE_IMMIGRANTS) {
        sprintf(messageBuffer, "ejected %d million", players[HUMAN_PLAYER].actionAmount);
        MessageWindow_Add(messageBuffer);
        MessageWindow_Add("libelous liberals.");
    }
    if (players[HUMAN_PLAYER].action == ACTION_DONE_IMMIGRANTS) {
        MessageWindow_Add("Your Human Catapult");
        sprintf(messageBuffer, "ejected %d million", players[HUMAN_PLAYER].actionAmount);
        MessageWindow_Add(messageBuffer);
        MessageWindow_Add("libelous liberals.");
    }
    if (players[HUMAN_PLAYER].action == ACTION_DONE_COW_STAMPEDE) {
        MessageWindow_Add("The flying cows of");
        MessageWindow_Add("CattleTech killed");
        if (players[HUMAN_PLAYER].actionAmount == 0)
            sprintf(messageBuffer, "absolutely no one.");
        else
            sprintf(messageBuffer, "%d million carnivores.", players[HUMAN_PLAYER].actionAmount);
        MessageWindow_Add(messageBuffer);
    }
    if (players[HUMAN_PLAYER].action == ACTION_DONE_SIXTEEN_TON) {
        MessageWindow_Add("A 16 ton weight from");
        MessageWindow_Add("Hell splattered");
        sprintf(messageBuffer, "%d million people.", players[HUMAN_PLAYER].actionAmount);
        MessageWindow_Add(messageBuffer);
    }
    if (players[HUMAN_PLAYER].action == ACTION_DONE_L5_COLONY) {
        sprintf(messageBuffer, "%d million space cadets", players[HUMAN_PLAYER].actionAmount);
        MessageWindow_Add(messageBuffer);
        MessageWindow_Add("joined the L-5 space");
        MessageWindow_Add("colony.");
    }
    if (players[HUMAN_PLAYER].action == ACTION_EVENT_DEFECTORS) {
        MessageWindow_Add("Your propaganda strike");
        sprintf(messageBuffer, "failed %d million", players[HUMAN_PLAYER].actionAmount);
        MessageWindow_Add(messageBuffer);
        sprintf(messageBuffer, "defected to %s.", playerNames[players[HUMAN_PLAYER].actionTargetPlayer]);
        MessageWindow_Add(messageBuffer);
    }
    if (players[HUMAN_PLAYER].action == ACTION_PROPAGANDA) {
        MessageWindow_Add("After a propaganda");
        if (players[HUMAN_PLAYER].actionAmount == 0)
            sprintf(messageBuffer, "strike, No one left");
        else
            sprintf(messageBuffer, "strike, %d million left", players[HUMAN_PLAYER].actionAmount);
        MessageWindow_Add(messageBuffer);
        sprintf(messageBuffer, "%s for you.", playerNames[players[HUMAN_PLAYER].actionTargetPlayer]);
        MessageWindow_Add(messageBuffer);
    }
    if (players[HUMAN_PLAYER].action == ACTION_BOMBER_STRIKE) {
        sprintf(messageBuffer, "You bombed %s", playerNames[players[HUMAN_PLAYER].actionTargetPlayer]);
        MessageWindow_Add(messageBuffer);
        if (players[HUMAN_PLAYER].actionAmount == 0)
            sprintf(messageBuffer, "for no casualties.");
        else
            sprintf(messageBuffer, "for %d million:", players[HUMAN_PLAYER].actionAmount);
        MessageWindow_Add(messageBuffer);
        sprintf(messageBuffer, "%d megatons remain.", deliveryMegatonsLeft);
        MessageWindow_Add(messageBuffer);
    }
    if (players[HUMAN_PLAYER].action == ACTION_DEPLOY_MISSILE) {
        sprintf(messageBuffer, "%s missile",
                selectedWeaponIndex == -1 ? BOMBER_NAMES[1] : MISSILE_NAMES[selectedWeaponIndex]);
        MessageWindow_Add(messageBuffer);
        sprintf(messageBuffer, "%d Megatons capacity", deliveryMegatonsLeft);
        MessageWindow_Add(messageBuffer);
        MessageWindow_Add("awaits orders.");
    }
    if (players[HUMAN_PLAYER].action == ACTION_DEPLOY_BOMBER) {
        sprintf(messageBuffer, "Bomber standing by,");
        MessageWindow_Add(messageBuffer);
        sprintf(messageBuffer, "%d megatons remain.", deliveryMegatonsLeft);
        MessageWindow_Add(messageBuffer);
    }
    Leaders_UpdateFaces();
    animFrameRequest = 0;
    waitFrames(1);                  /* was: WaitTOF() */

    /* the first turn: welcome, the manual-word copy protection and a greeting */
    if (firstTurnPending != 0) {
        firstTurnPending = 0;
        MessageWindow_Add("Welcome to Nuclear War.");
        if (copyProtectionPassed == 0) {
            for (tries = 2; tries != 0; tries--) {
                page = rand();
                column = rand();
                sprintf(messageBuffer, "Type word 1, page %d,", page % 0xe + 3);
                MessageWindow_Add(messageBuffer);
                sprintf(messageBuffer, "column %d.", column % 2 + 1);
                MessageWindow_Add(messageBuffer);
                MessageWindow_Append(":");
                messageBuffer[0] = '\0';
                do {
                    for (;;) {
                        for (;;) {
                            cls = 0;
                            while (cls != IDCMP_VANILLAKEY) {
                                msg = Select_GetMsg();      /* was: WaitPort + GetMsg */
                                cls = msg->Class;
                                code = msg->Code;
                                /* was: ReplyMsg(msg) */
                                if (cls == IDCMP_MENUPICK) {
                                    /* was: Forbid(); BltBitMap(&panelBitMap, 0, 0, displayBitMap, 0, 0, 0x140,
                                       0xf, 0xc0, 0xff, NULL); Permit() */
                                    blit(panelBitMap, 0, 0, displayBitMap, 0, 0, 0x140, 0xf, NULL);
                                    Leaders_UpdateFaces();
                                    Players_DrawFaceIcons(HUMAN_PLAYER);
                                    animFrameRequest = 0;
                                    waitFrames(1);  /* was: WaitTOF() */
                                }
                            }
                            /* backspace: drop the last letter and retype the line */
                            if (code != 8 || (short)strlen(messageBuffer) == 0)
                                break;
                            messageBuffer[(short)strlen(messageBuffer) - 1] = '\0';
                            MessageWindow_Add(":");
                            MessageWindow_Append(messageBuffer);
                        }
                        /* UNCERTAIN: VANILLAKEY codes 0x81..0xff index past the 130-byte ctype table into the
                           runtime's FILE structures; the port reads those bytes as 0 (not a letter). */
                        if (((unsigned short)(code + 1) < 130 ? CTYPE_TABLE[(unsigned short)(code + 1)] & 3 : 0) == 0
                            || 7 < (short)strlen(messageBuffer))
                            break;
                        messageBuffer[(short)strlen(messageBuffer)] = '\0';
                        if ((short)strlen(messageBuffer) == 0) {
                            messageBuffer[0] = toupper(code);
                            messageBuffer[1] = '\0';
                        } else {
                            messageBuffer[(short)strlen(messageBuffer) + 1] = '\0';
                            messageBuffer[(short)strlen(messageBuffer)] = toupper(code);
                        }
                        MessageWindow_Append(&messageBuffer[(short)strlen(messageBuffer) - 1]);
                    }
                } while (code != 0xd);
                if (strcmp(messageBuffer, PROTECTION_WORDS[column % 2 + (page % 0xe) * 2]) == 0) {
                    copyProtectionPassed = 1;
                    protectionWordChecked = 1;
                    break;
                }
            }
            if (copyProtectionPassed == 0) {
                /* failure: the human's country is wiped out and the game goes on as a demo */
                protectionWordChecked = 1;
                i = 0;
                do {
                    players[HUMAN_PLAYER].cityPopulation[i] = 0;
                    i++;
                } while (i < 5);
                players[HUMAN_PLAYER].missiles[0] = 0;
                players[HUMAN_PLAYER].warheads[0] = 0;
                players[HUMAN_PLAYER].defenses[0] = 0;
                demoMode = 1;
                copyProtectionFailed = 1;
                copyProtectionPassed = 0;
            }
        }
        MessageWindow_Add(WELCOME_GREETINGS[rand() % 0x30]);
        MessageWindow_Add("");
    }
    animFrameRequest = 1;
    displayedCountry = HUMAN_PLAYER;
    if ((players[HUMAN_PLAYER].action == ACTION_MISSILE_STRIKE || players[HUMAN_PLAYER].action == ACTION_BOMBER_STRIKE
         || players[HUMAN_PLAYER].action == ACTION_EVENT_DEFECTORS
         || players[HUMAN_PLAYER].action == ACTION_PROPAGANDA)
        && Player_CountLivingCities(players[HUMAN_PLAYER].actionTargetPlayer) != 0)
        Leader_SayRandomTaunt();
    players[HUMAN_PLAYER].actionTargetPlayer = -1;

LAB_009910f8:
    /* a failed protection check ends the turn at once */
    if (copyProtectionPassed == 0)
        goto LAB_009929e0;
    /* was: WaitPort(mainWindow->UserPort); msg = GetMsg(mainWindow->UserPort); the fields are copied, then
       a NULL message goes back to LAB_009910f8 (the port's message is never NULL) */
    msg = Select_GetMsg();
    cls = msg->Class;
    code = msg->Code;
    gadget = msg->IAddress;
    mouseX = msg->MouseX;
    mouseY = msg->MouseY;
    if (cls == IDCMP_MENUVERIFY) {
        animFrameRequest = 0;
        waitFrames(1);              /* was: WaitTOF() */
    }
    /* was: ReplyMsg(msg) */
    if (cls == IDCMP_MENUPICK) {
        /* was: Forbid(); BltBitMap(&panelBitMap, 0, 0, displayBitMap, 0, 0, 0x140, 0xf, 0xc0, 0xff, NULL); Permit() */
        blit(panelBitMap, 0, 0, displayBitMap, 0, 0, 0x140, 0xf, NULL);
        Leaders_UpdateFaces();
        Players_DrawFaceIcons(HUMAN_PLAYER);
        animFrameRequest = 1;
        if (code != MENUNULL && MENUNUM(code) == 0) {
            if (ITEMNUM(code) == 0) {       /* "Restart Game" */
                returnCode = 1;
                goto LAB_009929e0;
            }
            if (ITEMNUM(code) == 1) {       /* "Quit" */
                returnCode = 2;
                goto LAB_009929e0;
            }
        }
    }
    savedAnim = animFrameRequest;
    if (cls == IDCMP_INTUITICKS && speechBubbleTimer != 0 && --speechBubbleTimer == 0) {
        animFrameRequest = 0;
        waitFrames(1);              /* was: WaitTOF() */
    }
    animFrameRequest = savedAnim;

    if (cls == IDCMP_GADGETDOWN) {
        gadSize = (short)gadget->UserData;          /* low word of UserData: the sub-index */
        switch (gadget->GadgetID) {
        case GID_END_TURN:                          /* 'q' the "Nuclear War" logo */
            if (pendingAction == ACTION_NONE) {
                MessageWindow_Add("Select an action");
                MessageWindow_Add("before ending turn.");
                MessageWindow_Add("");
            } else {
                if ((pendingAction != ACTION_PROPAGANDA && pendingAction != ACTION_BOMBER_STRIKE
                     && pendingAction != ACTION_MISSILE_STRIKE) || targetCountry != -1)
                    goto LAB_009929e0;
                MessageWindow_Add("Choose a target city");
                MessageWindow_Add("Before ending turn.");
                MessageWindow_Add("");
            }
            goto LAB_009910f8;

        case GID_PROPAGANDA:                        /* 'p' */
            pendingAction = ACTION_PROPAGANDA;
            if (targetCountry == -1) {
                MessageWindow_Add("Select a target city");
                MessageWindow_Add("for your propaganda.");
                MessageWindow_Add("");
                goto LAB_009910f8;
            }
            cls = -1;
            sprintf(messageBuffer, "%s targeted", playerNames[targetCountry]);
            MessageWindow_Add(messageBuffer);
            sprintf(messageBuffer, "for propoganada.");
            MessageWindow_Add(messageBuffer);
            if (players[HUMAN_PLAYER].action != ACTION_DEPLOY_BOMBER
                && players[HUMAN_PLAYER].action != ACTION_DEPLOY_MISSILE)
                MessageWindow_Add("");
            if (players[HUMAN_PLAYER].action == ACTION_DEPLOY_BOMBER)
                MessageWindow_Add("This will junk a bomber");
            if (players[HUMAN_PLAYER].action == ACTION_DEPLOY_MISSILE)
                MessageWindow_Add("This will junk a missile");
            selectedWeaponIndex = rand() % 4;
            selectedMegatons = Weapon_Megatons(selectedWeaponIndex);
            rand();
            players[HUMAN_PLAYER].actionAmount = rand() % 10 + 1;
            if (viewedCountry == -1) {              /* a weapon panel is shown: synthesise a map click */
                forcedView = targetCountry;
                cls = IDCMP_MOUSEBUTTONS;
                code = SELECTDOWN;
            }
            break;

        case GID_WARHEAD:                           /* 'w' gadSize 0 = the largest in stock, 1..4 = 10/20/50/100 Mt */
            prevWeaponIndex = selectedWeaponIndex;  /* port: for W_Rejected */
            prevMegatons = selectedMegatons;
            if (gadSize == 0) {
                index = Player_BestWarheadType(HUMAN_PLAYER);
            } else {
                index = gadSize - 1;
                if (players[HUMAN_PLAYER].warheads[index] == 0) {
                    MessageWindow_Add("You have no warheads");
                    MessageWindow_Add("of that size.");
                    MessageWindow_Add("");
                    goto LAB_009910f8;
                }
            }
            selectedWeaponIndex = index;
            if (selectedWeaponIndex == -1) {
                MessageWindow_Add("You have no warheads.");
                MessageWindow_Add("Try to build some.");
                MessageWindow_Add("");
                goto W_Rejected;
            }
            selectedMegatons = Weapon_Megatons(selectedWeaponIndex);
            if (players[HUMAN_PLAYER].action == ACTION_DEPLOY_BOMBER
                || players[HUMAN_PLAYER].action == ACTION_BOMBER_STRIKE) {
                if (deliveryMegatonsLeft == 0) {
                    MessageWindow_Add("Your bomber has");
                    MessageWindow_Add("used all its bombs,");
                    MessageWindow_Add("deploy a new weapon.");
                    goto W_Rejected;
                }
                if (deliveryMegatonsLeft < selectedMegatons) {
                    sprintf(messageBuffer, "Warhead is too large.");
                    MessageWindow_Add(messageBuffer);
                    sprintf(messageBuffer, "The bomber can only");
                    MessageWindow_Add(messageBuffer);
                    sprintf(messageBuffer, "drop %d megatons.", deliveryMegatonsLeft);
                    MessageWindow_Add(messageBuffer);
                    goto W_Rejected;
                }
            }
            if (deliveryMegatonsLeft < selectedMegatons && players[HUMAN_PLAYER].action == ACTION_DEPLOY_MISSILE) {
                sprintf(messageBuffer, "Warhead is too large.");
                MessageWindow_Add(messageBuffer);
                sprintf(messageBuffer, "The missile can only");
                MessageWindow_Add(messageBuffer);
                sprintf(messageBuffer, "carry %d megatons.", deliveryMegatonsLeft);
                MessageWindow_Add(messageBuffer);
                goto W_Rejected;
            }
            if (players[HUMAN_PLAYER].action != ACTION_DEPLOY_BOMBER
                && players[HUMAN_PLAYER].action != ACTION_BOMBER_STRIKE
                && players[HUMAN_PLAYER].action != ACTION_DEPLOY_MISSILE) {
                MessageWindow_Add("You must first deploy");
                MessageWindow_Add("A delivery system.");
                goto W_Rejected;
            }
            if (targetCountry == -1) {
                MessageWindow_Add("Select a target first!");
                goto W_Rejected;
            }
            i = rand() % 4;                         /* dead store */
            Leader_EraseSpeechBubbles(viewedCountry);
            savedAnim = animFrameRequest;
            cls = -1;
            animFrameRequest = 0;
            if (savedAnim != 0)
                waitFrames(1);      /* was: WaitTOF() */
            i = 0;
            do {
                spriteFrame[i] = 0;
                i++;
            } while (i < 10);
            i = 5;
            do {
                spriteFrame[i] = -1;
                i++;
            } while (i < 9);
            animFrameRequest = savedAnim;
            setGadgets(NULL, 0);    /* was: RemoveGList(mainWindow, &selectGadgets[27], 0x1c) */
            i = 0;
            do {
                selectGadgets[23 + i].Flags |= GFLG_DISABLED;
                i++;
            } while (i < 5);
            /* was: AddGList(mainWindow, &selectGadgets[27], -1, 0x1c, NULL) */
            setGadgets(&selectGadgets[27], 0x1c);
            viewedCountry = -1;
            Players_DrawHatredNumbers(HUMAN_PLAYER);
            CenterWindow_Close();
            CenterWindow_Open(smallTilesBitMap, 0xc4, 0x40);
            weaponSceneState = 0;
            spriteFrame[4] = SCENE_WARHEAD;
            animFrameRequest = 1;
            Leaders_UpdateFaces();
            if (players[HUMAN_PLAYER].action == ACTION_DEPLOY_BOMBER
                || players[HUMAN_PLAYER].action == ACTION_BOMBER_STRIKE) {
                pendingAction = ACTION_BOMBER_STRIKE;
                MessageWindow_Add("");
                sprintf(messageBuffer, "%s targeted", playerNames[targetCountry]);
                MessageWindow_Add(messageBuffer);
                sprintf(messageBuffer, "by your bomber:");
                MessageWindow_Add(messageBuffer);
                sprintf(messageBuffer, "%d megaton payload.", selectedMegatons);
                MessageWindow_Add(messageBuffer);
            }
            if (players[HUMAN_PLAYER].action == ACTION_DEPLOY_MISSILE) {
                pendingAction = ACTION_MISSILE_STRIKE;
                MessageWindow_Add("");
                sprintf(messageBuffer, "%s targeted", playerNames[targetCountry]);
                MessageWindow_Add(messageBuffer);
                sprintf(messageBuffer, "by your missile.");
                MessageWindow_Add(messageBuffer);
                sprintf(messageBuffer, "%d megaton payload.", selectedMegatons);
                MessageWindow_Add(messageBuffer);
            }
            players[HUMAN_PLAYER].actionAmount = Weapon_WarheadDamage(selectedWeaponIndex);
            break;
        W_Rejected:
            /* FIXED BUG (unless --original-bugs): the original sets selectedWeaponIndex and selectedMegatons before
               the checks above and keeps them when a check rejects the click. A pending bomber, missile or defence
               then takes its megatons from the warhead, and the commit at exit decrements the stock array at the
               warhead's index: past the bombers (into defenses[]) or defences (into actionAmount/totalPopulation),
               or at -1. The fix keeps the selection the click found. */
            if (fixOriginalBugs) {
                selectedWeaponIndex = prevWeaponIndex;
                selectedMegatons = prevMegatons;
            }
            goto LAB_009910f8;

        case GID_BUILD:                             /* 's' the factory */
            /* ORIGINAL BUG: the text is formatted into the buffer but never shown (MessageWindow_Add("") follows) */
            sprintf(messageBuffer, "You decided to build.");
            MessageWindow_Add("");
            pendingAction = ACTION_BUILD;
            MessageWindow_Add("");
            sprintf(messageBuffer, "Weapons will be built.");
            MessageWindow_Add(messageBuffer);
            sprintf(messageBuffer, "Click on Nuclear war.");
            MessageWindow_Add(messageBuffer);
            if (players[HUMAN_PLAYER].action == ACTION_DEPLOY_BOMBER)
                MessageWindow_Add("This will junk a bomber");
            if (players[HUMAN_PLAYER].action == ACTION_DEPLOY_MISSILE)
                MessageWindow_Add("This will junk a missile");
            if (players[HUMAN_PLAYER].action == ACTION_BUILD)
                MessageWindow_Add("NOTE: You're stockpiling");
            else
                MessageWindow_Add("");
            cls = -1;
            if (viewedCountry == -1) {              /* a weapon panel is shown: back to the own map */
                forcedView = HUMAN_PLAYER;
                cls = IDCMP_MOUSEBUTTONS;
                code = SELECTDOWN;
            }
            break;

        case GID_MISSILE:                           /* 'm' gadSize 0 = the largest in stock, 1..4 = class */
            /* ORIGINAL BUG: this tests the stale selectedWeaponIndex of an earlier selection (e.g. -1 after a 'w'
               click with no warheads), not the missile stock. */
            if (selectedWeaponIndex == -1 && !fixOriginalBugs) {
            M_NoMissiles:
                MessageWindow_Add("Your arsenal contains");
                MessageWindow_Add("no missiles at this time.");
                MessageWindow_Add("");
                goto LAB_009910f8;
            }
            if (gadSize == 0) {
                /* ORIGINAL BUG: -1 (no missiles in stock) is not checked. The missile is then deployed with index
                   -1: its name reads BOMBER_NAMES[1], Weapon_Megatons(-1) = 0, and at exit missiles[-1] is
                   decremented (the phantom missile). */
                index = Player_BestMissileType(HUMAN_PLAYER);
                /* FIXED BUG (unless --original-bugs): the stock test the stale one above was meant to be */
                if (index == -1 && fixOriginalBugs)
                    goto M_NoMissiles;
            } else {
                index = gadSize - 1;
                if (players[HUMAN_PLAYER].missiles[index] == 0) {
                    MessageWindow_Add("You have no missiles");
                    MessageWindow_Add("of that size.");
                    MessageWindow_Add("");
                    goto LAB_009910f8;
                }
            }
            selectedWeaponIndex = index;
            selectedMegatons = Weapon_Megatons(selectedWeaponIndex);
            savedAnim = animFrameRequest;
            animFrameRequest = 0;
            if (savedAnim != 0)
                waitFrames(1);      /* was: WaitTOF() */
            Leader_EraseSpeechBubbles(viewedCountry);
            i = 0;
            do {
                spriteFrame[i] = 0;
                i++;
            } while (i < 10);
            i = 5;
            do {
                spriteFrame[i] = -1;
                i++;
            } while (i < 9);
            animFrameRequest = savedAnim;
            setGadgets(NULL, 0);    /* was: RemoveGList(mainWindow, &selectGadgets[27], 0x1c) */
            i = 0;
            do {
                selectGadgets[23 + i].Flags |= GFLG_DISABLED;
                i++;
            } while (i < 5);
            /* was: AddGList(mainWindow, &selectGadgets[27], -1, 0x1c, NULL) */
            setGadgets(&selectGadgets[27], 0x1c);
            viewedCountry = -1;
            Players_DrawHatredNumbers(HUMAN_PLAYER);
            CenterWindow_Close();
            CenterWindow_Open(bigTilesBitMap, 0xc0, 0x6f);
            cls = -1;
            if (lowMemory == 0) {
                weaponSceneState = 0;
                spriteFrame[4] = SCENE_MISSILE;
            }
            animFrameRequest = 1;
            pendingAction = ACTION_DEPLOY_MISSILE;
            Leaders_UpdateFaces();
            players[HUMAN_PLAYER].actionAmount = 2;
            sprintf(messageBuffer, "%s missile",
                    selectedWeaponIndex == -1 ? BOMBER_NAMES[1] : MISSILE_NAMES[selectedWeaponIndex]);
            MessageWindow_Add(messageBuffer);
            sprintf(messageBuffer, "%d megaton capacity.", selectedMegatons);
            MessageWindow_Add(messageBuffer);
            if (players[HUMAN_PLAYER].action != ACTION_DEPLOY_BOMBER
                && players[HUMAN_PLAYER].action != ACTION_DEPLOY_MISSILE)
                MessageWindow_Add("");
            if (players[HUMAN_PLAYER].action == ACTION_DEPLOY_BOMBER)
                MessageWindow_Add("This will junk a bomber");
            if (players[HUMAN_PLAYER].action == ACTION_DEPLOY_MISSILE)
                MessageWindow_Add("This will junk a missile");
            break;

        case GID_BOMBER:                            /* 'z' gadSize 0 = the larger class in stock, 1..2 = class */
            if (players[HUMAN_PLAYER].bombers[0] == 0 && players[HUMAN_PLAYER].bombers[1] == 0) {
                MessageWindow_Add("Your arseneal contains");
                MessageWindow_Add("no bombers at this time.");
                MessageWindow_Add("");
                goto LAB_009910f8;
            }
            if (gadSize == 0) {
                index = 0 < players[HUMAN_PLAYER].bombers[1];
            } else {
                index = gadSize - 1;
                if (players[HUMAN_PLAYER].bombers[index] == 0) {
                    MessageWindow_Add("Your have no bombers");
                    MessageWindow_Add("of that class.");
                    MessageWindow_Add("");
                    goto LAB_009910f8;
                }
            }
            selectedWeaponIndex = index;
            selectedMegatons = selectedWeaponIndex * 0x32 + 0x32;
            cls = -1;
            animFrameRequest = 0;
            if (savedAnim != 0)
                waitFrames(1);      /* was: WaitTOF() */
            Leader_EraseSpeechBubbles(viewedCountry);
            i = 0;
            do {
                spriteFrame[i] = 0;
                i++;
            } while (i < 10);
            i = 5;
            do {
                spriteFrame[i] = -1;
                i++;
            } while (i < 9);
            animFrameRequest = savedAnim;
            setGadgets(NULL, 0);    /* was: RemoveGList(mainWindow, &selectGadgets[27], 0x1c) */
            i = 0;
            do {
                selectGadgets[23 + i].Flags |= GFLG_DISABLED;
                i++;
            } while (i < 5);
            /* was: AddGList(mainWindow, &selectGadgets[27], -1, 0x1c, NULL) */
            setGadgets(&selectGadgets[27], 0x1c);
            viewedCountry = -1;
            Players_DrawHatredNumbers(HUMAN_PLAYER);
            CenterWindow_Close();
            CenterWindow_Open(bigTilesBitMap, 0xc0, 0x1f);
            sprintf(messageBuffer, "%s bomber", BOMBER_NAMES[selectedWeaponIndex]);
            MessageWindow_Add(messageBuffer);
            sprintf(messageBuffer, "%d megaton capacity.", selectedMegatons);
            MessageWindow_Add(messageBuffer);
            weaponSceneState = 0;
            spriteFrame[3] = 1;                     /* bomber scene on */
            pendingAction = ACTION_DEPLOY_BOMBER;
            if (players[HUMAN_PLAYER].action != ACTION_DEPLOY_BOMBER
                && players[HUMAN_PLAYER].action != ACTION_DEPLOY_MISSILE)
                MessageWindow_Add("");
            if (players[HUMAN_PLAYER].action == ACTION_DEPLOY_BOMBER)
                MessageWindow_Add("This will junk a bomber");
            if (players[HUMAN_PLAYER].action == ACTION_DEPLOY_MISSILE)
                MessageWindow_Add("This will junk a missile");
            animFrameRequest = 1;
            Leaders_UpdateFaces();
            break;

        case GID_DEFENSE:                           /* 'l' gadSize 0 = type 1 if in stock else 0, 1..2 = type */
            if (players[HUMAN_PLAYER].defenses[0] == 0 && players[HUMAN_PLAYER].defenses[1] == 0) {
                MessageWindow_Add("Your arsenal contains");
                MessageWindow_Add("no defensive weaponry");
                MessageWindow_Add("at this time.");
                goto LAB_009910f8;
            }
            if (gadSize == 0) {
                index = 0 < players[HUMAN_PLAYER].defenses[1];
            } else {
                index = gadSize - 1;
                if (players[HUMAN_PLAYER].defenses[index] == 0) {
                    MessageWindow_Add("Your stockpile contains");
                    MessageWindow_Add("no defensive weaponry.");
                    MessageWindow_Add("of that type.");
                    goto LAB_009910f8;
                }
            }
            selectedWeaponIndex = index;
            cls = -1;
            animFrameRequest = 0;
            if (savedAnim != 0)
                waitFrames(1);      /* was: WaitTOF() */
            Leader_EraseSpeechBubbles(viewedCountry);
            i = 0;
            do {
                spriteFrame[i] = 0;
                i++;
            } while (i < 10);
            i = 5;
            do {
                spriteFrame[i] = -1;
                i++;
            } while (i < 9);
            animFrameRequest = savedAnim;
            setGadgets(NULL, 0);    /* was: RemoveGList(mainWindow, &selectGadgets[27], 0x1c) */
            i = 0;
            do {
                selectGadgets[23 + i].Flags |= GFLG_DISABLED;
                i++;
            } while (i < 5);
            /* was: AddGList(mainWindow, &selectGadgets[27], -1, 0x1c, NULL) */
            setGadgets(&selectGadgets[27], 0x1c);
            viewedCountry = -1;
            Players_DrawHatredNumbers(HUMAN_PLAYER);
            Leaders_UpdateFaces();
            CenterWindow_Close();
            if (lowMemory == 0)
                CenterWindow_Open(bigTilesBitMap, 0, 0x120);
            else
                CenterWindow_Open(bigTilesBitMap, 0x40, 0x60);
            if (lowMemory == 0) {
                spriteFrame[4] = SCENE_DEFENSE;
                weaponSceneState = 0;
            }
            animFrameRequest = 1;
            waitFrames(1);          /* was: WaitTOF() */
            waitFrames(1);          /* was: WaitTOF() */
            animFrameRequest = 0;
            waitFrames(1);          /* was: WaitTOF() */
            pendingAction = ACTION_DEPLOY_DEFENSE;
            sprintf(messageBuffer, "%s system", DEFENCE_NAMES[selectedWeaponIndex]);
            MessageWindow_Add(messageBuffer);
            MessageWindow_Add("ready for action.");
            MessageWindow_Add("");
            animFrameRequest = 1;
            players[HUMAN_PLAYER].actionAmount = selectedWeaponIndex;
            break;
        }
    }

    /* 'a'..'d' opponent face: cycle the human's mood toward it (2, 1, 0, -1, -2, 2, ...) with a click tone */
    if (cls == IDCMP_GADGETDOWN && (face = gadget->GadgetID - GID_FACE0, -1 < face) && face < 4) {
        players[HUMAN_PLAYER].mood[face]--;
        if (players[HUMAN_PLAYER].mood[face] < -2)
            players[HUMAN_PLAYER].mood[face] = 2;
        if (Player_CountLivingCities(face) != 0) {
            Players_DrawFaceIcons(HUMAN_PLAYER);
            Synth_PlayClick(MOOD_TONE_PITCH[players[HUMAN_PLAYER].mood[face] + 2]);
        }
        cls = -1;
        mouseY = face;                              /* dead store */
    }

    /* '0'..'4' a city on the viewed opponent's map: target it and put the crosshair on it */
    if (cls == IDCMP_GADGETDOWN) {
        if (displayedCountry == HUMAN_PLAYER) {
            MessageWindow_Add("You may not target");
            MessageWindow_Add("your own country!");
            MessageWindow_Add("");
            goto LAB_009910f8;
        }
        if (pendingAction == ACTION_PROPAGANDA) {
            cls = -1;
            MessageWindow_Add("");
            sprintf(messageBuffer, "%s targeted", playerNames[displayedCountry]);
            MessageWindow_Add(messageBuffer);
            sprintf(messageBuffer, "for propaganada.");
            MessageWindow_Add(messageBuffer);
            if (players[HUMAN_PLAYER].action != ACTION_DEPLOY_BOMBER
                && players[HUMAN_PLAYER].action != ACTION_DEPLOY_MISSILE)
                MessageWindow_Add("");
            if (players[HUMAN_PLAYER].action == ACTION_DEPLOY_BOMBER)
                MessageWindow_Add("This will junk a bomber");
            if (players[HUMAN_PLAYER].action == ACTION_DEPLOY_MISSILE)
                MessageWindow_Add("This will junk a missile");
            selectedWeaponIndex = rand() % 4;
            selectedMegatons = Weapon_Megatons(selectedWeaponIndex);
            rand();
            players[HUMAN_PLAYER].actionAmount = rand() % 10 + 1;
            if (viewedCountry == -1) {              /* unreachable: the city gadgets are disabled then */
                forcedView = targetCountry;
                cls = IDCMP_MOUSEBUTTONS;
                code = SELECTDOWN;
            }
        }
        savedAnim = animFrameRequest;
        if (spriteFrame[0] != 0) {                  /* a crosshair is shown: restore what is under it */
            animFrameRequest = 0;
            if (savedAnim != 0)
                waitFrames(1);      /* was: WaitTOF() */
            /* was: OwnBlitter() */
            Blit_RestoreRect32x16((crossX >> 3) + crossY * 0x28, 0);
            /* was: DisownBlitter() */
        }
        crossX = gadget->LeftEdge;
        crossY = gadget->TopEdge;
        targetCountry = viewedCountry;
        animFrameRequest = 0;
        if (savedAnim != 0)
            waitFrames(1);          /* was: WaitTOF() */
        /* was: OwnBlitter() */
        Blit_SaveRect32x16((crossX >> 3) + crossY * 0x28, 0);
        /* was: DisownBlitter() */
        players[HUMAN_PLAYER].actionTargetPlayer = displayedCountry;
        spritePrevScreenOffset[0] = (crossX >> 3) + crossY * 0x28;
        spriteFrame[0] = 0xe3;
        spriteLastFrame[0] = 1;
        spriteFrameTimer[0] = 1;
        animFrameRequest = 1;
        players[HUMAN_PLAYER].actionTargetCity = gadget->GadgetID - GID_CITY0;
        spritePrevShift[0] = crossX;
    }

    /* a left click (or a synthesised one with forcedView set): the four corners of the window select opponents
       0 (top left), 1 (bottom left), 2 (top right) and 3 (bottom right); clicking the country already shown
       returns to the own map. From here mouseY holds the new view. */
    if (cls == IDCMP_MOUSEBUTTONS && code == SELECTDOWN) {
        if (forcedView == -1) {
            if ((0x44 < mouseX || (0x2b < mouseY && mouseY < 0x95))
                && (mouseX < 0xfb || (0x2b < mouseY && mouseY < 0x95)))
                goto LAB_009910f8;
            if (mouseX < 0x45)
                mouseY = 0x94 < mouseY;
            else
                mouseY = (0x94 < mouseY) + 2;
        } else {
            mouseY = forcedView;
        }
        Leader_EraseSpeechBubbles(forcedView);
        savedAnim = animFrameRequest;
        forcedView = -1;
        if (viewedCountry == mouseY)
            mouseY = HUMAN_PLAYER;
        if (viewedCountry != mouseY) {
            animFrameRequest = 0;
            if (savedAnim != 0)
                waitFrames(1);      /* was: WaitTOF() */
            i = 0;
            do {
                spriteFrame[i] = 0;
                i++;
            } while (i < 10);
            i = 5;
            do {
                spriteFrame[i] = -1;
                i++;
            } while (i < 9);
            displayedCountry = mouseY;
            waitFrames(1);          /* was: WaitTOF() */
            waitFrames(1);          /* was: WaitTOF() */
            waitFrames(1);          /* was: WaitTOF() */
            /* was: OwnBlitter() */
            /* ORIGINAL BUG (no effect): the "erase the old sprites" loop reuses its counter for the inner 5..8
               loop, so it only looks at slot 0, which was just cleared. */
            i = 0;
            do {
                if (spriteFrame[i] != 0) {
                    Blit_RestoreRect32x16(spritePrevScreenOffset[i], i);
                    spriteFrame[i] = 0;
                }
                /* was: DisownBlitter() */
                i = 5;
                do {
                    spriteFrame[i] = -1;
                    i++;
                } while (i < 9);
                i++;
            } while (i < 10);
            setGadgets(NULL, 0);    /* was: RemoveGList(mainWindow, &selectGadgets[27], 0x1c) */
            i = 0;
            do {
                selectGadgets[23 + i].Flags &= 0xfeff;  /* ~GFLG_DISABLED */
                i++;
            } while (i < 5);
            CenterWindow_Close();
            CenterWindow_Open(backgroundBitMap, ZOOM_ORIGIN_X[mouseY], ZOOM_ORIGIN_Y[mouseY]);
            viewedCountry = mouseY;
            City_DrawZoomedIcons(mouseY);
            if (Player_CountLivingCities(mouseY) != 0)
                /* ORIGINAL BUG: for the human (4) this reads leaderQuipSeed[4], the never-written word 0x9a86b6
                   after the array (0). */
                Leader_SayEventLine(mouseY, mouseY < 4 ? leaderQuipSeed[mouseY] : 0);
            if (mouseY == HUMAN_PLAYER) {
                i = 0;
                do {
                    j = players[HUMAN_PLAYER].cityX[i] - ZOOM_ORIGIN_X[HUMAN_PLAYER] + 0x76;
                    labelY = players[HUMAN_PLAYER].cityY[i] - ZOOM_ORIGIN_Y[HUMAN_PLAYER] + 0x46;
                    if (0xc6 < j)
                        j = players[HUMAN_PLAYER].cityX[i] - ZOOM_ORIGIN_X[HUMAN_PLAYER] + 0x5a;
                    sprintf(messageBuffer, "%d", players[HUMAN_PLAYER].cityPopulation[i]);
                    if (players[HUMAN_PLAYER].cityPopulation[i] != 0) {
                        penMoveTo(mainRastPort, j - 1, labelY + 1);
                        mainRastPort->fgPen = 0;            /* was: SetAPen(mainRastPort, 0) */
                        /* was: Forbid() */
                        drawText(mainRastPort, messageBuffer, strlen(messageBuffer));
                        penMoveTo(mainRastPort, j, labelY);
                        mainRastPort->fgPen = 0x1f;         /* was: SetAPen(mainRastPort, 0x1f) */
                        drawText(mainRastPort, messageBuffer, strlen(messageBuffer));
                        /* was: Permit() */
                    }
                    i++;
                } while (i < 5);
            }
            CenterWindow_StartActionAnim(mouseY);
            Leaders_UpdateFaces();
            if (mouseY == players[HUMAN_PLAYER].actionTargetPlayer) {
                /* the targeted city is on this map: redraw the crosshair */
                if (animFrameRequest != 0)
                    animFrameRequest = 0;
                waitFrames(1);      /* was: WaitTOF() */
                waitFrames(1);      /* was: WaitTOF() */
                waitFrames(1);      /* was: WaitTOF() */
                crossX = players[players[HUMAN_PLAYER].actionTargetPlayer].cityX[players[HUMAN_PLAYER].actionTargetCity]
                         - ZOOM_ORIGIN_X[mouseY] + ZOOM_VIEW_X;
                crossY = players[players[HUMAN_PLAYER].actionTargetPlayer].cityY[players[HUMAN_PLAYER].actionTargetCity]
                         - ZOOM_ORIGIN_Y[mouseY] + ZOOM_VIEW_Y;
                /* was: OwnBlitter() */
                Blit_SaveRect32x16((crossX >> 3) + crossY * 0x28, 0);
                /* was: DisownBlitter() */
                spritePrevScreenOffset[0] = (crossX >> 3) + crossY * 0x28;
                spriteFrame[0] = 0xe2;
                spriteLastFrame[0] = 1;
                spriteFrameTimer[0] = 1;
                animFrameRequest = 1;
                spritePrevShift[0] = crossX;
            }
            /* the five city gadgets on the new country's cities */
            i = 0;
            do {
                selectGadgets[23 + i].TopEdge = players[mouseY].cityY[i] - ZOOM_ORIGIN_Y[mouseY] + ZOOM_VIEW_Y;
                selectGadgets[23 + i].LeftEdge = players[mouseY].cityX[i] - ZOOM_ORIGIN_X[mouseY] + ZOOM_VIEW_X;
                if (players[mouseY].cityPopulation[i] == 0) {
                    selectGadgets[23 + i].Width = 0;
                    selectGadgets[23 + i].Height = 0;
                } else {
                    selectGadgets[23 + i].Width = 0x10;
                    selectGadgets[23 + i].Height = 0x10;
                }
                i++;
            } while (i < 5);
            /* was: AddGList(mainWindow, &selectGadgets[27], -1, 0x1c, NULL) */
            setGadgets(&selectGadgets[27], 0x1c);
            Players_DrawHatredNumbers(mouseY);
            animFrameRequest = 1;
        }
    }
    goto LAB_009910f8;

LAB_009929e0:
    /* close the select screen */
    CenterWindow_Close();
    setGadgets(NULL, 0);            /* was: RemoveGList(mainWindow, &selectGadgets[27], 0x1c) */
    i = 0;
    do {
        selectGadgets[23 + i].Flags &= 0xfeff;      /* ~GFLG_DISABLED */
        i++;
    } while (i < 5);
    animFrameRequest = 0;
    waitFrames(1);                  /* was: WaitTOF() */
    Anim_RemoveInterrupt();
    waitFrames(1);                  /* was: WaitTOF() */
    i = 0;
    do {
        spriteFrame[i] = 0;
        i++;
    } while (i < 10);
    i = 5;
    do {
        spriteFrame[i] = -1;
        i++;
    } while (i < 9);
    waitFrames(1);                  /* was: WaitTOF() */
    /* was: CopyMemQuick(backgroundPlaneMem[p], displayBitMap->Planes[p], 8000) for p = 0..4 */
    blit(backgroundPlaneMem, 0, 0, displayBitMap, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, NULL);
    if (copyProtectionPassed == 0)
        City_DrawAllIcons();

    /* junking penalties (building twice in a row, abandoning a deployed missile or bomber): every computer
       player hates the human more and every computer player, itself included, less.
       ORIGINAL BUG: the clamps test 0x4df8 / -0x4df7 instead of 0x7fff - 0x3332, so values in 0x4cce..0x4df7
       (and -0x4df7..-0x4cce) overflow the short and wrap to the opposite sign. */
    if (pendingAction == ACTION_BUILD && players[HUMAN_PLAYER].action == ACTION_BUILD) {
        i = 0;
        do {
            if (players[i].hatred[HUMAN_PLAYER] < 0x4df8)
                players[i].hatred[HUMAN_PLAYER] += 0x3332;
            else
                players[i].hatred[HUMAN_PLAYER] = 0x7fff;
            j = 0;
            do {
                if (players[i].hatred[j] < -0x4df7)
                    players[i].hatred[j] = -0x7fff;
                else
                    players[i].hatred[j] -= 0x3332;
                j++;
            } while (j < 4);
            i++;
        } while (i < 4);
    }
    if (players[HUMAN_PLAYER].action == ACTION_DEPLOY_MISSILE && pendingAction != ACTION_MISSILE_STRIKE) {
        i = 0;
        do {
            if (players[i].hatred[HUMAN_PLAYER] < 0x4df8)
                players[i].hatred[HUMAN_PLAYER] += 0x3332;
            else
                players[i].hatred[HUMAN_PLAYER] = 0x7fff;
            j = 0;
            do {
                if (players[i].hatred[j] < -0x4df7)
                    players[i].hatred[j] = -0x7fff;
                else
                    players[i].hatred[j] -= 0x3332;
                j++;
            } while (j < 4);
            i++;
        } while (i < 4);
    }
    if (players[HUMAN_PLAYER].action == ACTION_DEPLOY_BOMBER && pendingAction != ACTION_BOMBER_STRIKE) {
        i = 0;
        do {
            if (players[i].hatred[HUMAN_PLAYER] < 0x4df8)
                players[i].hatred[HUMAN_PLAYER] += 0x3332;
            else
                players[i].hatred[HUMAN_PLAYER] = 0x7fff;
            j = 0;
            do {
                if (players[i].hatred[j] < -0x4df7)
                    players[i].hatred[j] = -0x7fff;
                else
                    players[i].hatred[j] -= 0x3332;
                j++;
            } while (j < 4);
            i++;
        } while (i < 4);
    }

    /* commit the action and take the weapon out of stock */
    /* ORIGINAL BUG: the four decrements index the stock arrays with selectedWeaponIndex unchecked. A later click
       can change it without changing the pending action (a 'w' click sets it to -1..3 before its checks fail),
       so it can run past an array. The arrays lie back to back in the Player structure (missiles 0x5e,
       warheads 0x66, bombers 0x6e, defenses 0x72, then actionAmount 0x76, totalPopulation 0x78): the port spells
       the neighbouring field out instead of indexing out of bounds. */
    players[HUMAN_PLAYER].action = pendingAction;
    if (pendingAction == ACTION_DEPLOY_DEFENSE) {   /* 0x992d72: defenses (0x9a7ee4) + index * 2 */
        if (selectedWeaponIndex == -1)
            players[HUMAN_PLAYER].bombers[1]--;             /* defenses[-1] */
        else if (selectedWeaponIndex == 2)
            players[HUMAN_PLAYER].actionAmount--;           /* defenses[2] */
        else if (selectedWeaponIndex == 3)
            players[HUMAN_PLAYER].totalPopulation--;        /* defenses[3] */
        else
            players[HUMAN_PLAYER].defenses[selectedWeaponIndex]--;
    }
    if (players[HUMAN_PLAYER].action == ACTION_DEPLOY_BOMBER) {     /* 0x992d8a: bombers (0x9a7ee0) + index * 2 */
        if (selectedWeaponIndex == -1)
            players[HUMAN_PLAYER].warheads[3]--;            /* bombers[-1] */
        else if (selectedWeaponIndex >= 2)
            players[HUMAN_PLAYER].defenses[selectedWeaponIndex - 2]--;      /* bombers[2..3] */
        else
            players[HUMAN_PLAYER].bombers[selectedWeaponIndex]--;
        deliveryMegatonsLeft = selectedMegatons;
    }
    if (players[HUMAN_PLAYER].action == ACTION_DEPLOY_MISSILE) {
        /* ORIGINAL BUG: the phantom missile (see 'm'): with selectedWeaponIndex -1 this decrements missiles[-1],
           the word at Player + 0x5c, the last two bytes of pad_4a (the structure keeps the original layout;
           nothing reads them). The port spells the out-of-bounds word out (big-endian, as on the 68000). */
        if (selectedWeaponIndex == -1) {
            index = ((players[HUMAN_PLAYER].pad_4a[18] & 0xff) << 8 | (players[HUMAN_PLAYER].pad_4a[19] & 0xff)) - 1;
            players[HUMAN_PLAYER].pad_4a[18] = (char)(index >> 8);
            players[HUMAN_PLAYER].pad_4a[19] = (char)index;
        } else
            players[HUMAN_PLAYER].missiles[selectedWeaponIndex]--;
        deliveryMegatonsLeft = selectedMegatons;
    }
    if (players[HUMAN_PLAYER].action == ACTION_BOMBER_STRIKE || players[HUMAN_PLAYER].action == ACTION_MISSILE_STRIKE) {
        if (selectedWeaponIndex == -1)                      /* 0x992dce: warheads (0x9a7ed8) + index * 2 */
            players[HUMAN_PLAYER].missiles[3]--;            /* warheads[-1] */
        else
            players[HUMAN_PLAYER].warheads[selectedWeaponIndex]--;
        deliveryMegatonsLeft -= selectedMegatons;
    }
    return returnCode;
}
