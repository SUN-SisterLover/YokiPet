#ifndef YOKIPET_COLOR_PICKER_H
#define YOKIPET_COLOR_PICKER_H

#include "yokipet/app.h"
#include <SDL3/SDL.h>

/* Both the wheel and the palette use this entry point. */
void yokipet_color_pick(YokiPetApp *app);
/* Platform backend. Called only after any open palette has been hidden. */
void yokipet_color_pick_start(YokiPetApp *app);
bool yokipet_color_active(const YokiPetApp *app);
bool yokipet_color_event(YokiPetApp *app, const SDL_Event *event);
void yokipet_color_update(YokiPetApp *app);
void yokipet_color_close(YokiPetApp *app);

#ifndef __APPLE__
/* Consumes the snapshot, including on failure. */
bool yokipet_color_begin(YokiPetApp *app, SDL_Surface *snapshot, SDL_Rect bounds,
    bool (SDLCALL *copy_text)(const char *));
/* Coordinates in the snapshot are physical pixels, independent of UI scale. */
bool yokipet_color_sample(SDL_Surface *snapshot, SDL_Point point,
    SDL_Color *color, char hex[7]);
SDL_Point yokipet_color_position(SDL_Rect screen, SDL_Point cursor,
    int width, int height, int gap);
#endif
#endif
