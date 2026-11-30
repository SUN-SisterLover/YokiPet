#include "preferences_state.h"
#include "preferences_notice.h"
#include "yokipet/i18n.h"

#include <SDL3/SDL.h>

static const char *tr(YokiPetApp *app, const char *key, const char *fallback) {
    return yokipet_i18n_get(app->i18n, key, fallback);
}

static void SDLCALL sound_callback(void *userdata, const char *const *files,
    int filter) {
    (void)filter;
    YokiPetApp *app = userdata;
    if (!app || !files || !files[0]) return;
    YokiPetError error = {0};
    YokiPetResult result = yokipet_app_import_press_sound(app, files[0], &error);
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

bool yokipet_preferences_open_sound_dialog(YokiPetApp *app, SDL_Window *parent) {
    if (!app || !parent) return false;
    static const SDL_DialogFileFilter filters[] = {{"Audio files", "wav;mp3;flac"}};
    SDL_ShowOpenFileDialog(sound_callback, app, parent, filters, 1, NULL, false);
    return true;
}
