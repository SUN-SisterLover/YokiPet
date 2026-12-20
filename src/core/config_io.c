#include "config_internal.h"
#include "yokipet/path.h"

#include <stdio.h>
#include <string.h>

#define PREFERENCES_FORMAT "yokipet/preferences"

static bool get_bool(yyjson_val *obj, const char *key, bool fallback) {
    yyjson_val *value = yyjson_obj_get(obj, key);
    return yyjson_is_bool(value) ? yyjson_get_bool(value) : fallback;
}
static float get_float(yyjson_val *obj, const char *key, float fallback) {
    yyjson_val *value = yyjson_obj_get(obj, key);
    return yyjson_is_num(value) ? (float)yyjson_get_num(value) : fallback;
}
static const char *get_string(yyjson_val *obj, const char *key) {
    yyjson_val *value = yyjson_obj_get(obj, key);
    return yyjson_is_str(value) ? yyjson_get_str(value) : NULL;
}
static void copy_string(char *target, size_t capacity, const char *value) {
    if (value) snprintf(target, capacity, "%s", value);
}
static YokiPetTheme parse_theme(const char *value) {
    if (value && strcmp(value, "light") == 0) return YOKIPET_THEME_LIGHT;
    if (value && strcmp(value, "dark") == 0) return YOKIPET_THEME_DARK;
    return YOKIPET_THEME_AUTO;
}
static YokiPetLanguage parse_language(const char *value) {
    if (value) for (int i = 0; i < YOKIPET_LANG_COUNT; ++i)
        if (strcmp(value, yokipet_language_name((YokiPetLanguage)i)) == 0)
            return (YokiPetLanguage)i;
    return YOKIPET_LANG_EN_US;
}

static void read_model(yyjson_val *obj, YokiPetModelOptions *value) {
    if (!yyjson_is_obj(obj)) return;
    value->mirror = get_bool(obj, "mirror", value->mirror);
    value->auto_release_seconds = get_float(obj, "autoReleaseDelay",
        value->auto_release_seconds);
}
static void read_sound(yyjson_val *obj, YokiPetSoundOptions *value) {
    if (!yyjson_is_obj(obj)) return;
    value->enabled = get_bool(obj, "enabled", value->enabled);
    value->volume_percent = get_float(obj, "volume", value->volume_percent);
    value->event_enabled = get_bool(obj, "eventEnabled", value->event_enabled);
    value->countdown_enabled = get_bool(obj, "countdownEnabled", value->countdown_enabled);
    /* Older versions used the press volume for both kinds of reminder. */
    value->reminder_volume_percent = get_float(obj, "reminderVolume", value->volume_percent);
    copy_string(value->custom_path, sizeof(value->custom_path),
        get_string(obj, "customPath"));
}
static void read_window(yyjson_val *obj, YokiPetWindowOptions *value) {
    if (!yyjson_is_obj(obj)) return;
    value->pass_through = get_bool(obj, "passThrough", value->pass_through);
    value->always_on_top = get_bool(obj, "alwaysOnTop", value->always_on_top);
    value->hide_on_hover = get_bool(obj, "hideOnHover", value->hide_on_hover);
    value->keep_in_screen = get_bool(obj, "keepInScreen", value->keep_in_screen);
    value->hide_delay_seconds = get_float(obj, "hideOnHoverDelay",
        value->hide_delay_seconds);
}
static void read_app(yyjson_val *obj, YokiPetAppOptions *value) {
    if (!yyjson_is_obj(obj)) return;
    value->autostart = get_bool(obj, "autostart", value->autostart);
    value->tray_visible = get_bool(obj, "trayVisible", value->tray_visible);
    const char *theme = get_string(obj, "theme");
    if (theme) value->theme = parse_theme(theme);
    value->language = parse_language(get_string(obj, "language"));
}
static const char *const desktop_key_ids[YOKIPET_DESKTOP_KEY_COUNT] = {
    "visibleCat", "visiblePreference", "mirrorMode", "penetrable", "alwaysOnTop"
};

static void read_shortcuts(yyjson_val *obj, YokiPetShortcutOptions *value) {
    if (!yyjson_is_obj(obj)) return;
    copy_string(value->reference_switch, sizeof(value->reference_switch), get_string(obj, "referenceSwitch"));
    yyjson_val *desktop = yyjson_obj_get(obj, "desktopGlobal");
    for (int i = 0; i < YOKIPET_DESKTOP_KEY_COUNT; ++i)
        value->desktop_global[i] = get_bool(desktop, desktop_key_ids[i], false);
    yyjson_val *global = yyjson_obj_get(obj, "referenceGlobal");
    for (int i = 0; i < YOKIPET_REF_ACTION_COUNT; ++i)
        value->reference_global[i] = get_bool(global, yokipet_reference_action_ids[i], false);
    yyjson_val *reference = yyjson_obj_get(obj, "reference");
    for (int i = 0; i < YOKIPET_REF_ACTION_COUNT; ++i) {
        const char *binding = get_string(reference, yokipet_reference_action_ids[i]);
        if (binding) copy_string(value->reference[i], sizeof(value->reference[i]), binding);
    }
    copy_string(value->visible_cat, sizeof(value->visible_cat), get_string(obj, "visibleCat"));
    copy_string(value->visible_preferences, sizeof(value->visible_preferences),
        get_string(obj, "visiblePreference"));
    copy_string(value->mirror, sizeof(value->mirror), get_string(obj, "mirrorMode"));
    copy_string(value->pass_through, sizeof(value->pass_through), get_string(obj, "penetrable"));
    copy_string(value->always_on_top, sizeof(value->always_on_top), get_string(obj, "alwaysOnTop"));
}
static void read_adjustments(yyjson_val *array, YokiPetConfig *config) {
    if (!yyjson_is_arr(array)) return;
    config->adjustment_count = 0;
    size_t index, count;
    yyjson_val *item;
    yyjson_arr_foreach(array, index, count, item) {
        const char *id = get_string(item, "id");
        if (!id || !id[0] || config->adjustment_count >= YOKIPET_MODEL_CAP) continue;
        YokiPetModelAdjustment *value =
            &config->adjustments[config->adjustment_count++];
        memset(value, 0, sizeof(*value));
        copy_string(value->id, sizeof(value->id), id);
        value->offset_x = get_float(item, "x", 0.0f);
        value->offset_y = get_float(item, "y", 0.0f);
        value->scale_percent = get_float(item, "scale", 100.0f);
    }
}

YokiPetResult yokipet_preferences_load(const char *path,
    YokiPetConfig *config, YokiPetError *error) {
    if (!path || !config) return YOKIPET_ERROR_ARGUMENT;
    if (!yokipet_path_is_file(path)) return YOKIPET_OK;
    yyjson_doc *document = yokipet_config_read_document(path, PREFERENCES_FORMAT, error);
    if (!document) return YOKIPET_ERROR_FORMAT;
    YokiPetConfig loaded = *config;
    yyjson_val *root = yyjson_doc_get_root(document);
    read_model(yyjson_obj_get(root, "model"), &loaded.model);
    read_sound(yyjson_obj_get(root, "sound"), &loaded.sound);
    read_window(yyjson_obj_get(root, "window"), &loaded.window);
    read_app(yyjson_obj_get(root, "app"), &loaded.app);
    read_shortcuts(yyjson_obj_get(root, "shortcuts"), &loaded.shortcuts);
    read_adjustments(yyjson_obj_get(root, "modelAdjustments"), &loaded);
    yyjson_doc_free(document);
    yokipet_config_validate(&loaded);
    *config = loaded;
    return YOKIPET_OK;
}

static void write_model(yyjson_mut_doc *doc, yyjson_mut_val *obj,
    const YokiPetModelOptions *value) {
    yyjson_mut_obj_add_bool(doc, obj, "mirror", value->mirror);
    yyjson_mut_obj_add_real(doc, obj, "autoReleaseDelay", value->auto_release_seconds);
}
static void write_sound(yyjson_mut_doc *doc, yyjson_mut_val *obj,
    const YokiPetSoundOptions *value) {
    yyjson_mut_obj_add_bool(doc, obj, "enabled", value->enabled);
    yyjson_mut_obj_add_real(doc, obj, "volume", value->volume_percent);
    yyjson_mut_obj_add_bool(doc, obj, "eventEnabled", value->event_enabled);
    yyjson_mut_obj_add_bool(doc, obj, "countdownEnabled", value->countdown_enabled);
    yyjson_mut_obj_add_real(doc, obj, "reminderVolume", value->reminder_volume_percent);
    if (value->custom_path[0]) yyjson_mut_obj_add_strcpy(doc, obj,
        "customPath", value->custom_path);
}
static void write_window(yyjson_mut_doc *doc, yyjson_mut_val *obj,
    const YokiPetWindowOptions *value) {
    yyjson_mut_obj_add_bool(doc, obj, "passThrough", value->pass_through);
    yyjson_mut_obj_add_bool(doc, obj, "alwaysOnTop", value->always_on_top);
    yyjson_mut_obj_add_bool(doc, obj, "hideOnHover", value->hide_on_hover);
    yyjson_mut_obj_add_bool(doc, obj, "keepInScreen", value->keep_in_screen);
    yyjson_mut_obj_add_real(doc, obj, "hideOnHoverDelay", value->hide_delay_seconds);
}
static void write_app(yyjson_mut_doc *doc, yyjson_mut_val *obj,
    const YokiPetAppOptions *value) {
    yyjson_mut_obj_add_bool(doc, obj, "autostart", value->autostart);
    yyjson_mut_obj_add_bool(doc, obj, "trayVisible", value->tray_visible);
    yyjson_mut_obj_add_strcpy(doc, obj, "theme", yokipet_theme_name(value->theme));
    yyjson_mut_obj_add_strcpy(doc, obj, "language", yokipet_language_name(value->language));
}
static void write_shortcuts(yyjson_mut_doc *doc, yyjson_mut_val *obj,
    const YokiPetShortcutOptions *value) {
    yyjson_mut_obj_add_strcpy(doc, obj, "referenceSwitch", value->reference_switch);
    yyjson_mut_val *desktop = yyjson_mut_obj_add_obj(doc, obj, "desktopGlobal");
    for (int i = 0; i < YOKIPET_DESKTOP_KEY_COUNT; ++i)
        yyjson_mut_obj_add_bool(doc, desktop, desktop_key_ids[i], value->desktop_global[i]);
    yyjson_mut_val *global = yyjson_mut_obj_add_obj(doc, obj, "referenceGlobal");
    for (int i = 0; i < YOKIPET_REF_ACTION_COUNT; ++i)
        yyjson_mut_obj_add_bool(doc, global, yokipet_reference_action_ids[i], value->reference_global[i]);
    yyjson_mut_val *reference = yyjson_mut_obj_add_obj(doc, obj, "reference");
    for (int i = 0; i < YOKIPET_REF_ACTION_COUNT; ++i)
        yyjson_mut_obj_add_strcpy(doc, reference, yokipet_reference_action_ids[i], value->reference[i]);
    yyjson_mut_obj_add_strcpy(doc, obj, "visibleCat", value->visible_cat);
    yyjson_mut_obj_add_strcpy(doc, obj, "visiblePreference", value->visible_preferences);
    yyjson_mut_obj_add_strcpy(doc, obj, "mirrorMode", value->mirror);
    yyjson_mut_obj_add_strcpy(doc, obj, "penetrable", value->pass_through);
    yyjson_mut_obj_add_strcpy(doc, obj, "alwaysOnTop", value->always_on_top);
}
static void write_adjustments(yyjson_mut_doc *doc, yyjson_mut_val *root,
    const YokiPetConfig *config) {
    yyjson_mut_val *array = yyjson_mut_arr(doc);
    yyjson_mut_obj_add_val(doc, root, "modelAdjustments", array);
    for (size_t i = 0; i < config->adjustment_count; ++i) {
        const YokiPetModelAdjustment *value = &config->adjustments[i];
        if (!value->id[0]) continue;
        yyjson_mut_val *item = yyjson_mut_obj(doc);
        yyjson_mut_obj_add_strcpy(doc, item, "id", value->id);
        yyjson_mut_obj_add_real(doc, item, "x", value->offset_x);
        yyjson_mut_obj_add_real(doc, item, "y", value->offset_y);
        yyjson_mut_obj_add_real(doc, item, "scale", value->scale_percent);
        yyjson_mut_arr_add_val(array, item);
    }
}

YokiPetResult yokipet_preferences_save(const char *path,
    const YokiPetConfig *config, YokiPetError *error) {
    if (!path || !config) return YOKIPET_ERROR_ARGUMENT;
    yyjson_mut_doc *doc = yyjson_mut_doc_new(NULL);
    if (!doc) return YOKIPET_ERROR_MEMORY;
    yyjson_mut_val *root = yyjson_mut_obj(doc);
    yyjson_mut_doc_set_root(doc, root);
    yyjson_mut_obj_add_strcpy(doc, root, "format", PREFERENCES_FORMAT);
    yyjson_mut_obj_add_int(doc, root, "version", YOKIPET_CONFIG_VERSION);
    write_model(doc, yyjson_mut_obj_add_obj(doc, root, "model"), &config->model);
    write_sound(doc, yyjson_mut_obj_add_obj(doc, root, "sound"), &config->sound);
    write_window(doc, yyjson_mut_obj_add_obj(doc, root, "window"), &config->window);
    write_app(doc, yyjson_mut_obj_add_obj(doc, root, "app"), &config->app);
    write_shortcuts(doc, yyjson_mut_obj_add_obj(doc, root, "shortcuts"), &config->shortcuts);
    write_adjustments(doc, root, config);
    YokiPetResult result = yokipet_config_write_document(path, doc,
        "preferences file", error);
    yyjson_mut_doc_free(doc);
    return result;
}
