#include "preferences_state.h"
#include "ui_paint.h"
#include "yokipet/tray.h"

#include <SDL3/SDL.h>

bool yokipet_preferences_reload_language(YokiPetPreferences *value) {
    if (!value || value->font_language == value->app->config.app.language)
        return false;
    YokiPetLanguage previous = value->font_language;
    YokiPetLanguage requested = value->app->config.app.language;
    YokiPetError error = {0};
    if (!value->app->i18n || yokipet_i18n_reload(value->app->i18n,
        requested, &error) != YOKIPET_OK) {
        value->app->config.app.language = previous;
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s", error.message);
        return false;
    }
    value->font_language = requested;
    if (!yokipet_preferences_reload_fonts(value)) {
        YokiPetError restore = {0};
        value->app->config.app.language = previous;
        value->font_language = previous;
        yokipet_i18n_reload(value->app->i18n, previous, &restore);
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
            "Preferences font resources could not be rebuilt");
        return false;
    }
    yokipet_ui_paint_destroy(&value->ui);
    if (value->app->tray) yokipet_tray_sync(value->app->tray);
    value->render_dirty = true;
    return true;
}
