#include "preferences_state.h"
#include "preferences_notice.h"
#include "preferences_widgets.h"
#include "yokipet/i18n.h"
#include "yokipet/shortcut.h"

#ifdef _WIN32
#include "../platform/windows_reference_hotkeys.h"
#include "../platform/windows_photoshop.h"
#include "../platform/windows_paint_menus.h"
#include "preferences_model_glyphs.h"
#endif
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
    value->conflicts_checked = false;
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

#ifdef _WIN32
static const char *binding_for_slot(const YokiPetShortcutOptions *keys, int slot) {
    if (slot < YOKIPET_REF_ACTION_COUNT) return keys->reference[slot];
    const char *extra[] = {keys->reference_switch, keys->visible_cat, keys->visible_preferences,
        keys->mirror, keys->pass_through, keys->always_on_top};
    return extra[slot - YOKIPET_REF_ACTION_COUNT];
}

static const char *const app_names[] = {"Photoshop", "SAI", "CSP"};

static void shortcut_matches(const char *binding, bool reference, unsigned *counts,
    char *detail, size_t capacity) {
    const char *titles[] = {yokipet_photoshop_command(binding, reference),
        yokipet_paint_menu_command(YOKIPET_PAINT_SAI, binding, reference),
        yokipet_paint_menu_command(YOKIPET_PAINT_CSP, binding, reference)};
    for (int i = 0; i < (int)SDL_arraysize(titles); ++i) {
        if (!titles[i]) continue;
        if (counts) ++counts[i];
        if (!detail) continue;
        if (*detail) SDL_strlcat(detail, "\n", capacity);
        SDL_strlcat(detail, app_names[i], capacity);
        SDL_strlcat(detail, " · ", capacity);
        SDL_strlcat(detail, titles[i], capacity);
    }
}

bool yokipet_preferences_shortcut_glyphs(YokiPetPreferences *value, bool check_only) {
    if (value->studio || !value->conflicts_checked) return false;
    const YokiPetShortcutOptions *keys = &value->app->config.shortcuts;
    bool changed = false;
    for (int i = 0; i < YOKIPET_HOTKEY_SLOTS; ++i) {
        char title[8192] = "";
        shortcut_matches(binding_for_slot(keys, i), i < YOKIPET_REF_ACTION_COUNT, NULL, title, sizeof(title));
        if (*title && yokipet_preferences_text_glyphs(value->glyph_ranges,
            SDL_arraysize(value->glyph_ranges), title, check_only)) {
            if (check_only) return true;
            changed = true;
        }
    }
    return changed;
}

static void conflict_summary(YokiPetPreferences *value, char *out, size_t capacity) {
    unsigned counts[SDL_arraysize(app_names) + 1] = {0};
    const YokiPetShortcutOptions *keys = &value->app->config.shortcuts;
    for (int i = 0; i < YOKIPET_HOTKEY_SLOTS; ++i) {
        shortcut_matches(binding_for_slot(keys, i), i < YOKIPET_REF_ACTION_COUNT,
            counts, NULL, 0);
        if (value->shortcut_conflicts & (1u << i)) ++counts[SDL_arraysize(app_names)];
    }
    for (size_t i = 0; i < SDL_arraysize(counts); ++i) {
        if (!counts[i]) continue;
        const char *name = i < SDL_arraysize(app_names) ? app_names[i] : "Windows";
        char item[48];
        snprintf(item, sizeof(item), "%s%s (%u)", *out ? "   " : "", name, counts[i]);
        SDL_strlcat(out, item, capacity);
    }
}
#endif

static void shortcut_row(YokiPetPreferences *value, struct nk_context *context,
    const char *id, const char *label_key, const char *label_fallback,
    char *target, int capacity, int slot) {
    const char *detail = "";
#ifdef _WIN32
    char match[8192] = "";
    if (value->conflicts_checked && *target) {
        if (value->shortcut_conflicts & (1u << slot))
            SDL_strlcpy(match, tr(value, "referenceKeys.unavailable",
                "Occupied, reserved or conflicting binding"), sizeof(match));
        shortcut_matches(target, slot < YOKIPET_REF_ACTION_COUNT, NULL, match, sizeof(match));
        detail = match;
    }
#else
    (void)slot;
#endif
    bool active = yokipet_preferences_shortcut_active(value, id);
    int action = yokipet_pref_edit(context, id,
        tr(value, label_key, label_fallback), detail,
        target, active, tr(value, "components.shortcut.hints.clickRecordShortcut",
        "Click to record shortcut"), tr(value,
        "components.shortcut.hints.pressRecordShortcut", "Press shortcut"));
    if (action < 0) {
        value->conflicts_checked = false;
        target[0] = '\0'; value->render_dirty = true;
    } else if (action > 0) {
        yokipet_preferences_shortcut_begin(value, id, target, capacity);
    }
}

void yokipet_preferences_page_shortcuts(YokiPetPreferences *value,
    struct nk_context *context) {
    YokiPetShortcutOptions *keys = &value->app->config.shortcuts;
#ifdef _WIN32
    shortcut_row(value, context, "switch-reference-mode", "referenceKeys.master",
        "Global mode shortcut", keys->reference_switch, sizeof(keys->reference_switch), YOKIPET_HOTKEY_SWITCH);
    bool enabled = yokipet_hotkeys_enabled();
    if (yokipet_pref_toggle(context, "reference-global-mode", tr(value, "referenceKeys.mode",
        "Global reference mode"), "", &enabled)) {
        if (!yokipet_hotkeys_toggle(value->app))
            yokipet_preferences_notice_show(value->app, tr(value, "referenceKeys.needSwitch",
                "Set an available mode shortcut first."), true);
    }
    char summary[128] = "";
    if (value->conflicts_checked) conflict_summary(value, summary, sizeof(summary));
    if (yokipet_pref_check_button(context, "reference-check-keys",
        tr(value, "referenceKeys.checkTitle", "Shortcut conflicts"), summary,
        tr(value, "referenceKeys.check", "Check now"))) {
        yokipet_hotkeys_retry(value->app);
        yokipet_photoshop_refresh(true);
        yokipet_paint_menus_refresh();
        value->shortcut_conflicts = 0;
        for (int i = 0; i < YOKIPET_HOTKEY_SLOTS; ++i) {
            const char *binding = binding_for_slot(keys, i);
            if (!yokipet_hotkey_available(keys, binding)) value->shortcut_conflicts |= 1u << i;
        }
        value->conflicts_checked = true;
        value->render_dirty = true;
    }
#endif
    yokipet_pref_section(context, tr(value, "referenceKeys.title", "Reference shortcuts"));
    static const char *const labels[YOKIPET_REF_ACTION_COUNT] = {
        [YOKIPET_REF_UNDO] = "Undo",
        [YOKIPET_REF_SNIP] = "Quick screenshot",
        [YOKIPET_REF_PAN_UP] = "Move up",
        [YOKIPET_REF_PAN_DOWN] = "Move down",
        [YOKIPET_REF_PAN_LEFT] = "Move left",
        [YOKIPET_REF_PAN_RIGHT] = "Move right",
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
        shortcut_row(value, context, id, label_key, labels[i], keys->reference[i], sizeof(keys->reference[i]), i);
    }
    yokipet_pref_section(context, "YokiPet");
    shortcut_row(value, context, "shortcut-cat", "native.shortcut.toggleCat",
        "Show/Hide",
        keys->visible_cat, sizeof(keys->visible_cat), YOKIPET_REF_ACTION_COUNT + 1 + YOKIPET_KEY_VISIBLE);
    shortcut_row(value, context, "shortcut-pref", "native.shortcut.preferences",
        "Preferences",
        keys->visible_preferences, sizeof(keys->visible_preferences), YOKIPET_REF_ACTION_COUNT + 1 + YOKIPET_KEY_SETTINGS);
    shortcut_row(value, context, "shortcut-mirror", "native.shortcut.mirror",
        "Mirror",
        keys->mirror, sizeof(keys->mirror), YOKIPET_REF_ACTION_COUNT + 1 + YOKIPET_KEY_MIRROR);
    shortcut_row(value, context, "shortcut-pass", "native.shortcut.passThrough",
        "Pass Through",
        keys->pass_through, sizeof(keys->pass_through), YOKIPET_REF_ACTION_COUNT + 1 + YOKIPET_KEY_PASSTHROUGH);
    shortcut_row(value, context, "shortcut-top", "native.shortcut.alwaysOnTop",
        "Always on Top",
        keys->always_on_top, sizeof(keys->always_on_top), YOKIPET_REF_ACTION_COUNT + 1 + YOKIPET_KEY_TOP);
}
