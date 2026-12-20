#ifndef YOKIPET_COLOR_HARMONY_H
#define YOKIPET_COLOR_HARMONY_H

#include "yokipet/common.h"

/* OKLab D65. l is perceptual lightness, a and b are opponent axes. */
typedef struct YokiPetLab { float l, a, b; } YokiPetLab;
typedef struct YokiPetToneField {
    YokiPetLab center;
    float left, top, width, height;
    bool focused;
} YokiPetToneField;

typedef enum YokiPetHarmony {
    YOKIPET_ANALOGOUS, YOKIPET_COMPLEMENT, YOKIPET_SPLIT,
    YOKIPET_TRIAD, YOKIPET_RECTANGLE, YOKIPET_HARMONIES
} YokiPetHarmony;

#define YOKIPET_HARMONY_COLORS 5
#define YOKIPET_NEAR_COLORS 6
#define YOKIPET_TONE_RADIUS .08f

YokiPetLab yokipet_lab(uint32_t rgb);
uint32_t yokipet_lab_rgb(YokiPetLab color);
YokiPetLab yokipet_lab_fit(YokiPetLab color);
YokiPetToneField yokipet_tone_field(YokiPetLab base, float lightness, bool focused);
bool yokipet_tone_sample(const YokiPetToneField *field, float x, float y,
    bool clamp_to_edge, YokiPetLab *color);
void yokipet_tone_render(const YokiPetToneField *field, uint8_t *rgba, int width, int height);
void yokipet_near_colors(const YokiPetToneField *field, uint32_t colors[YOKIPET_NEAR_COLORS]);
void yokipet_harmony(uint32_t base, YokiPetHarmony kind, uint32_t colors[YOKIPET_HARMONY_COLORS]);

#endif
