#include "runtime.h"
#include "window_menu.h"
#include "yokipet/i18n.h"

#include <string.h>

static const char *tr(YokiPetApp *app, const char *key, const char *fallback) {
    return yokipet_i18n_get(app->i18n, key, fallback);
}

static void context_menu(YokiPetApp *app) {
    YokiPetWindowMenuPreview preview;
    yokipet_window_menu_preview_init(&preview, app);
    const char *model_names[YOKIPET_MODEL_CAP];
    size_t current_model = app->models.count;
    for (size_t i = 0; i < app->models.count; ++i) {
        model_names[i] = app->models.entries[i].id;
        if (strcmp(app->models.entries[i].id, app->config.current_model) == 0)
            current_model = i;
    }
    size_t motion_count = 0, expression_count = 0, current_expression = 0;
    bool dark_theme = app->config.app.theme == YOKIPET_THEME_DARK ||
        (app->config.app.theme == YOKIPET_THEME_AUTO &&
            SDL_GetSystemTheme() == SDL_SYSTEM_THEME_DARK);
    YokiPetMenuLabels labels = {
        tr(app, "composables.useAppMenu.labels.preference", "Preferences"),
        tr(app, "composables.useAppMenu.labels.hideCat", "Hide Cat"),
        tr(app, "composables.useAppMenu.labels.passThrough", "Pass Through"),
        tr(app, "composables.useAppMenu.labels.alwaysOnTop", "Always on top"),
        tr(app, "composables.useAppMenu.labels.windowSize", "Window Size"),
        tr(app, "composables.useAppMenu.labels.opacity", "Opacity"),
        tr(app, "composables.useAppMenu.labels.model", "Model"),
        tr(app, "composables.useAppMenu.labels.addModel", "Add Model"),
        tr(app, "composables.useAppMenu.labels.quitApp", "Exit"),
        tr(app, "composables.useAppMenu.labels.overallSizeHint", "Scale the tool ring and PNG together."),
        tr(app, "composables.useAppMenu.labels.wheelOpacityHint", "Ctrl+Wheel: opacity"),
        tr(app, "composables.useAppMenu.labels.motion", "Motions"),
        tr(app, "composables.useAppMenu.labels.expression", "Expressions"),
        model_names, NULL, NULL,
        app->models.count, current_model, motion_count, expression_count,
        current_expression,
        app->config.window.scale_percent, app->config.window.opacity_percent,
        app->config.window.pass_through, app->config.window.always_on_top,
        dark_theme,
        yokipet_window_menu_preview, yokipet_window_menu_preview_tick,
        yokipet_window_menu_restore, &preview};
    YokiPetMenuAction action = yokipet_platform_context_menu(&app->platform, &labels);
    yokipet_window_menu_action(app, action);
}

void yokipet_window_show_context_menu(YokiPetApp *app) { context_menu(app); }
