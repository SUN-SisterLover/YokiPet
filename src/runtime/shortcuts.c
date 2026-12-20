#include "runtime.h"
#include "yokipet/preferences.h"
#include "yokipet/shortcut.h"

#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include "../platform/windows_reference_hotkeys.h"
#endif

static bool desktop_match(YokiPetApp *app, const YokiPetInputEvent *event,
    YokiPetDesktopShortcut action, const char *binding) {
    if (!yokipet_shortcut_matches(&app->shortcut_state, event, binding)) return false;
#ifdef _WIN32
    return app->smoke || yokipet_hotkeys_desktop_allowed(action);
#else
    (void)action;
    return true;
#endif
}

void yokipet_desktop_action(YokiPetApp *app, YokiPetDesktopShortcut action) {
    if (action == YOKIPET_KEY_VISIBLE) {
        yokipet_window_set_visible(app, !app->config.window.visible);
    } else if (action == YOKIPET_KEY_SETTINGS) {
        yokipet_preferences_visible(app->preferences) ?
            yokipet_preferences_close(app->preferences) :
            yokipet_preferences_show(app->preferences);
    } else if (action == YOKIPET_KEY_MIRROR) {
        app->config.model.mirror = !app->config.model.mirror;
        app->dirty = true;
        yokipet_preferences_invalidate(app->preferences);
    } else if (action == YOKIPET_KEY_PASSTHROUGH) {
        app->config.window.pass_through = !app->config.window.pass_through;
        yokipet_window_mark_hit_dirty(app);
        yokipet_window_sync_click_through(app);
        yokipet_preferences_invalidate(app->preferences);
    } else if (action == YOKIPET_KEY_TOP) {
        yokipet_window_menu_action(app, YOKIPET_MENU_ALWAYS_ON_TOP);
    }
}

void yokipet_app_shortcuts(YokiPetApp *app, const YokiPetInputEvent *event) {
    if (!app || event->kind == YOKIPET_INPUT_GAMEPAD_BUTTON ||
        event->kind == YOKIPET_INPUT_GAMEPAD_AXIS ||
        !yokipet_shortcut_update(&app->shortcut_state, event)) return;
    YokiPetShortcutOptions *s = &app->config.shortcuts;
    const char *bindings[] = {s->visible_cat, s->visible_preferences, s->mirror,
        s->pass_through, s->always_on_top};
    for (int i = 0; i < YOKIPET_DESKTOP_KEY_COUNT; ++i) {
        if (!desktop_match(app, event, i, bindings[i])) continue;
        yokipet_desktop_action(app, i);
        break;
    }
}

static void test_key(YokiPetApp *app, YokiPetInputKind kind, const char *name) {
    YokiPetInputEvent event = {.kind = kind};
    snprintf(event.name, sizeof(event.name), "%s", name);
    yokipet_app_shortcuts(app, &event);
}

static void test_press(YokiPetApp *app, const char *name) {
    test_key(app, YOKIPET_INPUT_KEY_DOWN, name);
    test_key(app, YOKIPET_INPUT_KEY_UP, name);
}

bool yokipet_app_shortcuts_self_test(YokiPetApp *app) {
    if (!app || !app->preferences) return false;
    YokiPetShortcutOptions *keys = &app->config.shortcuts;
    snprintf(keys->visible_cat, sizeof(keys->visible_cat), "Control+B");
    snprintf(keys->visible_preferences, sizeof(keys->visible_preferences), "Control+Comma");
    snprintf(keys->mirror, sizeof(keys->mirror), "Control+M");
    snprintf(keys->pass_through, sizeof(keys->pass_through), "Control+P");
    snprintf(keys->always_on_top, sizeof(keys->always_on_top), "Control+T");
    app->config.window.visible = true;
    app->config.model.mirror = false;
    app->config.window.pass_through = false;
    app->config.window.always_on_top = false;
    test_key(app, YOKIPET_INPUT_KEY_DOWN, "ControlLeft");
    test_press(app, "KeyB");
    test_press(app, "KeyM");
    test_press(app, "KeyP");
    test_press(app, "KeyT");
    test_press(app, "Comma");
    test_key(app, YOKIPET_INPUT_KEY_UP, "ControlLeft");
    bool result = !app->config.window.visible && app->config.model.mirror &&
        app->config.window.pass_through && app->config.window.always_on_top &&
        yokipet_preferences_visible(app->preferences);
    yokipet_preferences_close(app->preferences);
    return result;
}
