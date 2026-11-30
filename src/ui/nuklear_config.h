#ifndef YOKIPET_NUKLEAR_CONFIG_H
#define YOKIPET_NUKLEAR_CONFIG_H

#define NK_INCLUDE_FIXED_TYPES
#define NK_INCLUDE_STANDARD_IO
#define NK_INCLUDE_STANDARD_VARARGS
#define NK_INCLUDE_DEFAULT_ALLOCATOR
#define NK_INCLUDE_VERTEX_BUFFER_OUTPUT
#define NK_INCLUDE_FONT_BAKING
#define NK_INCLUDE_DEFAULT_FONT
#include <nuklear.h>

// Draw a textured quad centered at (cx, cy) during command conversion.
void yokipet_ui_image_quad(struct nk_draw_list *list, int texture,
    float cx, float cy, float width, float height, float angle,
    float u0, float u1, struct nk_color tint);

#endif
