/*
 * files.c: the game's files, in the assets folder.
 *
 * Amiga paths are mapped: "Nuclear War 1:", "Nuclear War 2:" (the two game disks) and "Nuclear War:" are the
 * assets folder, "fonts:" is assets/fonts/. Names are case-insensitive like AmigaDOS: every path component is
 * looked up in its directory without regard to case. "Nuclear Key Disk:" always exists (the key disk is in).
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "files.h"
#include "../platform/platform.h"

#define PATH_SIZE 1024

/** Case-insensitive prefix test; returns the length of prefix if str starts with it, else 0. */
static int hasPrefix(const char *str, const char *prefix)
{
    int n = 0;

    while (prefix[n]) {
        if (tolower((unsigned char)str[n]) != tolower((unsigned char)prefix[n])) return 0;
        n++;
    }
    return n;
}

void assetPath(const char *path, char *buf, int bufSize)
{
    static const char *const VOLUMES[] = { "nuclear war 1:", "nuclear war 2:", "nuclear war:" };
    const char *p = path;
    int i, n, out = 0;

    for (i = 0; i < 3; i++) {
        if ((n = hasPrefix(p, VOLUMES[i])) != 0) {
            p += n;
            break;
        }
    }
    if ((n = hasPrefix(p, "fonts:")) != 0) {
        p += n;
        if (out < bufSize - 1) buf[out++] = 'f';
        if (out < bufSize - 1) buf[out++] = 'o';
        if (out < bufSize - 1) buf[out++] = 'n';
        if (out < bufSize - 1) buf[out++] = 't';
        if (out < bufSize - 1) buf[out++] = 's';
        if (out < bufSize - 1) buf[out++] = '/';
    }
    if (out == 0)
        while (*p == '/') p++;
    for (; *p && out < bufSize - 1; p++) buf[out++] = (char)(*p == '\\' ? '/' : tolower((unsigned char)*p));
    if (bufSize > 0) buf[out] = 0;
}

/**
 * The file system path of an Amiga path: each component of the asset path matched case-insensitively in its
 * directory. Returns 1 if every component exists (the last one as found, or as given when it does not exist).
 */
static int resolvePath(const char *path, char *full, int fullSize)
{
    char rel[PATH_SIZE], component[PATH_SIZE], actual[PATH_SIZE];
    const char *p, *slash;
    int found = 1;
    size_t len;

    assetPath(path, rel, sizeof rel);
    snprintf(full, (size_t)fullSize, "%s", platformAssetDir());
    for (p = rel; *p; p = slash ? slash + 1 : p + strlen(p)) {
        slash = strchr(p, '/');
        len = slash ? (size_t)(slash - p) : strlen(p);
        if (len == 0) continue;
        if (len >= sizeof component) len = sizeof component - 1;
        memcpy(component, p, len);
        component[len] = 0;
        if (found && platformMatchName(full, component, actual, sizeof actual)) {
            strncat(full, actual, (size_t)fullSize - strlen(full) - 1);
        } else {
            found = 0;
            strncat(full, component, (size_t)fullSize - strlen(full) - 1);
        }
        if (slash) strncat(full, "/", (size_t)fullSize - strlen(full) - 1);
    }
    return found;
}

unsigned char *readFile(const char *path, long *size)
{
    char full[PATH_SIZE];
    FILE *f;
    long n;
    unsigned char *bytes;

    if (size) *size = 0;
    if (!resolvePath(path, full, sizeof full)) return NULL;
    f = fopen(full, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0 || (n = ftell(f)) < 0 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return NULL;
    }
    bytes = malloc((size_t)n + 1);
    if (!bytes || fread(bytes, 1, (size_t)n, f) != (size_t)n) {
        free(bytes);
        fclose(f);
        return NULL;
    }
    fclose(f);
    bytes[n] = 0;
    if (size) *size = n;
    return bytes;
}

int fileExists(const char *path)
{
    char full[PATH_SIZE];
    FILE *f;

    if (hasPrefix(path, "nuclear key disk:")) return 1;     /* the key disk is always "inserted" */
    if (!resolvePath(path, full, sizeof full)) return 0;
    f = fopen(full, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

int writeFile(const char *path, const unsigned char *bytes, long size)
{
    char full[PATH_SIZE];
    FILE *f;
    int ok;

    resolvePath(path, full, sizeof full);
    f = fopen(full, "wb");
    if (!f) return 0;
    ok = size <= 0 || fwrite(bytes, 1, (size_t)size, f) == (size_t)size;
    if (fclose(f) != 0) ok = 0;
    return ok;
}
