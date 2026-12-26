/*
 * platform_win32.c: platform.h with plain Win32 and waveOut.
 *
 * The main thread owns the window and runs the message loop; the game runs on the game thread. The 320x200 frame
 * handed to platformPresent is shown at a 4:3 display aspect (320x240 per unit, like a monitor of the time), in the
 * largest 4:3 rectangle that fits the client area, nearest-neighbour scaled, with black bars. Alt+Enter and F11
 * toggle borderless full screen on the current monitor. Audio: a waveOut stream of 44100 Hz stereo int16 fed by
 * its own thread, which calls the engine's fill function under the audio lock.
 */
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601     /* Windows 7: CreateWaitableTimerExW, SetProcessDPIAware */
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <mmsystem.h>
#include <process.h>
#include <stdlib.h>
#include <string.h>

#include "platform.h"

#ifndef WM_DPICHANGED
#define WM_DPICHANGED 0x02E0
#endif
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

#define PICTURE_WIDTH  320
#define PICTURE_HEIGHT 200
#define ASPECT_W 4
#define ASPECT_H 3
#define DEFAULT_SCALE 3                 /* 960 x 720 */
#define EVENT_QUEUE_SIZE 1024
#define AUDIO_BUFFERS 4
#define AUDIO_BUFFER_MS 20
#define WM_APP_GAMEDONE (WM_APP + 1)
#define QUIT_WAIT_MS 3000

static const wchar_t WINDOW_CLASS[] = L"Nuclear War window";

/* --- state ------------------------------------------------------------------------------------------------ */

static CRITICAL_SECTION eventLock, frameLock, audioLock;
static int locksReady;

static PlatformEvent events[EVENT_QUEUE_SIZE];
static int eventHead, eventCount;

static uint32_t *frameRgb;              /* the last presented frame */
static int frameWidth, frameHeight;
static uint32_t *paintRgb;              /* the paint's copy */
static int paintCapacity;

static HWND window;
static int hiddenMode;
static int fullscreen;
static WINDOWPLACEMENT savedPlacement;
static HDC memDC;
static HBITMAP memBitmap, memOldBitmap;
static int memWidth, memHeight;
static HCURSOR crossCursor, arrowCursor;
static int buttonHeld[2];
static int lastX, lastY;                /* last mapped pointer position */

static int (*gameFn)(void);
static HANDLE gameThread;
static volatile LONG gameExitCode;

static LARGE_INTEGER counterFrequency;

static HWAVEOUT waveOut;
static WAVEHDR waveHeaders[AUDIO_BUFFERS];
static int16_t *waveData[AUDIO_BUFFERS];
static int waveFrames;
static HANDLE audioEvent, audioThread;
static AudioFillFn audioFill;
static volatile LONG audioStop;
static int audioStarted;

/* --- small helpers ---------------------------------------------------------------------------------------- */

static void initLocks(void)
{
    if (locksReady) return;
    InitializeCriticalSection(&eventLock);
    InitializeCriticalSection(&frameLock);
    InitializeCriticalSection(&audioLock);
    locksReady = 1;
}

static void queueEvent(const PlatformEvent *ev)
{
    PlatformEvent *last;

    EnterCriticalSection(&eventLock);
    last = eventCount ? &events[(eventHead + eventCount - 1) % EVENT_QUEUE_SIZE] : NULL;
    if (ev->type == PEV_MOUSE_MOVE && last && last->type == PEV_MOUSE_MOVE) {
        *last = *ev;                                    /* only the newest position matters */
    } else if (eventCount < EVENT_QUEUE_SIZE) {
        events[(eventHead + eventCount) % EVENT_QUEUE_SIZE] = *ev;
        eventCount++;
    } else if (ev->type == PEV_QUIT) {
        *last = *ev;                                    /* the close always arrives */
    }
    LeaveCriticalSection(&eventLock);
}

int platformPollEvent(PlatformEvent *ev)
{
    int got = 0;

    EnterCriticalSection(&eventLock);
    if (eventCount) {
        *ev = events[eventHead];
        eventHead = (eventHead + 1) % EVENT_QUEUE_SIZE;
        eventCount--;
        got = 1;
    }
    LeaveCriticalSection(&eventLock);
    return got;
}

void platformPushEvent(const PlatformEvent *ev)
{
    initLocks();
    queueEvent(ev);
}

/* --- frames ----------------------------------------------------------------------------------------------- */

void platformPresent(const uint32_t *rgb, int width, int height)
{
    if (width <= 0 || height <= 0) return;
    EnterCriticalSection(&frameLock);
    if (width != frameWidth || height != frameHeight) {
        free(frameRgb);
        frameRgb = malloc((size_t)width * height * sizeof *frameRgb);
        frameWidth = frameRgb ? width : 0;
        frameHeight = frameRgb ? height : 0;
    }
    if (frameRgb) memcpy(frameRgb, rgb, (size_t)width * height * sizeof *frameRgb);
    LeaveCriticalSection(&frameLock);
    if (window) InvalidateRect(window, NULL, FALSE);
}

void platformLastFrame(uint32_t *rgb, int width, int height)
{
    int y, n;

    memset(rgb, 0, (size_t)width * height * sizeof *rgb);
    EnterCriticalSection(&frameLock);
    if (frameRgb) {
        n = width < frameWidth ? width : frameWidth;
        for (y = 0; y < height && y < frameHeight; y++)
            memcpy(rgb + (size_t)y * width, frameRgb + (size_t)y * frameWidth, (size_t)n * sizeof *rgb);
    }
    LeaveCriticalSection(&frameLock);
}

/* --- time ------------------------------------------------------------------------------------------------- */

double platformTime(void)
{
    LARGE_INTEGER now;

    if (!counterFrequency.QuadPart) QueryPerformanceFrequency(&counterFrequency);
    QueryPerformanceCounter(&now);
    return (double)now.QuadPart / (double)counterFrequency.QuadPart;
}

void platformSleep(double seconds)
{
    static _Thread_local HANDLE timer;
    static _Thread_local int timerTried;
    LARGE_INTEGER due;

    if (seconds <= 0) {
        Sleep(0);
        return;
    }
    if (!timerTried) {
        timerTried = 1;
        timer = CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    }
    if (timer) {
        due.QuadPart = -(LONGLONG)(seconds * 1e7);      /* relative, 100 ns units */
        if (due.QuadPart == 0) due.QuadPart = -1;
        if (SetWaitableTimer(timer, &due, 0, NULL, NULL, FALSE)) {
            WaitForSingleObject(timer, INFINITE);
            return;
        }
    }
    Sleep((DWORD)(seconds * 1000.0));                   /* timeBeginPeriod(1) is in effect */
}

/* --- files ------------------------------------------------------------------------------------------------ */

const char *platformAssetDir(void)
{
    static char dir[MAX_PATH + 16];
    char path[MAX_PATH];
    DWORD n, attributes;
    char *p, *slash = NULL;

    if (dir[0]) return dir;
    n = GetModuleFileNameA(NULL, path, MAX_PATH);
    if (n > 0 && n < MAX_PATH) {
        for (p = path; *p; p++) {
            if (*p == '\\') *p = '/';
            if (*p == '/') slash = p;
        }
        if (slash) {
            slash[1] = 0;
            strcpy(dir, path);
            strcat(dir, "assets");
            attributes = GetFileAttributesA(dir);
            if (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY)) {
                strcat(dir, "/");
                return dir;
            }
        }
    }
    strcpy(dir, "assets/");
    return dir;
}

int platformMatchName(const char *dir, const char *name, char *actual, int actualSize)
{
    char pattern[MAX_PATH * 2];
    WIN32_FIND_DATAA fd;
    HANDLE find;
    int found = 0;
    size_t len = strlen(dir);

    if (len + 2 > sizeof pattern) return 0;
    memcpy(pattern, dir, len);
    pattern[len] = '*';
    pattern[len + 1] = 0;
    find = FindFirstFileA(pattern, &fd);
    if (find == INVALID_HANDLE_VALUE) return 0;
    do {
        if (_stricmp(fd.cFileName, name) == 0 && (int)strlen(fd.cFileName) < actualSize) {
            strcpy(actual, fd.cFileName);
            found = 1;
            break;
        }
    } while (FindNextFileA(find, &fd));
    FindClose(find);
    return found;
}

void platformExit(int code)
{
    exit(code);
}

/* --- audio ------------------------------------------------------------------------------------------------ */

void platformAudioLock(void)
{
    EnterCriticalSection(&audioLock);
}

void platformAudioUnlock(void)
{
    LeaveCriticalSection(&audioLock);
}

static void fillAndWrite(int i)
{
    EnterCriticalSection(&audioLock);
    audioFill(waveData[i], waveFrames);
    LeaveCriticalSection(&audioLock);
    waveOutWrite(waveOut, &waveHeaders[i], sizeof waveHeaders[i]);
}

static unsigned __stdcall audioThreadProc(void *arg)
{
    int i;

    (void)arg;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    for (i = 0; i < AUDIO_BUFFERS; i++) fillAndWrite(i);
    while (!audioStop) {
        WaitForSingleObject(audioEvent, 100);
        for (i = 0; i < AUDIO_BUFFERS && !audioStop; i++)
            if (waveHeaders[i].dwFlags & WHDR_DONE) fillAndWrite(i);
    }
    return 0;
}

/** At exit: stop the output at once (no stale buffer is heard while the process ends). */
static void stopAudio(void)
{
    if (!audioStarted) return;
    InterlockedExchange(&audioStop, 1);
    if (audioEvent) SetEvent(audioEvent);
    waveOutReset(waveOut);
}

int platformAudioStart(int rate, AudioFillFn fill)
{
    WAVEFORMATEX format;
    int i;

    if (audioStarted) return 1;
    if (hiddenMode) return 0;
    initLocks();
    memset(&format, 0, sizeof format);
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = 2;
    format.nSamplesPerSec = (DWORD)rate;
    format.wBitsPerSample = 16;
    format.nBlockAlign = 4;
    format.nAvgBytesPerSec = (DWORD)rate * 4;
    audioEvent = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!audioEvent) return 0;
    if (waveOutOpen(&waveOut, WAVE_MAPPER, &format, (DWORD_PTR)audioEvent, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
        CloseHandle(audioEvent);
        audioEvent = NULL;
        return 0;
    }
    audioFill = fill;
    waveFrames = rate * AUDIO_BUFFER_MS / 1000;
    for (i = 0; i < AUDIO_BUFFERS; i++) {
        waveData[i] = calloc((size_t)waveFrames * 2, sizeof(int16_t));
        memset(&waveHeaders[i], 0, sizeof waveHeaders[i]);
        waveHeaders[i].lpData = (LPSTR)waveData[i];
        waveHeaders[i].dwBufferLength = (DWORD)waveFrames * 4;
        waveOutPrepareHeader(waveOut, &waveHeaders[i], sizeof waveHeaders[i]);
    }
    audioThread = (HANDLE)_beginthreadex(NULL, 0, audioThreadProc, NULL, 0, NULL);
    if (!audioThread) {
        waveOutClose(waveOut);
        return 0;
    }
    audioStarted = 1;
    atexit(stopAudio);
    return 1;
}

/* --- window ----------------------------------------------------------------------------------------------- */

/** The largest 4:3 rectangle centred in the client area. */
static void pictureRect(int clientW, int clientH, int *x, int *y, int *w, int *h)
{
    if ((long long)clientW * ASPECT_H > (long long)clientH * ASPECT_W) {
        *h = clientH;
        *w = (int)((long long)clientH * ASPECT_W / ASPECT_H);
    } else {
        *w = clientW;
        *h = (int)((long long)clientW * ASPECT_H / ASPECT_W);
    }
    if (*w < 1) *w = 1;
    if (*h < 1) *h = 1;
    *x = (clientW - *w) / 2;
    *y = (clientH - *h) / 2;
}

/** Client coordinates -> picture pixels, clamped. */
static void mapPointer(HWND h, int cx, int cy, int *px, int *py)
{
    RECT rc;
    int x, y, w, hh;
    long long sx, sy;

    GetClientRect(h, &rc);
    pictureRect(rc.right, rc.bottom, &x, &y, &w, &hh);
    sx = cx - x >= 0 ? (long long)(cx - x) * PICTURE_WIDTH / w : -1;
    sy = cy - y >= 0 ? (long long)(cy - y) * PICTURE_HEIGHT / hh : -1;
    *px = (int)(sx < 0 ? 0 : sx > PICTURE_WIDTH - 1 ? PICTURE_WIDTH - 1 : sx);
    *py = (int)(sy < 0 ? 0 : sy > PICTURE_HEIGHT - 1 ? PICTURE_HEIGHT - 1 : sy);
}

static void pointerEvent(HWND h, PlatformEventType type, int button, LPARAM lParam)
{
    PlatformEvent ev;

    memset(&ev, 0, sizeof ev);
    mapPointer(h, (short)LOWORD(lParam), (short)HIWORD(lParam), &lastX, &lastY);
    ev.type = type;
    ev.button = button;
    ev.x = lastX;
    ev.y = lastY;
    queueEvent(&ev);
}

static void keyEvent(int key)
{
    PlatformEvent ev;

    memset(&ev, 0, sizeof ev);
    ev.type = PEV_KEY;
    ev.key = key;
    queueEvent(&ev);
}

/** Releases for held buttons when the capture is lost (another window took the mouse). */
static void releaseButtons(void)
{
    PlatformEvent ev;
    int b;

    for (b = 0; b < 2; b++) {
        if (!buttonHeld[b]) continue;
        buttonHeld[b] = 0;
        memset(&ev, 0, sizeof ev);
        ev.type = PEV_BUTTON_UP;
        ev.button = b;
        ev.x = lastX;
        ev.y = lastY;
        queueEvent(&ev);
    }
}

static void toggleFullscreen(HWND h)
{
    DWORD style = (DWORD)GetWindowLongW(h, GWL_STYLE);
    MONITORINFO mi;

    if (!fullscreen) {
        mi.cbSize = sizeof mi;
        savedPlacement.length = sizeof savedPlacement;
        if (!GetWindowPlacement(h, &savedPlacement)
            || !GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &mi)) return;
        SetWindowLongW(h, GWL_STYLE, (LONG)((style & ~WS_OVERLAPPEDWINDOW) | WS_POPUP));
        SetWindowPos(h, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left,
                     mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        fullscreen = 1;
    } else {
        SetWindowLongW(h, GWL_STYLE, (LONG)((style & ~WS_POPUP) | WS_OVERLAPPEDWINDOW));
        SetWindowPlacement(h, &savedPlacement);
        SetWindowPos(h, NULL, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        fullscreen = 0;
    }
    InvalidateRect(h, NULL, FALSE);
}

static void paint(HWND h)
{
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(h, &ps);
    RECT rc;
    BITMAPINFO bmi;
    int x, y, w, hh, fw = 0, fh = 0;

    GetClientRect(h, &rc);
    if (rc.right > 0 && rc.bottom > 0) {
        if (!memDC) memDC = CreateCompatibleDC(dc);
        if (!memBitmap || memWidth != rc.right || memHeight != rc.bottom) {
            if (memBitmap) {
                SelectObject(memDC, memOldBitmap);
                DeleteObject(memBitmap);
            }
            memBitmap = CreateCompatibleBitmap(dc, rc.right, rc.bottom);
            memOldBitmap = SelectObject(memDC, memBitmap);
            memWidth = rc.right;
            memHeight = rc.bottom;
        }
        FillRect(memDC, &rc, (HBRUSH)GetStockObject(BLACK_BRUSH));

        EnterCriticalSection(&frameLock);
        if (frameRgb) {
            if (frameWidth * frameHeight > paintCapacity) {
                free(paintRgb);
                paintRgb = malloc((size_t)frameWidth * frameHeight * sizeof *paintRgb);
                paintCapacity = paintRgb ? frameWidth * frameHeight : 0;
            }
            if (paintRgb) {
                memcpy(paintRgb, frameRgb, (size_t)frameWidth * frameHeight * sizeof *paintRgb);
                fw = frameWidth;
                fh = frameHeight;
            }
        }
        LeaveCriticalSection(&frameLock);

        if (fw > 0) {
            pictureRect(rc.right, rc.bottom, &x, &y, &w, &hh);
            memset(&bmi, 0, sizeof bmi);
            bmi.bmiHeader.biSize = sizeof bmi.bmiHeader;
            bmi.bmiHeader.biWidth = fw;
            bmi.bmiHeader.biHeight = -fh;               /* top-down */
            bmi.bmiHeader.biPlanes = 1;
            bmi.bmiHeader.biBitCount = 32;
            bmi.bmiHeader.biCompression = BI_RGB;
            SetStretchBltMode(memDC, COLORONCOLOR);
            StretchDIBits(memDC, x, y, w, hh, 0, 0, fw, fh, paintRgb, &bmi, DIB_RGB_COLORS, SRCCOPY);
        }
        BitBlt(dc, 0, 0, rc.right, rc.bottom, memDC, 0, 0, SRCCOPY);
    }
    EndPaint(h, &ps);
}

static LRESULT CALLBACK windowProc(HWND h, UINT msg, WPARAM wParam, LPARAM lParam)
{
    PlatformEvent ev;
    POINT pt;
    RECT rc;
    int x, y, w, hh, b;

    switch (msg) {
    case WM_CLOSE:
        memset(&ev, 0, sizeof ev);
        ev.type = PEV_QUIT;
        queueEvent(&ev);
        DestroyWindow(h);
        return 0;
    case WM_APP_GAMEDONE:
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        window = NULL;
        PostQuitMessage(0);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        paint(h);
        return 0;
    case WM_SIZE:
        InvalidateRect(h, NULL, FALSE);
        return 0;
    case WM_GETMINMAXINFO:
        ((MINMAXINFO *)lParam)->ptMinTrackSize.x = 200;
        ((MINMAXINFO *)lParam)->ptMinTrackSize.y = 160;
        return 0;
    case WM_DPICHANGED:
        if (!fullscreen) {
            const RECT *r = (const RECT *)lParam;
            SetWindowPos(h, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
        }
        return 0;
    case WM_SETCURSOR:
        if (LOWORD(lParam) == HTCLIENT) {
            GetCursorPos(&pt);
            ScreenToClient(h, &pt);
            GetClientRect(h, &rc);
            pictureRect(rc.right, rc.bottom, &x, &y, &w, &hh);
            SetCursor(pt.x >= x && pt.x < x + w && pt.y >= y && pt.y < y + hh ? crossCursor : arrowCursor);
            return TRUE;
        }
        break;
    case WM_MOUSEMOVE:
        pointerEvent(h, PEV_MOUSE_MOVE, 0, lParam);
        return 0;
    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
        b = msg == WM_RBUTTONDOWN;
        if (!buttonHeld[0] && !buttonHeld[1]) SetCapture(h);
        buttonHeld[b] = 1;
        pointerEvent(h, PEV_BUTTON_DOWN, b, lParam);
        return 0;
    case WM_LBUTTONUP:
    case WM_RBUTTONUP:
        b = msg == WM_RBUTTONUP;
        if (!buttonHeld[b]) return 0;
        buttonHeld[b] = 0;
        pointerEvent(h, PEV_BUTTON_UP, b, lParam);
        if (!buttonHeld[0] && !buttonHeld[1]) ReleaseCapture();
        return 0;
    case WM_CAPTURECHANGED:
        if ((HWND)lParam != h) releaseButtons();
        return 0;
    case WM_CHAR:
        if (wParam >= 1 && wParam <= 0xff) keyEvent((int)wParam);
        return 0;
    case WM_KEYDOWN:
        if (wParam == VK_DELETE) keyEvent(0x7f);
        else if (wParam == VK_F11) {
            if (!(lParam & (1L << 30))) toggleFullscreen(h);
            return 0;
        }
        break;
    case WM_SYSKEYDOWN:
        if (wParam == VK_RETURN && (lParam & (1L << 29))) {
            if (!(lParam & (1L << 30))) toggleFullscreen(h);
            return 0;
        }
        break;
    case WM_SYSCHAR:
        if (wParam == '\r') return 0;                   /* Alt+Enter: no beep */
        break;
    }
    return DefWindowProcW(h, msg, wParam, lParam);
}

static void setDpiAware(void)
{
    typedef BOOL (WINAPI *SetContextFn)(HANDLE);
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    SetContextFn setContext = user32 ? (SetContextFn)(void (*)(void))GetProcAddress(user32,
                                                                                     "SetProcessDpiAwarenessContext")
                                     : NULL;

    /* DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 = -4 */
    if (!setContext || !setContext((HANDLE)(LONG_PTR)-4)) SetProcessDPIAware();
}

static int createWindow(const PlatformConfig *cfg)
{
    WNDCLASSEXW wc;
    RECT rc, work;
    wchar_t title[256];
    int scale = cfg->scale > 0 ? cfg->scale : DEFAULT_SCALE;
    DWORD style = WS_OVERLAPPEDWINDOW;
    HINSTANCE instance = GetModuleHandleW(NULL);

    crossCursor = LoadCursorW(NULL, (LPCWSTR)IDC_CROSS);
    arrowCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    memset(&wc, 0, sizeof wc);
    wc.cbSize = sizeof wc;
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = windowProc;
    wc.hInstance = instance;
    wc.hIcon = LoadIconW(NULL, (LPCWSTR)IDI_APPLICATION);
    wc.hCursor = NULL;                                  /* WM_SETCURSOR */
    wc.hbrBackground = NULL;
    wc.lpszClassName = WINDOW_CLASS;
    if (!RegisterClassExW(&wc)) return 0;

    if (!MultiByteToWideChar(CP_UTF8, 0, cfg->title ? cfg->title : "Nuclear War", -1, title, 256))
        wcscpy(title, L"Nuclear War");
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    for (;;) {
        rc.left = rc.top = 0;
        rc.right = PICTURE_WIDTH * scale;
        rc.bottom = PICTURE_WIDTH * ASPECT_H / ASPECT_W * scale;
        AdjustWindowRectEx(&rc, style, FALSE, 0);
        if (scale <= 1 || (rc.right - rc.left <= work.right - work.left && rc.bottom - rc.top <= work.bottom - work.top))
            break;
        scale--;
    }
    window = CreateWindowExW(0, WINDOW_CLASS, title, style, CW_USEDEFAULT, CW_USEDEFAULT, rc.right - rc.left,
                             rc.bottom - rc.top, NULL, NULL, instance, NULL);
    if (!window) return 0;
    ShowWindow(window, SW_SHOWNORMAL);
    UpdateWindow(window);
    if (cfg->fullscreen) toggleFullscreen(window);
    return 1;
}

/* --- run -------------------------------------------------------------------------------------------------- */

static unsigned __stdcall gameThreadProc(void *arg)
{
    int code;
    HWND w;

    (void)arg;
    code = gameFn();
    InterlockedExchange(&gameExitCode, code);
    w = window;
    if (w) PostMessageW(w, WM_APP_GAMEDONE, 0, 0);
    return (unsigned)code;
}

int platformRun(const PlatformConfig *cfg, int (*gameMain)(void))
{
    MSG msg;

    initLocks();
    hiddenMode = cfg->hidden;
    platformTime();
    timeBeginPeriod(1);
    setDpiAware();
    if (!hiddenMode && !createWindow(cfg)) {
        MessageBoxW(NULL, L"Could not create the window.", L"Nuclear War", MB_ICONERROR);
        return 1;
    }
    gameFn = gameMain;
    gameThread = (HANDLE)_beginthreadex(NULL, 0, gameThreadProc, NULL, 0, NULL);
    if (!gameThread) return 1;
    if (hiddenMode) {
        WaitForSingleObject(gameThread, INFINITE);
        return (int)gameExitCode;
    }
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    /* The window is gone: the game thread ends the program at its next tick (PEV_QUIT) or has returned. */
    WaitForSingleObject(gameThread, QUIT_WAIT_MS);
    return (int)gameExitCode;
}
