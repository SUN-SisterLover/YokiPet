#ifndef YOKIPET_PREFERENCES_H
#define YOKIPET_PREFERENCES_H

#include "yokipet/common.h"

typedef union SDL_Event SDL_Event;
typedef struct SDL_Window SDL_Window;
typedef struct YokiPetApp YokiPetApp;
typedef struct YokiPetPreferences YokiPetPreferences;

YokiPetPreferences *yokipet_preferences_create(YokiPetApp *app);
YokiPetPreferences *yokipet_preferences_create_studio(YokiPetApp *app);
void yokipet_preferences_destroy(YokiPetPreferences *preferences);
void yokipet_preferences_show(YokiPetPreferences *preferences);
void yokipet_preferences_show_page(YokiPetPreferences *preferences, int page);
void yokipet_preferences_show_schedule_add(YokiPetPreferences *preferences);
bool yokipet_preferences_has_focus(const YokiPetPreferences *preferences);
void yokipet_preferences_close(YokiPetPreferences *preferences);
bool yokipet_preferences_visible(const YokiPetPreferences *preferences);
bool yokipet_preferences_needs_frame(const YokiPetPreferences *preferences);
void yokipet_preferences_input_begin(YokiPetPreferences *preferences);
void yokipet_preferences_input_end(YokiPetPreferences *preferences);
bool yokipet_preferences_event(YokiPetPreferences *preferences, const SDL_Event *event);
bool yokipet_preferences_shortcuts_blocked(
    const YokiPetPreferences *preferences);
void yokipet_preferences_render(YokiPetPreferences *preferences);
void yokipet_preferences_invalidate(YokiPetPreferences *preferences);
void yokipet_preferences_request_model_import(YokiPetPreferences *preferences);
bool yokipet_preferences_open_model_import(YokiPetPreferences *preferences,
    SDL_Window *parent);
void yokipet_preferences_adjust_model(YokiPetApp *app, const char *id);
bool yokipet_preferences_open_sound(YokiPetApp *app);

#endif
