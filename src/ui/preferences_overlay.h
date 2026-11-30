#ifndef YOKIPET_PREFERENCES_OVERLAY_H
#define YOKIPET_PREFERENCES_OVERLAY_H

#include "ui_catime.h"

#include <stdint.h>

typedef struct YokiPetOverlayFrame {
    struct nk_rect panel;
    float visibility;
    float close_amount;
    bool finished;
} YokiPetOverlayFrame;

YokiPetOverlayFrame yokipet_preferences_overlay_frame(
    struct nk_rect region, float width, float height, uint64_t opened_ns,
    uint64_t closing_ns);
bool yokipet_preferences_overlay_input_ready(struct nk_context *context,
    bool *armed);
void yokipet_preferences_overlay_draw(struct nk_context *context,
    struct nk_rect region, const YokiPetOverlayFrame *frame,
    YokiPetUIPalette palette);
struct nk_color yokipet_preferences_overlay_alpha(
    struct nk_color color, float visibility);

#endif
