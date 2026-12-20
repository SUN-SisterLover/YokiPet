#ifndef YOKIPET_CONFIG_H
#define YOKIPET_CONFIG_H

#include "yokipet/common.h"

#define YOKIPET_DEFAULT_AUTO_RELEASE_SECONDS 3.0f
#define YOKIPET_DEFAULT_WINDOW_SCALE_PERCENT 100.0f
#define YOKIPET_DEFAULT_WINDOW_OPACITY_PERCENT 100.0f
#define YOKIPET_PET_BASE_SIZE 360
#define YOKIPET_MODEL_MIN_SCALE 10.0f
#define YOKIPET_MODEL_MAX_SCALE 500.0f
#define YOKIPET_MODEL_OFFSET_LIMIT 160.0f

typedef enum YokiPetTheme { YOKIPET_THEME_AUTO, YOKIPET_THEME_LIGHT, YOKIPET_THEME_DARK } YokiPetTheme;
typedef enum YokiPetLanguage {
    YOKIPET_LANG_EN_US,
    YOKIPET_LANG_ZH_CN,
    YOKIPET_LANG_ZH_TW,
    YOKIPET_LANG_FR_FR,
    YOKIPET_LANG_DE_DE,
    YOKIPET_LANG_JA_JP,
    YOKIPET_LANG_KO_KR,
    YOKIPET_LANG_PT_BR,
    YOKIPET_LANG_RU_RU,
    YOKIPET_LANG_ES_ES,
    YOKIPET_LANG_COUNT
} YokiPetLanguage;

typedef struct YokiPetModelOptions {
    bool mirror;
    float auto_release_seconds;
} YokiPetModelOptions;

typedef struct YokiPetSoundOptions {
    bool enabled;
    bool event_enabled;
    bool countdown_enabled;
    float volume_percent;
    float reminder_volume_percent;
    char custom_path[YOKIPET_PATH_CAP];
} YokiPetSoundOptions;

typedef struct YokiPetModelAdjustment {
    char id[YOKIPET_ID_CAP];
    float offset_x;
    float offset_y;
    float scale_percent;
} YokiPetModelAdjustment;

typedef struct YokiPetWindowOptions {
    bool visible;
    bool pass_through;
    bool always_on_top;
    bool hide_on_hover;
    bool keep_in_screen;
    float scale_percent;
    float opacity_percent;
    float hide_delay_seconds;
    int x;
    int y;
    int width;
    int height;
} YokiPetWindowOptions;

typedef struct YokiPetAppOptions {
    bool autostart;
    bool tray_visible;
    YokiPetTheme theme;
    YokiPetLanguage language;
} YokiPetAppOptions;

typedef enum YokiPetReferenceAction {
    YOKIPET_REF_FLIP_X,
    YOKIPET_REF_FLIP_Y,
    YOKIPET_REF_ZOOM_IN,
    YOKIPET_REF_ZOOM_OUT,
    YOKIPET_REF_ROTATE,
    YOKIPET_REF_UNDO,
    YOKIPET_REF_SNIP,
    YOKIPET_REF_PAN_UP,
    YOKIPET_REF_PAN_DOWN,
    YOKIPET_REF_PAN_LEFT,
    YOKIPET_REF_PAN_RIGHT,
    YOKIPET_REF_ACTION_COUNT
} YokiPetReferenceAction;

extern const char *const yokipet_reference_action_ids[YOKIPET_REF_ACTION_COUNT];

typedef enum YokiPetDesktopShortcut {
    YOKIPET_KEY_VISIBLE, YOKIPET_KEY_SETTINGS, YOKIPET_KEY_MIRROR,
    YOKIPET_KEY_PASSTHROUGH, YOKIPET_KEY_TOP, YOKIPET_DESKTOP_KEY_COUNT
} YokiPetDesktopShortcut;

typedef struct YokiPetShortcutOptions {
    bool desktop_global[YOKIPET_DESKTOP_KEY_COUNT];
    char reference_switch[YOKIPET_SHORTCUT_CAP];
    bool reference_global[YOKIPET_REF_ACTION_COUNT];
    char reference[YOKIPET_REF_ACTION_COUNT][YOKIPET_SHORTCUT_CAP];
    char visible_cat[YOKIPET_SHORTCUT_CAP];
    char visible_preferences[YOKIPET_SHORTCUT_CAP];
    char mirror[YOKIPET_SHORTCUT_CAP];
    char pass_through[YOKIPET_SHORTCUT_CAP];
    char always_on_top[YOKIPET_SHORTCUT_CAP];
} YokiPetShortcutOptions;

typedef struct YokiPetConfig {
    YokiPetModelOptions model;
    YokiPetSoundOptions sound;
    YokiPetWindowOptions window;
    YokiPetAppOptions app;
    YokiPetShortcutOptions shortcuts;
    YokiPetModelAdjustment adjustments[YOKIPET_MODEL_CAP];
    size_t adjustment_count;
    char current_model[YOKIPET_PATH_CAP];
} YokiPetConfig;

#ifdef __cplusplus
extern "C" {
#endif

void yokipet_config_defaults(YokiPetConfig *config);
void yokipet_config_validate(YokiPetConfig *config);
bool yokipet_config_shortcut_conflicts(const YokiPetConfig *config,
    const char *shortcut, const char *exclude);
const YokiPetModelAdjustment *yokipet_config_find_adjustment(
    const YokiPetConfig *config, const char *id);
YokiPetModelAdjustment *yokipet_config_adjustment(YokiPetConfig *config,
    const char *id, bool create);
void yokipet_config_remove_adjustment(YokiPetConfig *config, const char *id);
YokiPetResult yokipet_preferences_load(const char *path,
    YokiPetConfig *config, YokiPetError *error);
YokiPetResult yokipet_preferences_save(const char *path,
    const YokiPetConfig *config, YokiPetError *error);
YokiPetResult yokipet_session_load(const char *path,
    YokiPetConfig *config, YokiPetError *error);
YokiPetResult yokipet_session_save(const char *path,
    const YokiPetConfig *config, YokiPetError *error);
const char *yokipet_theme_name(YokiPetTheme value);
const char *yokipet_language_name(YokiPetLanguage value);

#ifdef __cplusplus
}
#endif

#endif
