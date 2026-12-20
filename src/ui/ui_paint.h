#ifndef YOKIPET_UI_PAINT_H
#define YOKIPET_UI_PAINT_H

#include "nuklear_config.h"

struct YokiPetUIBackend;

struct nk_color yokipet_ui_color_mix(struct nk_color first,
    struct nk_color second, float amount);
struct nk_color yokipet_ui_color_alpha(struct nk_color color,
    float amount);
void yokipet_ui_paint_rounded_surface(struct nk_context *context,
    struct nk_rect bounds, float rounding, struct nk_color color);
void yokipet_ui_paint_panel(struct nk_context *context,
    struct nk_rect bounds, float radius, struct nk_color fill, struct nk_color edge);
void yokipet_ui_paint_pill(struct nk_context *context,
    struct nk_rect bounds, struct nk_color fill, struct nk_color edge);
void yokipet_ui_paint_shadow(struct nk_context *context,
    struct nk_rect bounds, float rounding, float offset_x, float offset_y,
    float blur, float spread, struct nk_color color);
void yokipet_ui_paint_dashed_rounded(struct nk_context *context,
    struct nk_rect bounds, float rounding, float thickness, float dash,
    float gap, struct nk_color color);
void yokipet_ui_paint_begin_frame(struct YokiPetUIBackend *backend);
void yokipet_ui_paint_destroy(struct YokiPetUIBackend *backend);

#endif
