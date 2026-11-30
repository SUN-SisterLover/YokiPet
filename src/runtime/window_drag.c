#include "runtime.h"
#include "modal_frame.h"

static int rounded_delta(float value) {
    return value < 0.0f ? (int)(value - 0.5f) : (int)(value + 0.5f);
}

static void move_with_pointer(YokiPetApp *app, float x, float y) {
    int next_x = app->drag_window_x + rounded_delta(x - app->drag_start_x);
    int next_y = app->drag_window_y + rounded_delta(y - app->drag_start_y);
    yokipet_window_drag_to(app, next_x, next_y);
}

void yokipet_window_drag_begin(YokiPetApp *app,
    const SDL_MouseButtonEvent *event) {
    if (!app || !event) return;
    yokipet_window_cancel_wheel_animation(app);
    app->drag_candidate = yokipet_window_visible_at_pointer(
        app, event->x, event->y);
    if (!app->drag_candidate || !SDL_GetWindowPosition(app->window,
        &app->drag_window_x, &app->drag_window_y)) {
        app->drag_candidate = false; return;
    }
    SDL_GetGlobalMouseState(&app->drag_start_x, &app->drag_start_y);
}

void yokipet_window_drag_motion(YokiPetApp *app,
    const SDL_MouseMotionEvent *event) {
    if (!app || !event || (!app->drag_candidate && !app->window_drag_active)) return;
    float pointer_x = 0.0f, pointer_y = 0.0f;
    SDL_MouseButtonFlags buttons = SDL_GetGlobalMouseState(&pointer_x, &pointer_y);
    if (!(buttons & SDL_BUTTON_LMASK)) {
        yokipet_window_drag_end(app); return;
    }
    if (app->window_drag_active) {
        if (app->config.window.keep_in_screen)
            move_with_pointer(app, pointer_x, pointer_y);
        return;
    }
    float x = pointer_x - app->drag_start_x;
    float y = pointer_y - app->drag_start_y;
    if (x * x + y * y < 9.0f) return;
    app->drag_candidate = false;
    app->window_drag_active = true;
    yokipet_app_pet_press(app, false);
    if (app->config.window.keep_in_screen) {
        yokipet_window_drag_bounds_refresh(app);
        if (!SDL_CaptureMouse(true)) SDL_LogWarn(SDL_LOG_CATEGORY_VIDEO,
            "Mouse capture is unavailable during constrained window drag: %s",
            SDL_GetError());
        move_with_pointer(app, pointer_x, pointer_y);
    } else {
        YokiPetModalFrame modal_frame;
        yokipet_modal_frame_init(&modal_frame, app);
        yokipet_platform_begin_drag(&app->platform,
            yokipet_modal_frame_tick, &modal_frame);
    }
}

void yokipet_window_drag_end(YokiPetApp *app) {
    if (!app) return;
    yokipet_app_pet_press(app, false);
    if (app->window_drag_active) SDL_CaptureMouse(false);
    app->drag_candidate = false;
    yokipet_window_clamp_to_display(app);
    app->window_drag_active = false;
    yokipet_window_drag_bounds_clear(app);
}
