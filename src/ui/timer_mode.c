#include "timer_mode.h"
#include "../runtime/radial_menu.h"
#ifdef _WIN32
#include <windows.h>
#endif

static bool pet_has_keyboard_focus(SDL_Window *window) {
#ifdef _WIN32
    /* The layered pet may receive SDL key events without a window ID. */
    HWND handle = SDL_GetPointerProperty(SDL_GetWindowProperties(window),
        SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
    return handle && GetForegroundWindow() == handle;
#else
    return SDL_GetKeyboardFocus() == window;
#endif
}

static void reset_timer(YokiPetApp *app, bool visible) {
    app->timer = (YokiPetTimer){0};
    app->timer_bar = (YokiPetTimerBar){.visible = visible, .selected = -1};
    app->timer_replace_digits = false;
    app->alarm_check_ms = 0;
    app->dirty = true;
}

void yokipet_timer_mode_exit(YokiPetApp *app) {
    reset_timer(app, false);
}

void yokipet_timer_mode_toggle(YokiPetApp *app) {
    reset_timer(app, !app->timer_bar.visible);
}

static void display_seconds(YokiPetApp *app, uint64_t seconds) {
    seconds = SDL_min(seconds, 359999); /* maximum two-digit hour */
    int parts[] = {(int)(seconds / 3600), (int)(seconds / 60 % 60), (int)(seconds % 60)};
    if (SDL_memcmp(app->timer_bar.parts, parts, sizeof(parts)) != 0) {
        SDL_memcpy(app->timer_bar.parts, parts, sizeof(parts));
        app->dirty = true;
    }
}

static void update_display(YokiPetApp *app, uint64_t now) {
    const YokiPetTimer *timer = &app->timer;
    uint64_t elapsed = yokipet_timer_elapsed(timer, now);
    uint64_t seconds = elapsed / 1000;
    if (timer->countdown) {
        uint64_t remaining = elapsed < timer->duration_ms ? timer->duration_ms - elapsed : 0;
        seconds = (remaining + 999) / 1000;
    }
    display_seconds(app, seconds);
}

void yokipet_timer_mode_update(YokiPetApp *app) {
    if (app->timer_bar.selected >= 0 && !pet_has_keyboard_focus(app->window)) {
        app->timer_bar.selected = -1;
        app->dirty = true;
    }
    if (app->timer_bar.visible && (app->timer.running || app->timer.finished)) {
        update_display(app, SDL_GetTicks());
    }
}

static void pause_timer(YokiPetApp *app, uint64_t now) {
    if (!app->timer.running) return;
    app->timer.accumulated_ms = yokipet_timer_elapsed(&app->timer, now);
    app->timer.running = false;
    update_display(app, now);
    app->dirty = true;
}

static void play_pause(YokiPetApp *app) {
    YokiPetTimer *timer = &app->timer;
    uint64_t now = SDL_GetTicks();
    app->timer_bar.selected = -1;
    if (timer->running) {
        pause_timer(app, now);
        return;
    }
    if (!timer->started_ms || timer->finished) {
        const int *parts = app->timer_bar.parts;
        int seconds = SDL_min(359999, parts[0] * 3600 + parts[1] * 60 + parts[2]);
        *timer = (YokiPetTimer){.countdown = seconds > 0, .duration_ms = (uint64_t)seconds * 1000};
        display_seconds(app, seconds);
    }
    timer->started_ms = now;
    timer->running = true;
    app->alarm_check_ms = 0;
    app->dirty = true;
}

static void select_field(YokiPetApp *app, int field) {
    app->timer_bar.selected = field;
    app->timer_replace_digits = true;
    app->dirty = true;
}

static bool edit_field(YokiPetApp *app, SDL_Keycode key, SDL_Keymod mod) {
    int field = app->timer_bar.selected;
    if (key == SDLK_TAB || key == SDLK_LEFT || key == SDLK_RIGHT) {
        int step = key == SDLK_LEFT || (key == SDLK_TAB && (mod & SDL_KMOD_SHIFT)) ? 2 : 1;
        select_field(app, (field + step) % 3);
        return true;
    }
    if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_ESCAPE) {
        select_field(app, -1);
        return true;
    }
    int digit = -1;
    if (key >= SDLK_0 && key <= SDLK_9) digit = (int)(key - SDLK_0);
    else if (key >= SDLK_KP_1 && key <= SDLK_KP_9) digit = (int)(key - SDLK_KP_1) + 1;
    else if (key == SDLK_KP_0) digit = 0;
    int value = app->timer_replace_digits ? 0 : app->timer_bar.parts[field];
    if (digit >= 0) value = (value * 10 + digit) % 100;
    else if (key == SDLK_BACKSPACE) value /= 10;
    else if (key == SDLK_DELETE) value = 0;
    else return false;
    app->timer = (YokiPetTimer){0};
    app->alarm_check_ms = 0;
    app->timer_bar.parts[field] = value;
    app->timer_replace_digits = false;
    app->dirty = true;
    return true;
}

bool yokipet_timer_mode_event(YokiPetApp *app, const SDL_Event *event) {
    YokiPetTimerBar *bar = &app->timer_bar;
    if (!bar->visible) return false;
    bool unassigned_key = event->type == SDL_EVENT_KEY_DOWN && !event->key.windowID &&
        bar->selected >= 0 && pet_has_keyboard_focus(app->window);
    if (!unassigned_key && SDL_GetWindowFromEvent(event) != app->window) return false;
    if (bar->selected >= 0 && (event->type == SDL_EVENT_WINDOW_FOCUS_LOST ||
        event->type == SDL_EVENT_WINDOW_HIDDEN || event->type == SDL_EVENT_WINDOW_MINIMIZED ||
        (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN && event->button.button != SDL_BUTTON_LEFT)))
        select_field(app, -1);
    if (yokipet_radial_menu_active(app)) return false;
    if (event->type == SDL_EVENT_KEY_DOWN && bar->selected >= 0)
        return edit_field(app, event->key.key, event->key.mod);
    if (event->type != SDL_EVENT_MOUSE_BUTTON_DOWN || event->button.button != SDL_BUTTON_LEFT ||
        !app->pet) return false;
    int w, h;
    if (!SDL_GetWindowSize(app->window, &w, &h) || w < 1 || h < 1) return false;
    SDL_FRect bounds = app->pet->timer_bounds;
    SDL_FPoint p = {event->button.x / w, event->button.y / h};
    if (!SDL_PointInRectFloat(&p, &bounds) || bounds.w <= 0) {
        if (bar->selected >= 0) select_field(app, -1);
        return false;
    }
    /* Same eight horizontal units as the display shader: button, three pairs, button. */
    float x = (p.x - bounds.x) * 8 / bounds.w;
    if (x < 1) play_pause(app);
    else if (x >= 7) reset_timer(app, true);
    else if (!app->timer.running) {
        select_field(app, (int)((x - 1) / 2));
        SDL_RaiseWindow(app->window);
    }
    return true;
}
