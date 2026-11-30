#ifndef YOKIPET_QUICK_REFERENCE_H
#define YOKIPET_QUICK_REFERENCE_H
#include "../runtime/radial_menu.h"

extern const YokiPetSubring yokipet_reference_ring;
void yokipet_reference_open(YokiPetApp *app, const char *path);
bool yokipet_reference_event(YokiPetApp *app, const SDL_Event *event);
bool yokipet_reference_animating(const YokiPetApp *app);
void yokipet_reference_render(YokiPetApp *app);
void yokipet_reference_shutdown(YokiPetApp *app);
#endif
