#include "preferences_internal.h"
#ifdef _WIN32
#include "../platform/windows_update.h"
#endif
#include "preferences_widgets.h"
#include "preferences_notice.h"
#include "preferences_theme.h"
#include "yokipet/audio.h"
#include "yokipet/i18n.h"
#include "yokipet/path.h"
#include "yokipet/preferences.h"
#include "yokipet/tray.h"
#include "../runtime/runtime.h"

#include <SDL3/SDL.h>
#include <string.h>

static const char *tr(YokiPetApp *app, const char *key, const char *fallback) {
    return yokipet_i18n_get(app->i18n, key, fallback);
}

static void section_gap(struct nk_context *context, float pixels) {
    context->current->layout->at_y += pixels;
}

void yokipet_preferences_page_cat(YokiPetApp *app, struct nk_context *context) {
    YokiPetWindowOptions *window = &app->config.window;
    yokipet_pref_section(context, tr(app, "pages.preference.cat.labels.windowSettings",
        "Window Settings"));
    if (yokipet_pref_toggle(context, "pass-through", tr(app,
        "composables.useAppMenu.labels.passThrough", "Pass Through"), "",
        &window->pass_through)) {
        yokipet_window_mark_hit_dirty(app);
        yokipet_window_sync_click_through(app);
    }
    if (yokipet_pref_toggle(context, "always-top", tr(app,
        "composables.useAppMenu.labels.alwaysOnTop", "Always on Top"), "",
        &window->always_on_top)) {
        yokipet_window_apply_always_on_top(app);
        yokipet_window_mark_hit_dirty(app);
        yokipet_window_sync_click_through(app);
    }
    if (yokipet_pref_toggle(context, "keep-in-screen", tr(app,
        "pages.preference.cat.labels.keepInScreen", "Keep on Screen"), "",
        &window->keep_in_screen) && window->keep_in_screen)
        yokipet_window_clamp_to_display(app);
    float old_scale = window->scale_percent;
    yokipet_pref_float(context, "window-size", tr(app,
        "pages.preference.cat.labels.windowSize", "Overall size"), tr(app,
        "composables.useAppMenu.labels.overallSizeHint", "Scale the tool ring and PNG together."),
        10.0f, &window->scale_percent, 500.0f, 1.0f,
        YOKIPET_DEFAULT_WINDOW_SCALE_PERCENT);
    if (old_scale != window->scale_percent && old_scale > 0.0f) {
        float requested_scale = window->scale_percent;
        window->scale_percent = old_scale;
        yokipet_window_cancel_wheel_animation(app);
        yokipet_window_set_scale(app, requested_scale);
    }
    float old_opacity = window->opacity_percent;
    yokipet_pref_slider(context, "opacity", tr(app,
        "pages.preference.cat.labels.opacity", "Opacity"), tr(app,
        "composables.useAppMenu.labels.wheelOpacityHint", "Ctrl+Wheel: opacity"),
        10.0f, &window->opacity_percent, 100.0f, 1.0f,
        YOKIPET_DEFAULT_WINDOW_OPACITY_PERCENT);
    if (old_opacity != window->opacity_percent) {
        yokipet_window_cancel_wheel_animation(app);
        if (!app->hover_hidden) yokipet_platform_set_opacity(&app->platform,
            window->opacity_percent / 100.0f);
    }
    section_gap(context, 10);
    yokipet_pref_section(context, tr(app, "pages.preference.cat.labels.modelSettings",
        "Character Settings"));
    if (yokipet_pref_toggle(context, "mirror", tr(app,
        "pages.preference.cat.labels.mirrorMode", "Mirror Mode"), "",
        &app->config.model.mirror)) app->dirty = true;

}

void yokipet_preferences_page_sound(YokiPetApp *app, struct nk_context *context) {
    yokipet_pref_section(context, tr(app, "pages.preference.cat.sound.section",
        "Press Sound"));
    if (yokipet_pref_toggle(context, "press-sound-enabled", tr(app,
        "pages.preference.cat.sound.enabled", "Play sound when the character is clicked"),
        "", &app->config.sound.enabled) && !app->config.sound.enabled)
        yokipet_audio_stop(app->audio, YOKIPET_AUDIO_PRESS);
    if (yokipet_pref_slider(context, "press-sound-volume", tr(app,
        "pages.preference.cat.sound.volume", "Sound Volume"), "",
        0.0f, &app->config.sound.volume_percent, 100.0f, 1.0f, 100.0f) &&
        app->config.sound.volume_percent <= 0.0f) yokipet_audio_stop(app->audio, YOKIPET_AUDIO_PRESS);
    const char *audio_name = app->config.sound.custom_path[0] ?
        yokipet_path_name(app->config.sound.custom_path) : tr(app,
        "pages.preference.cat.sound.defaultFile", "Built-in sound");
    if (yokipet_pref_button(context, "press-sound-file", tr(app,
        "pages.preference.cat.sound.file", "Audio File"), audio_name,
        tr(app, "pages.preference.cat.sound.select", "Select Audio")))
        yokipet_preferences_open_sound(app);
    if (yokipet_pref_button(context, "press-sound-preview", tr(app,
        "pages.preference.cat.sound.preview", "Preview"), "",
        tr(app, "pages.preference.cat.sound.play", "Play"))) {
        YokiPetError error = {0};
        if (yokipet_app_play_press_sound(app, true, &error) != YOKIPET_OK)
            yokipet_preferences_notice_show(app, error.message, true);
    }
    if (yokipet_pref_button(context, "press-sound-reset", tr(app,
        "pages.preference.cat.sound.reset", "Reset Sound"), tr(app,
        "pages.preference.cat.sound.resetHint", "Use the built-in sound"), tr(app,
        "pages.preference.cat.sound.restore", "Restore Default"))) {
        yokipet_audio_stop(app->audio, YOKIPET_AUDIO_PRESS);
        app->config.sound.custom_path[0] = '\0';
    }

    YokiPetSoundOptions *sound = &app->config.sound;
    section_gap(context, 10);
    yokipet_pref_section(context, tr(app, "pages.preference.sound.reminders", "Reminder Sounds"));
    yokipet_pref_toggle(context, "event-sound", tr(app, "pages.preference.sound.event",
        "When an event is due"), "", &sound->event_enabled);
    yokipet_pref_toggle(context, "countdown-sound", tr(app, "pages.preference.sound.countdown",
        "When a countdown ends"), "", &sound->countdown_enabled);
    if (yokipet_pref_slider(context, "reminder-volume", tr(app, "pages.preference.sound.volume",
        "Reminder Volume"), "", 0.0f, &sound->reminder_volume_percent, 100.0f, 1.0f, 100.0f) &&
        sound->reminder_volume_percent <= 0.0f)
        yokipet_audio_stop(app->audio, YOKIPET_AUDIO_REMINDER);
    if (yokipet_pref_button(context, "reminder-preview", tr(app, "pages.preference.sound.preview",
        "Preview Reminder"), "", tr(app, "pages.preference.cat.sound.play", "Play"))) {
        YokiPetError error = {0};
        if (yokipet_app_play_reminder_sound(app, &error) != YOKIPET_OK)
            yokipet_preferences_notice_show(app, error.message, true);
    }
}

static void update_autostart(YokiPetApp *app, bool old_value) {
    YokiPetError error = {0};
    if (yokipet_platform_set_autostart(app->config.app.autostart, &error) == YOKIPET_OK)
        return;
    app->config.app.autostart = old_value;
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s", error.message);
    yokipet_preferences_notice_show(app, error.message, true);
}

void yokipet_preferences_page_general(YokiPetApp *app, struct nk_context *context) {
    YokiPetAppOptions *options = &app->config.app;
    const char *ui_languages[] = {"简体中文", "繁體中文", "English",
        "Français", "Deutsch", "日本語", "한국어", "Português",
        "Русский", "Español"};
    yokipet_pref_section(context, tr(app, "pages.preference.general.labels.appSettings",
        "Application Settings"));
    bool old_autostart = options->autostart;
    if (yokipet_pref_toggle(context, "autostart", tr(app,
        "pages.preference.general.labels.launchOnStartup", "Launch on Startup"), "",
        &options->autostart)) update_autostart(app, old_autostart);
#ifdef _WIN32
    if (yokipet_pref_button(context, "release-update", tr(app, "update.title", "Software update"),
        "YokiPet " YOKIPET_VERSION, tr(app, "update.check", "Check for updates"))) {
        bool ok = yokipet_update_check(app->data_root,
            options->language == YOKIPET_LANG_ZH_CN || options->language == YOKIPET_LANG_ZH_TW);
        yokipet_preferences_notice_show(app, ok ? tr(app, "update.wait", "Checking GitHub Releases…")
            : tr(app, "update.failed", "Could not start the updater."), !ok);
    }
#endif
    section_gap(context, 7);
    yokipet_pref_section(context, tr(app,
        "pages.preference.general.labels.appearanceSettings", "Appearance Settings"));
    section_gap(context, 6);
    const int language_to_ui[] = {2, 0, 1, 3, 4, 5, 6, 7, 8, 9};
    const YokiPetLanguage ui_to_language[] = {
        YOKIPET_LANG_ZH_CN, YOKIPET_LANG_ZH_TW,
        YOKIPET_LANG_EN_US, YOKIPET_LANG_FR_FR, YOKIPET_LANG_DE_DE,
        YOKIPET_LANG_JA_JP, YOKIPET_LANG_KO_KR, YOKIPET_LANG_PT_BR,
        YOKIPET_LANG_RU_RU, YOKIPET_LANG_ES_ES};
    int selected = yokipet_pref_combo(context, "language", tr(app,
        "pages.preference.general.labels.language", "Language"), "",
        ui_languages, YOKIPET_LANG_COUNT, language_to_ui[options->language]);
    options->language = ui_to_language[selected];
    const char *themes[] = {
        tr(app, "pages.preference.general.options.auto", "System"),
        tr(app, "pages.preference.general.options.lightMode", "Light"),
        tr(app, "pages.preference.general.options.darkMode", "Dark")};
    options->theme = (YokiPetTheme)yokipet_pref_theme(context, "theme", tr(app,
        "pages.preference.general.labels.themeMode", "Theme"), themes, options->theme);
}
