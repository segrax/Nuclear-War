/*
 * menu.c: the Intuition menu strip of the game window (MENU_GAME), drawn as an overlay on the presented frame.
 *
 * The game sees the right press as its normal EV_DOWN (MENUDOWN / MENUVERIFY). While the right button is held the
 * bar is shown; the menu whose title is under the pointer drops down and the item under the pointer is highlighted
 * (HIGHCOMP). The release closes the menus and pushes EV_MENUPICK with Intuition's packed im->Code
 * (menu | item << 5 | sub << 11, sub = NOSUB), or MENUNULL when no item was picked. A pick is pushed for every
 * menu operation unless the game cancelled it with cancelMenu() (its MENUVERIFY reply MENUCANCEL).
 *
 * The strip is attached with installMenuStrip() (was: SetMenuStrip) and detached with clearMenuStrip(). The overlay
 * only draws on the presented copy, so the game's bitmaps are never touched.
 *
 * The data (strings, positions, sizes, flags, pens) are the Menu / MenuItem / IntuiText structures of the binary.
 * The chrome (bar height, title inset, box border) is not in the data: Intuition drew it.
 * UNCERTAIN: bar height 10, title inset 4, a 1-pixel box border in DetailPen; modelled on the 1.3 look.
 */
#include <stddef.h>

#include "menu.h"
#include "input.h"
#include "screen.h"
#include "draw.h"
#include "font.h"
#include "files.h"

/* The parts of the Intuition structures the menus use (NDK field names). */
struct IntuiText {
    unsigned char FrontPen, BackPen, DrawMode;
    short LeftEdge, TopEdge;
    const void *ITextFont;
    const char *IText;
    struct IntuiText *NextText;
};

struct MenuItem {
    struct MenuItem *NextItem;
    short LeftEdge, TopEdge, Width, Height;
    unsigned short Flags;
    long MutualExclude;
    struct IntuiText *ItemFill;
    void *SelectFill;
    char Command;
    struct MenuItem *SubItem;
    unsigned short NextSelect;
};

struct Menu {
    struct Menu *NextMenu;
    short LeftEdge, TopEdge, Width, Height;
    unsigned short Flags;
    const char *MenuName;
    struct MenuItem *FirstItem;
};

/** Intuition's im->Code packing (SHIFTMENU / SHIFTITEM / SHIFTSUB). */
#define MENU_NUM_MASK  0x1f
#define ITEM_NUM_MASK  0x3f
#define ITEM_NUM_SHIFT 5
#define SUB_NUM_SHIFT  11

/** Screen pens (NewScreen DetailPen / BlockPen). */
#define DETAIL_PEN 16
#define BLOCK_PEN  13
/** Item IntuiText pens (all items): FrontPen 16, BackPen 12, JAM2, offset 0,0, ITextFont NULL (the screen font). */
#define ITEM_FRONT_PEN 16
#define ITEM_BACK_PEN  12
#define ITEM_FLAGS (ITEMTEXT | ITEMENABLED | HIGHCOMP)     /* 0x52 */
/** Every title and item is one 8-pixel text line (the height of ld.font 8). */
#define LINE_HEIGHT 8

/* Chrome (UNCERTAIN, see the top). */
#define BAR_HEIGHT  10              /* rows 0..9 */
#define TITLE_INSET 4               /* title text x = menu LeftEdge + 4 */
#define TITLE_TOP   1               /* title text top row */
#define BOX_TOP     BAR_HEIGHT      /* the drop box's border row; the items start one row below */
#define FONT_PATH   "fonts:ld/8"
/** Intuition's COMPLEMENT highlight: XOR with all 5 bitplanes set. */
#define COMPLEMENT_MASK 31

#define ABOUT_LINES 11

#define ITEM_TEXT(text) { ITEM_FRONT_PEN, ITEM_BACK_PEN, JAM2, 0, 0, NULL, text, NULL }
#define ITEM(next, top, width, fill) { next, 0, top, width, LINE_HEIGHT, ITEM_FLAGS, 0, fill, NULL, 0, NULL, 0 }

/* 0x9a605a MENUTEXTS_ABOUT: the IntuiTexts of the About items */
static struct IntuiText MENUTEXTS_ABOUT[ABOUT_LINES] = {
    ITEM_TEXT("---------------------------"),
    ITEM_TEXT("        NUCLEAR WAR        "),
    ITEM_TEXT("---------------------------"),
    ITEM_TEXT("Design  : Eric Hyman       "),
    ITEM_TEXT("          Jon Van Caneghem "),
    ITEM_TEXT("Program : Eric Hyman       "),
    ITEM_TEXT("Graphics: Avril Harrison   "),
    ITEM_TEXT("---------------------------"),
    ITEM_TEXT("Release 1.0  Copyright 1990"),
    ITEM_TEXT(" New World Computing Inc.  "),
    ITEM_TEXT("    All Rights Reserved    "),
};
/* 0x9a6136 MENUTEXT_RESTART */
static struct IntuiText MENUTEXT_RESTART = ITEM_TEXT(" Restart Game");
/* 0x9a614a MENUTEXT_QUIT */
static struct IntuiText MENUTEXT_QUIT = ITEM_TEXT(" Quit        ");

/* 0x9a615e MENUITEMS_ABOUT: 11 items of 162 x 8, one under the other */
static struct MenuItem MENUITEMS_ABOUT[ABOUT_LINES] = {
    ITEM(&MENUITEMS_ABOUT[1], 0 * LINE_HEIGHT, 162, &MENUTEXTS_ABOUT[0]),
    ITEM(&MENUITEMS_ABOUT[2], 1 * LINE_HEIGHT, 162, &MENUTEXTS_ABOUT[1]),
    ITEM(&MENUITEMS_ABOUT[3], 2 * LINE_HEIGHT, 162, &MENUTEXTS_ABOUT[2]),
    ITEM(&MENUITEMS_ABOUT[4], 3 * LINE_HEIGHT, 162, &MENUTEXTS_ABOUT[3]),
    ITEM(&MENUITEMS_ABOUT[5], 4 * LINE_HEIGHT, 162, &MENUTEXTS_ABOUT[4]),
    ITEM(&MENUITEMS_ABOUT[6], 5 * LINE_HEIGHT, 162, &MENUTEXTS_ABOUT[5]),
    ITEM(&MENUITEMS_ABOUT[7], 6 * LINE_HEIGHT, 162, &MENUTEXTS_ABOUT[6]),
    ITEM(&MENUITEMS_ABOUT[8], 7 * LINE_HEIGHT, 162, &MENUTEXTS_ABOUT[7]),
    ITEM(&MENUITEMS_ABOUT[9], 8 * LINE_HEIGHT, 162, &MENUTEXTS_ABOUT[8]),
    ITEM(&MENUITEMS_ABOUT[10], 9 * LINE_HEIGHT, 162, &MENUTEXTS_ABOUT[9]),
    ITEM(NULL, 10 * LINE_HEIGHT, 162, &MENUTEXTS_ABOUT[10]),
};
/* 0x9a62f6 MENUITEM_QUIT */
static struct MenuItem MENUITEM_QUIT = ITEM(NULL, LINE_HEIGHT, 79, &MENUTEXT_QUIT);
/* 0x9a62d4 MENUITEM_RESTART */
static struct MenuItem MENUITEM_RESTART = ITEM(&MENUITEM_QUIT, 0, 79, &MENUTEXT_RESTART);

/* 0x9a633a MENU_ABOUT: menu 1 */
static struct Menu MENU_ABOUT = { NULL, 78, 0, 162, LINE_HEIGHT, MENUENABLED, "About", &MENUITEMS_ABOUT[0] };
/* 0x9a6358 MENU_GAME: menu 0, the first of the strip */
static struct Menu MENU_GAME = { &MENU_ABOUT, 0, 0, 67, LINE_HEIGHT, MENUENABLED, "Game", &MENUITEM_RESTART };

static struct Menu *strip;          /* the attached strip (SetMenuStrip), or NULL */
static int open;                    /* a menu operation is in progress (right button held) */
static int droppedMenu = -1;        /* index of the dropped menu, -1 none */
static int highlightedItem = -1;    /* index of the highlighted item of droppedMenu, -1 none */
static Font *font;                  /* the screen font, ld.font 8 */
static int pressPending, releasePending;    /* a raw right press / release seen since the last poll */
static int initialised;

/** port: closes the menus (nothing dropped, nothing highlighted). */
static void closeMenus(void)
{
    open = 0;
    droppedMenu = -1;
    highlightedItem = -1;
}

void installMenuStrip(void)
{
    strip = &MENU_GAME;
}

void clearMenuStrip(void)
{
    strip = NULL;
    closeMenus();
}

void cancelMenu(void)
{
    closeMenus();
}

int menuOpen(void)
{
    return open;
}

void menuRightButton(int down)
{
    if (down) pressPending = 1;
    else releasePending = 1;
}

static struct Menu *menuAt(int index)
{
    struct Menu *menu = strip;

    while (menu && index-- > 0) menu = menu->NextMenu;
    return menu;
}

/** Screen rectangle of a menu item (inclusive coordinates). */
static void itemRect(const struct Menu *menu, const struct MenuItem *item, int *x0, int *y0, int *x1, int *y1)
{
    *x0 = menu->LeftEdge + item->LeftEdge;
    *y0 = BOX_TOP + 1 + item->TopEdge;
    *x1 = *x0 + item->Width - 1;
    *y1 = *y0 + item->Height - 1;
}

/** Packed im->Code of the current selection. */
static unsigned short pickCode(void)
{
    if (droppedMenu < 0 || highlightedItem < 0) return MENUNULL;
    return (unsigned short)((droppedMenu & MENU_NUM_MASK) | (highlightedItem & ITEM_NUM_MASK) << ITEM_NUM_SHIFT
                            | NOSUB << SUB_NUM_SHIFT);
}

/** Follow the pointer: a title on the bar drops its menu; below the bar, the item under the pointer is selected. */
static void track(void)
{
    int x = mouse.x, y = mouse.y, index, x0, y0, x1, y1;
    struct Menu *menu;
    struct MenuItem *item;

    highlightedItem = -1;
    if (y < BAR_HEIGHT) {
        for (menu = strip, index = 0; menu; menu = menu->NextMenu, index++) {
            if ((menu->Flags & MENUENABLED) && x >= menu->LeftEdge && x < menu->LeftEdge + menu->Width) {
                droppedMenu = index;
                break;
            }
        }
        return;
    }
    if (droppedMenu < 0) return;
    menu = menuAt(droppedMenu);
    for (item = menu->FirstItem, index = 0; item; item = item->NextItem, index++) {
        if (!(item->Flags & ITEMENABLED)) continue;
        itemRect(menu, item, &x0, &y0, &x1, &y1);
        if (x >= x0 && x <= x1 && y >= y0 && y <= y1) {
            highlightedItem = index;
            break;
        }
    }
}

void menuPoll(void)
{
    int press = pressPending || (mouse.right && !open);
    InputEvent ev = { 0 };

    pressPending = 0;
    if (strip == NULL) {
        open = 0;
        releasePending = 0;
        return;
    }
    if (press && !open && (mouse.right || releasePending)) {
        open = 1;
        droppedMenu = -1;
        highlightedItem = -1;
    }
    if (!open) {
        releasePending = 0;
        return;
    }
    track();
    if (releasePending || !mouse.right) {
        releasePending = 0;
        ev.type = EV_MENUPICK;
        ev.code = pickCode();
        closeMenus();
        pushEvent(&ev);
    }
}

/** XOR a rectangle with COMPLEMENT_MASK (complement all 5 planes, Intuition's COMPLEMENT highlight). */
static void complement(Bitmap *bm, int x0, int y0, int x1, int y1)
{
    int x, y;

    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > bm->width - 1) x1 = bm->width - 1;
    if (y1 > bm->height - 1) y1 = bm->height - 1;
    for (y = y0; y <= y1; y++)
        for (x = x0; x <= x1; x++) bm->pixels[y * bm->width + x] ^= COMPLEMENT_MASK;
}

static void drawString(TextPen *pen, const char *s)
{
    int n = 0;

    while (s[n]) n++;
    drawText(pen, s, n);
}

/** The overlay: the bar with the titles and, when a menu is dropped, its box and items. */
static void drawMenus(Bitmap *bm)
{
    TextPen pen = { 0 };
    struct Menu *menu;
    struct MenuItem *item;
    struct IntuiText *text;
    int index, x0, y0, x1, y1, bx0, by0, bx1, by1;

    if (!open || strip == NULL) return;
    pen.bitmap = bm;
    pen.font = font;
    /* The bar with the titles. */
    fillRect(bm, 0, 0, bm->width - 1, BAR_HEIGHT - 1, BLOCK_PEN);
    for (menu = strip, index = 0; menu; menu = menu->NextMenu, index++) {
        if (font) {
            pen.fgPen = DETAIL_PEN;
            pen.bgPen = BLOCK_PEN;
            pen.drawMode = JAM2;
            penMoveTo(&pen, (short)(menu->LeftEdge + TITLE_INSET), (short)(TITLE_TOP + font->baseline));
            drawString(&pen, menu->MenuName);
        }
        if (index == droppedMenu) complement(bm, menu->LeftEdge, 0, menu->LeftEdge + menu->Width - 1, BAR_HEIGHT - 1);
    }
    if (droppedMenu < 0) return;
    /* The dropped menu: box, item texts, the highlighted item. */
    menu = menuAt(droppedMenu);
    bx0 = by0 = 0x7fff;
    bx1 = by1 = -0x7fff;                /* the union of the item rectangles */
    for (item = menu->FirstItem; item; item = item->NextItem) {
        itemRect(menu, item, &x0, &y0, &x1, &y1);
        if (x0 < bx0) bx0 = x0;
        if (y0 < by0) by0 = y0;
        if (x1 > bx1) bx1 = x1;
        if (y1 > by1) by1 = y1;
    }
    fillRect(bm, bx0 - 1, by0 - 1, bx1 + 1, by1 + 1, DETAIL_PEN);
    fillRect(bm, bx0, by0, bx1, by1, BLOCK_PEN);
    for (item = menu->FirstItem, index = 0; item; item = item->NextItem, index++) {
        itemRect(menu, item, &x0, &y0, &x1, &y1);
        text = item->ItemFill;
        if (font) {
            pen.fgPen = text->FrontPen;
            pen.bgPen = text->BackPen;
            pen.drawMode = text->DrawMode;
            penMoveTo(&pen, (short)(x0 + text->LeftEdge), (short)(y0 + text->TopEdge + font->baseline));
            drawString(&pen, text->IText);
        }
        if (index == highlightedItem && (item->Flags & HIGHCOMP)) complement(bm, x0, y0, x1, y1);
    }
}

void menuInit(void)
{
    unsigned char *bytes;
    long size;

    if (initialised) return;
    initialised = 1;
    bytes = readFile(FONT_PATH, &size);
    if (bytes) font = loadFont(bytes, size);       /* the font may point into the file bytes: they are kept */
    addOverlay(drawMenus);
}
