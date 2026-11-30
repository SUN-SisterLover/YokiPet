#include "runtime.h"
#include "yokipet/preferences.h"

#define WHEEL_OPACITY_STEP 5.0f
#define WHEEL_OPACITY_RESPONSE_SECONDS 0.05f
#define WHEEL_OPACITY_SPEED_PER_SECOND 100.0f
#define WHEEL_MAX_FRAME_SECONDS (1.0f / 60.0f)
#define WHEEL_GESTURE_IDLE_NS 120000000ull

static float wheel_delta(const SDL_MouseWheelEvent *event) {
    float value = event ? event->y : 0.0f;
    return event && event->direction == SDL_MOUSEWHEEL_FLIPPED ? -value : value;
}

void yokipet_window_wheel(YokiPetApp *app, const SDL_MouseWheelEvent *event) {
    if (!app || !app->window || !event) return;
    if (!(SDL_GetModState() & SDL_KMOD_CTRL) &&
        !yokipet_input_control_down(&app->input)) return;
    float delta = wheel_delta(event);
    if (SDL_fabsf(delta) < 0.001f) return;
    delta = SDL_clamp(delta, -1.0f, 1.0f);
    uint64_t event_ns = event->timestamp ? event->timestamp : SDL_GetTicksNS();
    bool continuing = app->wheel_gesture_active && event_ns >= app->wheel_event_ns &&
        event_ns - app->wheel_event_ns < WHEEL_GESTURE_IDLE_NS;
    if (!continuing) app->wheel_opacity_target = app->config.window.opacity_percent;
    app->wheel_event_ns = event_ns;
    app->wheel_gesture_active = true;
    float old_opacity_target = app->wheel_opacity_target;
    app->wheel_opacity_target = SDL_clamp(app->wheel_opacity_target +
        delta * WHEEL_OPACITY_STEP, 10.0f, 100.0f);
    uint64_t input_ns = SDL_GetTicksNS();
    if (old_opacity_target == app->wheel_opacity_target) {
        if (app->wheel_animation_active) app->wheel_input_ns = input_ns;
        return;
    }
    if (!app->wheel_animation_active) app->wheel_animation_ns = input_ns;
    app->wheel_input_ns = input_ns;
    app->wheel_animation_active = true;
    app->dirty = true;
}

static float approach(float current, float target, float elapsed_seconds,
    float response_seconds, float speed_per_second, float snap_distance) {
    float difference = target - current;
    if (SDL_fabsf(difference) < snap_distance) return target;
    float alpha = elapsed_seconds / (response_seconds + elapsed_seconds);
    float step = difference * alpha;
    float maximum = speed_per_second * elapsed_seconds;
    step = SDL_clamp(step, -maximum, maximum);
    return SDL_fabsf(step) >= SDL_fabsf(difference) ? target : current + step;
}

void yokipet_window_update_wheel_animation(YokiPetApp *app, uint64_t now) {
    if (!app || !app->wheel_animation_active) return;
    uint64_t elapsed_ns = now >= app->wheel_animation_ns
        ? now - app->wheel_animation_ns : 0;
    app->wheel_animation_ns = now;
    float elapsed_seconds = SDL_min((float)elapsed_ns / 1000000000.0f,
        WHEEL_MAX_FRAME_SECONDS);
    float opacity = approach(app->config.window.opacity_percent,
        app->wheel_opacity_target, elapsed_seconds,
        WHEEL_OPACITY_RESPONSE_SECONDS, WHEEL_OPACITY_SPEED_PER_SECOND, 0.01f);
    bool changed = SDL_fabsf(opacity - app->config.window.opacity_percent) > 0.001f;
    if (changed) {
        app->config.window.opacity_percent = opacity;
        if (!app->hover_hidden) yokipet_platform_set_opacity(
            &app->platform, opacity / 100.0f);
    }
    bool reached =
        SDL_fabsf(app->config.window.opacity_percent - app->wheel_opacity_target) < 0.01f;
    bool recent_input = now >= app->wheel_input_ns &&
        now - app->wheel_input_ns < WHEEL_GESTURE_IDLE_NS;
    app->wheel_animation_active = !reached || recent_input;
    if (changed || !app->wheel_animation_active) app->dirty = true;
    if (changed) yokipet_preferences_invalidate(app->preferences);
}

void yokipet_window_cancel_wheel_animation(YokiPetApp *app) {
    if (!app) return;
    app->wheel_animation_active = false;
    app->wheel_gesture_active = false;
}

bool yokipet_window_wheel_self_test(YokiPetApp *app) {
    if (!app || !app->window) return false;
    YokiPetWindowOptions backup = app->config.window;
    int original_width, original_height;
    SDL_GetWindowSize(app->window, &original_width, &original_height);
    SDL_Keymod modifiers = SDL_GetModState();
    SDL_SetModState(modifiers | SDL_KMOD_CTRL);
    app->config.window.opacity_percent = 80.0f;
    app->config.window.scale_percent = 100.0f;
    yokipet_window_cancel_wheel_animation(app);
    SDL_MouseWheelEvent wheel = {.y = -1.0f};
    yokipet_window_wheel(app, &wheel);
    uint64_t started = app->wheel_animation_ns;
    for (int i = 1; i <= 30; ++i)
        yokipet_window_update_wheel_animation(app, started + i * 16666667ull);
    bool opacity = SDL_fabsf(app->config.window.opacity_percent - 75.0f) < 0.1f;
    SDL_SetModState(modifiers & ~SDL_KMOD_CTRL);
    yokipet_window_cancel_wheel_animation(app);
    wheel.y = 1.0f;
    yokipet_window_wheel(app, &wheel);
    wheel.direction = SDL_MOUSEWHEEL_FLIPPED;
    yokipet_window_wheel(app, &wheel);
    int width, height;
    SDL_GetWindowSize(app->window, &width, &height);
    bool unchanged = !app->wheel_animation_active &&
        app->config.window.scale_percent == 100.0f &&
        width == original_width && height == original_height;
    wheel.direction = SDL_MOUSEWHEEL_NORMAL;
    SDL_SetModState(modifiers | SDL_KMOD_CTRL);
    app->config.window.opacity_percent = 100.0f;
    wheel.y = 1.0f;
    yokipet_window_wheel(app, &wheel);
    bool opacity_maximum = !app->wheel_animation_active;
    yokipet_window_cancel_wheel_animation(app);
    app->config.window.opacity_percent = 10.0f;
    wheel.y = -1.0f;
    yokipet_window_wheel(app, &wheel);
    bool opacity_minimum = !app->wheel_animation_active;
    SDL_SetModState(modifiers);
    app->config.window = backup;
    yokipet_window_cancel_wheel_animation(app);
    yokipet_platform_set_opacity(&app->platform,
        backup.opacity_percent / 100.0f);
    return opacity && unchanged && opacity_maximum && opacity_minimum;
}
