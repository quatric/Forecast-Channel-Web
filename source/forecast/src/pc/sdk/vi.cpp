// VI: the video interface, backed by an SDL3 window.
//
// What the SDK's VI does (src/revolution/VI/vi.c) and what happens here:
//
// - VIConfigure(), VISetNextFrameBuffer() and VISetBlack() write shadow
//   registers. VIFlush() marks them for the next vertical retrace, where the
//   interrupt handler latches them. Same here: the shadow state becomes
//   current at the next retrace after a VIFlush().
// - The retrace interrupt calls the pre-retrace callback, latches the
//   registers, calls the post-retrace callback and wakes the threads sleeping
//   in VIWaitForRetrace(). Here there is no interrupt: VIWaitForRetrace()
//   itself sleeps until the next retrace time (59.94 Hz, or 50 Hz for PAL),
//   then does that work on the calling thread. A retrace therefore only
//   happens while the application waits for one, which is all a single-buffer
//   presenter needs.
// - The retrace is also where the window is served: SDL events are pumped and
//   the picture is presented.
//
// Closing the window is the power button: see PCVISetCloseHandler().
//
// The picture: GXCopyDisp() leaves each frame in a texture of the GX backend
// (src/pc/gx), keyed by the XFB pointer, and the retrace presents the one
// the application selected with VISetNextFrameBuffer(), unless the screen is
// blanked (VISetBlack).

#include <revolution/vi.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <pthread.h>
#include <unistd.h>

#ifdef __EMSCRIPTEN__
#include <emscripten/html5.h>
#endif
#include <SDL3/SDL.h>
#ifdef __EMSCRIPTEN__
#include <GLES3/gl3.h> // WebGL 2 (docs/web_port.md)
#else
#include <SDL3/SDL_opengl.h>
#endif

#include <revolution/sc.h>
#include <revolution/wpad.h>

#include <pc/os.h>

#include "gx/gl_loader.h"
#include "gx/pc_gx.h"
#include "pc_config.h"
#include "pc_input.h"
#include "pc_video.h"

namespace {

// Registers written by the application and latched at retrace.
struct Registers {
    void* frameBuffer;
    BOOL black;
    GXRenderModeObj mode;
    bool configured;
};

struct State {
    bool initialized;
    pthread_t thread; // the thread that called VIInit(): owns the window

    SDL_Window* window;
    SDL_GLContext context;
    bool hidden; // --no-window with screenshots: a context, nothing on screen
    int createdWidth, createdHeight; // the size the window was created with

    Registers shadow;
    Registers current;
    bool flushPending;

    VIRetraceCallback preCallback;
    VIRetraceCallback postCallback;

    u32 retraceCount;
    Uint64 nextRetrace; // SDL_GetTicksNS() of the next retrace

    bool closeRequested;
    u32 closeRetrace; // retraceCount when the window was closed
    void (*closeHandler)();
};

// Zero-initialised, so VI calls made by global constructors are harmless.
State s;

const u32 kCloseGraceRetraces = 300; // about 5 seconds

Uint64 RetracePeriodNS() {
    // PAL at 50 Hz; everything else at the NTSC field rate.
    if (s.current.configured) {
        u32 format = static_cast<u32>(s.current.mode.viTVmode) >> 2;
        if (format == VI_PAL || format == VI_DEBUG_PAL) {
            return 20000000ull;
        }
    }
    return 1001000000ull / 60; // 59.94 Hz
}

bool Wide() {
    return SCGetAspectRatio() == SC_ASPECT_RATIO_16x9;
}

void OpenWindow() {
    const PCConfig* config = PCGetConfig();
    // Events come first: SIGINT/SIGTERM arrive as a quit event even without a window.
    SDL_InitSubSystem(SDL_INIT_EVENTS);
    // --no-window with --screenshot: the frames still have to be drawn, so
    // there is a window, but it is never shown.
    bool hidden = config->noWindow && PCGXWantsContext();
    if (config->noWindow && !hidden) {
        return;
    }
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "VIInit: no video (%s); running without a window\n", SDL_GetError());
        return;
    }

    // The window has the shape of the television screen, 4:3 or 16:9, so that
    // the picture (PCVIGetPictureRect()) fills it without bars. The game's 456
    // lines are scaled to it, as the 640 (or 608) pixels of a line are scaled
    // to viWidth by the video interface.
    int width = Wide() ? 854 : 640;
    int height = 480;
    if (config->windowWidth != 0 && config->windowHeight != 0) {
        // --window-size
        width = config->windowWidth;
        height = config->windowHeight;
    }
    s.createdWidth = width;
    s.createdHeight = height;

    // An OpenGL 3.3 core context for the GX layer of milestone 3, or whatever
    // the driver offers if that is not available.
#ifdef __EMSCRIPTEN__
    // WebGL 2 is OpenGL ES 3.0.
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
#endif
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);

    SDL_WindowFlags flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE;
    if (hidden) {
        flags |= SDL_WINDOW_HIDDEN;
    }
    s.hidden = hidden;
    s.window = SDL_CreateWindow("Forecast Channel", width, height, flags);
    if (s.window == nullptr) {
        SDL_GL_ResetAttributes();
        s.window = SDL_CreateWindow("Forecast Channel", width, height, flags);
    }
    if (s.window != nullptr) {
#ifdef __EMSCRIPTEN__
        // SDL's own context never commits an OffscreenCanvas frame while main()
        // blocks on this worker, so the page stayed black. Explicit swap control
        // lets PresentWindow() commit each frame itself.
        {
            EmscriptenWebGLContextAttributes a;
            emscripten_webgl_init_context_attributes(&a);
            a.majorVersion = 2;
            a.alpha = 0;
            a.depth = 1;
            a.antialias = 0;
            a.explicitSwapControl = 1;
            a.enableExtensionsByDefault = 1;
            EMSCRIPTEN_WEBGL_CONTEXT_HANDLE h = emscripten_webgl_create_context("#canvas", &a);
            if (h > 0 && emscripten_webgl_make_context_current(h) == EMSCRIPTEN_RESULT_SUCCESS) {
                s.context = reinterpret_cast<SDL_GLContext>(static_cast<intptr_t>(h));
            }
        }
#else
        s.context = SDL_GL_CreateContext(s.window);
#endif
        if (s.context == nullptr) {
            std::fprintf(stderr, "VIInit: no OpenGL context (%s)\n", SDL_GetError());
        } else {
            // Pacing is done by VIWaitForRetrace(), not by the swap.
            SDL_GL_SetSwapInterval(0);
            PCGXLoadGLFunctions();
            // A window that is never shown has no back buffer to rely on:
            // what would be presented goes into a texture of its size.
            PCGXSetOffscreenWindow(hidden && PCGXScreenshotWindowWanted());
        }
    } else {
        // No OpenGL at all (for example the "dummy" video driver).
        s.window = hidden ? nullptr : SDL_CreateWindow("Forecast Channel", width, height, SDL_WINDOW_RESIZABLE);
        if (s.window == nullptr) {
            std::fprintf(stderr, "VIInit: cannot open a window (%s); running without one\n", SDL_GetError());
        }
    }
}

// Shows the frame the application selected: the picture of the current XFB,
// scaled into the picture rectangle of the window, or black while the
// screen is blanked. Also the moment a requested screenshot is saved.
// The window's size and the picture rectangle in it, in pixels (OpenGL's
// unit; PCVIGetPictureRect() is in window coordinates). A hidden window has
// the size it was created with.
void GetPictureInPixels(int* width, int* height, int* x, int* y, int* w, int* h) {
    PCVIGetPictureRect(x, y, w, h);
    if (s.hidden) {
        *width = s.createdWidth;
        *height = s.createdHeight;
        return;
    }
    SDL_GetWindowSizeInPixels(s.window, width, height);
    int pointsW = 0, pointsH = 0;
    SDL_GetWindowSize(s.window, &pointsW, &pointsH);
    if (pointsW > 0 && pointsH > 0 && (pointsW != *width || pointsH != *height)) {
        *x = *x * *width / pointsW;
        *w = *w * *width / pointsW;
        *y = *y * *height / pointsH;
        *h = *h * *height / pointsH;
    }
}

// Tells the GX backend how large the picture is on the screen (the
// enhancement `hires` draws the frame that large, pc_gx.h).
void ReportOutputSize() {
    if (s.window == nullptr || s.context == nullptr) {
        return;
    }
    int width, height, x, y, w, h;
    GetPictureInPixels(&width, &height, &x, &y, &w, &h);
    PCGXSetOutputSize(w, h);
}

void Present() {
    const void* frame = s.current.black ? nullptr : s.current.frameBuffer;
    PCGXRetrace(s.retraceCount, frame);
    ReportOutputSize();
    // Without a window on screen there is nothing to present, unless the
    // presented picture was asked for (--screenshot-window).
    if (s.window == nullptr || s.context == nullptr || (s.hidden && !PCGXScreenshotWindowWanted())) {
        return;
    }
    int width, height;
    int x, y, w, h;
    GetPictureInPixels(&width, &height, &x, &y, &w, &h);
    PCGXPresent(frame, x, y, w, h, width, height);
    PCGXAfterPresent(width, height);
    if (!s.hidden) {
#ifdef __EMSCRIPTEN__
        emscripten_webgl_commit_frame();
#else
        SDL_GL_SwapWindow(s.window);
#endif
    }
}

void RequestClose() {
    if (s.closeRequested) {
        // Second request: the application is not reacting.
        PCExit(0);
    }
    s.closeRequested = true;
    s.closeRetrace = s.retraceCount;
    if (s.closeHandler == nullptr) {
        PCExit(0);
    }
    s.closeHandler();
}

void PumpEvents() {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
        case SDL_EVENT_QUIT:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            RequestClose();
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            // The input layer decides what a wheel means (pc_input.h); in
            // purist mode it means nothing.
            PCInputWheel(event.wheel.x, event.wheel.y, event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED,
                         (SDL_GetModState() & SDL_KMOD_CTRL) != 0, PCVIWheelIsTrackpad());
            break;
        default:
            break;
        }
    }
}

void SleepUntil(Uint64 deadline) {
    Uint64 now = SDL_GetTicksNS();
    if (deadline > now) {
        SDL_DelayPrecise(deadline - now);
    }
}

} // namespace

// --- PC interface (pc_video.h) -----------------------------------------------

SDL_Window* PCVIGetWindow() {
    return s.hidden ? nullptr : s.window;
}

void* PCVIGetGLContext() {
    return s.context;
}

void PCVIGetPictureRect(int* x, int* y, int* width, int* height) {
    int w = 0, h = 0;
    if (s.window != nullptr && s.hidden) {
        w = s.createdWidth;
        h = s.createdHeight;
    } else if (s.window != nullptr) {
        SDL_GetWindowSize(s.window, &w, &h);
    }
    if (PCPortraitHeight() != 0) { // the tall screen is the whole window
        *x = 0;
        *y = 0;
        *width = w;
        *height = h;
        return;
    }
    // Largest 4:3 or 16:9 rectangle that fits, centred.
    int num = Wide() ? 16 : 4;
    int den = Wide() ? 9 : 3;
    int pw = w, ph = h;
    if (w * den > h * num) {
        pw = h * num / den;
    } else {
        ph = w * den / num;
    }
    *x = (w - pw) / 2;
    *y = (h - ph) / 2;
    *width = pw;
    *height = ph;
}

#ifdef __EMSCRIPTEN__
// What the page (web/touch.js) tells the game. SDL gets neither a touch screen's finger (it needs a mouse that has
// entered the window) nor the keys of a keyboard or the on-screen pad when the page has no keyboard focus, which is
// the normal state on iOS; so the page reads them itself and the game thread reads them from shared memory.
static std::atomic<float> sPageTwist;              // two fingers: how far they have turned (degrees, clockwise +)
static std::atomic<unsigned char> sPageKeys[512];  // keys held, by SDL scancode
static std::atomic<int> sTouchOn;                  // a finger is the pointer
static std::atomic<int> sTouchA;                   // ... and presses A (the left mouse button)
static std::atomic<float> sTouchX, sTouchY;        // ... where, as a fraction of the canvas
static std::atomic<int> sWheelTrackpad;           // 1 while the last wheel movement was a trackpad's (the page says so; web only)
static std::atomic<u32> sGlobeFrame;               // the last frame the globe was on the screen
static std::atomic<u32> sListFrame;                // the last frame a draggable list was on the screen
static std::atomic<float> sPageScroll;             // a finger dragging the list: screen heights moved since the last frame
#endif

bool PCVIGetPointer(f32* x, f32* y) {
    float mx, my;
    bool touch = false;
#ifdef __EMSCRIPTEN__
    touch = sTouchOn.load(std::memory_order_acquire) != 0 && s.window != nullptr;
#endif
    if (!touch && (s.window == nullptr || SDL_GetMouseFocus() != s.window)) {
        return false;
    }
    int px, py, pw, ph;
    PCVIGetPictureRect(&px, &py, &pw, &ph);
    if (pw <= 0 || ph <= 0) {
        return false;
    }
#ifdef __EMSCRIPTEN__
    if (touch) {
        int w = 0, h = 0;
        SDL_GetWindowSize(s.window, &w, &h);
        mx = sTouchX.load(std::memory_order_relaxed) * static_cast<f32>(w);
        my = sTouchY.load(std::memory_order_relaxed) * static_cast<f32>(h);
    } else
#endif
    {
        SDL_GetMouseState(&mx, &my);
    }
    f32 nx = (mx - static_cast<f32>(px)) / static_cast<f32>(pw) * 2.0f - 1.0f;
    f32 ny = (my - static_cast<f32>(py)) / static_cast<f32>(ph) * 2.0f - 1.0f;
    if (nx < -1.0f || nx > 1.0f || ny < -1.0f || ny > 1.0f) {
        return false;
    }
    *x = nx;
    *y = ny;
    return true;
}

u32 PCVIGetMouseButtons() {
#ifdef __EMSCRIPTEN__
    if (sTouchOn.load(std::memory_order_acquire) != 0) {
        return sTouchA.load(std::memory_order_relaxed) != 0 ? PC_MOUSE_LEFT : 0;
    }
#endif
    // Mouse buttons count only while the pointer is over the window.
    if (s.window == nullptr || SDL_GetMouseFocus() != s.window) {
        return 0;
    }
    SDL_MouseButtonFlags mouse = SDL_GetMouseState(nullptr, nullptr);
    u32 buttons = 0;
    if (mouse & SDL_BUTTON_LMASK) buttons |= PC_MOUSE_LEFT;
    if (mouse & SDL_BUTTON_RMASK) buttons |= PC_MOUSE_RIGHT;
    if (mouse & SDL_BUTTON_MMASK) buttons |= PC_MOUSE_MIDDLE;
    return buttons;
}

#ifdef __EMSCRIPTEN__
// 1: the last wheel movement came from a trackpad's two-finger scroll, 0: a mouse wheel. Both reach the game as SDL's
// wheel, so the page's wheel listener (web/touch.js) tells them apart and says so here before each event is read.
extern "C" EMSCRIPTEN_KEEPALIVE void pc_set_wheel_trackpad(int on) {
    sWheelTrackpad.store(on, std::memory_order_relaxed);
}
extern "C" EMSCRIPTEN_KEEPALIVE void pc_set_twist(float degrees) {
    sPageTwist.store(degrees, std::memory_order_relaxed);
}
extern "C" EMSCRIPTEN_KEEPALIVE void pc_set_key(int scancode, int down) {
    if (scancode >= 0 && scancode < 512) {
        sPageKeys[scancode].store(down != 0 ? 1 : 0, std::memory_order_relaxed);
    }
}
extern "C" EMSCRIPTEN_KEEPALIVE void pc_set_touch(int on, float x, float y, int a) {
    sTouchX.store(x, std::memory_order_relaxed);
    sTouchY.store(y, std::memory_order_relaxed);
    sTouchA.store(a, std::memory_order_relaxed);
    sTouchOn.store(on, std::memory_order_release);
}
// 1 while the globe is up: a finger drags it (A held); elsewhere a finger points and a tap clicks.
extern "C" EMSCRIPTEN_KEEPALIVE int pc_globe_screen(void) {
    return PCVIGetFrameCount() - sGlobeFrame.load(std::memory_order_relaxed) <= 3;
}
// 1 while a list the finger can drag (the region and city list) is up.
extern "C" EMSCRIPTEN_KEEPALIVE int pc_list_screen(void) {
    return PCVIGetFrameCount() - sListFrame.load(std::memory_order_relaxed) <= 3;
}
extern "C" EMSCRIPTEN_KEEPALIVE void pc_set_scroll(float fraction) {
    sPageScroll.store(fraction, std::memory_order_relaxed);
}
#endif

void PCVIMarkList() {
#ifdef __EMSCRIPTEN__
    sListFrame.store(PCVIGetFrameCount(), std::memory_order_relaxed);
#endif
}

f32 PCVIGetScroll() {
#ifdef __EMSCRIPTEN__
    return sPageScroll.load(std::memory_order_relaxed);
#else
    return 0.0f;
#endif
}

bool PCVIWheelIsTrackpad() {
#ifdef __EMSCRIPTEN__
    return sWheelTrackpad.load(std::memory_order_relaxed) != 0;
#else
    return false;
#endif
}
void PCVIMarkGlobe() {
#ifdef __EMSCRIPTEN__
    sGlobeFrame.store(PCVIGetFrameCount(), std::memory_order_relaxed);
#endif
}

f32 PCVIGetTwist() {
#ifdef __EMSCRIPTEN__
    float twist = sPageTwist.load(std::memory_order_relaxed);
    if (twist != 0.0f) {
        return twist;
    }
#endif
    return (PCVIGetKey(SDL_SCANCODE_E) ? 45.0f : 0.0f) - (PCVIGetKey(SDL_SCANCODE_Q) ? 45.0f : 0.0f);
}

bool PCVIGetKey(int scancode) {
#ifdef __EMSCRIPTEN__
    if (scancode >= 0 && scancode < 512 && sPageKeys[scancode].load(std::memory_order_relaxed) != 0) {
        return true;
    }
#endif
    if (s.window == nullptr || SDL_GetKeyboardFocus() != s.window) {
        return false;
    }
    int count = 0;
    const bool* keys = SDL_GetKeyboardState(&count);
    return scancode >= 0 && scancode < count && keys[scancode];
}

static u32 sFullscreenToggles;

void PCVIToggleFullscreen() {
    sFullscreenToggles++;
    if (s.window != nullptr && !s.hidden) {
        bool fullscreen = (SDL_GetWindowFlags(s.window) & SDL_WINDOW_FULLSCREEN) != 0;
        SDL_SetWindowFullscreen(s.window, !fullscreen);
    }
}

u32 PCVIGetFullscreenToggles() {
    return sFullscreenToggles;
}

const _GXRenderModeObj* PCVIGetRenderMode() {
    return s.shadow.configured ? &s.shadow.mode : nullptr;
}

void PCVISetCloseHandler(void (*handler)()) {
    s.closeHandler = handler;
}

bool PCVIShutdownRequested() {
    return s.closeRequested;
}

u32 PCVIGetFrameCount() {
    return s.retraceCount;
}

// PCOSExit() hook: every way the program ends (OSShutdownSystem(),
// OSReturnToMenu(), OSRestart(), PCExit()) closes the window.
static void CloseWindow() {
    if (s.context != nullptr) {
#ifdef __EMSCRIPTEN__
        emscripten_webgl_destroy_context(static_cast<EMSCRIPTEN_WEBGL_CONTEXT_HANDLE>(reinterpret_cast<intptr_t>(s.context)));
#else
        SDL_GL_DestroyContext(s.context);
#endif
        s.context = nullptr;
    }
    if (s.window != nullptr) {
        SDL_DestroyWindow(s.window);
        s.window = nullptr;
    }
    SDL_Quit();
}

void PCExit(int code) {
    if (!s.initialized) {
        SDL_Quit();
    }
    PCOSExit(code);
}

// --- SDK API -----------------------------------------------------------------

extern "C" {

void VIInit(void) {
    if (s.initialized) {
        return;
    }
    s.initialized = true;
    s.thread = pthread_self();
    s.shadow.black = TRUE; // the SDK starts with the screen blanked
    s.current.black = TRUE;
    OpenWindow();
    ReportOutputSize();
    PCOSAtExit(CloseWindow);
    s.nextRetrace = SDL_GetTicksNS() + RetracePeriodNS();
}

void VIConfigure(const GXRenderModeObj* mode) {
    s.shadow.mode = *mode;
    s.shadow.configured = true;
}

void VIConfigurePan(u16, u16, u16, u16) {}

void VISetNextFrameBuffer(void* frameBuffer) {
    s.shadow.frameBuffer = frameBuffer;
}

void* VIGetNextFrameBuffer(void) {
    return s.shadow.frameBuffer;
}

void* VIGetCurrentFrameBuffer(void) {
    return s.current.frameBuffer;
}

void VISetBlack(BOOL black) {
    s.shadow.black = black;
}

void VIFlush() {
    s.flushPending = true;
}

VIRetraceCallback VISetPreRetraceCallback(VIRetraceCallback callback) {
    VIRetraceCallback old = s.preCallback;
    s.preCallback = callback;
    return old;
}

VIRetraceCallback VISetPostRetraceCallback(VIRetraceCallback callback) {
    VIRetraceCallback old = s.postCallback;
    s.postCallback = callback;
    return old;
}

void VIWaitForRetrace() {
    if (!s.initialized) {
        // The SDK would sleep forever on a queue nothing wakes. Be kinder.
        SDL_DelayNS(RetracePeriodNS());
        return;
    }

    if (!pthread_equal(pthread_self(), s.thread)) {
        // Another thread waiting for a retrace: only the thread that owns the
        // window may run one, so wait for the count to move (or one period,
        // if the owner is not presenting just now).
        u32 count = s.retraceCount;
        Uint64 deadline = SDL_GetTicksNS() + RetracePeriodNS();
        while (s.retraceCount == count && SDL_GetTicksNS() < deadline) {
            SDL_DelayNS(1000000);
        }
        return;
    }

    // Sleep until the retrace. If the application is late, the retrace has
    // already happened: take it now and restart the schedule from here.
    Uint64 period = RetracePeriodNS();
    Uint64 now = SDL_GetTicksNS();
    if (now > s.nextRetrace + period * 4) {
        s.nextRetrace = now;
    }
    SleepUntil(s.nextRetrace);
    s.nextRetrace += period;

    // The retrace "interrupt".
    // The callbacks run with interrupts disabled, as on the console.
    BOOL enabled = OSDisableInterrupts();
    s.retraceCount++;
    if (s.preCallback != nullptr) {
        s.preCallback(s.retraceCount);
    }
    if (s.flushPending) {
        s.current = s.shadow;
        s.flushPending = false;
    }
    if (s.postCallback != nullptr) {
        s.postCallback(s.retraceCount);
    }
    OSRestoreInterrupts(enabled);

    PumpEvents();
    Present();

    const PCConfig* config = PCGetConfig();
    if (config->maxFrames > 0 && s.retraceCount >= static_cast<u32>(config->maxFrames)) {
        std::printf("forecastchannel: %u frames done (--frames), exiting\n", s.retraceCount);
        PCExit(0);
    }
    if (s.closeRequested && s.retraceCount - s.closeRetrace > kCloseGraceRetraces) {
        std::fprintf(stderr, "forecastchannel: the application did not shut down; exiting\n");
        PCExit(0);
    }
}

u32 VIGetRetraceCount(void) {
    return s.retraceCount;
}

// Field that the next retrace starts. Interlaced modes alternate; a
// progressive frame has no fields.
u32 VIGetNextField(void) {
    if (VIGetScanMode() == VI_PROGRESSIVE) {
        return VI_FIELD_BELOW;
    }
    return (s.retraceCount & 1) ? VI_FIELD_ABOVE : VI_FIELD_BELOW;
}

u32 VIGetCurrentLine(void) {
    return 0;
}

u32 VIGetTvFormat(void) {
    return PCGetConfig()->tvFormat;
}

// VI_INTERLACE, VI_NON_INTERLACE or VI_PROGRESSIVE: the low two bits of the
// TV mode last configured. Before the first VIConfigure() the console is in
// the mode the Wii Menu left it in, which is the system setting.
u32 VIGetScanMode(void) {
    if (s.shadow.configured) {
        return static_cast<u32>(s.shadow.mode.viTVmode) & 3;
    }
    return PCGetConfig()->progressive ? VI_PROGRESSIVE : VI_INTERLACE;
}

// 1 if a component (progressive-capable) cable is connected. A PC monitor is.
u32 VIGetDTVStatus(void) {
    return 1;
}

// Screen burn-in reduction (dimming after minutes without input): not needed.
BOOL VIEnableDimming(BOOL) {
    return TRUE;
}

u32 VIGetDimmingCount(void) {
    return 0;
}

BOOL VIResetDimmingCount() {
    return TRUE;
}

} // extern "C"
