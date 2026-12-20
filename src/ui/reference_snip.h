#ifndef YOKIPET_REFERENCE_SNIP_H
#define YOKIPET_REFERENCE_SNIP_H

#include <SDL3/SDL.h>
#include "yokipet/common.h"

typedef struct YokiPetSnip YokiPetSnip;

#ifndef __APPLE__
SDL_Surface *yokipet_grab_desktop(SDL_Window *owner, SDL_Rect *bounds);
#endif

bool yokipet_snip_hide(SDL_Window *window);
YokiPetSnip *yokipet_snip_start(SDL_Window *owner);
bool yokipet_snip_event(YokiPetSnip *snip, const SDL_Event *event);
bool yokipet_snip_update(YokiPetSnip *snip, SDL_Surface **selection, YokiPetError *error);
void yokipet_snip_destroy(YokiPetSnip *snip);

#endif
