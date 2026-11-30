#define NK_IMPLEMENTATION
#include "nuklear_config.h"

#include <math.h>
#include <stdbool.h>

void yokipet_ui_image_quad(struct nk_draw_list *list, int texture,
    float cx, float cy, float width, float height, float angle,
    float u0, float u1, struct nk_color tint) {
    nk_draw_list_push_image(list, nk_handle_id(texture));
    nk_draw_index base = (nk_draw_index)list->vertex_count;
    void *vertices = nk_draw_list_alloc_vertices(list, 4);
    nk_draw_index *indices = nk_draw_list_alloc_elements(list, 6);
    if (!vertices || !indices) return;
    static const unsigned char order[] = {0, 1, 2, 0, 2, 3};
    for (int i = 0; i < 6; ++i) indices[i] = (nk_draw_index)(base + order[i]);
    float cosine = cosf(angle), sine = sinf(angle);
    struct nk_colorf color;
    nk_color_fv(&color.r, tint);
    for (int i = 0; i < 4; ++i) {
        bool right = i == 1 || i == 2, bottom = i >= 2;
        float x = (right ? .5f : -.5f) * width;
        float y = (bottom ? .5f : -.5f) * height;
        vertices = nk_draw_vertex(vertices, &list->config,
            nk_vec2(cx + x * cosine - y * sine, cy + x * sine + y * cosine),
            nk_vec2(right ? u1 : u0, bottom ? 1.0f : 0.0f), color);
    }
}
