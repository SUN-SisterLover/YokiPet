#ifndef YOKIPET_REFERENCE_SNIP_H
#define YOKIPET_REFERENCE_SNIP_H

#include <SDL3/SDL.h>
#include "yokipet/common.h"

typedef struct YokiPetSnip YokiPetSnip;

YokiPetSnip *yokipet_snip_start(SDL_Window *owner);
bool yokipet_snip_event(YokiPetSnip *snip, const SDL_Event *event);
bool yokipet_snip_update(YokiPetSnip *snip, SDL_Surface **selection, YokiPetError *error);
void yokipet_snip_destroy(YokiPetSnip *snip);

#endif
