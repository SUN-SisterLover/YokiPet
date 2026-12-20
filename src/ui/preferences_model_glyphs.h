#ifndef YOKIPET_PREFERENCES_MODEL_GLYPHS_H
#define YOKIPET_PREFERENCES_MODEL_GLYPHS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct YokiPetApp YokiPetApp;
typedef struct YokiPetSchedulePage YokiPetSchedulePage;

bool yokipet_preferences_text_glyphs(uint32_t *ranges, size_t capacity,
    const char *text, bool check_only);
void yokipet_preferences_model_glyphs(const YokiPetApp *app,
    uint32_t *ranges, size_t capacity);
void yokipet_preferences_schedule_glyphs(const YokiPetSchedulePage *page,
    uint32_t *ranges, size_t capacity);

#endif
