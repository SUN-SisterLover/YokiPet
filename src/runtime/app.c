#include "runtime.h"
#ifdef _WIN32
#include "../platform/windows_reference_hotkeys.h"
#endif
#include "alarms.h"
#include "studio_store.h"
#ifdef _WIN32
#include "../platform/windows_update.h"
#endif
#include "../ui/timer_mode.h"
#include "../ui/quick_reference.h"
#include "../ui/color_picker.h"
#include "../ui/color_board.h"
#include "../ui/web_search.h"
#include "radial_menu.h"
#include "yokipet/audio.h"
#include "yokipet/file.h"
#include "yokipet/i18n.h"
#include "yokipet/path.h"
#include "yokipet/preferences.h"
#include "yokipet/tray.h"

#include <SDL3/SDL_opengl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool load_selected_model(YokiPetApp *app, YokiPetError *error) {
    if (app->config.current_model[0] &&
        yokipet_app_select_model(app, app->config.current_model)) return true;
    if (yokipet_app_select_model(app, "standard")) return true;
    for (size_t i = 0; i < app->models.count; ++i)
        if (yokipet_app_select_model(app, app->models.entries[i].id)) return true;
    yokipet_error_set(error, YOKIPET_ERROR_FORMAT,
        "No usable PNG character could be loaded");
    return false;
}

static bool initialize(YokiPetApp *app, int argc, char **argv, YokiPetError *error) {
    memset(app, 0, sizeof(*app));
    app->timer_bar.selected = -1;
    app->smoke_language = -1;
    app->smoke_theme = -1;
    app->smoke_preference_page = -1;
    yokipet_config_defaults(&app->config);
    yokipet_input_init(&app->input);
    yokipet_shortcut_init(&app->shortcut_state);
    yokipet_models_init(&app->models);
    if (!yokipet_startup_prepare(app, argc, argv, error)) return false;
    YokiPetResult loaded = yokipet_preferences_load(
        app->preferences_path, &app->config, error);
    app->preferences_store_valid = loaded == YOKIPET_OK &&
        yokipet_path_is_file(app->preferences_path);
    if (loaded != YOKIPET_OK)
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Preferences ignored: %s", error->message);
    *error = (YokiPetError){0};
    loaded = yokipet_session_load(app->session_path, &app->config, error);
    app->session_store_valid = loaded == YOKIPET_OK &&
        yokipet_path_is_file(app->session_path);
    if (loaded != YOKIPET_OK)
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Session ignored: %s", error->message);
    *error = (YokiPetError){0};
    yokipet_studio_load(app, YOKIPET_STORE_SCHEDULE);
    if (!yokipet_path_join(app->alarms_path, sizeof(app->alarms_path), app->data_root, "alarms.json"))
        return false;
    yokipet_studio_load(app, YOKIPET_STORE_ALARMS);
    yokipet_config_store_initialize(app);
    if (app->smoke_language >= 0)
        app->config.app.language = (YokiPetLanguage)app->smoke_language;
    if (app->smoke_theme >= 0) app->config.app.theme = (YokiPetTheme)app->smoke_theme;
    if (app->smoke_pass_through) app->config.window.pass_through = true;
    if (app->smoke_model[0]) snprintf(app->config.current_model,
        sizeof(app->config.current_model), "%s", app->smoke_model);
    if (!app->autostart_launch) app->config.window.visible = true;
    yokipet_startup_stage(app, "configuration-ready");
    if (yokipet_window_create(app, error) != YOKIPET_OK) return false;
    yokipet_startup_stage(app, "window-ready");
    if (yokipet_app_locate_assets(app, error) != YOKIPET_OK) return false;
    yokipet_startup_stage(app, "assets-ready");
    YokiPetError optional = {0};
    app->i18n = yokipet_i18n_create(app->locale_root, app->config.app.language, &optional);
    if (!app->i18n) SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "%s", optional.message);
    if (yokipet_platform_init(&app->platform, app->window, &app->input, error) != YOKIPET_OK)
        return false;
    yokipet_window_apply(app);
    yokipet_startup_stage(app, "platform-ready");
    app->pet = yokipet_pet_create(error);
    if (!app->pet) return false;
    app->audio = yokipet_audio_create();
    if (!app->audio) SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
        "Press sound is unavailable because audio state could not be allocated");
    app->radial = yokipet_radial_menu_create(app);
    if (!app->radial) SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Radial menu disabled");
    yokipet_app_rescan_models(app);
    if (!load_selected_model(app, error)) return false;
    yokipet_startup_stage(app, "model-ready");
    if (app->smoke_import_path[0]) {
        YokiPetError import_error = {0};
        if (yokipet_app_import_model(app, app->smoke_import_path, &import_error) != YOKIPET_OK) {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s", import_error.message);
            yokipet_startup_ci_failure(app, &import_error);
        } else if (app->smoke_remove_imported) {
            char imported[YOKIPET_PATH_CAP];
            snprintf(imported, sizeof(imported), "%s", app->config.current_model);
            if (yokipet_app_remove_model(app, imported, &import_error) != YOKIPET_OK)
                yokipet_startup_ci_failure(app, &import_error);
        }
    }
    app->running = true;
    optional = (YokiPetError){0};
    app->tray = yokipet_tray_create(app, &optional);
    if (!app->tray && app->config.app.tray_visible)
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "%s", optional.message);
    app->preferences = yokipet_preferences_create(app);
    if (!app->preferences) SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
        "Preferences are unavailable because their state could not be allocated");
    app->studio = yokipet_preferences_create_studio(app);
    if (!app->studio) SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
        "The artist studio is unavailable because its state could not be allocated");
    if (!app->tray && !app->config.window.visible) yokipet_window_set_visible(app, true);
    if (app->smoke_context_menu) yokipet_window_show_context_menu(app);
    if (app->smoke_shortcuts && !yokipet_app_shortcuts_self_test(app)) {
        YokiPetError shortcut_error = {0};
        yokipet_error_set(&shortcut_error, YOKIPET_ERROR_PLATFORM,
            "Shortcut action self-test failed");
        yokipet_startup_ci_failure(app, &shortcut_error);
    }
    if (app->smoke_menu) {
        bool menu = yokipet_window_menu_self_test(app);
        bool geometry = yokipet_window_geometry_self_test(app);
        bool display = yokipet_window_display_self_test(app);
        bool wheel = yokipet_window_wheel_self_test(app);
        bool tray = yokipet_tray_self_test(app->tray);
        bool wait = yokipet_window_wait_timeout_self_test();
        SDL_Log("Menu self-test: menu=%d geometry=%d display=%d wheel=%d tray=%d wait=%d",
            menu, geometry, display, wheel, tray, wait);
        if (!menu || !geometry || !display || !wheel || !tray || !wait) {
            YokiPetError menu_error = {0};
            yokipet_error_set(&menu_error, YOKIPET_ERROR_PLATFORM,
                "Context menu action self-test failed");
            yokipet_startup_ci_failure(app, &menu_error);
        }
    }
    if (app->smoke_preferences) yokipet_preferences_show(app->preferences);
    if (app->smoke_model_adjust && app->preferences) {
        yokipet_preferences_show_page(app->preferences, 2);
        yokipet_preferences_adjust_model(app, app->config.current_model);
    }
    if (app->smoke_studio && app->studio)
        yokipet_preferences_show_page(app->studio, app->smoke_preference_page == 1 ? 1 : 0);
    if (app->smoke_schedule_add && app->studio)
        yokipet_preferences_show_schedule_add(app->studio);
    if (app->smoke_radial) yokipet_radial_menu_show(app);
    if (app->smoke_pet_press) yokipet_app_pet_press(app, true);
    app->last_frame_ns = SDL_GetTicksNS();
    app->dirty = true;
    app->startup_raise_due_ns = !app->smoke && !app->autostart_launch &&
        app->config.window.visible ? app->last_frame_ns + 250000000ull : 0;
    if (app->smoke_deadline_ns) app->smoke_deadline_ns += app->last_frame_ns;
    if (!app->config.window.visible) yokipet_startup_ready(app);
    return true;
}

static void handle_event(YokiPetApp *app, const SDL_Event *event) {
#ifdef _WIN32
    if (yokipet_hotkeys_event(app, event)) return;
#endif
    if (yokipet_color_event(app, event)) return;
    if (yokipet_web_event(app, event)) return;
    if (yokipet_color_board_event(app, event)) return;
    if (yokipet_reference_event(app, event)) return;
    if (yokipet_reminder_event(app, event)) return;
    if (yokipet_preferences_event(app->preferences, event)) return;
    if (yokipet_preferences_event(app->studio, event)) return;
    if (!yokipet_window_event(app, event)) app->running = false;
}

void yokipet_app_drain_input(YokiPetApp *app, bool allow_shortcuts) {
    bool shortcuts = allow_shortcuts && !yokipet_color_active(app) &&
        !yokipet_color_board_focused(app) && !yokipet_web_focused(app) &&
        !yokipet_preferences_shortcuts_blocked(app->preferences) &&
        !yokipet_preferences_has_focus(app->studio) && app->timer_bar.selected < 0;
    YokiPetInputEvent event;
    while (yokipet_input_pop(&app->input, &event)) {
        if (app->smoke_ignore_global_input) continue;
        if (app->smoke_input_audit) {
            char path[YOKIPET_PATH_CAP];
            yokipet_path_join(path, sizeof(path), app->data_root, "input-audit.txt");
            FILE *file = yokipet_file_open(path, "ab");
            if (file) {
                fprintf(file, "kind=%d name=%s value=%.3f\n",
                    event.kind, event.name, event.value);
                fclose(file);
            }
        }
        uint64_t delay = strcmp(event.name, "CapsLock") == 0 ? 100 : 0;
#ifdef _WIN32
        if (event.kind == YOKIPET_INPUT_KEY_DOWN && !delay)
            delay = (uint64_t)(app->config.model.auto_release_seconds * 1000.0f);
#endif
        yokipet_input_auto_release(&app->input, &event, delay);
        if (shortcuts) yokipet_app_shortcuts(app, &event);
    }
    uint64_t now = SDL_GetTicks();
    while (yokipet_input_take_release(&app->input, now, &event))
        if (shortcuts) yokipet_app_shortcuts(app, &event);
    if (!app->smoke_ignore_global_input) yokipet_app_apply_mouse(app);
}

static void take_instance_wake(YokiPetApp *app) {
    if (!yokipet_platform_single_instance_take_wake()) return;
    yokipet_window_set_visible(app, true);
    yokipet_platform_raise_window(app->window);
}

static void loop(YokiPetApp *app) {
    while (app->running) {
#ifdef _WIN32
        yokipet_hotkeys_sync(app);
#endif
        int wait_ms = yokipet_window_wait_timeout(app, SDL_GetTicksNS());
        yokipet_preferences_input_begin(app->preferences);
        yokipet_preferences_input_begin(app->studio);
        SDL_Event event;
        if (yokipet_wait_event(&event, wait_ms)) {
            handle_event(app, &event);
            unsigned queued = 0;
            while (queued++ < 256 && SDL_PollEvent(&event)) handle_event(app, &event);
        }
        yokipet_preferences_input_end(app->preferences);
        yokipet_preferences_input_end(app->studio);
        take_instance_wake(app);
#ifdef _WIN32
        if (yokipet_update_requested_exit()) app->running = false;
#endif
        uint64_t now = SDL_GetTicksNS();
        app->last_frame_ns = now;
        yokipet_window_update_wheel_animation(app, now);
        yokipet_window_update_display_recovery(app, now);
        yokipet_window_apply_pending_resize(app);
        yokipet_radial_menu_update(app, now);
        yokipet_app_update_pet_press(app, now);
        yokipet_app_update_hover(app, now);
        yokipet_app_drain_input(app, true);
        if (!app->config.window.visible || app->window_minimized)
            yokipet_memory_policy_idle();
        if (app->config.window.visible && !app->window_minimized && app->dirty)
            yokipet_app_render_frame(app);
        yokipet_alarms_tick(app);
        yokipet_timer_mode_update(app);
        yokipet_reference_render(app);
        yokipet_color_update(app);
        yokipet_color_board_update(app);
        yokipet_web_update(app);
        yokipet_preferences_render(app->preferences);
        yokipet_preferences_render(app->studio);
        if (app->config.window.visible && !app->window_minimized && app->dirty)
            yokipet_app_render_frame(app);
        yokipet_tray_sync(app->tray);
        yokipet_window_raise_when_due(app, now);
        yokipet_config_store_update(app, now);
        if (app->smoke_deadline_ns && now >= app->smoke_deadline_ns) app->running = false;
    }
}

static void shutdown(YokiPetApp *app) {
#ifdef _WIN32
    yokipet_update_close();
#endif
    yokipet_config_store_flush(app);
#ifdef _WIN32
    yokipet_hotkeys_close();
#endif
    yokipet_color_close(app);
    yokipet_web_shutdown(app);
    yokipet_color_board_shutdown(app);
    yokipet_reference_shutdown(app);
    yokipet_timer_mode_exit(app);
    yokipet_reminder_close(app);
    yokipet_preferences_destroy(app->preferences);
    yokipet_preferences_destroy(app->studio);
    yokipet_i18n_destroy(app->i18n);
    yokipet_tray_destroy(app->tray);
    yokipet_radial_menu_destroy(app->radial);
    yokipet_audio_destroy(app->audio);
    yokipet_pet_destroy(app->pet);
    yokipet_platform_shutdown(&app->platform);
    yokipet_window_destroy(app);
}

int yokipet_app_run(int argc, char **argv) {
    if (!yokipet_platform_single_instance_begin()) return 0;
    YokiPetApp *app = calloc(1, sizeof(*app));
    if (!app) {
        YokiPetError memory = {0};
        yokipet_error_set(&memory, YOKIPET_ERROR_MEMORY,
            "Cannot allocate application state");
        yokipet_startup_failure(NULL, &memory);
        yokipet_platform_single_instance_end();
        return 1;
    }
    YokiPetError error = {0};
    if (!initialize(app, argc, argv, &error)) {
        yokipet_startup_failure(app, &error);
        if (app->smoke) yokipet_startup_ci_failure(app, &error);
        shutdown(app);
        free(app);
        yokipet_platform_single_instance_end();
        return 1;
    }
    loop(app);
    shutdown(app);
    int exit_code = app->exit_code;
    free(app);
    yokipet_platform_single_instance_end();
    return exit_code;
}
