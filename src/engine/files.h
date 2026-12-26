/*
 * files.h: the game's files.
 * Amiga paths are mapped: "Nuclear War 1:" / "Nuclear War 2:" / "Nuclear War:" are the assets folder (next to the
 * exe, or the working directory), "fonts:" is assets/fonts/. Names are case-insensitive like AmigaDOS.
 * "Nuclear Key Disk:" always exists. HighScores is written back to the assets folder.
 */
#ifndef NW_FILES_H
#define NW_FILES_H

/** Map an Amiga path to a relative asset path (lower case, '/' separators) in buf. */
void assetPath(const char *path, char *buf, int bufSize);
/** Whole file contents (malloc'ed, caller frees; one extra 0 byte after the end), or NULL if it does not exist. */
unsigned char *readFile(const char *path, long *size);
int fileExists(const char *path);
/** Replace a file (only HighScores is written by the game). Returns 0 on failure. */
int writeFile(const char *path, const unsigned char *bytes, long size);

#endif
