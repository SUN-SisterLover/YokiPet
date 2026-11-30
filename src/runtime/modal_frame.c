#include "modal_frame.h"
#include "alarms.h"

static float modal_elapsed(YokiPetModalFrame *state, uint64_t app_frame_ns,
    uint64_t now) {
    uint64_t baseline = state->last_tick_ns;
    if (app_frame_ns > baseline) baseline = app_frame_ns;
    state->last_tick_ns = now;
    if (now <= baseline) return 0.0f;
    float elapsed = (float)((now - baseline) / 1000000000.0);
    return elapsed > 0.25f ? 0.25f : elapsed;
}

void yokipet_modal_frame_init(YokiPetModalFrame *state, YokiPetApp *app) {
    if (!state) return;
    *state = (YokiPetModalFrame){.app = app,
        .last_tick_ns = SDL_GetTicksNS()};
}

void yokipet_modal_frame_tick(void *userdata) {
    YokiPetModalFrame *state = userdata;
    if (!state || !state->app) return;
    YokiPetApp *app = state->app;
    uint64_t now = SDL_GetTicksNS();
    float elapsed = modal_elapsed(state, app->last_frame_ns, now);
    (void)elapsed;
    app->last_frame_ns = now;
    state->tick_count++;
    if (app->window_drag_active) {
        yokipet_reminder_follow(app);
        yokipet_app_update_pet_press(app, now);
    }
    yokipet_app_drain_input(app, false);
    yokipet_app_update_hover(app, now);
    if (!app->window_drag_active || app->dirty) yokipet_app_render_now(app);
}

bool yokipet_modal_frame_self_test(void) {
    YokiPetModalFrame state = {0};
    float first = modal_elapsed(&state, 983333333ull, 1000000000ull);
    float second = modal_elapsed(&state, 0, 1020000000ull);
    state.last_tick_ns = 1000000000ull;
    float main_loop_newer = modal_elapsed(&state, 1040000000ull, 1050000000ull);
    float capped = modal_elapsed(&state, 0, 1550000000ull);
    float backwards = modal_elapsed(&state, 0, 1500000000ull);
    return SDL_fabsf(first - 1.0f / 60.0f) < 0.0001f &&
        SDL_fabsf(second - 0.02f) < 0.0001f &&
        SDL_fabsf(main_loop_newer - 0.01f) < 0.0001f &&
        SDL_fabsf(capped - 0.25f) < 0.0001f && backwards == 0.0f;
}
