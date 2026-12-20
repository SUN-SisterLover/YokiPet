#include "yokipet/platform.h"
#include "macos_internal.h"
#include "../ui/color_picker.h"
#include "../ui/color_board.h"

#ifdef __APPLE__
#import <Cocoa/Cocoa.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_properties.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <unistd.h>

/* Use the macOS screen sampler so consent and Retina coordinates stay native. */
static NSColorSampler *screen_sampler;
static YokiPetApp *sampler_app;

void yokipet_color_pick_start(YokiPetApp *app) {
    if (@available(macOS 10.15, *)) {
        sampler_app = app;
        screen_sampler = [[NSColorSampler alloc] init];
        [screen_sampler showSamplerWithSelectionHandler:^(NSColor *picked) {
            NSColor *rgb = [picked colorUsingColorSpace:[NSColorSpace sRGBColorSpace]];
            if (rgb) {
                char hex[7];
                SDL_snprintf(hex, sizeof(hex), "%02X%02X%02X",
                    (unsigned)SDL_round(rgb.redComponent * 255),
                    (unsigned)SDL_round(rgb.greenComponent * 255),
                    (unsigned)SDL_round(rgb.blueComponent * 255));
                if (sampler_app && SDL_SetClipboardText(hex))
                    yokipet_color_board_picked(sampler_app, hex);
            }
            [screen_sampler release];
            screen_sampler = nil;
            sampler_app = NULL;
        }];
    }
}

bool yokipet_color_active(const YokiPetApp *app) { (void)app; return screen_sampler != nil; }
bool yokipet_color_event(YokiPetApp *app, const SDL_Event *event) { (void)app; (void)event; return false; }
void yokipet_color_update(YokiPetApp *app) { (void)app; }
void yokipet_color_close(YokiPetApp *app) { if (sampler_app == app) sampler_app = NULL; }

static int instance_lock = -1;
static YokiPetPlatform *active_platform;
static NSObject *instance_observer;
static bool instance_show_pending;

/* SDL 3.2's pinned Cocoa tray layout; kept local to the platform adapter. */
typedef struct YokiPetSDLTrayMenu { NSMenu *menu; } YokiPetSDLTrayMenu;
typedef struct YokiPetSDLTray {
    NSStatusBar *status_bar; NSStatusItem *status_item; YokiPetSDLTrayMenu *menu;
} YokiPetSDLTray;

@interface YokiPetTrayTarget : NSObject {
    NSStatusItem *item_; NSMenu *menu_; YokiPetTrayClick callback_;
    YokiPetModalTick modal_tick_; void *userdata_;
}
- (id)initWithItem:(NSStatusItem *)item menu:(NSMenu *)menu
    callback:(YokiPetTrayClick)callback modalTick:(YokiPetModalTick)modalTick
    userdata:(void *)userdata;
- (void)clicked:(id)sender;
- (void)tickModal:(NSTimer *)timer;
- (void)unbind;
@end

@implementation YokiPetTrayTarget
- (id)initWithItem:(NSStatusItem *)item menu:(NSMenu *)menu
    callback:(YokiPetTrayClick)callback modalTick:(YokiPetModalTick)modalTick
    userdata:(void *)userdata {
    self = [super init];
    if (self) { item_ = item; menu_ = menu; callback_ = callback;
        modal_tick_ = modalTick; userdata_ = userdata; }
    return self;
}
- (void)clicked:(id)sender {
    (void)sender;
    NSEvent *event = [NSApp currentEvent];
    if ([event type] == NSEventTypeLeftMouseUp) callback_(userdata_);
    else {
        if (modal_tick_) modal_tick_(userdata_);
        NSTimer *timer = modal_tick_ ? [NSTimer timerWithTimeInterval:1.0 / 60.0
            target:self selector:@selector(tickModal:) userInfo:nil repeats:YES] : nil;
        if (timer) [[NSRunLoop currentRunLoop] addTimer:timer
            forMode:NSRunLoopCommonModes];
        [NSMenu popUpContextMenu:menu_ withEvent:event forView:[item_ button]];
        [timer invalidate];
    }
}
- (void)tickModal:(NSTimer *)timer {
    (void)timer;
    if (modal_tick_) modal_tick_(userdata_);
}
- (void)unbind {
    [[item_ button] setTarget:nil]; [[item_ button] setAction:nil];
    [item_ setMenu:menu_];
}
@end

static YokiPetTrayTarget *tray_target;

@interface YokiPetModalTarget : NSObject { YokiPetModalTick callback_; void *userdata_; }
- (id)initWithCallback:(YokiPetModalTick)callback userdata:(void *)userdata;
- (void)tick:(NSTimer *)timer;
@end
@implementation YokiPetModalTarget
- (id)initWithCallback:(YokiPetModalTick)callback userdata:(void *)userdata {
    self = [super init];
    if (self) { callback_ = callback; userdata_ = userdata; }
    return self;
}
- (void)tick:(NSTimer *)timer { (void)timer; callback_(userdata_); }
@end

static NSWindow *native_window(YokiPetPlatform *platform) {
    return (__bridge NSWindow *)SDL_GetPointerProperty(SDL_GetWindowProperties(platform->window),
        SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, NULL);
}

static void configure_capture_window(NSWindow *window) {
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    [window setSharingType:NSWindowSharingReadOnly];
}

static void show_instance(void) {
    if (!active_platform) { instance_show_pending = true; return; }
    NSWindow *window = native_window(active_platform); configure_capture_window(window);
    [window orderFrontRegardless];
    [NSApp activateIgnoringOtherApps:YES];
    instance_show_pending = false;
}

@interface YokiPetInstanceObserver : NSObject
- (void)showWindow:(NSNotification *)notification;
@end
@implementation YokiPetInstanceObserver
- (void)showWindow:(NSNotification *)notification {
    if (![NSThread isMainThread]) {
        [self performSelectorOnMainThread:@selector(showWindow:)
            withObject:notification waitUntilDone:NO];
        return;
    }
    show_instance();
}
@end

static void observe_instance(void) {
    if (instance_observer) return;
    instance_observer = [[YokiPetInstanceObserver alloc] init];
    [[NSDistributedNotificationCenter defaultCenter] addObserver:instance_observer
        selector:@selector(showWindow:) name:@"com.yokipet.desktop.show" object:nil
        suspensionBehavior:NSNotificationSuspensionBehaviorDeliverImmediately];
}
YokiPetResult yokipet_platform_init(YokiPetPlatform *platform, SDL_Window *window,
    YokiPetInputState *input, YokiPetError *error) {
    memset(platform, 0, sizeof(*platform));
    platform->window = window;
    platform->input = input;
    platform->window_opacity = 1.0f;
    platform->wake_event_type = SDL_RegisterEvents(1);
    if (platform->wake_event_type == (Uint32)-1) {
        yokipet_error_set(error, YOKIPET_ERROR_PLATFORM,
            "Cannot reserve the macOS input wake event");
        return YOKIPET_ERROR_PLATFORM;
    }
    active_platform = platform;
    configure_capture_window(native_window(platform));
    YokiPetError input_error = {0};
    if (!yokipet_macos_input_start(platform, &input_error))
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "%s", input_error.message);
    if (instance_show_pending) show_instance();
    return YOKIPET_OK;
}
void yokipet_platform_shutdown(YokiPetPlatform *platform) {
    yokipet_macos_input_stop(platform);
    if (active_platform == platform) active_platform = NULL;
}
void yokipet_platform_stack_below(SDL_Window *window, SDL_Window *above) {
    NSWindow *lower = (__bridge NSWindow *)SDL_GetPointerProperty(SDL_GetWindowProperties(window),
        SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, NULL);
    NSWindow *upper = (__bridge NSWindow *)SDL_GetPointerProperty(SDL_GetWindowProperties(above),
        SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, NULL);
    if (lower && upper) [lower orderWindow:NSWindowBelow relativeTo:upper.windowNumber];
}

bool yokipet_platform_reference_passthrough(SDL_Window *window, bool enabled) {
    NSWindow *native = (__bridge NSWindow *)SDL_GetPointerProperty(SDL_GetWindowProperties(window),
        SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, NULL);
    [native setIgnoresMouseEvents:enabled];
    return native != nil;
}
void yokipet_platform_set_click_through(YokiPetPlatform *platform,
    bool forced, bool pointer_transparent) {
    [native_window(platform) setIgnoresMouseEvents:forced || pointer_transparent];
}
bool yokipet_platform_set_opacity(YokiPetPlatform *platform, float opacity) {
    if (!platform || !platform->window) return false;
    if (!SDL_SetWindowOpacity(platform->window, opacity)) return false;
    platform->window_opacity = opacity;
    return true;
}
float yokipet_platform_get_opacity(const YokiPetPlatform *platform) {
    return platform ? platform->window_opacity : 1.0f;
}
bool yokipet_platform_present(YokiPetPlatform *platform, int width, int height) {
    (void)width; (void)height;
    return platform && platform->window && SDL_GL_SwapWindow(platform->window);
}
bool yokipet_platform_frame_alpha(const YokiPetPlatform *platform,
    int width, int height, int x, int y, uint8_t *alpha) {
    (void)platform; (void)width; (void)height; (void)x; (void)y; (void)alpha;
    return false;
}
void yokipet_platform_set_visible(YokiPetPlatform *platform, bool visible) {
    if (!platform || !platform->window) return;
    visible ? SDL_ShowWindow(platform->window) : SDL_HideWindow(platform->window); if (visible) configure_capture_window(native_window(platform));
}
bool yokipet_platform_pointer_local(YokiPetPlatform *platform, double screen_x,
    double screen_y, float *local_x, float *local_y) {
    int x, y, width, height;
    if (!platform || !local_x || !local_y ||
        !SDL_GetWindowPosition(platform->window, &x, &y) ||
        !SDL_GetWindowSize(platform->window, &width, &height)) return false;
    *local_x = (float)(screen_x - x); *local_y = (float)(screen_y - y);
    return *local_x >= 0 && *local_x < width && *local_y >= 0 && *local_y < height;
}
bool yokipet_platform_relative_pointer(YokiPetPlatform *platform,
    double *x, double *y) {
    (void)platform; (void)x; (void)y;
    return false;
}
void yokipet_platform_relative_pointer_reset(YokiPetPlatform *platform) {
    (void)platform;
}
void yokipet_platform_set_always_on_top(YokiPetPlatform *platform, bool enabled) {
    [native_window(platform) setLevel:enabled ? NSFloatingWindowLevel : NSNormalWindowLevel];
}
void yokipet_platform_raise_window(SDL_Window *window) {
    if (!window) return;
    SDL_ShowWindow(window);
    SDL_RaiseWindow(window);
    NSWindow *native = (__bridge NSWindow *)SDL_GetPointerProperty(
        SDL_GetWindowProperties(window), SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, NULL);
    configure_capture_window(native);
    [NSApp activateIgnoringOtherApps:YES];
    [native makeKeyAndOrderFront:nil];
}

bool yokipet_platform_set_geometry(YokiPetPlatform *platform,
    int x, int y, int width, int height) {
    if (!platform || !platform->window) return false;
    int current_width, current_height;
    if ((!SDL_GetWindowSize(platform->window, &current_width, &current_height) ||
        current_width != width || current_height != height) &&
        !SDL_SetWindowSize(platform->window, width, height)) return false;
    int current_x, current_y;
    if (!SDL_GetWindowPosition(platform->window, &current_x, &current_y) ||
        current_x != x || current_y != y)
        SDL_SetWindowPosition(platform->window, x, y);
    return true;
}
void yokipet_platform_begin_drag(YokiPetPlatform *platform,
    YokiPetModalTick modal_tick, void *userdata) {
    NSWindow *window = native_window(platform);
    YokiPetModalTarget *target = modal_tick ? [[YokiPetModalTarget alloc]
        initWithCallback:modal_tick userdata:userdata] : nil;
    if (modal_tick) modal_tick(userdata);
    NSTimer *timer = target ? [NSTimer timerWithTimeInterval:1.0 / 60.0
        target:target selector:@selector(tick:) userInfo:nil repeats:YES] : nil;
    if (timer) [[NSRunLoop currentRunLoop] addTimer:timer
        forMode:NSRunLoopCommonModes];
    [window performWindowDragWithEvent:[NSApp currentEvent]];
    [timer invalidate];
    if (modal_tick) modal_tick(userdata);
    [target release];
}
bool yokipet_platform_dynamic_hit_supported(void) {
    return yokipet_macos_input_supported();
}

bool yokipet_platform_open_directory(const char *path) {
    if (!path || !path[0]) return false;
    @autoreleasepool {
        NSString *directory = [NSString stringWithUTF8String:path];
        return directory && [[NSWorkspace sharedWorkspace]
            openURL:[NSURL fileURLWithPath:directory isDirectory:YES]];
    }
}

void yokipet_platform_set_tray_callbacks(void *tray,
    YokiPetTrayClick left_click, YokiPetModalTick modal_tick,
    void *userdata) {
    YokiPetSDLTray *native = tray;
    if (tray_target) {
        [tray_target unbind]; [tray_target release]; tray_target = nil;
    }
    if (!native || !left_click || !native->status_item || !native->menu) return;
    tray_target = [[YokiPetTrayTarget alloc] initWithItem:native->status_item
        menu:native->menu->menu callback:left_click modalTick:modal_tick
        userdata:userdata];
    [native->status_item setMenu:nil];
    [[native->status_item button] setTarget:tray_target];
    [[native->status_item button] setAction:@selector(clicked:)];
    [[native->status_item button] sendActionOn:NSEventMaskLeftMouseUp |
        NSEventMaskRightMouseUp];
}
bool yokipet_platform_single_instance_begin(void) {
    char path[96]; snprintf(path, sizeof(path), "/tmp/yoki-pet-%lu.lock",
        (unsigned long)getuid());
    instance_lock = open(path, O_CREAT | O_RDWR, 0600);
    if (instance_lock < 0 || flock(instance_lock, LOCK_EX | LOCK_NB) == 0) {
        observe_instance(); return true;
    }
    [[NSDistributedNotificationCenter defaultCenter]
        postNotificationName:@"com.yokipet.desktop.show" object:nil
        userInfo:nil deliverImmediately:YES];
    close(instance_lock); instance_lock = -1; return false;
}
bool yokipet_platform_single_instance_take_wake(void) { return false; }
void yokipet_platform_single_instance_end(void) {
    if (instance_lock >= 0) close(instance_lock);
    instance_lock = -1;
    if (instance_observer) {
        [[NSDistributedNotificationCenter defaultCenter] removeObserver:instance_observer];
        [instance_observer release]; instance_observer = nil;
    }
}
YokiPetResult yokipet_platform_set_autostart(bool enabled, YokiPetError *error) {
    @autoreleasepool {
        NSString *directory = [NSHomeDirectory()
            stringByAppendingPathComponent:@"Library/LaunchAgents"];
        NSString *path = [directory
            stringByAppendingPathComponent:@"com.yokipet.desktop.plist"];
        NSFileManager *files = [NSFileManager defaultManager];
        if (!enabled) {
            if (![files fileExistsAtPath:path] || [files removeItemAtPath:path error:nil])
                return YOKIPET_OK;
            yokipet_error_set(error, YOKIPET_ERROR_IO, "Cannot remove macOS launch agent");
            return YOKIPET_ERROR_IO;
        }
        NSString *executable = [[NSBundle mainBundle] executablePath];
        if (!executable || ![files createDirectoryAtPath:directory
            withIntermediateDirectories:YES attributes:nil error:nil]) {
            yokipet_error_set(error, YOKIPET_ERROR_IO, "Cannot create macOS launch agent directory");
            return YOKIPET_ERROR_IO;
        }
        NSDictionary *plist = @{ @"Label": @"com.yokipet.desktop",
            @"ProgramArguments": @[executable, @"--autostart"], @"RunAtLoad": @YES };
        if ([plist writeToFile:path atomically:YES]) return YOKIPET_OK;
        yokipet_error_set(error, YOKIPET_ERROR_IO, "Cannot write macOS launch agent");
        return YOKIPET_ERROR_IO;
    }
}
YokiPetMenuAction yokipet_platform_context_menu(YokiPetPlatform *platform,
    const YokiPetMenuLabels *labels) {
    return yokipet_macos_context_menu(platform, labels);
}
YokiPetResult yokipet_platform_embedded_assets(const char *target, YokiPetError *error) {
    (void)target; (void)error; return YOKIPET_ERROR_PLATFORM;
}
#endif
