#ifndef YOKIPET_SHORTCUT_H
#define YOKIPET_SHORTCUT_H

#include "yokipet/input.h"

typedef struct YokiPetShortcutState {
    uint8_t control;
    uint8_t shift;
    uint8_t alt;
    uint8_t meta;
    char pressed[YOKIPET_ID_CAP];
} YokiPetShortcutState;

void yokipet_shortcut_init(YokiPetShortcutState *state);
bool yokipet_shortcut_update(YokiPetShortcutState *state, const YokiPetInputEvent *event);
bool yokipet_shortcut_matches(const YokiPetShortcutState *state,
    const YokiPetInputEvent *event, const char *shortcut);
bool yokipet_shortcut_release_matches(const YokiPetInputEvent *event,
    const char *shortcut);

#endif
