#ifndef YOKIPET_PREFERENCES_MODEL_COVER_H
#define YOKIPET_PREFERENCES_MODEL_COVER_H

#include "yokipet/model.h"

typedef struct YokiPetApp YokiPetApp;

typedef struct YokiPetModelCover {
    unsigned int texture;
    int width;
    int height;
} YokiPetModelCover;

void yokipet_preferences_model_covers_begin(void);
void yokipet_preferences_model_cover_cache_clear(YokiPetApp *app);
const YokiPetModelCover *yokipet_preferences_model_cover(
    YokiPetApp *app, const YokiPetModelEntry *entry,
    int pixel_width, int pixel_height);
void yokipet_preferences_model_covers_prune(YokiPetApp *app);

#endif
