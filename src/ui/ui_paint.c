#include "ui_paint.h"
#include "ui_backend.h"
#include "ui_paint_border.h"
#include "ui_paint_cache.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>

#define YOKIPET_UI_PAINT_SCALE_MAX 2.25f

static float clamp01(float value) {
    return NK_CLAMP(0.0f, value, 1.0f);
}

struct nk_color yokipet_ui_color_mix(struct nk_color first,
    struct nk_color second, float amount) {
    amount = clamp01(amount);
    return nk_rgba((nk_byte)(first.r + (second.r - first.r) * amount + .5f),
        (nk_byte)(first.g + (second.g - first.g) * amount + .5f),
        (nk_byte)(first.b + (second.b - first.b) * amount + .5f),
        (nk_byte)(first.a + (second.a - first.a) * amount + .5f));
}

struct nk_color yokipet_ui_color_alpha(struct nk_color color,
    float amount) {
    color.a = (nk_byte)(color.a * clamp01(amount) + .5f);
    return color;
}

static uint32_t pack(struct nk_color color) {
    return (uint32_t)color.r | (uint32_t)color.g << 8 |
        (uint32_t)color.b << 16 | (uint32_t)color.a << 24;
}

static bool texture_dimensions(struct nk_context *context,
    struct nk_rect bounds, int *width, int *height, float *scale_x,
    float *scale_y, YokiPetUIBackend **backend) {
    *backend = yokipet_ui_backend_for_context(context);
    if (!*backend || !(*backend)->window) return false;
    float logical_width = 0.0f, logical_height = 0.0f;
    int pixel_width, pixel_height;
    yokipet_ui_logical_size(*backend, &logical_width, &logical_height);
    SDL_GetWindowSizeInPixels((*backend)->window, &pixel_width, &pixel_height);
    if (logical_width < 1.0f || logical_height < 1.0f) return false;
    *scale_x = NK_MIN(pixel_width / logical_width,
        YOKIPET_UI_PAINT_SCALE_MAX);
    *scale_y = NK_MIN(pixel_height / logical_height,
        YOKIPET_UI_PAINT_SCALE_MAX);
    *width = NK_MAX(1, (int)ceilf(bounds.w * *scale_x));
    *height = NK_MAX(1, (int)ceilf(bounds.h * *scale_y));
    return true;
}

void yokipet_ui_paint_dashed_rounded(struct nk_context *context,
    struct nk_rect bounds, float rounding, float thickness, float dash,
    float gap, struct nk_color color) {
    int width, height; float sx, sy; YokiPetUIBackend *backend;
    if (!texture_dimensions(context, bounds, &width, &height, &sx, &sy,
        &backend)) {
        nk_stroke_rect(nk_window_get_canvas(context), bounds, rounding,
            thickness, color); return;
    }
    float scale = (sx + sy) * .5f;
    int gap_and_thickness = NK_CLAMP(1, (int)lroundf(gap * scale), 32767) << 16 |
        NK_CLAMP(1, (int)lroundf(thickness * scale), 65535);
    YokiPetUIPaintKey key = {YOKIPET_UI_PAINT_DASHED_ROUNDED,
        width, height,
        (int)lroundf(rounding * scale),
        NK_MAX(1, (int)lroundf(dash * scale)), gap_and_thickness,
        pack(color), 0};
    YokiPetUIPaintTexture *item =
        yokipet_ui_paint_cache_get(backend, &key);
    if (!item) return;
    if (!yokipet_ui_paint_cache_ready(item)) {
        unsigned char *pixels = malloc((size_t)width * height * 4);
        if (!pixels) return;
        yokipet_ui_raster_dashed_rounded(pixels, width, height,
            (float)key.radius, (float)(key.second_parameter & 65535),
            (float)key.first_parameter, (float)(key.second_parameter >> 16),
            color);
        if (!yokipet_ui_paint_cache_upload(item, pixels, false)) {
            free(pixels); return;
        }
        free(pixels);
    }
    yokipet_ui_paint_cache_draw(context, bounds, item,
        nk_rgb(255, 255, 255));
}

void yokipet_ui_paint_begin_frame(YokiPetUIBackend *backend) {
    yokipet_ui_paint_cache_begin_frame(backend);
}

void yokipet_ui_paint_destroy(YokiPetUIBackend *backend) {
    yokipet_ui_paint_cache_destroy(backend);
}
