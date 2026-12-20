#ifndef YOKIPET_UI_WEB_SEARCH_H
#define YOKIPET_UI_WEB_SEARCH_H

#include "yokipet/app.h"
#include <SDL3/SDL.h>

void yokipet_web_open(YokiPetApp *app);
bool yokipet_web_event(YokiPetApp *app, const SDL_Event *event);
void yokipet_web_update(YokiPetApp *app);
bool yokipet_web_focused(const YokiPetApp *app);
bool yokipet_web_needs_frame(const YokiPetApp *app);
void yokipet_web_shutdown(YokiPetApp *app);

#endif
