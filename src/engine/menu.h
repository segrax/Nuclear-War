/*
 * menu.h: the Intuition menu strip of the game window (MENU_GAME), drawn as a screen overlay.
 * While the right button is held the bar is shown, the menu under the pointer drops down and the item under the
 * pointer is highlighted (HIGHCOMP); the release pushes EV_MENUPICK with Intuition's packed code (MENUNULL if no
 * item), unless the game cancelled with cancelMenu() (its MENUVERIFY reply). The right press itself is also an
 * EV_DOWN (MENUDOWN). Strings, positions and pens are the NewMenu/MenuItem/IntuiText data of the binary.
 */
#ifndef NW_MENU_H
#define NW_MENU_H

#define MENUENABLED 0x0001
#define ITEMTEXT    0x0002
#define ITEMENABLED 0x0010
#define HIGHCOMP    0x0040
#define NOSUB       31
#define MENUNULL    0xffff

/** Intuition's im->Code unpacking (MENUNUM / ITEMNUM / SUBNUM). */
#define MENUNUM(code) ((code) & 0x1f)
#define ITEMNUM(code) (((code) >> 5) & 0x3f)
#define SUBNUM(code)  (((code) >> 11) & 0x1f)

/** was: SetMenuStrip(mainWindow, &MENU_GAME) */
void installMenuStrip(void);
/** was: ClearMenuStrip(mainWindow). Closes an open menu without a pick. */
void clearMenuStrip(void);
/** The game's MENUVERIFY reply MENUCANCEL: close the menus, no EV_MENUPICK. */
void cancelMenu(void);
int menuOpen(void);

/** Engine internal: per-tick tracking; pushes EV_MENUPICK. */
void menuPoll(void);
/** Engine internal: registers the overlay; loads the screen font. */
void menuInit(void);
/** Engine internal (pollInput): a raw right press (down 1) / release (down 0), latched so a click shorter than a
 *  tick still opens and closes a menu operation. */
void menuRightButton(int down);

#endif
