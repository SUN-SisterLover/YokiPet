#include "window_menu.h"

#include <stdio.h>
#include <string.h>

static const YokiPetModelEntry *menu_model(const YokiPetApp *app,
    YokiPetMenuAction action) {
    if (!app || action < YOKIPET_MENU_MODEL_FIRST ||
        action >= YOKIPET_MENU_MODEL_FIRST + YOKIPET_MODEL_CAP) return NULL;
    size_t index = (size_t)(action - YOKIPET_MENU_MODEL_FIRST);
    return index < app->models.count ? &app->models.entries[index] : NULL;
}

static int preview_group(const YokiPetApp *app, YokiPetMenuAction action) {
    if (action >= YOKIPET_MENU_SCALE_50 && action <= YOKIPET_MENU_SCALE_200)
        return 1;
    if (action >= YOKIPET_MENU_OPACITY_10 && action <= YOKIPET_MENU_OPACITY_100)
        return 2;
    if (menu_model(app, action)) return 3;
    return 0;
}

void yokipet_window_menu_preview_init(YokiPetWindowMenuPreview *state,
    YokiPetApp *app) {
    if (!state) return;
    *state = (YokiPetWindowMenuPreview){.app = app,
        .scale = app ? app->config.window.scale_percent : 100.0f,
        .opacity = app ? app->config.window.opacity_percent : 100.0f,
        .last = YOKIPET_MENU_NONE};
    yokipet_modal_frame_init(&state->modal_frame, app);
    if (app) snprintf(state->model, sizeof(state->model), "%.*s",
        (int)sizeof(state->model) - 1, app->config.current_model);
}

void yokipet_window_menu_preview(void *userdata, YokiPetMenuAction action) {
    YokiPetWindowMenuPreview *state = userdata;
    if (!state || !state->app || action == state->last) return;
    YokiPetApp *app = state->app;
    int previous_group = preview_group(app, state->last);
    int next_group = preview_group(app, action);
    if (state->last != YOKIPET_MENU_NONE && previous_group != next_group)
        yokipet_window_menu_restore(state, YOKIPET_MENU_NONE);
    if (!next_group) {
        if (!previous_group) yokipet_window_menu_restore(state, YOKIPET_MENU_NONE);
        state->last = action;
        return;
    }
    state->last = action;
    const YokiPetModelEntry *model = menu_model(app, action);
    if (model) yokipet_app_select_model(app, model->id);
    else if (next_group == 1) yokipet_window_set_scale(app,
        (float)(50 + 10 * (action - YOKIPET_MENU_SCALE_50)));
    else {
        app->config.window.opacity_percent =
            (float)(10 * (action - YOKIPET_MENU_OPACITY_10 + 1));
        yokipet_platform_set_opacity(&app->platform,
            app->config.window.opacity_percent / 100.0f);
    }
    yokipet_app_render_now(app);
}

void yokipet_window_menu_preview_tick(void *userdata) {
    YokiPetWindowMenuPreview *state = userdata;
    if (state) yokipet_modal_frame_tick(&state->modal_frame);
}

void yokipet_window_menu_restore(void *userdata, YokiPetMenuAction selected) {
    YokiPetWindowMenuPreview *state = userdata;
    if (!state || !state->app) return;
    YokiPetApp *app = state->app;
    bool changed = false;
    if (!menu_model(app, selected) && strcmp(app->config.current_model, state->model)) {
        yokipet_app_select_model(app, state->model);
        changed = true;
    }
    bool keep_scale = selected >= YOKIPET_MENU_SCALE_50 &&
        selected <= YOKIPET_MENU_SCALE_200;
    if (!keep_scale && SDL_fabsf(app->config.window.scale_percent - state->scale) > .01f) {
        yokipet_window_set_scale(app, state->scale);
        changed = true;
    }
    bool keep_opacity = selected >= YOKIPET_MENU_OPACITY_10 &&
        selected <= YOKIPET_MENU_OPACITY_100;
    if (!keep_opacity && SDL_fabsf(app->config.window.opacity_percent - state->opacity) > .01f) {
        app->config.window.opacity_percent = state->opacity;
        yokipet_platform_set_opacity(&app->platform, state->opacity / 100.0f);
        changed = true;
    }
    if (changed) yokipet_app_render_now(app);
}
