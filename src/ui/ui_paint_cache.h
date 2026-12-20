#ifndef YOKIPET_UI_PAINT_CACHE_H
#define YOKIPET_UI_PAINT_CACHE_H

#include "ui_backend.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum YokiPetUIPaintKind {
    YOKIPET_UI_PAINT_SHADOW = 1,
    YOKIPET_UI_PAINT_DASHED_ROUNDED,
    YOKIPET_UI_PAINT_ROUNDED_SURFACE
} YokiPetUIPaintKind;

typedef struct YokiPetUIPaintKey {
    int kind, width, height, radius;
    int first_parameter, second_parameter;
    uint32_t first_color, second_color;
} YokiPetUIPaintKey;

typedef struct YokiPetUIPaintTexture YokiPetUIPaintTexture;

YokiPetUIPaintTexture *yokipet_ui_paint_cache_get(
    YokiPetUIBackend *backend, const YokiPetUIPaintKey *key);
bool yokipet_ui_paint_cache_ready(
    const YokiPetUIPaintTexture *item);
bool yokipet_ui_paint_cache_upload(YokiPetUIPaintTexture *item,
    const unsigned char *pixels, bool single_channel);
void yokipet_ui_paint_cache_draw(struct nk_context *context,
    struct nk_rect bounds, const YokiPetUIPaintTexture *item,
    struct nk_color tint);
void yokipet_ui_paint_cache_slices(struct nk_context *context,
    struct nk_rect bounds, const YokiPetUIPaintTexture *item,
    int corner, struct nk_color tint);
void yokipet_ui_paint_cache_begin_frame(YokiPetUIBackend *backend);
size_t yokipet_ui_paint_cache_usage(YokiPetUIBackend *backend,
    size_t *texture_count);
void yokipet_ui_paint_cache_destroy(YokiPetUIBackend *backend);

#endif
