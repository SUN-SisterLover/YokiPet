#ifndef YOKIPET_QUICK_REFERENCE_H
#define YOKIPET_QUICK_REFERENCE_H
#include "../runtime/radial_menu.h"

#ifdef _WIN32
SDL_WindowID yokipet_reference_global_target(YokiPetApp *app, bool *has_picture);
void yokipet_reference_global_action(YokiPetApp *app, SDL_WindowID window,
    YokiPetReferenceAction action, bool repeat);
#endif

extern const YokiPetSubring yokipet_reference_ring;
void yokipet_reference_open(YokiPetApp *app, const char *path);
bool yokipet_reference_event(YokiPetApp *app, const SDL_Event *event);
void yokipet_reference_render(YokiPetApp *app);
void yokipet_reference_shutdown(YokiPetApp *app);
#endif
