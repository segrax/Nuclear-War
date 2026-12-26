/*
 * main.c: start-up. Parse the options, open the platform (window, audio), then run the intro program and the game
 * on the game thread, as the intro's Execute() of "quick nuclear war" did on the Amiga.
 *
 * Options (tests):
 *   --seed N          random seed: randSeed for the intro, and the clock (micros = N) the game seeds srand from
 *   --turbo N         N fields per real field
 *   --frames N        quit after N fields
 *   --hidden          no window and no audio output (the frames are still produced for --shots)
 *   --deterministic   ticks run only in the waits, never from wall time (frame-exact repeatable runs)
 *   --script LIST     comma-separated steps at given field numbers:
 *                       F:x:y            left click at x,y (press at field F, release CLICK_FIELDS later)
 *                       F:x:y:x2:y2      press at x,y, move to x2,y2 the next field, release there
 *                       F:Rx:y... or RF:x:y...   the same with the right button (the menu)
 *                       F:Kc or KF:c     a key: a character, or enter, esc, bs, tab, del, space, comma, colon, 0xNN
 *   --shots DIR       a PNG of the screen at each script step (DIR/shot_<F>.png) and at the end (DIR/shot_end.png)
 *   --hashes FILE     a line "<F> <hash>" per field: FNV-1a of the screen (0xRRGGBB pixels) at the start of the tick
 *   --shot-from F     with --shots: also a PNG at every field from F on (DIR/f_<F>.png), up to --shot-to T
 *   --scale N, --fullscreen   initial window size (320x240 per unit) / start in full screen
 *
 * Play option:
 *   --original-bugs   keep the original's state-corrupting bugs that the port fixes (FIXED BUG in the source),
 *                     e.g. a rejected warhead click that later decrements the wrong stock; the default fixes them
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#endif

#include "platform/platform.h"
#include "engine/engine.h"
#include "engine/png.h"
#include "intro/intro.h"
#include "game/core.h"
#include "game/globals.h"

#define MAX_STEPS 16384
#define CLICK_FIELDS 3          /* a scripted click is held this many fields */
#define PATH_SIZE 1024

enum { STEP_LEFT, STEP_RIGHT, STEP_KEY };

typedef struct ScriptStep {
    long frame;
    int kind;
    int x, y, x2, y2;
    int key;
} ScriptStep;

static int mainArgc;
static char **mainArgv;
static int seedGiven;
static unsigned long seedValue;
static int turboFactor = 1;
static long maxFrames;
static const char *shotsDir;
static FILE *hashFile;
static long shotFrom = -1, shotTo = -1;
static ScriptStep steps[MAX_STEPS];
static int stepCount;
static int endShotWritten;

static uint32_t shotRgb[SCREEN_WIDTH * SCREEN_HEIGHT];

static void usage(void)
{
    fprintf(stderr, "usage: nuclear-war [--seed N] [--turbo N] [--frames N] [--hidden] [--script LIST] [--shots DIR]"
                    " [--scale N] [--fullscreen] [--original-bugs]\n");
    exit(2);
}

/** A key of a K step. */
static int parseKey(const char *s)
{
    static const struct { const char *name; int key; } NAMES[] = {
        { "enter", '\r' }, { "return", '\r' }, { "esc", 0x1b }, { "bs", '\b' }, { "backspace", '\b' },
        { "tab", '\t' }, { "del", 0x7f }, { "space", ' ' }, { "comma", ',' }, { "colon", ':' },
    };
    size_t i;

    if (s[0] && !s[1]) return (unsigned char)s[0];
    for (i = 0; i < sizeof NAMES / sizeof NAMES[0]; i++)
        if (strcmp(s, NAMES[i].name) == 0) return NAMES[i].key;
    if ((s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) || (s[0] == '\\' && s[1] == 'x'))
        return (int)strtol(s + 2, NULL, 16) & 0xff;
    return -1;
}

static void parseScript(const char *list)
{
    char token[256], *p, *end;
    const char *t = list, *comma;
    ScriptStep *s;
    size_t len;

    while (*t) {
        comma = strchr(t, ',');
        len = comma ? (size_t)(comma - t) : strlen(t);
        if (len >= sizeof token) len = sizeof token - 1;
        memcpy(token, t, len);
        token[len] = 0;
        t = comma ? comma + 1 : t + strlen(t);
        if (!token[0]) continue;
        if (stepCount == MAX_STEPS) {
            fprintf(stderr, "--script: more than %d steps, the rest are ignored\n", MAX_STEPS);
            break;
        }
        s = &steps[stepCount];
        memset(s, 0, sizeof *s);
        s->kind = STEP_LEFT;
        p = token;
        if (*p == 'R' || *p == 'r') { s->kind = STEP_RIGHT; p++; }
        else if (*p == 'K' || *p == 'k') { s->kind = STEP_KEY; p++; }
        s->frame = strtol(p, &end, 10);
        if (end == p || *end != ':') goto bad;
        p = end + 1;
        if (s->kind == STEP_LEFT && (*p == 'R' || *p == 'r')) { s->kind = STEP_RIGHT; p++; }
        else if (s->kind == STEP_LEFT && (*p == 'K' || *p == 'k')) { s->kind = STEP_KEY; p++; }
        if (s->kind == STEP_KEY) {
            if ((s->key = parseKey(p)) < 0) goto bad;
        } else {
            s->x = (int)strtol(p, &end, 10);
            if (end == p || *end != ':') goto bad;
            p = end + 1;
            s->y = (int)strtol(p, &end, 10);
            if (end == p) goto bad;
            s->x2 = s->x;
            s->y2 = s->y;
            if (*end == ':') {
                p = end + 1;
                s->x2 = (int)strtol(p, &end, 10);
                if (end == p || *end != ':') goto bad;
                p = end + 1;
                s->y2 = (int)strtol(p, &end, 10);
                if (end == p) goto bad;
            }
            if (*end) goto bad;
        }
        stepCount++;
        continue;
    bad:
        fprintf(stderr, "bad script step '%s'\n", token);
        exit(2);
    }
}

static void parseOptions(int argc, char **argv, PlatformConfig *cfg)
{
    int i;

    for (i = 1; i < argc; i++) {
        const char *a = argv[i];
        int more = i + 1 < argc;

        if (strcmp(a, "--seed") == 0 && more) {
            seedGiven = 1;
            seedValue = strtoul(argv[++i], NULL, 0);
        } else if (strcmp(a, "--turbo") == 0 && more) {
            turboFactor = atoi(argv[++i]);
        } else if (strcmp(a, "--frames") == 0 && more) {
            maxFrames = atol(argv[++i]);
        } else if (strcmp(a, "--hidden") == 0) {
            cfg->hidden = 1;
        } else if (strcmp(a, "--original-bugs") == 0) {
            fixOriginalBugs = 0;
        } else if (strcmp(a, "--deterministic") == 0) {
            setDeterministicYield(1);
        } else if (strcmp(a, "--script") == 0 && more) {
            parseScript(argv[++i]);
        } else if (strcmp(a, "--hashes") == 0 && more) {
            hashFile = fopen(argv[++i], "w");
        } else if (strcmp(a, "--shot-from") == 0 && more) {
            shotFrom = atol(argv[++i]);
        } else if (strcmp(a, "--shot-to") == 0 && more) {
            shotTo = atol(argv[++i]);
        } else if (strcmp(a, "--shots") == 0 && more) {
            shotsDir = argv[++i];
        } else if (strcmp(a, "--scale") == 0 && more) {
            cfg->scale = atoi(argv[++i]);
        } else if (strcmp(a, "--fullscreen") == 0) {
            cfg->fullscreen = 1;
        } else if (strncmp(a, "--", 2) == 0) {
            usage();
        }
    }
}

static void writeShot(const char *name, int refresh)
{
    char path[PATH_SIZE];

    if (!shotsDir) return;
    if (refresh) present();
    platformLastFrame(shotRgb, SCREEN_WIDTH, SCREEN_HEIGHT);
    snprintf(path, sizeof path, "%s/%s.png", shotsDir, name);
    if (!pngWrite(path, shotRgb, SCREEN_WIDTH, SCREEN_HEIGHT)) fprintf(stderr, "cannot write %s\n", path);
}

/** At exit (the game quit, --frames, the window closed): the last presented frame. */
static void writeEndShot(void)
{
    if (endShotWritten) return;
    endShotWritten = 1;
    writeShot("shot_end", 0);
}

static void pushPointer(PlatformEventType type, int button, int x, int y)
{
    PlatformEvent ev;

    memset(&ev, 0, sizeof ev);
    ev.type = type;
    ev.button = button;
    ev.x = x < 0 ? 0 : x > SCREEN_WIDTH - 1 ? SCREEN_WIDTH - 1 : x;
    ev.y = y < 0 ? 0 : y > SCREEN_HEIGHT - 1 ? SCREEN_HEIGHT - 1 : y;
    platformPushEvent(&ev);
}

/** The test script, run at the start of every tick (the events are polled by the same tick). */
static void scriptTick(long frame)
{
    char name[32];
    int i, shot = 0, button;
    ScriptStep *s;
    PlatformEvent ev;

    if (maxFrames > 0 && frame > maxFrames) {
        present();
        writeEndShot();
        exit(0);
    }
    if (hashFile) {
        uint32_t h = 2166136261u;
        long k;
        present();
        platformLastFrame(shotRgb, SCREEN_WIDTH, SCREEN_HEIGHT);
        for (k = 0; k < SCREEN_WIDTH * SCREEN_HEIGHT; k++) { h ^= shotRgb[k] & 0xffffff; h *= 16777619u; }
        fprintf(hashFile, "%ld %08x\n", frame, (unsigned)h);
    }
    if (shotFrom >= 0 && frame >= shotFrom && (shotTo < 0 || frame <= shotTo)) {
        snprintf(name, sizeof name, "f_%06ld", frame);
        writeShot(name, 1);
    }
    for (i = 0; i < stepCount; i++) {
        s = &steps[i];
        button = s->kind == STEP_RIGHT ? 1 : 0;
        if (frame == s->frame) {
            if (!shot) {
                snprintf(name, sizeof name, "shot_%06ld", frame);
                writeShot(name, 1);
                shot = 1;
            }
            if (s->kind == STEP_KEY) {
                memset(&ev, 0, sizeof ev);
                ev.type = PEV_KEY;
                ev.key = s->key;
                platformPushEvent(&ev);
            } else {
                pushPointer(PEV_MOUSE_MOVE, 0, s->x, s->y);
                pushPointer(PEV_BUTTON_DOWN, button, s->x, s->y);
            }
        } else if (s->kind != STEP_KEY && frame == s->frame + 1 && (s->x2 != s->x || s->y2 != s->y)) {
            pushPointer(PEV_MOUSE_MOVE, 0, s->x2, s->y2);
        } else if (s->kind != STEP_KEY && frame == s->frame + CLICK_FIELDS) {
            pushPointer(PEV_BUTTON_UP, button, s->x2, s->y2);
        }
    }
}

static int gameMain(void)
{
    if (seedGiven) {
        randSeed = seedValue;
        setFixedClock(0, seedValue);    /* Game_Init seeds srand from CurrentTime's micros */
    }
    if (turboFactor > 1) setTurbo(turboFactor);
    if (stepCount || maxFrames > 0 || shotsDir || hashFile) setTickHook(scriptTick);
    Intro_Run((short)mainArgc, mainArgv);
    if (seedGiven) randSeed = seedValue;
    Game_Loop();
    exit(0);
    return 0;
}

int main(int argc, char **argv)
{
    PlatformConfig cfg;

    memset(&cfg, 0, sizeof cfg);
    cfg.title = "Nuclear War";
    cfg.scale = 3;
    mainArgc = argc;
    mainArgv = argv;
    parseOptions(argc, argv, &cfg);
    if (shotsDir) {
#ifdef _WIN32
        _mkdir(shotsDir);
#else
        mkdir(shotsDir, 0777);
#endif
        atexit(writeEndShot);
    }
    return platformRun(&cfg, gameMain);
}
