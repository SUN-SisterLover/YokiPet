#ifndef YOKIPET_APP_H
#define YOKIPET_APP_H

#include "yokipet/config.h"
#include "yokipet/alarm.h"
#include "yokipet/input.h"
#include "yokipet/model.h"
#include "yokipet/mouse.h"
#include "yokipet/pet.h"
#include "yokipet/platform.h"
#include "yokipet/schedule.h"
#include "yokipet/shortcut.h"

typedef struct YokiPetTray YokiPetTray;
typedef struct YokiPetPreferences YokiPetPreferences;
typedef struct YokiPetI18n YokiPetI18n;
typedef struct YokiPetRadialMenu YokiPetRadialMenu;
typedef struct YokiPetAudio YokiPetAudio;

/* One linked stopwatch. Only the part after saved_ms is still owed to the order. */
typedef struct YokiPetWorkSession {
    uint32_t order_id;
    uint64_t saved_ms;
    uint64_t checkpoint_ms;
    bool save_failed;
} YokiPetWorkSession;

typedef struct YokiPetApp {
    YokiPetConfig config;
    YokiPetInputState input;
    YokiPetShortcutState shortcut_state;
    YokiPetModelCatalog models;
    YokiPetSchedule schedule;
    YokiPetAlarms alarms;
    bool schedule_load_failed;
    bool alarms_load_failed;
    YokiPetTimer timer;
    YokiPetWorkSession work;
    YokiPetTimerBar timer_bar;
    bool timer_replace_digits;
    struct YokiPetAlarmPopup *alarm_popup;
    uint64_t alarm_check_ms;
    uint64_t hotkey_hint_until_ms;
    char alarms_path[YOKIPET_PATH_CAP];
    YokiPetI18n *i18n;
    YokiPetPlatform platform;
    YokiPetPet *pet;
    YokiPetAudio *audio;
    YokiPetTray *tray;
    YokiPetRadialMenu *radial;
    struct YokiPetReference *references;
    struct YokiPetColorPicker *color_picker;
    struct YokiPetColorBoard *color_board;
    struct YokiPetWebSearch *web_search;
    YokiPetPreferences *preferences;
    YokiPetPreferences *studio;
    SDL_Window *window;
    void *gl_context;
    char preferences_path[YOKIPET_PATH_CAP];
    char session_path[YOKIPET_PATH_CAP];
    char schedule_path[YOKIPET_PATH_CAP];
    char data_root[YOKIPET_PATH_CAP];
    char asset_root[YOKIPET_PATH_CAP];
    char locale_root[YOKIPET_PATH_CAP];
    char smoke_import_path[YOKIPET_PATH_CAP];
    char smoke_model[YOKIPET_ID_CAP];
    char loaded_model[YOKIPET_ID_CAP];
    bool running;
    bool preferences_store_valid;
    bool session_store_valid;
    bool autostart_launch;
    uint64_t startup_raise_due_ns;
    bool smoke;
    bool smoke_preferences;
    bool smoke_model_adjust;
    bool smoke_studio;
    bool smoke_schedule_add;
    bool smoke_preference_shortcut;
    bool smoke_preference_model_select;
    bool smoke_remove_imported;
    bool smoke_shortcuts;
    bool smoke_menu;
    bool smoke_input_audit;
    bool smoke_ignore_global_input;
    bool smoke_pass_through;
    bool smoke_context_menu;
    bool smoke_radial;
    bool smoke_pet_press;
    bool smoke_frame_audited;
    bool smoke_frame_series;
    unsigned model_selection_serial;
    int smoke_language;
    int smoke_theme;
    int smoke_preference_page;
    int exit_code;
    bool dirty;
    uint64_t last_frame_ns;
    uint64_t render_retry_ns;
    uint64_t smoke_deadline_ns;
    uint64_t hover_deadline_ns;
    uint64_t pointer_hit_deadline_ns;
    uint64_t display_recovery_due_ns;
    uint64_t mouse_last_ns;
    uint64_t frame_audit_bmp_ns;
    uint64_t preferences_saved_hash, preferences_observed_hash;
    uint64_t session_saved_hash, session_observed_hash;
    uint64_t preferences_save_due_ns, session_save_due_ns;
    YokiPetMouseTracking mouse_tracking;
    bool hover_inside;
    bool hover_hidden;
    bool pointer_known;
    bool pointer_hit_dirty;
    bool pointer_transparent;
    bool click_through_valid;
    bool click_through_applied;
    bool click_through_forced_applied;
    bool left_mouse_down;
    bool right_mouse_down;
    bool side_mouse_down;
    bool pet_pressed;
    float pet_press;
    float pet_press_velocity;
    uint64_t pet_press_ns;
    bool window_minimized;
    double pointer_x, pointer_y;
    bool resize_gesture;
    float resize_scale_start, resize_scale_target;
    int resize_base_width, resize_base_height;
    bool resize_pending;
    bool wheel_animation_active;
    bool wheel_gesture_active;
    int resize_pixel_width, resize_pixel_height;
    uint64_t wheel_animation_ns, wheel_input_ns, wheel_event_ns;
    float wheel_opacity_target;
    bool drag_candidate;
    bool window_drag_active;
    float drag_start_x, drag_start_y;
    int drag_window_x, drag_window_y;
    void *drag_display_bounds;
    int drag_display_count;
} YokiPetApp;

int yokipet_app_run(int argc, char **argv);
void yokipet_gamepad_event(YokiPetApp *app, const void *sdl_event);
void yokipet_app_shortcuts(YokiPetApp *app, const YokiPetInputEvent *event);
bool yokipet_app_select_model(YokiPetApp *app, const char *id);
bool yokipet_app_select_model_with_error(YokiPetApp *app,
    const char *id, YokiPetError *error);
YokiPetResult yokipet_app_import_model(YokiPetApp *app, const char *source,
    YokiPetError *error);
YokiPetResult yokipet_app_remove_model(YokiPetApp *app, const char *id,
    YokiPetError *error);
void yokipet_app_rescan_models(YokiPetApp *app);
void yokipet_config_store_flush(YokiPetApp *app);

#endif
