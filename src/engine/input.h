/*
 * input.h: mouse, keyboard and gadgets.
 * Pointer coordinates are screen pixels (320x200). Events are queued in order:
 *   EV_DOWN / EV_UP   button, x, y      (IDCMP_MOUSEBUTTONS SELECTDOWN/UP, MENUDOWN/UP)
 *   EV_GADGETDOWN     gadget, x, y      (IDCMP_GADGETDOWN; IAddress = the gadget)
 *   EV_KEY            key               (IDCMP_VANILLAKEY: '\r', '\b', 0x1b, '\t', 0x7f or the character)
 *   EV_MENUPICK       code              (IDCMP_MENUPICK; packed menu | item << 5 | sub << 11, or MENUNULL)
 * A left press inside an attached, enabled gadget is reported as EV_GADGETDOWN for the first gadget of the chain
 * containing the point, and its release is swallowed (Intuition, GADGIMMEDIATE boolean gadgets).
 */
#ifndef NW_INPUT_H
#define NW_INPUT_H

/** The Intuition Gadget fields the game uses, in the generated initializer order (see globals.c). */
struct Gadget {
    struct Gadget *NextGadget;
    short LeftEdge, TopEdge, Width, Height;
    unsigned short Flags, Activation, GadgetType;
    unsigned short GadgetID;
    long UserData;
};

#define GFLG_DISABLED 0x0100

typedef struct Mouse {
    short x, y;
    char left, right;
} Mouse;
extern Mouse mouse;

enum { EV_NONE, EV_DOWN, EV_UP, EV_GADGETDOWN, EV_KEY, EV_MENUPICK };
enum { BUTTON_LEFT, BUTTON_RIGHT };

typedef struct InputEvent {
    short type;
    short button;               /* EV_DOWN / EV_UP */
    short x, y;
    struct Gadget *gadget;      /* EV_GADGETDOWN */
    char key;                   /* EV_KEY */
    unsigned short code;        /* EV_MENUPICK */
} InputEvent;

/**
 * Attach the window's gadgets (was: AddGList(win, first, pos, count) / RemoveGList): count gadgets following the
 * NextGadget chain from first (count < 0: up to the NULL link). setGadgets(NULL, 0) removes all.
 */
void setGadgets(struct Gadget *first, int count);
/** First attached enabled gadget containing (x, y), or NULL. */
struct Gadget *hitGadget(int x, int y);

/** Take the oldest event; returns 0 (and ev->type = EV_NONE) if the queue is empty (was: GetMsg(win->UserPort)). */
int nextEvent(InputEvent *ev);
void pushEvent(const InputEvent *ev);
void clearEvents(void);

/** Engine internal: move the raw platform events into the queue / mouse state (called at every tick). */
void pollInput(void);

#endif
