#ifndef YOKIPET_PREFERENCES_STATE_H
#define YOKIPET_PREFERENCES_STATE_H

#include "preferences_internal.h"
#include "preferences_schedule.h"
#include "ui_backend.h"
#include "yokipet/i18n.h"
#include "yokipet/preferences.h"
#include "../runtime/modal_frame.h"

typedef struct YokiPetPreferenceNotice {
    char message[384];
    uint64_t started_ns;
    uint64_t until_ns;
    bool error;
} YokiPetPreferenceNotice;

enum { YOKIPET_PREF_BASE_RANGE_CAP = 2048 };

struct YokiPetPreferences {
    YokiPetApp *app;
    bool studio;
    SDL_Window *window;
    SDL_GLContext gl_context;
    bool owns_gl_context;
    bool transparent_window;
    bool ui_initialized;
    YokiPetUIBackend ui;
    unsigned int logo_texture;
    unsigned int icon_texture;
    unsigned int icon_texture_hidpi;
    int logo_width;
    int logo_height;
    int page;
    int style_theme;
    YokiPetLanguage font_language;
    /* Reserve room for live shortcut titles even when order descriptions fill the base ranges. */
    nk_rune glyph_ranges[YOKIPET_PREF_BASE_RANGE_CAP + 6144];
    bool input_active;
    bool import_requested;
    YokiPetImportDialog *import_dialog;
    YokiPetSchedulePage schedule;
    int alarm_tab;
    uint32_t pending_delete_id;
    char alarm_date[16], alarm_clock[8], alarm_text[YOKIPET_ALARM_TEXT];
    bool event_form_open;
    int64_t timeline_minute;
    bool frame_checked;
    bool frame_captured;
    bool dialog_captured;
    uint64_t smoke_started_ns;
    bool render_dirty;
    bool font_reload_pending;
    uint64_t last_render_ns;
    float pending_raster_scale;
    uint64_t raster_retry_ns;
    uint64_t render_retry_ns;
    float scroll_current[5];
    float scroll_target[5];
    bool scroll_ready[5];
    bool page_seen;
    int last_page;
    uint64_t page_transition_ns;
    YokiPetPreferenceNotice notices[4];
    bool native_drag;
    bool chrome_dragging;
    bool live_resize_active;
    bool live_resize_rendering;
    bool live_resize_pending;
    bool live_resize_timer;
    bool live_resize_modal_ready;
    YokiPetModalFrame live_resize_modal_frame;
    unsigned live_resize_layout_frames;
    int drag_window_x;
    int drag_window_y;
    float drag_pointer_x;
    float drag_pointer_y;
    char shortcut_id[YOKIPET_ID_CAP + 16];
    char *shortcut_target;
    int shortcut_capacity;
    char shortcut_original[YOKIPET_SHORTCUT_CAP];
    SDL_Keycode shortcut_key;
    bool shortcut_recording;
    bool conflicts_checked;
    unsigned shortcut_conflicts;
    uint64_t shortcut_suppress_until_ns;
};

#ifdef _WIN32
bool yokipet_preferences_shortcut_glyphs(YokiPetPreferences *value, bool check_only);
#endif
bool yokipet_studio_recovery(YokiPetPreferences *value, struct nk_context *context, bool orders);
void yokipet_alarm_panel(YokiPetPreferences *value, struct nk_context *context);
int yokipet_preferences_resolved_theme(const YokiPetPreferences *value);
void yokipet_preferences_apply_theme(YokiPetPreferences *value);
bool yokipet_preferences_init_renderer(YokiPetPreferences *value,
    float layout_scale, float raster_scale);
bool yokipet_preferences_open_window(YokiPetPreferences *value);
bool yokipet_preferences_scale_event(YokiPetPreferences *value,
    const SDL_Event *event);
bool yokipet_preferences_refresh_raster(YokiPetPreferences *value);
bool yokipet_preferences_reload_fonts(YokiPetPreferences *value);
bool yokipet_preferences_reload_language(YokiPetPreferences *value);
void yokipet_preferences_drag_tick(YokiPetPreferences *value);
void yokipet_preferences_live_resize_install(YokiPetPreferences *value);
void yokipet_preferences_live_resize_uninstall(YokiPetPreferences *value);
bool yokipet_preferences_draw_frame(YokiPetPreferences *value, float width, float height, bool dark);
void yokipet_preferences_record_frame(YokiPetPreferences *value);
void yokipet_preferences_assets_load(YokiPetPreferences *value);
void yokipet_preferences_assets_clear(YokiPetPreferences *value);
void yokipet_preferences_model_cover_cache_clear(YokiPetApp *app);
void yokipet_preferences_smoke_frame(YokiPetPreferences *value);
void yokipet_preferences_icon_draw(const YokiPetPreferences *value,
    struct nk_command_buffer *canvas, int icon, struct nk_rect bounds,
    struct nk_color color);

#endif
