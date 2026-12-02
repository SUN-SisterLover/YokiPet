#include "preferences_state.h"
#include "preferences_notice.h"
#include "preferences_widgets.h"
#include "yokipet/i18n.h"
#include "yokipet/shortcut.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

static const char *tr(const YokiPetPreferences *value, const char *key,
    const char *fallback) {
    return yokipet_i18n_get(value->app->i18n, key, fallback);
}

bool yokipet_preferences_shortcut_active(const YokiPetPreferences *value,
    const char *id) {
    return value && value->shortcut_recording && value->shortcut_id[0] && id &&
        strcmp(value->shortcut_id, id) == 0;
}

static void finish(YokiPetPreferences *value) {
    value->shortcut_recording = false;
    value->shortcut_id[0] = '\0';
    value->shortcut_target = NULL;
    value->shortcut_capacity = 0;
    value->shortcut_key = SDLK_UNKNOWN;
    value->shortcut_suppress_until_ns = SDL_GetTicksNS() + 250000000ULL;
    yokipet_shortcut_init(&value->app->shortcut_state);
    value->render_dirty = true;
}

void yokipet_preferences_shortcut_cancel(YokiPetPreferences *value) {
    if (!value || !value->shortcut_recording) return;
    if (value->shortcut_target && value->shortcut_capacity > 0)
        snprintf(value->shortcut_target, (size_t)value->shortcut_capacity, "%s",
            value->shortcut_original);
    finish(value);
}

void yokipet_preferences_shortcut_begin(YokiPetPreferences *value,
    const char *id, char *target, int capacity) {
    if (!value || !id || !target || capacity < 1) return;
    if (yokipet_preferences_shortcut_active(value, id)) return;
    yokipet_preferences_shortcut_cancel(value);
    snprintf(value->shortcut_id, sizeof(value->shortcut_id), "%s", id);
    value->shortcut_target = target;
    value->shortcut_capacity = capacity;
    snprintf(value->shortcut_original, sizeof(value->shortcut_original), "%s", target);
    value->shortcut_key = SDLK_UNKNOWN;
    value->shortcut_recording = true;
    yokipet_shortcut_init(&value->app->shortcut_state);
    value->render_dirty = true;
}

static bool modifier_key(SDL_Keycode key) {
    return key == SDLK_LCTRL || key == SDLK_RCTRL ||
        key == SDLK_LSHIFT || key == SDLK_RSHIFT ||
        key == SDLK_LALT || key == SDLK_RALT ||
        key == SDLK_LGUI || key == SDLK_RGUI;
}

static bool capture_key(YokiPetPreferences *value,
    const SDL_KeyboardEvent *event) {
    if (event->repeat) return true;
    if (!event->down) {
        if (value->shortcut_key != SDLK_UNKNOWN && event->key == value->shortcut_key)
            finish(value);
        return true;
    }
    bool reference = strncmp(value->shortcut_id, "ref-", 4) == 0;
    if (!reference && event->key == SDLK_ESCAPE) {
        yokipet_preferences_shortcut_cancel(value); return true;
    }
    if (event->key == SDLK_BACKSPACE || event->key == SDLK_DELETE) {
        value->shortcut_target[0] = '\0'; value->shortcut_key = event->key;
        value->render_dirty = true; return true;
    }
    if (modifier_key(event->key)) return true;
    char shortcut[YOKIPET_SHORTCUT_CAP];
    if (!yokipet_ui_shortcut_name(event, reference, shortcut)) return true;
    if (yokipet_config_shortcut_conflicts(&value->app->config, shortcut,
        value->shortcut_target)) {
        snprintf(value->shortcut_target, (size_t)value->shortcut_capacity, "%s",
            value->shortcut_original);
        yokipet_preferences_notice_show(value->app, tr(value,
            "components.shortcut.hints.alreadyUsed",
            "This shortcut is already in use."), true);
        finish(value);
        return true;
    }
    snprintf(value->shortcut_target, (size_t)value->shortcut_capacity, "%s", shortcut);
    value->shortcut_key = event->key;
    value->render_dirty = true;
    return true;
}

bool yokipet_preferences_shortcut_event(YokiPetPreferences *value,
    const SDL_Event *event) {
    if (!value || !event || !value->shortcut_recording) return false;
    if (event->type == SDL_EVENT_KEY_DOWN || event->type == SDL_EVENT_KEY_UP)
        return capture_key(value, &event->key);
    if (event->type == SDL_EVENT_WINDOW_FOCUS_LOST) {
        yokipet_preferences_shortcut_cancel(value); return false;
    }
    return false;
}

bool yokipet_preferences_shortcuts_blocked(
    const YokiPetPreferences *value) {
    return value && (value->shortcut_recording ||
        SDL_GetTicksNS() < value->shortcut_suppress_until_ns);
}

static void shortcut_row(YokiPetPreferences *value, struct nk_context *context,
    const char *id, const char *label_key, const char *label_fallback,
    char *target, int capacity) {
    bool active = yokipet_preferences_shortcut_active(value, id);
    int action = yokipet_pref_edit(context, id,
        tr(value, label_key, label_fallback), "",
        target, active, tr(value, "components.shortcut.hints.clickRecordShortcut",
        "Click to record shortcut"), tr(value,
        "components.shortcut.hints.pressRecordShortcut", "Press shortcut"));
    if (action < 0) {
        target[0] = '\0'; value->render_dirty = true;
    } else if (action > 0) {
        yokipet_preferences_shortcut_begin(value, id, target, capacity);
    }
}

void yokipet_preferences_page_shortcuts(YokiPetPreferences *value,
    struct nk_context *context) {
    YokiPetShortcutOptions *keys = &value->app->config.shortcuts;
    yokipet_pref_section(context, tr(value,
        "pages.preference.shortcut.title", "Shortcuts"));
    shortcut_row(value, context, "shortcut-cat", "native.shortcut.toggleCat",
        "Show/Hide",
        keys->visible_cat, sizeof(keys->visible_cat));
    shortcut_row(value, context, "shortcut-pref", "native.shortcut.preferences",
        "Preferences",
        keys->visible_preferences, sizeof(keys->visible_preferences));
    shortcut_row(value, context, "shortcut-mirror", "native.shortcut.mirror",
        "Mirror",
        keys->mirror, sizeof(keys->mirror));
    shortcut_row(value, context, "shortcut-pass", "native.shortcut.passThrough",
        "Pass Through",
        keys->pass_through, sizeof(keys->pass_through));
    shortcut_row(value, context, "shortcut-top", "native.shortcut.alwaysOnTop",
        "Always on Top",
        keys->always_on_top, sizeof(keys->always_on_top));
    yokipet_pref_section(context, tr(value, "referenceKeys.title", "Reference shortcuts"));
    static const char *const labels[YOKIPET_REF_ACTION_COUNT] = {
        [YOKIPET_REF_ZOOM_OUT] = "Zoom out (5%)",
        [YOKIPET_REF_ZOOM_IN] = "Zoom in (5%)",
        [YOKIPET_REF_ROTATE] = "Rotate clockwise",
        [YOKIPET_REF_FLIP_X] = "Flip horizontally",
        [YOKIPET_REF_FLIP_Y] = "Flip vertically",
    };
    for (int i = 0; i < YOKIPET_REF_ACTION_COUNT; ++i) {
        char id[48], label_key[64];
        snprintf(id, sizeof(id), "ref-%s", yokipet_reference_action_ids[i]);
        snprintf(label_key, sizeof(label_key), "referenceKeys.%s", yokipet_reference_action_ids[i]);
        shortcut_row(value, context, id, label_key, labels[i], keys->reference[i], sizeof(keys->reference[i]));
    }
}
