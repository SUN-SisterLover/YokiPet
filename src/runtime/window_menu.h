#ifndef YOKIPET_WINDOW_MENU_INTERNAL_H
#define YOKIPET_WINDOW_MENU_INTERNAL_H

#include "modal_frame.h"

typedef struct YokiPetWindowMenuPreview {
    YokiPetApp *app;
    char model[YOKIPET_ID_CAP];
    float scale, opacity;
    YokiPetMenuAction last;
    YokiPetModalFrame modal_frame;
} YokiPetWindowMenuPreview;

void yokipet_window_menu_preview_init(YokiPetWindowMenuPreview *state,
    YokiPetApp *app);
void yokipet_window_menu_preview(void *userdata, YokiPetMenuAction action);
void yokipet_window_menu_preview_tick(void *userdata);
void yokipet_window_menu_restore(void *userdata, YokiPetMenuAction selected);

#endif
