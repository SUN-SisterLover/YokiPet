#ifndef YOKIPET_MODAL_FRAME_INTERNAL_H
#define YOKIPET_MODAL_FRAME_INTERNAL_H

#include "runtime.h"

typedef struct YokiPetModalFrame {
    YokiPetApp *app;
    uint64_t last_tick_ns;
    uint64_t tick_count;
} YokiPetModalFrame;

void yokipet_modal_frame_init(YokiPetModalFrame *state, YokiPetApp *app);
void yokipet_modal_frame_tick(void *userdata);

#endif
