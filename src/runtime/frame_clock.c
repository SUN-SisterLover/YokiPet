#include "runtime.h"
#include "radial_menu.h"
#include "../ui/color_board.h"
#include "../ui/web_search.h"
#include "yokipet/preferences.h"

#include <stdlib.h>

static int remaining_ms(uint64_t deadline, uint64_t now) {
    if (deadline <= now) return 0;
    uint64_t ns = deadline - now;
    uint64_t ms = ns / 1000000ull + (ns % 1000000ull != 0);
    return ms > 250 ? 250 : (int)ms;
}

int yokipet_window_wait_timeout(const YokiPetApp *app, uint64_t now) {
    (void)now;
    if (!app) return 250;
    int wait_ms = yokipet_color_board_needs_frame(app) || yokipet_web_needs_frame(app) ? 12 : 250;
    if (!app->config.window.visible || app->window_minimized) return wait_ms;
    if (app->dirty) wait_ms = 8;
    if (yokipet_preferences_needs_frame(app->preferences)) wait_ms = 4;
    if (yokipet_preferences_needs_frame(app->studio)) wait_ms = 4;
    if (app->wheel_animation_active && wait_ms > 8) wait_ms = 8;
    if (yokipet_radial_menu_active(app) && wait_ms > 8) wait_ms = 8;
    if (yokipet_app_pet_press_animating(app) && wait_ms > 8) wait_ms = 8;
    if (app->click_through_applied && wait_ms > 16) wait_ms = 16;
    bool pending_hit = app->pointer_hit_dirty && app->pointer_hit_deadline_ns &&
        !app->config.window.pass_through && !app->hover_hidden &&
        !app->left_mouse_down && !app->right_mouse_down;
    if (!pending_hit) return wait_ms;
    int hit_wait = remaining_ms(app->pointer_hit_deadline_ns, now);
    return hit_wait < wait_ms ? hit_wait : wait_ms;
}

bool yokipet_wait_event(SDL_Event *event, int timeout_ms) {
    if (!event) return false;
    if (timeout_ms <= 0) return SDL_PollEvent(event);
    uint64_t deadline = SDL_GetTicksNS() + (uint64_t)timeout_ms * 1000000ull;
    for (;;) {
        int remaining = remaining_ms(deadline, SDL_GetTicksNS());
        if (!remaining) return false;
        if (SDL_WaitEventTimeout(event, remaining)) return true;
        if (SDL_GetTicksNS() >= deadline) return false;
        SDL_Delay(1);
    }
}

bool yokipet_window_wait_timeout_self_test(void) {
    YokiPetApp *app = calloc(1, sizeof(*app));
    if (!app) return false;
    const uint64_t now = 1000000000ull;
    app->config.window.visible = true;
    app->pointer_hit_dirty = true;
    app->pointer_hit_deadline_ns = now + 8000000ull;
    bool result = yokipet_window_wait_timeout(app, now) == 8;
    if (result && yokipet_window_wait_timeout(app,
        app->pointer_hit_deadline_ns) != 0) result = false;
    app->pointer_hit_dirty = false;
    app->click_through_applied = true;
    if (result && yokipet_window_wait_timeout(app, now) != 16) result = false;
    app->click_through_applied = false;
    app->window_minimized = true;
    if (result && yokipet_window_wait_timeout(app, now) != 250) result = false;
    app->window_minimized = false;
    app->wheel_animation_active = true;
    if (result && yokipet_window_wait_timeout(app, now) != 8) result = false;
    free(app);
    return result;
}
