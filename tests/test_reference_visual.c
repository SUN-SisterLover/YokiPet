/* Optional, interactive checks run with yokipet_color_tests --visual. */
#include "test.h"
#include "alarms.h"
#include "yokipet/i18n.h"
#ifdef _WIN32
#include <windows.h>
#endif
#include "quick_reference.h"
#include "reference_layout.h"
#include "reference_snip.h"
#include "ui_backend.h"

static void pump_reference(YokiPetApp *app) {
    for (int i = 0; i < 6; ++i) {
        SDL_Event event;
        while (SDL_PollEvent(&event))
            if (!yokipet_reminder_event(app,&event)) yokipet_reference_event(app, &event);
        yokipet_reference_render(app);
        SDL_Delay(12);
    }
}

static void click_tool(YokiPetApp *app, SDL_Window *window, int tool, float fraction) {
    int w = 0;
    SDL_GetWindowSize(window, &w, NULL);
    float scale = yokipet_ui_display_layout_scale(SDL_GetDisplayForWindow(app->window));
    struct nk_rect rect = tool_bounds(w / scale, tool);
    SDL_Event click = {0};
    click.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    click.button.windowID = SDL_GetWindowID(window);
    click.button.button = SDL_BUTTON_LEFT;
    click.button.x = (rect.x + fraction * rect.w) * scale;
    click.button.y = (rect.y + rect.h * .5f) * scale;
    CHECK(yokipet_reference_event(app, &click));
    click.type = SDL_EVENT_MOUSE_BUTTON_UP;
    CHECK(yokipet_reference_event(app, &click));
    pump_reference(app);
}

static void save_toolbar(SDL_Window *window, const char *name, float scale) {
    SDL_Rect bounds, strip;
    SDL_GetWindowPosition(window, &strip.x, &strip.y);
    SDL_GetWindowSize(window, &strip.w, &strip.h);
    strip.h = SDL_min(strip.h, (int)(60 * scale));
    SDL_Surface *desktop = yokipet_grab_desktop(window, &bounds);
    CHECK(desktop != NULL);
    if (!desktop) return;
    strip.x -= bounds.x;
    strip.y -= bounds.y;
    SDL_Surface *toolbar = SDL_CreateSurface(strip.w, strip.h, SDL_PIXELFORMAT_RGB24);
    CHECK(toolbar && SDL_BlitSurface(desktop, &strip, toolbar, NULL) && SDL_SaveBMP(toolbar, name));
    SDL_DestroySurface(toolbar);
    SDL_DestroySurface(desktop);
}

#ifdef _WIN32
static void feedback_preview(YokiPetApp *app, float scale) {
    YokiPetReminder notice = {.kind=YOKIPET_REMINDER_HOTKEYS, .stamp=1};
    SDL_strlcpy(notice.text,yokipet_i18n_get(app->i18n,"referenceKeys.modeOn","On"),sizeof(notice.text));
    yokipet_reminder_show(app, &notice);
    int count = 0;
    SDL_Window **windows = SDL_GetWindows(&count);
    SDL_Window *popup = NULL;
    for (int i = 0; i < count; ++i)
        if (!SDL_strcmp(SDL_GetWindowTitle(windows[i]),"YokiPet Reminder")) popup = windows[i];
    SDL_free(windows);
    CHECK(popup != NULL);
    if (popup) {
        HWND hwnd = SDL_GetPointerProperty(SDL_GetWindowProperties(popup),
            SDL_PROP_WINDOW_WIN32_HWND_POINTER,NULL);
        pump_reference(app);
        CHECK(GetWindowLongPtrW(hwnd,GWL_EXSTYLE) & WS_EX_TRANSPARENT);
        CHECK(SDL_GetKeyboardFocus() != popup);
        CHECK(!yokipet_reminder_dismiss(app,&notice));
        save_toolbar(popup,"keyboard-on.bmp",scale);
        YokiPetReminder order = {.kind=YOKIPET_REMINDER_ORDER,.title="Order",.text="Sample"};
        yokipet_reminder_show(app,&order);
        pump_reference(app);
        CHECK(app->alarm_popup && !(GetWindowLongPtrW(hwnd,GWL_EXSTYLE) & WS_EX_TRANSPARENT));
        if (app->alarm_popup) save_toolbar(popup,"keyboard-order.bmp",scale);
    }
    yokipet_reminder_close(app);
}
#endif

void test_reference_visual(YokiPetApp *app) {
    const YokiPetSubring *ring = &yokipet_reference_ring;
    yokipet_reference_open(app, YOKIPET_TEST_ASSETS "/logo.png");
    pump_reference(app);
    YokiPetRingEntry first = ring->entry(app, 0);
    CHECK(first.id && first.texture && ring->count(app) == 1);
    SDL_Window *window = SDL_GetWindowFromID(first.id);
    if (window) {
        float scale = yokipet_ui_display_layout_scale(SDL_GetDisplayForWindow(app->window));
        SDL_SetWindowSize(window,(int)(REFERENCE_MIN_WIDTH*scale),(int)(200*scale));
        pump_reference(app);
        click_tool(app,window,REF_FLIP_X,.5f);
        CHECK(ring->entry(app,0).flip_x);
        click_tool(app,window,REF_UNDO,.5f);
        CHECK(!ring->entry(app,0).flip_x);
        click_tool(app,window,REF_PIN,.5f);
        CHECK(SDL_GetWindowFlags(window) & SDL_WINDOW_ALWAYS_ON_TOP);
        click_tool(app,window,REF_RANK,.9f);
        save_toolbar(window,"reference-narrow.bmp",scale);
        SDL_SetWindowSize(window,(int)(460*scale),(int)(200*scale));
        pump_reference(app);
        click_tool(app,window,REF_RANK,.1f);
        save_toolbar(window,"reference-wide.bmp",scale);
        click_tool(app,window,REF_PIN,.5f);
        CHECK(!(SDL_GetWindowFlags(window) & SDL_WINDOW_ALWAYS_ON_TOP));
#ifdef _WIN32
        feedback_preview(app,scale);
        bool picture = false;
        CHECK(yokipet_reference_global_target(app,&picture) == first.id && picture);
        yokipet_reference_open(app,NULL);
        pump_reference(app);
        unsigned empty = ring->entry(app,1).id;
        CHECK(empty && yokipet_reference_global_target(app,&picture) == empty && !picture);
        ring->activate(app,first.id);
        CHECK(yokipet_reference_global_target(app,&picture) == first.id && picture);
#endif
    }
    yokipet_reference_shutdown(app);
}
