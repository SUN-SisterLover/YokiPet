#include "test.h"
#include "yokipet/config.h"
#include "yokipet/file.h"
#include "yokipet/path.h"

#include <string.h>

static void write_text(const char *path, const char *text) {
    FILE *file = yokipet_file_open(path, "wb");
    CHECK(file != NULL);
    if (file) {
        CHECK(fputs(text, file) >= 0);
        CHECK(fclose(file) == 0);
    }
}

static bool contains_text(const char *path, const char *needle) {
    char content[16384] = {0};
    FILE *file = yokipet_file_open(path, "rb");
    if (!file) return false;
    size_t length = fread(content, 1, sizeof(content) - 1, file);
    fclose(file);
    content[length] = '\0';
    return strstr(content, needle) != NULL;
}

void test_config(void) {
    YokiPetConfig value;
    yokipet_config_defaults(&value);
    CHECK(value.app.theme == YOKIPET_THEME_LIGHT);
    value.app.theme = YOKIPET_THEME_DARK;
    CHECK(value.window.width == YOKIPET_PET_BASE_SIZE);
    CHECK(strcmp(value.shortcuts.reference_switch, "Control+Alt+F9") == 0);
    CHECK(!value.shortcuts.reference_global[YOKIPET_REF_ZOOM_IN]);
    value.shortcuts.desktop_global[YOKIPET_KEY_MIRROR] = true;
    value.shortcuts.reference_global[YOKIPET_REF_ZOOM_IN] = true;
    snprintf(value.shortcuts.reference_switch, sizeof(value.shortcuts.reference_switch), "F17");
    CHECK(value.window.height == YOKIPET_PET_BASE_SIZE);
    CHECK(value.window.visible && value.window.always_on_top);
    CHECK(!value.window.keep_in_screen);
    CHECK(value.adjustment_count == 0);
    CHECK(value.sound.enabled && value.sound.volume_percent == 100.0f);
    CHECK(value.sound.event_enabled && value.sound.countdown_enabled);
    CHECK(value.sound.reminder_volume_percent == 100.0f);
    CHECK(!value.sound.custom_path[0]);

    CHECK(strcmp(value.shortcuts.reference[YOKIPET_REF_ZOOM_IN], "Control+=") == 0);
    CHECK(yokipet_config_shortcut_conflicts(&value, "R", NULL));
    value.shortcuts.reference[YOKIPET_REF_ROTATE][0] = 0;
    memcpy(value.shortcuts.reference[YOKIPET_REF_FLIP_X], "F14", sizeof("F14"));
    value.sound.volume_percent = 140.0f;
    value.window.scale_percent = -2.0f;
    value.window.opacity_percent = 123.0f;
    YokiPetModelAdjustment *standard =
        yokipet_config_adjustment(&value, "standard", true);
    YokiPetModelAdjustment *custom =
        yokipet_config_adjustment(&value, "custom", true);
    CHECK(standard && custom);
    CHECK(standard->scale_percent == 100.0f && custom->scale_percent == 100.0f);
    standard->scale_percent = 85.0f;
    custom->scale_percent = 999.0f;
    standard->offset_x = 24.0f;
    standard->offset_y = -36.0f;
    custom->offset_x = 500.0f;
    custom->offset_y = -500.0f;
    CHECK(yokipet_config_adjustment(&value, "standard", true) == standard);
    yokipet_config_validate(&value);
    CHECK(value.window.scale_percent == 10.0f);
    CHECK(value.window.opacity_percent == 100.0f);
    CHECK(value.sound.volume_percent == 100.0f);
    CHECK(standard->offset_x == 24.0f && standard->offset_y == -36.0f);
    CHECK(custom->offset_x == YOKIPET_MODEL_OFFSET_LIMIT);
    CHECK(custom->offset_y == -YOKIPET_MODEL_OFFSET_LIMIT);

    YokiPetConfig duplicates;
    yokipet_config_defaults(&duplicates);
    memcpy(duplicates.shortcuts.visible_cat, "Control+B", sizeof("Control+B"));
    memcpy(duplicates.shortcuts.visible_preferences, "control+b", sizeof("control+b"));
    YokiPetModelAdjustment *first = yokipet_config_adjustment(&duplicates, "same", true);
    first->offset_x = 10.0f;
    YokiPetModelAdjustment *second = yokipet_config_adjustment(&duplicates, "other", true);
    snprintf(second->id, sizeof(second->id), "same");
    second->offset_x = 99.0f;
    yokipet_config_validate(&duplicates);
    CHECK(!duplicates.shortcuts.visible_preferences[0]);
    CHECK(duplicates.adjustment_count == 1);
    CHECK(yokipet_config_find_adjustment(&duplicates, "same")->offset_x == 10.0f);
    CHECK(yokipet_config_shortcut_conflicts(&duplicates, "control+b", NULL));
    CHECK(!yokipet_config_shortcut_conflicts(&duplicates, "control+b",
        duplicates.shortcuts.visible_cat));

    value.window.scale_percent = 100.0f;
    value.window.opacity_percent = 100.0f;
    value.model.mirror = true;
    value.sound.enabled = false;
    value.sound.volume_percent = 42.0f;
    value.sound.event_enabled = false;
    value.sound.reminder_volume_percent = 73.0f;
    memcpy(value.sound.custom_path, "custom-audio/press.mp3",
        sizeof("custom-audio/press.mp3"));
    value.window.pass_through = true;
    value.window.x = -321;
    value.window.opacity_percent = 75.0f;
    value.app.language = YOKIPET_LANG_ZH_CN;
    memcpy(value.current_model, "custom", sizeof("custom"));

    const char *preferences = "yokipet-\xE5\x81\x8F\xE5\xA5\xBD.json";
    const char *session = "yokipet-\xE4\xBC\x9A\xE8\xAF\x9D.json";
    YokiPetError error = {0};
    CHECK(yokipet_preferences_save(preferences, &value, &error) == YOKIPET_OK);
    CHECK(contains_text(preferences, "\"modelAdjustments\""));
    CHECK(!contains_text(preferences, "\"behaviorShortcuts\""));
    CHECK(!contains_text(preferences, "\"mouseCenterTracking\""));
    CHECK(yokipet_session_save(session, &value, &error) == YOKIPET_OK);

    YokiPetConfig loaded;
    yokipet_config_defaults(&loaded);
    CHECK(yokipet_preferences_load(preferences, &loaded, &error) == YOKIPET_OK);
    CHECK(loaded.model.mirror);
    CHECK(loaded.app.theme == YOKIPET_THEME_DARK);
    CHECK(!strcmp(loaded.shortcuts.reference_switch, "F17"));
    CHECK(loaded.shortcuts.desktop_global[YOKIPET_KEY_MIRROR]);
    CHECK(!loaded.shortcuts.desktop_global[YOKIPET_KEY_SETTINGS]);
    CHECK(loaded.shortcuts.reference_global[YOKIPET_REF_ZOOM_IN]);
    CHECK(!loaded.shortcuts.reference_global[YOKIPET_REF_ZOOM_OUT]);
    CHECK(!loaded.shortcuts.reference[YOKIPET_REF_ROTATE][0]);
    CHECK(strcmp(loaded.shortcuts.reference[YOKIPET_REF_FLIP_X], "F14") == 0);
    CHECK(!loaded.sound.enabled && loaded.sound.volume_percent == 42.0f);
    CHECK(!loaded.sound.event_enabled && loaded.sound.countdown_enabled);
    CHECK(loaded.sound.reminder_volume_percent == 73.0f);
    CHECK(strcmp(loaded.sound.custom_path, "custom-audio/press.mp3") == 0);
    CHECK(loaded.window.pass_through);
    CHECK(loaded.app.language == YOKIPET_LANG_ZH_CN);
    const YokiPetModelAdjustment *loaded_standard =
        yokipet_config_find_adjustment(&loaded, "standard");
    const YokiPetModelAdjustment *loaded_custom =
        yokipet_config_find_adjustment(&loaded, "custom");
    CHECK(loaded_standard && loaded_standard->offset_x == 24.0f &&
        loaded_standard->offset_y == -36.0f && loaded_standard->scale_percent == 85.0f);
    CHECK(loaded_custom && loaded_custom->offset_x == 160.0f &&
        loaded_custom->offset_y == -160.0f && loaded_custom->scale_percent == YOKIPET_MODEL_MAX_SCALE);
    CHECK(strcmp(loaded.current_model, "standard") == 0);

    for (int language = 0; language < YOKIPET_LANG_COUNT; ++language) {
        value.app.language = (YokiPetLanguage)language;
        CHECK(yokipet_preferences_save(preferences, &value, &error) == YOKIPET_OK);
        YokiPetConfig language_loaded;
        yokipet_config_defaults(&language_loaded);
        CHECK(yokipet_preferences_load(preferences, &language_loaded, &error) == YOKIPET_OK);
        CHECK(language_loaded.app.language == (YokiPetLanguage)language);
    }

    CHECK(yokipet_session_load(session, &loaded, &error) == YOKIPET_OK);
    CHECK(loaded.window.x == -321);
    CHECK(loaded.window.opacity_percent == 75.0f);
    CHECK(strcmp(loaded.current_model, "custom") == 0);

    const char *legacy = "yokipet-legacy-switches.json";
    write_text(legacy, "{\"format\":\"yokipet/preferences\",\"version\":2,"
        "\"shortcuts\":{\"reference\":{\"resetView\":\"Escape\",\"pin\":\"F19\",\"flipY\":\"F19\"}},"
        "\"sound\":{\"enabled\":false,\"volume\":34}}");
    YokiPetConfig old_sound;
    yokipet_config_defaults(&old_sound);
    CHECK(yokipet_preferences_load(legacy, &old_sound, &error) == YOKIPET_OK);
    CHECK(!yokipet_config_shortcut_conflicts(&old_sound, "Escape", NULL));
    CHECK(strcmp(old_sound.shortcuts.reference[YOKIPET_REF_FLIP_Y], "F19") == 0);
    CHECK(!old_sound.sound.enabled && old_sound.sound.volume_percent == 34.0f);
    CHECK(old_sound.sound.event_enabled && old_sound.sound.countdown_enabled);
    CHECK(old_sound.sound.reminder_volume_percent == 34.0f);
    write_text(legacy, "{\"format\":\"bongo-cat/preferences\",\"version\":2,"
        "\"modelAdjustments\":[{\"id\":\"standard\",\"x\":12}],"
        "\"model\":{\"maxFPS\":42,\"autoReleaseDelay\":0.5,"
        "\"motionSound\":false,\"behavior\":false}}");
    CHECK(yokipet_preferences_load(legacy, &loaded, &error) == YOKIPET_OK);
    loaded_standard = yokipet_config_find_adjustment(&loaded, "standard");
    CHECK(loaded_standard && loaded_standard->scale_percent == 100.0f && loaded_standard->offset_x == 12.0f);
    CHECK(loaded.model.auto_release_seconds > 0.49f &&
        loaded.model.auto_release_seconds < 0.51f);
    CHECK(yokipet_preferences_save(legacy, &loaded, &error) == YOKIPET_OK);
    CHECK(contains_text(legacy, "\"yokipet/preferences\""));
    CHECK(!contains_text(legacy, "\"motionSound\""));
    CHECK(!contains_text(legacy, "\"maxFPS\""));

    const char *unsupported = "yokipet-unsupported.json";
    write_text(unsupported, "{\"schemaVersion\":2}");
    float preserved_delay = loaded.model.auto_release_seconds;
    CHECK(yokipet_preferences_load(unsupported, &loaded, &error) == YOKIPET_ERROR_FORMAT);
    CHECK(loaded.model.auto_release_seconds == preserved_delay);
    write_text(unsupported, "{\"format\":\"yokipet/preferences\",\"version\":3}");
    CHECK(yokipet_preferences_load(unsupported, &loaded, &error) == YOKIPET_ERROR_FORMAT);

    const char *broken_session = "yokipet-broken-session.json";
    write_text(broken_session, "{ invalid");
    bool preserved_mirror = loaded.model.mirror;
    CHECK(yokipet_session_load(broken_session, &loaded, &error) == YOKIPET_ERROR_FORMAT);
    CHECK(loaded.model.mirror == preserved_mirror);

    yokipet_config_remove_adjustment(&value, "custom");
    CHECK(!yokipet_config_find_adjustment(&value, "custom"));
    CHECK(yokipet_config_find_adjustment(&value, "standard"));
    CHECK(yokipet_file_remove(preferences));
    CHECK(yokipet_file_remove(session));
    CHECK(yokipet_file_remove(unsupported));
    CHECK(yokipet_file_remove(broken_session));
    CHECK(yokipet_file_remove(legacy));
}
