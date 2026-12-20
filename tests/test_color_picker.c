#include "test.h"
#include "color_picker.h"
#include "color_board.h"
#include "radial_menu.h"
#include "reference_snip.h"
#include "ui_icons.h"
#include "yokipet/i18n.h"
#include <SDL3/SDL_opengl.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#endif

int yokipet_test_failures;
void test_reference_visual(YokiPetApp *app);
void test_floating_visual(YokiPetApp *app);

static void samples(void) {
    const SDL_PixelFormat formats[] = { SDL_PIXELFORMAT_BGRX32, SDL_PIXELFORMAT_RGBA32 };
    for (size_t i = 0; i < SDL_arraysize(formats); ++i) {
        SDL_Surface *s = SDL_CreateSurface(3, 2, formats[i]);
        CHECK(s != NULL);
        if (!s) return;
        CHECK(SDL_FillSurfaceRect(s, NULL, SDL_MapSurfaceRGB(s, 255,255,255)));
        CHECK(SDL_WriteSurfacePixel(s, 0, 0, 0,0,0,255));
        CHECK(SDL_WriteSurfacePixel(s, 2, 1, 3,161,254,255));
        char hex[7];
        SDL_Color color;
        CHECK(yokipet_color_sample(s,(SDL_Point){0,0},&color,hex) && !strcmp(hex,"000000"));
        CHECK(yokipet_color_sample(s,(SDL_Point){1,0},&color,hex) && !strcmp(hex,"FFFFFF"));
        CHECK(yokipet_color_sample(s,(SDL_Point){2,1},&color,hex) && !strcmp(hex,"03A1FE"));
        CHECK(color.r==3 && color.g==161 && color.b==254);
        CHECK(!yokipet_color_sample(s,(SDL_Point){-1,0},&color,hex));
        CHECK(!yokipet_color_sample(s,(SDL_Point){3,1},&color,hex));
        CHECK(!yokipet_color_sample(s,(SDL_Point){2,2},&color,hex));
        SDL_DestroySurface(s);
    }
    SDL_Rect screen = {-1920, -160, 1920, 1080};
    for (int factor = 4; factor <= 8; ++factor) {
        int w = 208 * factor / 4, h = 194 * factor / 4;
        for (int i = 0; i < 4; ++i) {
            SDL_Point cursor = {screen.x + (i & 1 ? screen.w - 1 : 0),
                screen.y + (i & 2 ? screen.h - 1 : 0)};
            SDL_Point at = yokipet_color_position(screen, cursor, w, h, 22);
            SDL_Rect panel = {at.x, at.y, w, h};
            CHECK(!SDL_PointInRect(&cursor, &panel));
            CHECK(at.x >= screen.x && at.x + w <= screen.x + screen.w);
            CHECK(at.y >= screen.y && at.y + h <= screen.y + screen.h);
        }
    }
    const YokiPetRadialItem *items = yokipet_radial_items();
    _Static_assert(YOKIPET_RADIAL_COUNT == 10, "Wheel must retain ten petals");
    CHECK(items[3].icon == YOKIPET_UI_ICON_REFERENCE);
    CHECK(items[4].icon == YOKIPET_UI_ICON_PICKER && items[4].run == yokipet_color_pick &&
        strcmp(items[4].label, "屏幕取色") == 0);
    CHECK(items[5].icon == YOKIPET_UI_ICON_PALETTE && items[5].run == yokipet_color_board_open &&
        strcmp(items[5].label, "调色板") == 0);
    CHECK(items[9].run);
}

static char clipboard[16];
static bool fail_copy;
static bool SDLCALL copy_text(const char *text) {
    if (fail_copy) return false;
    SDL_strlcpy(clipboard, text, sizeof(clipboard));
    return true;
}

static SDL_Window *find_window(const char *title) {
    int n = 0;
    SDL_Window **windows = SDL_GetWindows(&n);
    SDL_Window *result = NULL;
    for (int i = 0; i < n; ++i) {
        if (strcmp(SDL_GetWindowTitle(windows[i]),title) == 0) result = windows[i];
    }
    SDL_free(windows);
    return result;
}

static void pump(YokiPetApp *app) {
    for (int i = 0; i < 8; ++i) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) yokipet_color_event(app, &event);
        yokipet_color_update(app);
        SDL_Delay(12);
    }
}

/* Optional, interactive smoke test. Only save the test card, never the desktop. */
static void save_panel(YokiPetApp *app, const char *file) {
    SDL_Window *window = find_window("YokiPet - Color");
    CHECK(window != NULL);
    if (!window) return;
    SDL_Rect bounds, rect;
    SDL_GetWindowPosition(window, &rect.x, &rect.y);
    SDL_GetWindowSize(window, &rect.w, &rect.h);
    SDL_Surface *desktop = yokipet_grab_desktop(app->window, &bounds);
    CHECK(desktop != NULL);
    if (!desktop) return;
    rect.x -= bounds.x;
    rect.y -= bounds.y;
    SDL_Surface *panel = SDL_CreateSurface(rect.w,rect.h,SDL_PIXELFORMAT_RGB24);
    CHECK(panel && SDL_BlitSurface(desktop,&rect,panel,NULL));
    if (panel) {
        char hex[7];
        SDL_Color color;
        bool receipt = rect.h < rect.w/2;
        SDL_Point swatch = {rect.w*35/208, receipt ? rect.h/2 : rect.h*130/194};
        CHECK(yokipet_color_sample(panel,swatch,&color,hex) && !strcmp(hex,"03A1FE"));
        if (!receipt) {
            SDL_Point center = {rect.w/2, rect.h*56/194};
            CHECK(yokipet_color_sample(panel,center,&color,hex) && !strcmp(hex,"03A1FE"));
        }
        CHECK(SDL_SaveBMP(panel,file));
    }
    SDL_DestroySurface(panel);
    SDL_DestroySurface(desktop);
}

/* Read the real menu from its back buffer without showing a test pet. */
static void wheel_preview(YokiPetApp *app) {
    SDL_strlcpy(app->asset_root, YOKIPET_TEST_ASSETS, sizeof(app->asset_root));
    YokiPetRadialMenu *menu = app->radial = yokipet_radial_menu_create(app);
    CHECK(menu && menu->ready && menu->labels);
    if (!menu) return;
    SDL_Window *overlay = menu->overlay;
    if (overlay) {
        CHECK(SDL_SetWindowSize(overlay,560,560));
        CHECK(SDL_SyncWindow(overlay));
        CHECK(SDL_GL_MakeCurrent(overlay,menu->overlay_context));
        menu->overlay = NULL;
    }
    menu->open = true;
    menu->open_ns = SDL_GetTicksNS() - SDL_NS_PER_SECOND;
    menu->radius = 560 * YOKIPET_RADIAL_RADIUS_FACTOR;
    menu->center_x = menu->center_y = 280;
    YokiPetError error = {0};
    YokiPetPet *sample = yokipet_pet_create(&error);
    CHECK(sample && yokipet_pet_load(sample,YOKIPET_TEST_ASSETS "/windows-icon.png",&error) == YOKIPET_OK);
    YokiPetModelAdjustment fit = {.scale_percent=55};
    YokiPetTimerBar hidden = {.selected=-1};
    glViewport(0,0,560,560);
    if (app->config.app.theme == YOKIPET_THEME_DARK) glClearColor(.14f,.12f,.16f,1);
    else glClearColor(1,.969f,.929f,1);
    glReadBuffer(GL_BACK);
    SDL_Surface *out = SDL_CreateSurface(560,560,SDL_PIXELFORMAT_RGBA32);
    CHECK(out != NULL);
    if (out) {
        const char *names[] = {"wheel-open.bmp","wheel.bmp","wheel-timer.bmp","wheel-palette.bmp","wheel-search.bmp"};
        for (size_t i=0;i<SDL_arraysize(names);++i) {
            menu->highlight[4] = i==1 ? 1.f : 0.f;
            menu->highlight[5] = i==3 ? 1.f : 0.f;
            menu->highlight[6] = i==4 ? 1.f : 0.f;
            menu->highlight[2] = i==2 ? 1.f : 0.f;
            app->timer_bar.visible = i==2;
            glClear(GL_COLOR_BUFFER_BIT);
            if (sample) yokipet_pet_draw(sample,560,560,false,&fit,0,&hidden,false);
            yokipet_radial_menu_draw(app,560,560);
            glReadPixels(0,0,560,560,GL_RGBA,GL_UNSIGNED_BYTE,out->pixels);
            CHECK(SDL_FlipSurface(out,SDL_FLIP_VERTICAL));
            CHECK(SDL_SaveBMP(out,names[i]));
            CHECK(glGetError()==GL_NO_ERROR);
        }
        app->timer_bar.visible = false;
        menu->highlight[2] = menu->highlight[5] = menu->highlight[6] = 0.f;
        SDL_DestroySurface(out);
    }
    if (sample) yokipet_pet_destroy(sample);
    menu->overlay = overlay;
    menu->open = false;
    SDL_GL_MakeCurrent(app->window,app->gl_context);
}

static void visual(YokiPetApp *app) {
    SDL_Rect display;
    if (!SDL_GetDisplayBounds(SDL_GetPrimaryDisplay(), &display)) { CHECK(false); return; }
    SDL_Rect bounds = {display.x+80, display.y+80, 640, 480};
    SDL_Surface *s = SDL_CreateSurface(bounds.w, bounds.h, SDL_PIXELFORMAT_BGRX32);
    CHECK(s != NULL);
    if (!s) return;
    SDL_FillSurfaceRect(s, NULL, SDL_MapSurfaceRGB(s, 168,199,244));
    for (int y=0; y<bounds.h; ++y) {
        SDL_Rect line = {0,y,30+y,1};
        SDL_FillSurfaceRect(s, &line, SDL_MapSurfaceRGB(s, 90,120,210));
    }
    SDL_WriteSurfacePixel(s, 130,100, 3,161,254,255);
    CHECK(yokipet_color_begin(app,s,bounds,copy_text));
    pump(app);
    SDL_Window *window = find_window("YokiPet - Color picker");
    CHECK(window && yokipet_color_active(app));
    if (!window) return;
    SDL_Event motion = {0};
    motion.type = SDL_EVENT_MOUSE_MOTION;
    motion.motion.windowID = SDL_GetWindowID(window);
    motion.motion.x = 130; motion.motion.y = 100;
    CHECK(yokipet_color_event(app,&motion));
    pump(app);
    save_panel(app,"picker-card.bmp");
    SDL_Event click = {0};
    click.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    click.button.windowID = motion.motion.windowID;
    click.button.button = SDL_BUTTON_LEFT;
    click.button.x = 130; click.button.y = 100;
    CHECK(yokipet_color_event(app,&click));
    click.type = SDL_EVENT_MOUSE_BUTTON_UP;
    CHECK(yokipet_color_event(app,&click));
    fail_copy = true;
    yokipet_color_update(app);
    CHECK(yokipet_color_active(app) && !*clipboard);
    pump(app);
    save_panel(app,"picker-copy-failed.bmp");
    fail_copy = false;
    SDL_Event key = {0};
    key.type = SDL_EVENT_KEY_DOWN;
    key.key.windowID = motion.motion.windowID;
    key.key.key = SDLK_RETURN;
    CHECK(yokipet_color_event(app,&key));
    pump(app);
    CHECK(!yokipet_color_active(app));
    CHECK(!strcmp(clipboard, "03A1FE"));
    save_panel(app,"picker-receipt.bmp");
    SDL_Delay(920);
    yokipet_color_update(app);
    CHECK(!app->color_picker && !find_window("YokiPet - Color"));

    /* Reopen and exercise cancel without ever invoking the real clipboard. */
    for (int i = 0; i < 3; ++i) {
        s = SDL_CreateSurface(bounds.w,bounds.h,SDL_PIXELFORMAT_BGRX32);
        if (!s) { CHECK(false); return; }
        SDL_FillSurfaceRect(s,NULL,SDL_MapSurfaceRGB(s,241,26,10));
        CHECK(yokipet_color_begin(app,s,bounds,copy_text));
        window = find_window("YokiPet - Color picker");
        if (!window) { CHECK(false); return; }
        click.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        click.button.windowID = SDL_GetWindowID(window);
        click.button.button = i == 0 ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT;
        CHECK(yokipet_color_event(app,&click));
        if (i == 1) {
            SDL_Event lost = {0};
            lost.type = SDL_EVENT_WINDOW_FOCUS_LOST;
            lost.window.windowID = click.button.windowID;
            CHECK(yokipet_color_event(app,&lost));
        }
        click.type = SDL_EVENT_MOUSE_BUTTON_UP;
        CHECK(yokipet_color_event(app,&click));
        yokipet_color_update(app);
        CHECK(!yokipet_color_active(app));
        CHECK(!strcmp(clipboard, i == 2 ? "F11A0A" : "03A1FE"));
        if (i < 2) CHECK(!app->color_picker);
    }
    /* Exercise actual full-screen capture from the petal, but never change
       the user's clipboard. */
    yokipet_radial_menu_activate(app,4);
    pump(app);
    window = find_window("YokiPet - Color picker");
    CHECK(window && yokipet_color_active(app));
    if (window) {
        SDL_Rect extent;
        CHECK(SDL_GetWindowPosition(window,&extent.x,&extent.y));
        CHECK(SDL_GetWindowSize(window,&extent.w,&extent.h));
        int count = 0;
        SDL_DisplayID *displays = SDL_GetDisplays(&count);
        CHECK(displays && count > 0);
        for (int i=0; i<count; ++i) {
            SDL_Rect screen, overlap;
            CHECK(SDL_GetDisplayBounds(displays[i],&screen));
            CHECK(SDL_GetRectIntersection(&extent,&screen,&overlap) && SDL_RectsEqual(&screen,&overlap));
        }
        SDL_free(displays);
        CHECK(SDL_GL_GetCurrentContext() == app->gl_context);
        key.key.windowID = SDL_GetWindowID(window);
        key.key.key = SDLK_ESCAPE;
        CHECK(yokipet_color_event(app,&key));
        yokipet_color_update(app);
        CHECK(!app->color_picker);
    }
}

/* Use only a private clipboard. The normal test uses SDL's dummy driver.
 * On Windows the optional integration test uses a separate window station,
 * so a failed setup must return before the first clipboard operation. */
static void clipboard_test(void) {
    SDL_Surface *s = SDL_CreateSurface(1,1,SDL_PIXELFORMAT_BGRX32);
    CHECK(s != NULL);
    if (!s) return;
    char hex[7] = {0};
    SDL_Color color;
    CHECK(SDL_WriteSurfacePixel(s,0,0,3,161,254,255));
    CHECK(yokipet_color_sample(s,(SDL_Point){0,0},&color,hex));
    SDL_DestroySurface(s);
    CHECK(SDL_SetClipboardText(hex));
    char *value = SDL_GetClipboardText();
    CHECK(value && !strcmp(value,"03A1FE"));
    SDL_free(value);
}

#ifdef _WIN32
static int windows_clipboard_test(void) {
    HWINSTA original = GetProcessWindowStation();
    HWINSTA station = CreateWindowStationW(NULL,0,MAXIMUM_ALLOWED,NULL);
    if (!original || !station || original == station || !SetProcessWindowStation(station)) {
        fprintf(stderr,"station %p error %lu\n",(void*)station,GetLastError());
        return 10;
    }
    HDESK desktop = CreateDesktopW(L"YokiPet",NULL,NULL,0,MAXIMUM_ALLOWED,NULL);
    USEROBJECTFLAGS flags;
    if (!desktop || !SetThreadDesktop(desktop) ||
        !GetUserObjectInformationW(GetProcessWindowStation(),UOI_FLAGS,&flags,sizeof(flags),NULL) ||
        (flags.dwFlags & WSF_VISIBLE)) return 11;
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr,"%s\n",SDL_GetError());
        return 12;
    }
    SDL_Window *window = SDL_CreateWindow("Clipboard test",32,32,SDL_WINDOW_HIDDEN);
    if (!window || strcmp(SDL_GetCurrentVideoDriver(),"windows")) return 13;
    if (CountClipboardFormats() != 0) return 15;
    clipboard_test();
    SDL_DestroyWindow(window);
    /* Check that a different consumer can paste after the overlay closes. */
    if (!OpenClipboard(NULL)) return 14;
    HANDLE data = GetClipboardData(CF_UNICODETEXT);
    const wchar_t *text = data ? GlobalLock(data) : NULL;
    CHECK(text && !wcscmp(text,L"03A1FE"));
    if (text) GlobalUnlock(data);
    CHECK(EmptyClipboard());
    CloseClipboard();
    SDL_Quit();
    return yokipet_test_failures ? 1 : 0;
}
#endif

int main(int argc, char **argv) {
#ifdef _WIN32
    if (argc == 2 && !strcmp(argv[1],"--clipboard")) return windows_clipboard_test();
#endif
    samples();
    bool preview = argc == 2 && !strcmp(argv[1],"--preview");
    if (preview || (argc == 2 && !strcmp(argv[1],"--visual"))) {
        if (!SDL_Init(SDL_INIT_VIDEO)) return 2;
        YokiPetApp *app = calloc(1, sizeof(*app));
        if (!app) return 3;
        YokiPetError error = {0};
        YokiPetLanguage language = YOKIPET_LANG_ZH_CN;
        const char *code = SDL_getenv("YOKIPET_TEST_LANGUAGE");
        for (int i=0; code && i<YOKIPET_LANG_COUNT; ++i)
            if (!strcmp(code,yokipet_language_name((YokiPetLanguage)i))) language = (YokiPetLanguage)i;
        app->i18n = yokipet_i18n_create(YOKIPET_TEST_ASSETS "/locales", language, &error);
        if (!app->i18n) return 4;
        app->config.app.theme = SDL_getenv("YOKIPET_TEST_DARK") ? YOKIPET_THEME_DARK : YOKIPET_THEME_LIGHT;
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);
        app->window = SDL_CreateWindow("Test",560,560,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN|
            (preview ? SDL_WINDOW_NOT_FOCUSABLE : 0));
        if (app->window) app->gl_context = SDL_GL_CreateContext(app->window);
        if (!app->gl_context) return 5;
        wheel_preview(app);
        if (preview) test_floating_visual(app);
        else {
            visual(app);
            test_reference_visual(app);
            yokipet_color_close(app);
        }
        yokipet_radial_menu_destroy(app->radial);
        SDL_GL_DestroyContext(app->gl_context);
        SDL_DestroyWindow(app->window);
        yokipet_i18n_destroy(app->i18n);
        free(app);
    } else {
        /* The SDL dummy video driver keeps this clipboard private. */
        if (!SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE) ||
            !SDL_Init(SDL_INIT_VIDEO) || strcmp(SDL_GetCurrentVideoDriver(), "dummy")) {
            fprintf(stderr,"Isolated test video driver unavailable: %s\n",SDL_GetError());
            return 6;
        }
        clipboard_test();
    }
    SDL_Quit();
    return yokipet_test_failures ? 1 : 0;
}
