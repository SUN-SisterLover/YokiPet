#include "preferences_state.h"
#include "preferences_notice.h"
#include "yokipet/i18n.h"

#include <SDL3/SDL.h>

static const char *tr(YokiPetApp *app, const char *key, const char *fallback) {
    return yokipet_i18n_get(app->i18n, key, fallback);
}

void yokipet_preferences_apply_sound(YokiPetApp *app, const char *path) {
    YokiPetError error = {0};
    YokiPetResult result = yokipet_app_import_press_sound(app, path, &error);
    if (result == YOKIPET_OK)
        result = yokipet_app_play_press_sound(app, true, &error);
    if (result == YOKIPET_OK) {
        yokipet_preferences_notice_show(app, tr(app,
            "pages.preference.cat.sound.updated", "Press sound updated"), false);
    } else {
        yokipet_preferences_notice_show(app, error.message[0] ? error.message :
            "Unable to use this audio file", true);
    }
    yokipet_preferences_invalidate(app->preferences);
}
