#include "preferences_state.h"
#include "../runtime/runtime.h"
#include "ui_icons.h"
#include "ui_catime.h"
#include "yokipet/image.h"
#include "yokipet/path.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#include <math.h>

static unsigned int load(YokiPetPreferences *value, const char *name,
    int size, float radius, int *width, int *height) {
    char path[YOKIPET_PATH_CAP];
    if (!yokipet_path_join(path, sizeof(path), value->app->asset_root,
        name)) return 0;
    YokiPetError error = {0};
    yokipet_gl_clear_errors();
    unsigned int texture = radius > 0.0f
        ? yokipet_image_texture_resampled(path, size, size, radius, width, height, &error)
        : yokipet_image_texture_thumbnail(path, size, size, width, height, &error);
    GLenum upload_error = glGetError();
    if (texture && upload_error != GL_NO_ERROR) {
        glDeleteTextures(1, &texture);
        texture = 0;
    }
    if (upload_error != GL_NO_ERROR)
        SDL_LogWarn(SDL_LOG_CATEGORY_VIDEO,
            "UI asset upload failed for %s (0x%x)", name,
            (unsigned)upload_error);
    if (!texture && error.message[0])
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "%s", error.message);
    return texture;
}

static int raster_size(const YokiPetPreferences *value, int logical) {
    float scale = value->ui.raster_scale > 0.0f ? value->ui.raster_scale : 1.0f;
    return SDL_clamp((int)ceilf(logical * scale), logical, logical * 4);
}

void yokipet_preferences_assets_load(YokiPetPreferences *value) {
    yokipet_window_set_icon(value->app, value->window);
    int size = raster_size(value, 72);
    value->logo_texture = load(value, "logo.png", size, size * YOKIPET_UI_LOGO_CORNER_RATIO,
        &value->logo_width, &value->logo_height);
    int width = 0, height = 0;
    value->icon_texture = load(value, "ui-symbols.png", 0, 0, &width, &height);
    value->icon_texture_hidpi = load(value, "ui-symbols@4x.png", 0, 0,
        &width, &height);
}

void yokipet_preferences_icon_draw(const YokiPetPreferences *value,
    struct nk_command_buffer *canvas, int icon, struct nk_rect bounds,
    struct nk_color color) {
    if (icon == YOKIPET_UI_ICON_SOUND) {
        const float s = SDL_min(bounds.w, bounds.h) / 24.0f;
        const float x = bounds.x, y = bounds.y;
        nk_fill_circle(canvas, nk_rect(x + 2*s, y + 14*s, 7*s, 6*s), color);
        nk_fill_circle(canvas, nk_rect(x + 13*s, y + 12*s, 7*s, 6*s), color);
        nk_stroke_line(canvas, x + 8*s, y + 17*s, x + 8*s, y + 6*s, 2*s, color);
        nk_stroke_line(canvas, x + 19*s, y + 15*s, x + 19*s, y + 4*s, 2*s, color);
        nk_stroke_line(canvas, x + 7*s, y + 6*s, x + 20*s, y + 4*s, 3*s, color);
        return;
    }
    if (!value || !value->icon_texture || icon < 0 ||
        icon >= YOKIPET_UI_ICON_COUNT) return;
    bool large = bounds.w > 24.0f || bounds.h > 24.0f;
    bool hidpi = value->icon_texture_hidpi && (large ||
        value->ui.raster_scale > 1.05f);
    int cell = hidpi ? 96 : 24;
    int atlas_width = cell * YOKIPET_UI_ICON_COUNT;
    unsigned int texture = hidpi ? value->icon_texture_hidpi : value->icon_texture;
    struct nk_image image = nk_subimage_id((int)texture, (nk_ushort)atlas_width,
        (nk_ushort)cell, nk_recti(icon * cell, 0, cell, cell));
    nk_draw_image(canvas, bounds, &image, color);
}

static void clear(unsigned int *texture) {
    if (*texture) glDeleteTextures(1, texture);
    *texture = 0;
}

void yokipet_preferences_assets_clear(YokiPetPreferences *value) {
    clear(&value->logo_texture);
    clear(&value->icon_texture);
    clear(&value->icon_texture_hidpi);
}
