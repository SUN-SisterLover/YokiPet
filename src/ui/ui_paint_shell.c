#include "ui_paint.h"
#include "ui_backend.h"
#include "ui_paint_cache.h"

#include <math.h>
#include <stdlib.h>

#define YOKIPET_UI_SHELL_SCALE_MAX 2.25f

void yokipet_ui_paint_panel(struct nk_context *context, struct nk_rect bounds,
    float radius, struct nk_color fill, struct nk_color edge) {
    if (edge.a) {
        yokipet_ui_paint_rounded_surface(context,bounds,radius,edge);
        bounds = nk_rect(bounds.x+1,bounds.y+1,bounds.w-2,bounds.h-2);
        radius = NK_MAX(0.f,radius-1);
    }
    yokipet_ui_paint_rounded_surface(context,bounds,radius,fill);
}

void yokipet_ui_paint_pill(struct nk_context *context, struct nk_rect bounds,
    struct nk_color fill, struct nk_color edge) {
    yokipet_ui_paint_panel(context,bounds,bounds.h*.5f,fill,edge);
}

static float rounded_distance(float x, float y, float width, float height,
    float radius) {
    radius = NK_CLAMP(0.0f, radius, NK_MIN(width, height) * .5f);
    float qx = fabsf(x - width * .5f) - (width * .5f - radius);
    float qy = fabsf(y - height * .5f) - (height * .5f - radius);
    float ox = NK_MAX(qx, 0.0f), oy = NK_MAX(qy, 0.0f);
    return sqrtf(ox * ox + oy * oy) +
        NK_MIN(NK_MAX(qx, qy), 0.0f) - radius;
}

/* One small, square alpha mask for each corner profile. The middle two
   texels stretch along straight edges, even when a dialog is being resized. */
static bool draw_mask(struct nk_context *context, struct nk_rect bounds, int corner,
    float inset, float blur, struct nk_color color) {
    YokiPetUIBackend *backend = yokipet_ui_backend_for_context(context);
    if (!backend || !backend->window || corner < 2 || corner > 256) return false;
    float scale = NK_CLAMP(1.f,backend->layout_scale,YOKIPET_UI_SHELL_SCALE_MAX);
    int radius = (int)lroundf(corner * scale);
    int side = 2 * radius + 2;
    YokiPetUIPaintKey key = {blur > 0 ? YOKIPET_UI_PAINT_SHADOW : YOKIPET_UI_PAINT_ROUNDED_SURFACE,
        side, side, radius, (int)lroundf(inset * scale), (int)lroundf(blur * scale), 0, 0};
    YokiPetUIPaintTexture *item = yokipet_ui_paint_cache_get(backend,&key);
    if (!item) return false;
    if (!yokipet_ui_paint_cache_ready(item)) {
        unsigned char *pixels = malloc((size_t)side * side);
        if (!pixels) return false;
        /* A Gaussian edge with sigma = blur / 2. Only rasterize on cache miss. */
        float softness = NK_MAX(1.f,key.second_parameter * .70710678f);
        for (int y=0; y<side; ++y) for (int x=0; x<side; ++x) {
            float distance = rounded_distance(x+.5f, y+.5f, (float)side, (float)side,
                (float)radius) + key.first_parameter;
            float coverage = blur > 0 ? .5f * erfcf(distance / softness) :
                NK_CLAMP(0.f,.5f-distance,1.f);
            pixels[(size_t)y * side + x] = (unsigned char)(coverage * 255.f + .5f);
        }
        bool ready = yokipet_ui_paint_cache_upload(item,pixels,true);
        free(pixels);
        if (!ready) return false;
    }
    yokipet_ui_paint_cache_slices(context,bounds,item,corner,color);
    return true;
}

void yokipet_ui_paint_rounded_surface(struct nk_context *context,
    struct nk_rect bounds, float rounding, struct nk_color color) {
    if (!color.a || bounds.w < 1 || bounds.h < 1) return;
    int corner = (int)lroundf(NK_MIN(rounding,NK_MIN(bounds.w,bounds.h)*.5f));
    if (!draw_mask(context,bounds,corner,0,0,color))
        nk_fill_rect(nk_window_get_canvas(context),bounds,rounding,color);
}

void yokipet_ui_paint_shadow(struct nk_context *context, struct nk_rect bounds,
    float rounding, float offset_x, float offset_y, float blur, float spread,
    struct nk_color color) {
    if (!color.a || bounds.w < 1 || bounds.h < 1) return;
    float pad = ceilf(blur * 1.5f + spread + 2);
    int corner = (int)lroundf(NK_MIN(rounding,NK_MIN(bounds.w,bounds.h)*.5f) + pad);
    struct nk_rect rect = nk_rect(bounds.x + offset_x - pad, bounds.y + offset_y - pad,
        bounds.w + pad*2, bounds.h + pad*2);
    draw_mask(context,rect,corner,pad-spread,blur,color);
}
