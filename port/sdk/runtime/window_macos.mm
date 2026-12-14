#import <Cocoa/Cocoa.h>
#import <QuartzCore/CAMetalLayer.h>
#import <CoreVideo/CoreVideo.h>
#include <pthread.h>
#include <time.h>
#include "../d3d/gpu_backend.h"
extern "C" {
#include "port_window.h"
#include "port_config.h"
#include "port_runtime.h"
#include "../input/port_input.h"
#include "../xam/clipboard.h"
#include "../xam/guide.h"
#include "../xam/guide_host.h"
#include "../xam/guide_ingame.h"
int PORT_MS_ABI port_game_main(void);
}

static void on_main(dispatch_block_t block)
{
    if ([NSThread isMainThread]) block();
    else dispatch_sync(dispatch_get_main_queue(), block);
}
static pthread_mutex_t input_mutex = PTHREAD_MUTEX_INITIALIZER;
extern "C" void port_window_input_lock(void) { pthread_mutex_lock(&input_mutex); }
extern "C" void port_window_input_unlock(void) { pthread_mutex_unlock(&input_mutex); }

int port_window_key_code(uintptr_t key, intptr_t)
{
    // Hardware key codes for the ANSI keyboard positions, independent of layout.
    static const e_port_key keys[] = {
        k_port_key_a,k_port_key_s,k_port_key_d,k_port_key_f,k_port_key_h,k_port_key_g,k_port_key_z,k_port_key_x,
        k_port_key_c,k_port_key_v,k_port_key_none,k_port_key_b,k_port_key_q,k_port_key_w,k_port_key_e,k_port_key_r,
        k_port_key_y,k_port_key_t,k_port_key_1,k_port_key_2,k_port_key_3,k_port_key_4,k_port_key_6,k_port_key_5,
        k_port_key_equals,k_port_key_9,k_port_key_7,k_port_key_minus,k_port_key_8,k_port_key_0,k_port_key_rbracket,k_port_key_o,
        k_port_key_u,k_port_key_lbracket,k_port_key_i,k_port_key_p,k_port_key_return,k_port_key_l,k_port_key_j,k_port_key_apostrophe,
        k_port_key_k,k_port_key_semicolon,k_port_key_backslash,k_port_key_comma,k_port_key_slash,k_port_key_n,k_port_key_m,k_port_key_period,
        k_port_key_tab,k_port_key_space,k_port_key_grave,k_port_key_backspace,k_port_key_none,k_port_key_escape,
        k_port_key_none,k_port_key_none,k_port_key_lshift,k_port_key_capslock,k_port_key_lalt,k_port_key_lctrl,
        k_port_key_rshift,k_port_key_ralt,k_port_key_rctrl
    };
    if (key < sizeof(keys)/sizeof(*keys)) return keys[key];
    switch (key) {
    case 96: return k_port_key_f5; case 97: return k_port_key_f6; case 98: return k_port_key_f7;
    case 99: return k_port_key_f3; case 100: return k_port_key_f8; case 101: return k_port_key_f9;
    case 103: return k_port_key_f11; case 109: return k_port_key_f10; case 111: return k_port_key_f12;
    case 114: return k_port_key_insert; case 115: return k_port_key_home; case 116: return k_port_key_pageup;
    case 117: return k_port_key_delete; case 118: return k_port_key_f4; case 119: return k_port_key_end;
    case 120: return k_port_key_f2; case 121: return k_port_key_pagedown; case 122: return k_port_key_f1;
    case 123: return k_port_key_left; case 124: return k_port_key_right;
    case 125: return k_port_key_down; case 126: return k_port_key_up;
    default: return k_port_key_none;
    }
}

@interface H3Window : NSWindow <NSWindowDelegate>
@end
static H3Window *window;
static CAMetalLayer *layer;
static pthread_mutex_t geometry_mutex = PTHREAD_MUTEX_INITIALIZER;
static unsigned pixel_width, pixel_height;
static unsigned long revision;
static bool focused = true;
static bool closed;
static bool modifiers[128];
static bool guide_input; // the in-game guide had the window's input at the last event (main thread)

// While the in-game guide shows (guide_ingame.h), the window's keys and mouse go to it instead of the game, as the
// X11 and Win32 hosts pass theirs: the game's keyboard-as-controller mapping sends nothing in the guide's context
// (keyboard_mouse.c), so without this a keyboard could not act in the guide (Enter on a SIGN IN tile did nothing).
// The guide's lock is taken by the guide's entries and by guide_ingame_input, so they run outside the window's input
// lock (the game thread may hold the guide's while it reads input).
static int guide_key_of(NSEvent *e, unsigned long *character);
static bool guide_follow(void)
{
    const bool guide = guide_ingame_input() != 0;
    if (guide != guide_input) {
        guide_input = guide;
        port_window_input_lock();
        port_input_release_all();
        port_window_input_unlock();
    }
    return guide;
}

// A window point (AppKit's, y up) for guide_ingame_pointer: y down, in a window of the content view's size.
static void guide_pointer(NSWindow *w, NSEvent *e, int event, int button)
{
    NSRect bounds = w.contentView.bounds;
    NSPoint p = [w.contentView convertPoint:e.locationInWindow fromView:nil];
    guide_ingame_pointer(event, button, (int)p.x, (int)(NSMaxY(bounds) - p.y), (int)bounds.size.width,
                         (int)bounds.size.height);
}

// Passes `e` to the in-game guide while it shows (outside the input lock). Returns whether the game must not also see
// it: a press, a move or a wheel notch the guide took; releases still reach the game (a key held as the guide opened
// is let go).
static bool guide_route(NSWindow *w, NSEvent *e)
{
    if (!guide_follow()) return false;
    switch (e.type) {
    case NSEventTypeKeyDown: case NSEventTypeKeyUp: {
        unsigned long character;
        const int key = guide_key_of(e, &character);
        const bool press = e.type == NSEventTypeKeyDown;
        if (key >= 0)
            guide_ingame_key_action(key, character, !press ? GUIDE_KEY_RELEASED :
                                    e.isARepeat ? GUIDE_KEY_REPEATED : GUIDE_KEY_PRESSED);
        return press;
    }
    case NSEventTypeLeftMouseDown: case NSEventTypeRightMouseDown: case NSEventTypeOtherMouseDown:
        guide_pointer(w, e, GUIDE_POINTER_PRESS, e.buttonNumber == 0 ? 1 : e.buttonNumber == 1 ? 3 : 2);
        return true;
    case NSEventTypeMouseMoved: case NSEventTypeLeftMouseDragged: case NSEventTypeRightMouseDragged:
    case NSEventTypeOtherMouseDragged:
        guide_pointer(w, e, GUIDE_POINTER_MOVE, 0);
        return true;
    case NSEventTypeScrollWheel: {
        const int notch = (e.scrollingDeltaY > 0) - (e.scrollingDeltaY < 0);
        if (notch) guide_pointer(w, e, GUIDE_POINTER_WHEEL, -notch);
        return true;
    }
    default: return false;
    }
}

// A key event as guide_key's key (guide_host_navigation_key for Enter, Esc, the arrows, Tab...; the text typed for a
// printable key, which the guide uses as A / LB / RB / Y outside a text field), -1 for one the guide does not use.
static int guide_key_of(NSEvent *e, unsigned long *character)
{
    *character = 0;
    const NSEventModifierFlags flags = e.modifierFlags;
    const int code = port_window_key_code(e.keyCode, 0);
    if (code == k_port_key_v && (flags & (NSEventModifierFlagCommand | NSEventModifierFlagControl)))
        return GUIDE_KEY_PASTE;
    if (code == k_port_key_insert && (flags & NSEventModifierFlagShift))
        return GUIDE_KEY_PASTE;
    if (flags & NSEventModifierFlagCommand)
        return -1; // Cmd shortcuts stay AppKit's
    const int navigation = guide_host_navigation_key(code, (flags & NSEventModifierFlagShift) != 0);
    if (navigation >= 0) return navigation;
    NSString *typed = e.characters;
    if (typed.length == 1) {
        const unichar c = [typed characterAtIndex:0];
        if (c >= 0x20 && c < 0x7f) {
            *character = c;
            return GUIDE_KEY_CHARACTER;
        }
    }
    return -1;
}

@implementation H3Window
- (void)windowDidResize:(NSNotification *)note
{
    NSRect pixels = [self.contentView convertRectToBacking:self.contentView.bounds];
    layer.contentsScale = self.backingScaleFactor;
    layer.drawableSize = pixels.size;
    pthread_mutex_lock(&geometry_mutex);
    pixel_width = pixels.size.width;
    pixel_height = pixels.size.height;
    ++revision;
    pthread_mutex_unlock(&geometry_mutex);
}
- (void)windowDidChangeBackingProperties:(NSNotification *)note { [self windowDidResize:note]; }
- (void)windowDidBecomeKey:(NSNotification *)note { __atomic_store_n(&focused, true, __ATOMIC_RELEASE); }
- (void)windowWillClose:(NSNotification *)note { __atomic_store_n(&closed, true, __ATOMIC_RELEASE); }
- (void)windowDidResignKey:(NSNotification *)note
{
    port_window_input_lock();
    __atomic_store_n(&focused, false, __ATOMIC_RELEASE);
    memset(modifiers, 0, sizeof(modifiers));
    port_input_release_all();
    port_window_input_unlock();
    guide_keys_released(); // the guide's held arrows stop repeating
}
- (void)sendEvent:(NSEvent *)e
{
    const bool guide_took = guide_route(self, e);
    port_window_input_lock();
    switch (guide_took ? NSEventTypeApplicationDefined : e.type) {
    case NSEventTypeFlagsChanged: {
        unsigned key = e.keyCode;
        if (key < 128) {
            modifiers[key] = CGEventSourceKeyState(kCGEventSourceStateCombinedSessionState, key);
            port_input_key((e_port_key)port_window_key_code(key,0), modifiers[key]);
        }
        break;
    }
    case NSEventTypeKeyDown: case NSEventTypeKeyUp:
        if (!e.isARepeat) port_input_key((e_port_key)port_window_key_code(e.keyCode,0), e.type == NSEventTypeKeyDown);
        break;
    case NSEventTypeLeftMouseDown: case NSEventTypeLeftMouseUp: case NSEventTypeRightMouseDown:
    case NSEventTypeRightMouseUp: case NSEventTypeOtherMouseDown: case NSEventTypeOtherMouseUp:
        if ((unsigned)e.buttonNumber < k_port_mouse_button_count)
            port_input_mouse_button((e_port_mouse_button)e.buttonNumber, e.type == NSEventTypeLeftMouseDown ||
                e.type == NSEventTypeRightMouseDown || e.type == NSEventTypeOtherMouseDown);
        break;
    case NSEventTypeMouseMoved: case NSEventTypeLeftMouseDragged: case NSEventTypeRightMouseDragged:
    case NSEventTypeOtherMouseDragged: {
        NSRect bounds = self.contentView.bounds;
        NSPoint p = [self.contentView convertPoint:e.locationInWindow fromView:nil];
        port_input_mouse_position(p.x, NSMaxY(bounds)-p.y, bounds.size.width, bounds.size.height);
        if (port_input_mouse_raw()) port_input_mouse_raw_motion(e.deltaX, e.deltaY);
        else port_input_mouse_motion(e.deltaX, e.deltaY);
        break;
    }
    case NSEventTypeScrollWheel: port_input_mouse_wheel((e.scrollingDeltaY > 0) - (e.scrollingDeltaY < 0)); break;
    default: break;
    }
    port_window_input_unlock();
    // The game owns the keyboard: keys without Command go only to it. Passed on, AppKit turns Esc into
    // cancelOperation: (which leaves fullscreen) and beeps for every other key nothing handles. Command shortcuts
    // (Cmd-Q, Cmd-Ctrl-F, Cmd-H) still reach AppKit; NSApp matches key equivalents before this method runs.
    if ((e.type == NSEventTypeKeyDown || e.type == NSEventTypeKeyUp) &&
        !(e.modifierFlags & NSEventModifierFlagCommand))
        return;
    [super sendEvent:e];
}
@end

// ---- the display's refresh clock ----
// A CVDisplayLink on the window's display (the main display before a window opens) counts the panel's refreshes; the
// D3D device's vertical blank thread (port/sdk/d3d/null_device.cpp) waits on it, so the game's frame clock, Metal's
// presents and the panel share one clock instead of a software timer that drifts against the panel. The link runs on
// its own CoreVideo thread; it is started on first use and never stopped. CVDisplayLink is deprecated from macOS 15
// (CADisplayLink / CAMetalDisplayLink replace it there, but the former needs a run loop and the latter owns the
// layer's drawables, which the Metal backend acquires itself); it still runs on every macOS this port supports.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
static pthread_mutex_t refresh_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t refresh_cond = PTHREAD_COND_INITIALIZER;
static pthread_once_t refresh_once = PTHREAD_ONCE_INIT;
static unsigned long long refresh_count;
static CVDisplayLinkRef refresh_link;
static unsigned refresh_hz; // the nominal refresh rate, 0: no display link

static CVReturn refresh_tick(CVDisplayLinkRef, const CVTimeStamp *, const CVTimeStamp *, CVOptionFlags, CVOptionFlags *,
                             void *)
{
    pthread_mutex_lock(&refresh_mutex);
    ++refresh_count;
    pthread_cond_broadcast(&refresh_cond);
    pthread_mutex_unlock(&refresh_mutex);
    return kCVReturnSuccess;
}

static unsigned refresh_hz_of(CVDisplayLinkRef link, CGDirectDisplayID display)
{
    const CVTime period = CVDisplayLinkGetNominalOutputVideoRefreshPeriod(link);
    if (!(period.flags & kCVTimeIsIndefinite) && period.timeValue > 0 && period.timeScale > 0)
        return (unsigned)((double)period.timeScale / (double)period.timeValue + 0.5);
    CGDisplayModeRef mode = CGDisplayCopyDisplayMode(display);
    unsigned hz = 0;
    if (mode) {
        hz = (unsigned)(CGDisplayModeGetRefreshRate(mode) + .5);
        CGDisplayModeRelease(mode);
    }
    return hz != 0 ? hz : 60u; // built-in panels report 0: the MacBook Air's is 60 Hz
}

static void refresh_start(void)
{
    const CGDirectDisplayID display = CGMainDisplayID();
    CVDisplayLinkRef link = nullptr;
    if (CVDisplayLinkCreateWithCGDisplay(display, &link) != kCVReturnSuccess || !link) {
        port_write_error("port: display clock: no display link; the vertical blank keeps its software clock\n");
        return;
    }
    CVDisplayLinkSetOutputCallback(link, refresh_tick, nullptr);
    if (CVDisplayLinkStart(link) != kCVReturnSuccess) {
        CVDisplayLinkRelease(link);
        port_write_error("port: display clock: the display link did not start; the vertical blank keeps its software clock\n");
        return;
    }
    const unsigned hz = refresh_hz_of(link, display);
    pthread_mutex_lock(&refresh_mutex);
    refresh_link = link;
    refresh_hz = hz;
    pthread_mutex_unlock(&refresh_mutex);
    char line[96];
    snprintf(line, sizeof(line), "port: display clock: display link on display %u, %u Hz\n", (unsigned)display, hz);
    port_write_error(line);
}

// The window moved to another display: follow its refresh.
static void refresh_follow(CGDirectDisplayID display)
{
    pthread_mutex_lock(&refresh_mutex);
    CVDisplayLinkRef link = refresh_link;
    pthread_mutex_unlock(&refresh_mutex);
    if (!link || display == 0 || CVDisplayLinkGetCurrentCGDisplay(link) == display)
        return;
    if (CVDisplayLinkSetCurrentCGDisplay(link, display) != kCVReturnSuccess)
        return;
    const unsigned hz = refresh_hz_of(link, display);
    pthread_mutex_lock(&refresh_mutex);
    refresh_hz = hz;
    pthread_mutex_unlock(&refresh_mutex);
    char line[96];
    snprintf(line, sizeof(line), "port: display clock: now display %u, %u Hz\n", (unsigned)display, hz);
    port_write_error(line);
}
#pragma clang diagnostic pop

// The nominal refresh rate of the display the clock follows; 0 when there is no display link (HALO3_DISPLAY_CLOCK=0
// asks for none). Starts the link on first call. Any thread.
extern "C" unsigned int PORT_MS_ABI port_display_refresh_hz(void)
{
    static int off = -1;
    if (off < 0) {
        const char *text = getenv("HALO3_DISPLAY_CLOCK");
        off = text != nullptr && text[0] == '0' && text[1] == 0 ? 1 : 0;
    }
    if (off)
        return 0;
    pthread_once(&refresh_once, refresh_start);
    pthread_mutex_lock(&refresh_mutex);
    const unsigned hz = refresh_hz;
    pthread_mutex_unlock(&refresh_mutex);
    return hz;
}

// Waits for the refresh `refreshes` after *seen (the refresh count the caller last returned on) and stores the count
// it returns on. Already past it (the caller was late): returns at once on the latest refresh, so missed refreshes
// never come as a burst and the next wait stays on the display's grid. 1 on a refresh; 0 when none came within
// timeout_ms (the display slept, the link stopped) or there is no link: *seen is then the latest count.
extern "C" int PORT_MS_ABI port_display_refresh_wait(unsigned long long *seen, unsigned int refreshes,
                                                     unsigned int timeout_ms)
{
    if (port_display_refresh_hz() == 0)
        return 0;
    struct timespec deadline;
    clock_gettime(CLOCK_REALTIME, &deadline);
    deadline.tv_sec += timeout_ms / 1000u;
    deadline.tv_nsec += (long)(timeout_ms % 1000u) * 1000000l;
    if (deadline.tv_nsec >= 1000000000l) {
        deadline.tv_sec++;
        deadline.tv_nsec -= 1000000000l;
    }
    pthread_mutex_lock(&refresh_mutex);
    const unsigned long long target = *seen + (refreshes != 0 ? refreshes : 1u);
    int ticked = 1;
    while (refresh_count < target) {
        if (pthread_cond_timedwait(&refresh_cond, &refresh_mutex, &deadline) != 0 && refresh_count < target) {
            ticked = 0;
            break;
        }
    }
    *seen = refresh_count;
    pthread_mutex_unlock(&refresh_mutex);
    return ticked;
}

int port_window_open(const char *title, unsigned width, unsigned height)
{
    __block int ok = 0;
    on_main(^{
        if (!window) {
            window = [[H3Window alloc] initWithContentRect:NSMakeRect(0,0,width,height)
                styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskResizable|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable
                backing:NSBackingStoreBuffered defer:NO];
            window.releasedWhenClosed = NO;
            window.title = [NSString stringWithUTF8String:title];
            window.acceptsMouseMovedEvents = YES;
            window.delegate = window;
            layer = [CAMetalLayer layer];
            window.contentView.wantsLayer = YES;
            window.contentView.layer = layer;
            [window center];
            [window makeKeyAndOrderFront:nil];
            [window windowDidResize:[NSNotification notificationWithName:NSWindowDidResizeNotification object:window]];
            if (port_config_window_mode() == PORT_WINDOW_MODE_FULLSCREEN) [window toggleFullScreen:nil];
            __atomic_store_n(&closed, false, __ATOMIC_RELEASE);
            port_window_input_lock();
            port_input_keyboard_attach(1);
            port_window_input_unlock();
        }
        ok = window != nil;
    });
    return ok;
}
void port_window_extent(unsigned *w, unsigned *h, unsigned long *rev)
{
    pthread_mutex_lock(&geometry_mutex);
    if (w) *w = pixel_width;
    if (h) *h = pixel_height;
    if (rev) *rev = revision;
    pthread_mutex_unlock(&geometry_mutex);
}
@implementation H3Window (DisplayClock)
- (void)windowDidChangeScreen:(NSNotification *)note
{
    NSNumber *number = self.screen.deviceDescription[@"NSScreenNumber"];
    if (number) refresh_follow((CGDirectDisplayID)number.unsignedIntValue);
}
@end
int port_window_system(void) { return PORT_WINDOW_SYSTEM_METAL; }
void *port_window_native_display(void) { return NULL; }
uintptr_t port_window_native_window(void)
{
    __block uintptr_t result; on_main(^{result = (uintptr_t)(__bridge void *)layer;}); return result;
}
int port_window_has_viewporter(void) { return 0; }
int port_window_pump(void) { return !__atomic_load_n(&closed, __ATOMIC_ACQUIRE); }
int port_window_is_focused(void) { return __atomic_load_n(&focused, __ATOMIC_ACQUIRE); }
void port_window_close(void) { on_main(^{ [window close]; window = nil; layer = nil; }); }
extern "C" void port_window_poll_input(void) {} // AppKit delivers events on the main run loop.
extern "C" void port_window_cursor_mode_changed(void)
{
    dispatch_async(dispatch_get_main_queue(), ^{ CGAssociateMouseAndMouseCursorPosition(!port_input_mouse_capture()); });
}
int port_clipboard_host_set(const char *text)
{
    __block int ok = 0;
    on_main(^{ NSString *s = [NSString stringWithUTF8String:text]; if (s) {
        [NSPasteboard.generalPasteboard clearContents]; ok = [NSPasteboard.generalPasteboard setString:s forType:NSPasteboardTypeString];
    }});
    return ok;
}
int port_clipboard_host_get(char *text, unsigned long capacity)
{
    __block int ok = 0;
    on_main(^{ NSString *s = [NSPasteboard.generalPasteboard stringForType:NSPasteboardTypeString];
        ok = [s getCString:text maxLength:capacity encoding:NSUTF8StringEncoding]; });
    return ok;
}

extern "C" void PORT_MS_ABI port_write_error(const char *s)
{
    size_t left = strlen(s);
    while (left) {
        ssize_t n = write(STDERR_FILENO, s, left);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        s += n; left -= n;
    }
}
extern "C" void PORT_MS_ABI port_exit(int code) { port_input_hardware_shutdown(); _exit(code); }
extern "C" void PORT_MS_ABI port_run_atexit(void) {}
// A dedicated stack keeps game main and its fibers independent of the AppKit run loop.
struct GameArgs { int argc; char **argv; };
static void *game_thread(void *context)
{
    GameArgs args = *static_cast<GameArgs *>(context);
    @autoreleasepool {
        port_install_crash_handler();
        if (args.argc >= 2 && !strcmp(args.argv[1], "--metal-smoke")) {
            NSString *path = args.argc >= 3 ? [NSString stringWithUTF8String:args.argv[2]] :
                [NSBundle.mainBundle pathForResource:@"halo3" ofType:@"metallib"];
            port_exit(port_metal_smoke(path.fileSystemRepresentation ?: "halo3.metallib", args.argc >= 4 ? args.argv[3] : nullptr));
        }
        int result = port_game_main();
        port_exit_flush();
        port_exit(result);
    }
    return nullptr;
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        [NSApp finishLaunching];
        [NSApp activateIgnoringOtherApps:YES];
        port_config_init();
        port_protect_poisoned_data();
        static GameArgs args = {argc, argv};
        pthread_t thread;
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        pthread_attr_setstacksize(&attr, 8 * 1024 * 1024);
        int failed = pthread_create(&thread, &attr, game_thread, &args);
        pthread_attr_destroy(&attr);
        if (failed) return 1;
        pthread_detach(thread);
        [NSApp run];
    }
    return 0;
}

#include "config_host.h"
// The main display's panel: its native pixel size (the mode IOKit flags native, kDisplayModeNativeFlag), not the
// current mode's backing size. A scaled "looks like" mode on a Retina panel has a backing store of twice its points
// (1680x1050 points on a 2560x1600 panel is 3360x2100 pixels), larger than the panel itself. Falls back to the current
// mode's pixels when no mode is flagged native. The refresh rate is the current mode's.
void port_config_host_display_mode(port_display_mode *out)
{
    enum { native_flag = 0x02000000 }; // IOKit/graphics/IOGraphicsTypes.h kDisplayModeNativeFlag
    CGDirectDisplayID id = CGMainDisplayID();
    CGDisplayModeRef mode = CGDisplayCopyDisplayMode(id);
    *out = {};
    if (mode) {
        out->width = (unsigned)CGDisplayModeGetPixelWidth(mode);
        out->height = (unsigned)CGDisplayModeGetPixelHeight(mode);
        out->hz = (unsigned)(CGDisplayModeGetRefreshRate(mode) + .5);
        CGDisplayModeRelease(mode);
    }
    NSDictionary *options = @{(__bridge NSString *)kCGDisplayShowDuplicateLowResolutionModes : @YES};
    CFArrayRef modes = CGDisplayCopyAllDisplayModes(id, (__bridge CFDictionaryRef)options);
    if (!modes) return;
    unsigned long long best = 0;
    for (CFIndex i = 0; i < CFArrayGetCount(modes); i++) {
        CGDisplayModeRef candidate = (CGDisplayModeRef)CFArrayGetValueAtIndex(modes, i);
        if (!(CGDisplayModeGetIOFlags(candidate) & native_flag)) continue;
        unsigned width = (unsigned)CGDisplayModeGetPixelWidth(candidate);
        unsigned height = (unsigned)CGDisplayModeGetPixelHeight(candidate);
        if ((unsigned long long)width * height > best) {
            best = (unsigned long long)width * height;
            out->width = width;
            out->height = height;
        }
    }
    CFRelease(modes);
}
