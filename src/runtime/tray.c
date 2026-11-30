#include "yokipet/tray.h"
#include "yokipet/app.h"
#include "yokipet/image.h"
#include "yokipet/i18n.h"
#include "yokipet/path.h"
#include "yokipet/preferences.h"
#include "modal_frame.h"
#include "runtime.h"

#include <SDL3/SDL.h>
#include <stdlib.h>

struct YokiPetTray {
    YokiPetApp *app;
    SDL_Tray *handle;
    SDL_TrayEntry *visible;
    SDL_TrayEntry *pass_through;
    SDL_TrayEntry *always_on_top;
    SDL_TrayEntry *preferences;
    SDL_TrayEntry *exit;
    YokiPetModalFrame modal_frame;
    bool state_valid;
    bool last_visible, last_pass_through, last_always_on_top;
    YokiPetLanguage last_language;
};

static void on_visible(void *userdata, SDL_TrayEntry *entry) {
    (void)entry;
    YokiPetTray *tray = userdata;
    YokiPetApp *app = tray->app;
    yokipet_window_set_visible(app, !app->config.window.visible);
    yokipet_tray_sync(tray);
    yokipet_preferences_invalidate(app->preferences);
}

static void on_pass_through(void *userdata, SDL_TrayEntry *entry) {
    (void)entry;
    YokiPetTray *tray = userdata;
    tray->app->config.window.pass_through = !tray->app->config.window.pass_through;
    yokipet_window_mark_hit_dirty(tray->app);
    yokipet_window_sync_click_through(tray->app);
    yokipet_tray_sync(tray);
    yokipet_preferences_invalidate(tray->app->preferences);
}

static void on_always_on_top(void *userdata, SDL_TrayEntry *entry) {
    (void)entry;
    YokiPetTray *tray = userdata;
    yokipet_window_menu_action(tray->app, YOKIPET_MENU_ALWAYS_ON_TOP);
    yokipet_tray_sync(tray);
}

static void on_preferences(void *userdata, SDL_TrayEntry *entry) {
    (void)entry;
    YokiPetTray *tray = userdata;
    yokipet_preferences_show(tray->app->preferences);
}

static void on_tray_left_click(void *userdata) {
    YokiPetTray *tray = userdata;
    if (tray && tray->app && tray->app->preferences)
        yokipet_preferences_show(tray->app->preferences);
}

static void on_tray_modal_frame(void *userdata) {
    YokiPetTray *tray = userdata;
    if (tray) yokipet_modal_frame_tick(&tray->modal_frame);
}

static void on_exit(void *userdata, SDL_TrayEntry *entry) {
    (void)entry;
    ((YokiPetTray *)userdata)->app->running = false;
}

static SDL_TrayEntry *add(SDL_TrayMenu *menu, const char *label,
    SDL_TrayEntryFlags flags, SDL_TrayCallback callback, YokiPetTray *tray) {
    SDL_TrayEntry *entry = SDL_InsertTrayEntryAt(menu, -1, label, flags);
    if (entry && callback) SDL_SetTrayEntryCallback(entry, callback, tray);
    return entry;
}

YokiPetTray *yokipet_tray_create(YokiPetApp *app, YokiPetError *error) {
    if (!app || !app->config.app.tray_visible) return NULL;
    YokiPetTray *tray = calloc(1, sizeof(*tray));
    if (!tray) return NULL;
    tray->app = app;
    yokipet_modal_frame_init(&tray->modal_frame, app);
    char path[YOKIPET_PATH_CAP];
    YokiPetImage icon = {0};
    yokipet_path_join(path, sizeof(path), app->asset_root,
#if defined(_WIN32)
        "windows-tray.png");
#elif defined(__APPLE__)
        "tray-mac.png");
#else
        "tray.png");
#endif
    if (yokipet_image_load(path, &icon, error) != YOKIPET_OK) {
        yokipet_image_free(&icon);
        yokipet_tray_destroy(tray);
        return NULL;
    }
    tray->handle = SDL_CreateTray(icon.surface, YOKIPET_NAME);
    yokipet_image_free(&icon);
    if (!tray->handle) {
        yokipet_error_set(error, YOKIPET_ERROR_PLATFORM, "Tray creation failed: %s", SDL_GetError());
        yokipet_tray_destroy(tray);
        return NULL;
    }
    SDL_TrayMenu *menu = SDL_CreateTrayMenu(tray->handle);
    tray->preferences = add(menu, yokipet_i18n_get(app->i18n,
        "composables.useAppMenu.labels.preference", "Preferences"), SDL_TRAYENTRY_BUTTON,
        on_preferences, tray);
    add(menu, NULL, 0, NULL, tray);
    tray->visible = add(menu, yokipet_i18n_get(app->i18n,
        "composables.useAppMenu.labels.showCat", "Show YokiPet"), SDL_TRAYENTRY_CHECKBOX,
        on_visible, tray);
    tray->pass_through = add(menu, yokipet_i18n_get(app->i18n,
        "composables.useAppMenu.labels.passThrough", "Mouse pass-through"), SDL_TRAYENTRY_CHECKBOX,
        on_pass_through, tray);
    tray->always_on_top = add(menu, yokipet_i18n_get(app->i18n,
        "composables.useAppMenu.labels.alwaysOnTop", "Always on top"), SDL_TRAYENTRY_CHECKBOX,
        on_always_on_top, tray);
    add(menu, NULL, 0, NULL, tray);
    tray->exit = add(menu, yokipet_i18n_get(app->i18n,
        "composables.useAppMenu.labels.quitApp", "Exit"), SDL_TRAYENTRY_BUTTON, on_exit, tray);
    yokipet_platform_set_tray_callbacks(tray->handle,
        on_tray_left_click, on_tray_modal_frame, tray);
    yokipet_tray_sync(tray);
    return tray;
}

void yokipet_tray_sync(YokiPetTray *tray) {
    if (!tray) return;
    YokiPetApp *app = tray->app;
    if (tray->state_valid && tray->last_visible == app->config.window.visible &&
        tray->last_pass_through == app->config.window.pass_through &&
        tray->last_always_on_top == app->config.window.always_on_top &&
        tray->last_language == app->config.app.language) return;
    tray->state_valid = true;
    tray->last_visible = app->config.window.visible;
    tray->last_pass_through = app->config.window.pass_through;
    tray->last_always_on_top = app->config.window.always_on_top;
    tray->last_language = app->config.app.language;
    SDL_SetTrayEntryChecked(tray->visible, tray->app->config.window.visible);
    SDL_SetTrayEntryChecked(tray->pass_through, tray->app->config.window.pass_through);
    SDL_SetTrayEntryChecked(tray->always_on_top, tray->app->config.window.always_on_top);
    // The checkbox already communicates visibility; keep the action name
    // stable so users do not have to reinterpret the menu after each click.
    SDL_SetTrayEntryLabel(tray->visible, yokipet_i18n_get(tray->app->i18n,
        "composables.useAppMenu.labels.showCat", "Show YokiPet"));
    SDL_SetTrayEntryLabel(tray->pass_through, yokipet_i18n_get(tray->app->i18n,
        "composables.useAppMenu.labels.passThrough", "Mouse pass-through"));
    SDL_SetTrayEntryLabel(tray->always_on_top, yokipet_i18n_get(tray->app->i18n,
        "composables.useAppMenu.labels.alwaysOnTop", "Always on top"));
    SDL_SetTrayEntryLabel(tray->preferences, yokipet_i18n_get(tray->app->i18n,
        "composables.useAppMenu.labels.preference", "Preferences"));
    SDL_SetTrayEntryLabel(tray->exit, yokipet_i18n_get(tray->app->i18n,
        "composables.useAppMenu.labels.quitApp", "Exit"));
    SDL_UpdateTrays();
}

bool yokipet_tray_self_test(YokiPetTray *tray) {
    if (!tray || !tray->handle || !tray->visible || !tray->pass_through ||
        !tray->always_on_top || !tray->preferences || !tray->exit) return false;
    SDL_Log("Tray self-test: entries ready");
    int count = 0;
    const SDL_TrayEntry **entries = SDL_GetTrayEntries(
        SDL_GetTrayEntryParent(tray->preferences), &count);
    if (!entries || count < 1 || entries[0] != tray->preferences) return false;
    YokiPetApp *app = tray->app;
    bool visible = app->config.window.visible;
    bool pass_through = app->config.window.pass_through;
    bool always_on_top = app->config.window.always_on_top;
    on_visible(tray, tray->visible); on_visible(tray, tray->visible);
    on_pass_through(tray, tray->pass_through);
    on_pass_through(tray, tray->pass_through);
    on_always_on_top(tray, tray->always_on_top);
    on_always_on_top(tray, tray->always_on_top);
    SDL_Log("Tray self-test: state actions restored");
    on_preferences(tray, tray->preferences);
    bool preferences = yokipet_preferences_visible(app->preferences);
    SDL_Log("Tray self-test: preferences visible=%d", preferences);
    yokipet_preferences_close(app->preferences);
    SDL_Log("Tray self-test: preferences closed");
    bool result = preferences && yokipet_modal_frame_self_test() &&
        app->config.window.visible == visible &&
        app->config.window.pass_through == pass_through &&
        app->config.window.always_on_top == always_on_top;
    SDL_Log("Tray self-test: result=%d", result);
    return result;
}

void yokipet_tray_destroy(YokiPetTray *tray) {
    if (!tray) return;
    yokipet_platform_set_tray_callbacks(tray->handle, NULL, NULL, NULL);
    if (tray->handle) SDL_DestroyTray(tray->handle);
    free(tray);
}
