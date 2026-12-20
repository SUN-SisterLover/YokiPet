#ifndef YOKIPET_COLOR_BOARD_H
#define YOKIPET_COLOR_BOARD_H

#include "yokipet/app.h"
#include <SDL3/SDL.h>

void yokipet_color_board_open(YokiPetApp *app);
void yokipet_color_board_picked(YokiPetApp *app, const char *hex);
bool yokipet_color_board_event(YokiPetApp *app, const SDL_Event *event);
void yokipet_color_board_update(YokiPetApp *app);
bool yokipet_color_board_focused(const YokiPetApp *app);
bool yokipet_color_board_needs_frame(const YokiPetApp *app);
void yokipet_color_board_shutdown(YokiPetApp *app);

#endif
