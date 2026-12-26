/*
 * input.c: mouse, keyboard and gadgets (the window's IDCMP messages).
 *
 * At every tick pollInput() takes the raw platform events: the pointer position and button state go to `mouse`,
 * the presses, releases and keys become queued InputEvents in order. Gadgets: a left press inside an attached,
 * enabled gadget is reported as EV_GADGETDOWN for the first gadget of the chain that contains the point and its
 * release is swallowed, as Intuition does for GADGIMMEDIATE boolean gadgets; other presses are EV_DOWN / EV_UP.
 */
#include <stdlib.h>
#include <string.h>

#include "input.h"
#include "menu.h"
#include "screen.h"
#include "../platform/platform.h"

#define QUEUE_SIZE 512

Mouse mouse;

static InputEvent queue[QUEUE_SIZE];
static int queueHead, queueCount;
static struct Gadget *gadgetFirst;     /* the attached chain (was: the window's gadget list) */
static int gadgetCount;
static int gadgetPressed;               /* the left press went to a gadget: its release is swallowed */

void setGadgets(struct Gadget *first, int count)
{
    gadgetFirst = first;
    gadgetCount = first ? count : 0;
}

struct Gadget *hitGadget(int x, int y)
{
    struct Gadget *g;
    int n;

    for (g = gadgetFirst, n = 0; g && (gadgetCount < 0 || n < gadgetCount); g = g->NextGadget, n++) {
        if (g->Flags & GFLG_DISABLED) continue;         /* Intuition ignores disabled gadgets */
        if (x >= g->LeftEdge && x < g->LeftEdge + g->Width && y >= g->TopEdge && y < g->TopEdge + g->Height)
            return g;
    }
    return NULL;
}

int nextEvent(InputEvent *ev)
{
    if (queueCount == 0) {
        memset(ev, 0, sizeof *ev);
        ev->type = EV_NONE;
        return 0;
    }
    *ev = queue[queueHead];
    queueHead = (queueHead + 1) % QUEUE_SIZE;
    queueCount--;
    return 1;
}

void pushEvent(const InputEvent *ev)
{
    if (queueCount == QUEUE_SIZE) return;               /* the game has not read its messages for a long time */
    queue[(queueHead + queueCount) % QUEUE_SIZE] = *ev;
    queueCount++;
}

void clearEvents(void)
{
    queueHead = 0;
    queueCount = 0;
}

static void setPointer(int x, int y)
{
    mouse.x = (short)(x < 0 ? 0 : x > SCREEN_WIDTH - 1 ? SCREEN_WIDTH - 1 : x);
    mouse.y = (short)(y < 0 ? 0 : y > SCREEN_HEIGHT - 1 ? SCREEN_HEIGHT - 1 : y);
}

void pollInput(void)
{
    PlatformEvent pe;
    InputEvent ev;
    struct Gadget *gadget;

    while (platformPollEvent(&pe)) {
        memset(&ev, 0, sizeof ev);
        switch (pe.type) {
        case PEV_MOUSE_MOVE:
            setPointer(pe.x, pe.y);
            break;
        case PEV_BUTTON_DOWN:
            setPointer(pe.x, pe.y);
            if (pe.button == BUTTON_RIGHT) {
                mouse.right = 1;
                menuRightButton(1);
                gadget = NULL;
            } else {
                mouse.left = 1;
                gadget = hitGadget(mouse.x, mouse.y);
            }
            ev.x = mouse.x;
            ev.y = mouse.y;
            if (gadget) {
                gadgetPressed = 1;
                ev.type = EV_GADGETDOWN;
                ev.gadget = gadget;
            } else {
                ev.type = EV_DOWN;
                ev.button = (short)(pe.button == BUTTON_RIGHT ? BUTTON_RIGHT : BUTTON_LEFT);
            }
            pushEvent(&ev);
            break;
        case PEV_BUTTON_UP:
            setPointer(pe.x, pe.y);
            if (pe.button == BUTTON_RIGHT) {
                menuRightButton(0);
                if (!mouse.right) break;
                mouse.right = 0;
            } else {
                if (!mouse.left) break;
                mouse.left = 0;
                if (gadgetPressed) {
                    gadgetPressed = 0;
                    break;
                }
            }
            ev.type = EV_UP;
            ev.button = (short)(pe.button == BUTTON_RIGHT ? BUTTON_RIGHT : BUTTON_LEFT);
            ev.x = mouse.x;
            ev.y = mouse.y;
            pushEvent(&ev);
            break;
        case PEV_KEY:
            ev.type = EV_KEY;
            ev.key = (char)pe.key;
            pushEvent(&ev);
            break;
        case PEV_QUIT:
            exit(0);                /* the window was closed */
        }
    }
}
