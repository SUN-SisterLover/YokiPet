#ifndef YOKIPET_TIMER_MODE_H
#define YOKIPET_TIMER_MODE_H
#include "yokipet/app.h"
#include <SDL3/SDL_events.h>

void yokipet_timer_mode_toggle(YokiPetApp *app);
bool yokipet_timer_mode_event(YokiPetApp *app, const SDL_Event *event);
void yokipet_timer_mode_update(YokiPetApp *app);
void yokipet_timer_mode_exit(YokiPetApp *app);
void yokipet_timer_play_pause(YokiPetApp *app);
/* Bind after a successful schedule commit only. Zero releases the clock. */
void yokipet_timer_bind_order(YokiPetApp *app, uint32_t order_id);

#endif
