#ifndef YOKIPET_RUNTIME_INTERNAL_H
#define YOKIPET_RUNTIME_INTERNAL_H

#include "yokipet/app.h"
#include "yokipet/memory_policy.h"
#include <SDL3/SDL.h>

YokiPetResult yokipet_window_create(YokiPetApp *app, YokiPetError *error);
void yokipet_window_set_icon(YokiPetApp *app, SDL_Window *window);
YokiPetResult yokipet_app_locate_assets(YokiPetApp *app, YokiPetError *error);
bool yokipet_startup_prepare(YokiPetApp *app, int argc, char **argv,
    YokiPetError *error);
void yokipet_startup_stage(YokiPetApp *app, const char *stage);
void yokipet_startup_ready(YokiPetApp *app);
void yokipet_startup_failure(YokiPetApp *app, const YokiPetError *error);
void yokipet_startup_ci_failure(YokiPetApp *app, const YokiPetError *error);
void yokipet_window_destroy(YokiPetApp *app);
void yokipet_window_apply(YokiPetApp *app);
void yokipet_window_apply_always_on_top(YokiPetApp *app);
bool yokipet_window_event(YokiPetApp *app, const SDL_Event *event);
bool yokipet_window_visible_at_pointer(YokiPetApp *app, float x, float y);
void yokipet_window_capture_pointer_hit(YokiPetApp *app);
void yokipet_window_mark_hit_dirty(YokiPetApp *app);
void yokipet_window_set_visible(YokiPetApp *app, bool visible);
void yokipet_window_raise_when_due(YokiPetApp *app, uint64_t now);
void yokipet_window_schedule_pointer_hit(YokiPetApp *app);
void yokipet_window_schedule_hit_check(YokiPetApp *app);
int yokipet_window_wait_timeout(const YokiPetApp *app, uint64_t now);
bool yokipet_modal_frame_self_test(void);
bool yokipet_window_wait_timeout_self_test(void);
bool yokipet_wait_event(SDL_Event *event, int timeout_ms);
void yokipet_window_sync_click_through(YokiPetApp *app);
void yokipet_window_apply_pending_resize(YokiPetApp *app);
void yokipet_window_wheel(YokiPetApp *app, const SDL_MouseWheelEvent *event);
void yokipet_window_update_wheel_animation(YokiPetApp *app, uint64_t now);
void yokipet_window_cancel_wheel_animation(YokiPetApp *app);
bool yokipet_window_wheel_self_test(YokiPetApp *app);
bool yokipet_window_scaled_size(int base_width, int base_height, float base_scale,
    float requested_scale, float *actual_scale, int *width, int *height);
bool yokipet_window_apply_geometry(YokiPetApp *app, int x, int y,
    float scale, int width, int height);
bool yokipet_window_set_scale(YokiPetApp *app, float scale);
void yokipet_window_clamp_to_display(YokiPetApp *app);
void yokipet_window_drag_to(YokiPetApp *app, int x, int y);
void yokipet_window_drag_bounds_refresh(YokiPetApp *app);
void yokipet_window_drag_bounds_clear(YokiPetApp *app);
bool yokipet_window_recover_to_display(YokiPetApp *app);
void yokipet_window_display_event(YokiPetApp *app, const SDL_Event *event);
void yokipet_window_update_display_recovery(YokiPetApp *app, uint64_t now);
bool yokipet_window_display_self_test(YokiPetApp *app);
void yokipet_window_drag_begin(YokiPetApp *app,
    const SDL_MouseButtonEvent *event);
void yokipet_window_drag_motion(YokiPetApp *app,
    const SDL_MouseMotionEvent *event);
void yokipet_window_drag_end(YokiPetApp *app);
void yokipet_window_resize_by_pointer(YokiPetApp *app, const SDL_Event *event);
void yokipet_app_apply_mouse(YokiPetApp *app);
void yokipet_app_reset_pointer_tracking(YokiPetApp *app);
void yokipet_app_drain_input(YokiPetApp *app, bool allow_shortcuts);
void yokipet_app_track_hover(YokiPetApp *app, double x, double y);
void yokipet_app_update_hover(YokiPetApp *app, uint64_t now);
bool yokipet_app_shortcuts_self_test(YokiPetApp *app);
void yokipet_window_menu_action(YokiPetApp *app, YokiPetMenuAction action);
bool yokipet_window_menu_self_test(YokiPetApp *app);
bool yokipet_window_geometry_self_test(YokiPetApp *app);
void yokipet_window_show_context_menu(YokiPetApp *app);
void yokipet_frame_audit(YokiPetApp *app, int width, int height);
void yokipet_app_render_frame(YokiPetApp *app);
void yokipet_app_render_now(YokiPetApp *app);
void yokipet_app_pet_press(YokiPetApp *app, bool pressed);
void yokipet_app_update_pet_press(YokiPetApp *app, uint64_t now);
bool yokipet_app_pet_press_animating(const YokiPetApp *app);
void yokipet_config_store_initialize(YokiPetApp *app);
void yokipet_config_store_update(YokiPetApp *app, uint64_t now);
void yokipet_config_store_flush(YokiPetApp *app);
YokiPetResult yokipet_app_play_press_sound(YokiPetApp *app, bool preview,
    YokiPetError *error);
YokiPetResult yokipet_app_play_reminder_sound(YokiPetApp *app, YokiPetError *error);
YokiPetResult yokipet_app_import_press_sound(YokiPetApp *app,
    const char *source, YokiPetError *error);

#endif
