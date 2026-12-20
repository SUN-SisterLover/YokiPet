#include "yokipet/config.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

const char *const yokipet_reference_action_ids[YOKIPET_REF_ACTION_COUNT] = {
    [YOKIPET_REF_UNDO] = "undo",
    [YOKIPET_REF_SNIP] = "snip",
    [YOKIPET_REF_PAN_UP] = "panUp",
    [YOKIPET_REF_PAN_DOWN] = "panDown",
    [YOKIPET_REF_PAN_LEFT] = "panLeft",
    [YOKIPET_REF_PAN_RIGHT] = "panRight",
    [YOKIPET_REF_ZOOM_OUT] = "zoomOut",
    [YOKIPET_REF_ZOOM_IN] = "zoomIn",
    [YOKIPET_REF_ROTATE] = "rotate",
    [YOKIPET_REF_FLIP_X] = "flipX",
    [YOKIPET_REF_FLIP_Y] = "flipY",
};

static float clampf(float value, float low, float high) {
    return value < low ? low : value > high ? high : value;
}

static bool shortcut_equal(const char *left, const char *right) {
    if (!left || !right || !left[0] || !right[0]) return false;
    while (*left && *right) {
        if (tolower((unsigned char)*left++) != tolower((unsigned char)*right++))
            return false;
    }
    return *left == *right;
}

bool yokipet_config_shortcut_conflicts(const YokiPetConfig *config,
    const char *shortcut, const char *exclude) {
    if (!config || !shortcut || !shortcut[0]) return false;
    const char *global[] = {config->shortcuts.visible_cat,
        config->shortcuts.visible_preferences, config->shortcuts.mirror,
        config->shortcuts.pass_through, config->shortcuts.always_on_top,
        config->shortcuts.reference_switch};
    for (size_t i = 0; i < sizeof(global) / sizeof(global[0]); ++i)
        if (global[i] != exclude && shortcut_equal(global[i], shortcut)) return true;
    for (int i = 0; i < YOKIPET_REF_ACTION_COUNT; ++i) {
        const char *binding = config->shortcuts.reference[i];
        if (binding != exclude && shortcut_equal(binding, shortcut)) return true;
    }
    return false;
}

static void validate_shortcuts(YokiPetConfig *config) {
    for (int i = 0; i < YOKIPET_REF_ACTION_COUNT; ++i)
        if (shortcut_equal(config->shortcuts.reference[i], config->shortcuts.reference_switch))
            config->shortcuts.reference_switch[0] = 0;
    char *global[] = {config->shortcuts.visible_cat,
        config->shortcuts.visible_preferences, config->shortcuts.mirror,
        config->shortcuts.pass_through, config->shortcuts.always_on_top,
        config->shortcuts.reference_switch};
    for (size_t i = 0; i < sizeof(global) / sizeof(global[0]); ++i) {
        global[i][YOKIPET_SHORTCUT_CAP - 1] = '\0';
        for (size_t j = 0; j < i; ++j)
            if (shortcut_equal(global[i], global[j])) global[i][0] = '\0';
    }
    for (int i = 0; i < YOKIPET_REF_ACTION_COUNT; ++i) {
        char *key = config->shortcuts.reference[i];
        key[YOKIPET_SHORTCUT_CAP - 1] = 0;
        for (size_t j = 0; j < sizeof(global) / sizeof(global[0]); ++j)
            if (shortcut_equal(key, global[j])) key[0] = 0;
        for (int j = 0; j < i; ++j)
            if (shortcut_equal(key, config->shortcuts.reference[j])) key[0] = 0;
    }
}

const YokiPetModelAdjustment *yokipet_config_find_adjustment(
    const YokiPetConfig *config, const char *id) {
    if (!config || !id || !id[0]) return NULL;
    for (size_t i = 0; i < config->adjustment_count; ++i)
        if (strcmp(config->adjustments[i].id, id) == 0) return &config->adjustments[i];
    return NULL;
}

YokiPetModelAdjustment *yokipet_config_adjustment(YokiPetConfig *config,
    const char *id, bool create) {
    if (!config || !id || !id[0]) return NULL;
    for (size_t i = 0; i < config->adjustment_count; ++i)
        if (strcmp(config->adjustments[i].id, id) == 0) return &config->adjustments[i];
    if (!create || config->adjustment_count >= YOKIPET_MODEL_CAP) return NULL;
    YokiPetModelAdjustment *value =
        &config->adjustments[config->adjustment_count++];
    memset(value, 0, sizeof(*value));
    value->scale_percent = 100.0f;
    snprintf(value->id, sizeof(value->id), "%s", id);
    return value;
}

void yokipet_config_remove_adjustment(YokiPetConfig *config, const char *id) {
    if (!config || !id) return;
    size_t output = 0;
    for (size_t i = 0; i < config->adjustment_count; ++i) {
        if (strcmp(config->adjustments[i].id, id) == 0) continue;
        if (output != i) config->adjustments[output] = config->adjustments[i];
        output++;
    }
    config->adjustment_count = output;
}

void yokipet_config_defaults(YokiPetConfig *config) {
    if (!config) return;
    memset(config, 0, sizeof(*config));
    memcpy(config->shortcuts.reference_switch, "Control+Alt+F9", sizeof("Control+Alt+F9"));
    memcpy(config->shortcuts.reference[YOKIPET_REF_UNDO], "Control+Z", sizeof("Control+Z"));
    memcpy(config->shortcuts.reference[YOKIPET_REF_SNIP], "Control+Shift+S", sizeof("Control+Shift+S"));
    memcpy(config->shortcuts.reference[YOKIPET_REF_PAN_UP], "ArrowUp", sizeof("ArrowUp"));
    memcpy(config->shortcuts.reference[YOKIPET_REF_PAN_DOWN], "ArrowDown", sizeof("ArrowDown"));
    memcpy(config->shortcuts.reference[YOKIPET_REF_PAN_LEFT], "ArrowLeft", sizeof("ArrowLeft"));
    memcpy(config->shortcuts.reference[YOKIPET_REF_PAN_RIGHT], "ArrowRight", sizeof("ArrowRight"));
    memcpy(config->shortcuts.reference[YOKIPET_REF_ZOOM_OUT], "Control+-", sizeof("Control+-"));
    memcpy(config->shortcuts.reference[YOKIPET_REF_ZOOM_IN], "Control+=", sizeof("Control+="));
    memcpy(config->shortcuts.reference[YOKIPET_REF_ROTATE], "R", sizeof("R"));
    config->model.auto_release_seconds = YOKIPET_DEFAULT_AUTO_RELEASE_SECONDS;
    config->sound.enabled = true;
    config->sound.event_enabled = true;
    config->sound.countdown_enabled = true;
    config->sound.volume_percent = 100.0f;
    config->sound.reminder_volume_percent = 100.0f;
    config->window.visible = true;
    config->window.always_on_top = true;
    config->window.keep_in_screen = false;
    config->window.scale_percent = YOKIPET_DEFAULT_WINDOW_SCALE_PERCENT;
    config->window.opacity_percent = YOKIPET_DEFAULT_WINDOW_OPACITY_PERCENT;
    config->window.width = YOKIPET_PET_BASE_SIZE;
    config->window.height = YOKIPET_PET_BASE_SIZE;
    config->app.tray_visible = true;
    config->app.theme = YOKIPET_THEME_LIGHT;
    config->app.language = YOKIPET_LANG_ZH_CN;
    memcpy(config->current_model, "standard", sizeof("standard"));
}

void yokipet_config_validate(YokiPetConfig *config) {
    if (!config) return;
    config->model.auto_release_seconds = clampf(
        config->model.auto_release_seconds, 0.05f, 30.0f);
    if (!isfinite(config->sound.volume_percent)) config->sound.volume_percent = 100.0f;
    config->sound.volume_percent = clampf(config->sound.volume_percent, 0.0f, 100.0f);
    if (!isfinite(config->sound.reminder_volume_percent)) config->sound.reminder_volume_percent = 100.0f;
    config->sound.reminder_volume_percent = clampf(config->sound.reminder_volume_percent, 0.0f, 100.0f);
    config->sound.custom_path[YOKIPET_PATH_CAP - 1] = '\0';
    config->window.scale_percent = clampf(config->window.scale_percent, 10.0f, 500.0f);
    config->window.opacity_percent = clampf(config->window.opacity_percent, 10.0f, 100.0f);
    config->window.hide_delay_seconds = clampf(config->window.hide_delay_seconds, 0.0f, 60.0f);
    config->window.width = (int)clampf((float)config->window.width, 64.0f, 8192.0f);
    config->window.height = (int)clampf((float)config->window.height, 64.0f, 8192.0f);
    if (config->app.theme > YOKIPET_THEME_DARK) config->app.theme = YOKIPET_THEME_AUTO;
    if ((unsigned)config->app.language >= YOKIPET_LANG_COUNT)
        config->app.language = YOKIPET_LANG_ZH_CN;
    config->current_model[sizeof(config->current_model) - 1] = '\0';
    if (config->adjustment_count > YOKIPET_MODEL_CAP)
        config->adjustment_count = YOKIPET_MODEL_CAP;
    size_t output = 0;
    for (size_t i = 0; i < config->adjustment_count; ++i) {
        YokiPetModelAdjustment value = config->adjustments[i];
        value.id[YOKIPET_ID_CAP - 1] = '\0';
        if (!value.id[0]) continue;
        bool duplicate = false;
        for (size_t j = 0; j < output; ++j)
            if (strcmp(config->adjustments[j].id, value.id) == 0) duplicate = true;
        if (duplicate) continue;
        if (!isfinite(value.offset_x)) value.offset_x = 0.0f;
        if (!isfinite(value.offset_y)) value.offset_y = 0.0f;
        value.offset_x = clampf(value.offset_x, -YOKIPET_MODEL_OFFSET_LIMIT,
            YOKIPET_MODEL_OFFSET_LIMIT);
        value.offset_y = clampf(value.offset_y, -YOKIPET_MODEL_OFFSET_LIMIT,
            YOKIPET_MODEL_OFFSET_LIMIT);
        if (!isfinite(value.scale_percent) || value.scale_percent <= 0.0f)
            value.scale_percent = 100.0f;
        value.scale_percent = clampf(value.scale_percent, YOKIPET_MODEL_MIN_SCALE,
            YOKIPET_MODEL_MAX_SCALE);
        config->adjustments[output++] = value;
    }
    config->adjustment_count = output;
    validate_shortcuts(config);
}

const char *yokipet_theme_name(YokiPetTheme value) {
    const char *names[] = {"auto", "light", "dark"};
    return value <= YOKIPET_THEME_DARK ? names[value] : names[0];
}

const char *yokipet_language_name(YokiPetLanguage value) {
    const char *names[] = {"en-US", "zh-CN", "zh-TW", "fr-FR", "de-DE",
        "ja-JP", "ko-KR", "pt-BR", "ru-RU", "es-ES"};
    return (unsigned)value < YOKIPET_LANG_COUNT ? names[value] : names[0];
}
