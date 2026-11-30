#ifndef YOKIPET_PLATFORM_H
#define YOKIPET_PLATFORM_H

#include "yokipet/config.h"
#include "yokipet/input.h"

#include <stdint.h>

typedef struct SDL_Window SDL_Window;

typedef struct YokiPetPlatform {
    SDL_Window *window;
    YokiPetInputState *input;
    void *native;
    void *presenter;
    void *relative_pointer;
    uint32_t wake_event_type;
    float window_opacity;
} YokiPetPlatform;

typedef enum YokiPetMenuAction {
    YOKIPET_MENU_NONE,
    YOKIPET_MENU_PREFERENCES,
    YOKIPET_MENU_HIDE,
    YOKIPET_MENU_PASS_THROUGH,
    YOKIPET_MENU_ALWAYS_ON_TOP,
    YOKIPET_MENU_SCALE_50,
    YOKIPET_MENU_SCALE_60,
    YOKIPET_MENU_SCALE_70,
    YOKIPET_MENU_SCALE_80,
    YOKIPET_MENU_SCALE_90,
    YOKIPET_MENU_SCALE_100,
    YOKIPET_MENU_SCALE_110,
    YOKIPET_MENU_SCALE_120,
    YOKIPET_MENU_SCALE_130,
    YOKIPET_MENU_SCALE_140,
    YOKIPET_MENU_SCALE_150,
    YOKIPET_MENU_SCALE_160,
    YOKIPET_MENU_SCALE_170,
    YOKIPET_MENU_SCALE_180,
    YOKIPET_MENU_SCALE_190,
    YOKIPET_MENU_SCALE_200,
    YOKIPET_MENU_OPACITY_10,
    YOKIPET_MENU_OPACITY_20,
    YOKIPET_MENU_OPACITY_30,
    YOKIPET_MENU_OPACITY_40,
    YOKIPET_MENU_OPACITY_50,
    YOKIPET_MENU_OPACITY_60,
    YOKIPET_MENU_OPACITY_70,
    YOKIPET_MENU_OPACITY_80,
    YOKIPET_MENU_OPACITY_90,
    YOKIPET_MENU_OPACITY_100,
    YOKIPET_MENU_EXIT,
    YOKIPET_MENU_MODEL_ADD,
    YOKIPET_MENU_MODEL_FIRST = 1000,
    YOKIPET_MENU_MOTION_FIRST = 2000,
    YOKIPET_MENU_EXPRESSION_FIRST = 3000
} YokiPetMenuAction;
typedef void (*YokiPetMenuPreview)(void *userdata, YokiPetMenuAction action);

typedef struct YokiPetMenuLabels {
    const char *preferences, *hide, *pass_through, *always_on_top;
    const char *window_size, *opacity, *model, *add_model, *exit;
    const char *wheel_size_hint, *wheel_opacity_hint, *motion, *expression;
    const char *const *model_names, *const *motion_names, *const *expression_names;
    size_t model_count, current_model, motion_count, expression_count, current_expression;
    float scale_percent, opacity_percent;
    bool pass_through_checked, always_on_top_checked, dark_theme;
    YokiPetMenuPreview preview;
    void (*preview_tick)(void *userdata);
    YokiPetMenuPreview restore;
    void *preview_userdata;
} YokiPetMenuLabels;

typedef void (*YokiPetTrayClick)(void *userdata);
typedef void (*YokiPetModalTick)(void *userdata);

YokiPetResult yokipet_platform_init(YokiPetPlatform *platform, SDL_Window *window,
    YokiPetInputState *input, YokiPetError *error);
void yokipet_platform_shutdown(YokiPetPlatform *platform);
void yokipet_platform_stack_below(SDL_Window *window, SDL_Window *above);
bool yokipet_platform_reference_passthrough(SDL_Window *window, bool enabled);
void yokipet_platform_set_click_through(YokiPetPlatform *platform,
    bool forced, bool pointer_transparent);
bool yokipet_platform_set_opacity(YokiPetPlatform *platform, float opacity);
float yokipet_platform_get_opacity(const YokiPetPlatform *platform);
bool yokipet_platform_present(YokiPetPlatform *platform, int width, int height);
bool yokipet_platform_frame_alpha(const YokiPetPlatform *platform,
    int width, int height, int x, int y, uint8_t *alpha);
void yokipet_platform_set_visible(YokiPetPlatform *platform, bool visible);
bool yokipet_platform_pointer_local(YokiPetPlatform *platform, double screen_x,
    double screen_y, float *local_x, float *local_y);
bool yokipet_platform_relative_pointer(YokiPetPlatform *platform,
    double *x, double *y);
void yokipet_platform_relative_pointer_reset(YokiPetPlatform *platform);
void yokipet_platform_set_always_on_top(YokiPetPlatform *platform, bool enabled);
void yokipet_platform_raise_window(SDL_Window *window);
bool yokipet_platform_open_directory(const char *path);
bool yokipet_platform_set_geometry(YokiPetPlatform *platform,
    int x, int y, int width, int height);
void yokipet_platform_begin_drag(YokiPetPlatform *platform,
    YokiPetModalTick modal_tick, void *userdata);
bool yokipet_platform_dynamic_hit_supported(void);
void yokipet_platform_set_tray_callbacks(void *tray,
    YokiPetTrayClick left_click, YokiPetModalTick modal_tick,
    void *userdata);
bool yokipet_platform_single_instance_begin(void);
bool yokipet_platform_single_instance_take_wake(void);
void yokipet_platform_single_instance_end(void);
YokiPetResult yokipet_platform_set_autostart(bool enabled, YokiPetError *error);
YokiPetMenuAction yokipet_platform_context_menu(YokiPetPlatform *platform,
    const YokiPetMenuLabels *labels);
YokiPetResult yokipet_platform_embedded_assets(const char *target, YokiPetError *error);

#endif
