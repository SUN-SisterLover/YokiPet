#ifndef YOKIPET_COLOR_MAGNIFIER_H
#define YOKIPET_COLOR_MAGNIFIER_H

#include "nuklear_config.h"

#define YOKIPET_LENS_COLS 15
#define YOKIPET_LENS_ROWS 7

typedef struct nk_color (*YokiPetLensSample)(const void *state, int dx, int dy);

void yokipet_color_grid(struct nk_command_buffer *cv, float left, float top,
    float cell, const void *state, YokiPetLensSample sample);

#endif
