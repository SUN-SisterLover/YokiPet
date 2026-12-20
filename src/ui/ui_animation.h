#ifndef YOKIPET_UI_ANIMATION_H
#define YOKIPET_UI_ANIMATION_H

#include "nuklear_config.h"
#include <stdbool.h>

typedef enum YokiPetUIEasing {
    YOKIPET_UI_EASE_LINEAR,
    YOKIPET_UI_EASE_OUT_CUBIC,
    YOKIPET_UI_EASE_STANDARD,
    YOKIPET_UI_EASE_SWIFT,
    YOKIPET_UI_EASE_SPRING
} YokiPetUIEasing;

bool yokipet_ui_motion_enabled(void);
struct nk_rect yokipet_ui_bounce(struct nk_context *context, const char *id,
    struct nk_rect hit, bool hover);
float yokipet_ui_ease(YokiPetUIEasing easing, float progress);
float yokipet_ui_animate_eased(struct nk_context *context,
    const char *id, float target, float duration_ms, YokiPetUIEasing easing);
float yokipet_ui_animate(struct nk_context *context, const char *id,
    float target, float duration_ms);
float yokipet_ui_animate_pulse(struct nk_context *context,
    const char *id, bool triggered, float hold_ms, float fade_ms);
bool yokipet_ui_animations_active(const struct nk_context *context);
void yokipet_ui_animations_reset(const struct nk_context *context);

#endif
