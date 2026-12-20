#include "radial_menu.h"

#include "runtime.h"
#include "../ui/nuklear_config.h"
#include "../ui/ui_font.h"
#include "../ui/ui_icons.h"
#include "../ui/ui_animation.h"
#include "yokipet/image.h"
#include "yokipet/path.h"

#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL_opengl.h>

#define RADIAL_PI 3.14159265358979323846f
#define RADIAL_TEXTURE_PAD 24.0f
#define RADIAL_VERTEX_CAPACITY (YOKIPET_RADIAL_COUNT * 6)
#define RADIAL_ICON_VERTEX_CAPACITY ((YOKIPET_RADIAL_COUNT + 1) * 6)
#define RADIAL_LABEL_VERTEX_CAPACITY (8 * 6)

typedef struct RadialVertex {
    float x, y;
    float u, v;
    float r, g, b, a;
} RadialVertex;

static struct nk_font_atlas label_atlas;
static struct nk_font *label_font;
static bool label_atlas_initialized;
static const char *vertex_source =
    "#version 330 core\n"
    "layout(location=0) in vec2 a_pos;\n"
    "layout(location=1) in vec2 a_uv;\n"
    "layout(location=2) in vec4 a_color;\n"
    "out vec2 v_uv; out vec4 v_color;\n"
    "void main(){gl_Position=vec4(a_pos,0.0,1.0);v_uv=a_uv;v_color=a_color;}\n";

static const char *fragment_source =
    "#version 330 core\n"
    "in vec2 v_uv; in vec4 v_color; out vec4 color;\n"
    "uniform sampler2D u_texture; uniform int shape;\n"
    "void main(){"
    " if(shape==1){"
    /* Only sample the petal's coverage. Transparent edge texels can have black RGB. */
    " vec2 dx=dFdx(v_uv), dy=dFdy(v_uv);"
    " vec2 a=(dx+dy)*.28, b=(dx-dy)*.28;"
    " float mask=.25*(texture(u_texture,v_uv+a).a+texture(u_texture,v_uv-a).a"
    "                 +texture(u_texture,v_uv+b).a+texture(u_texture,v_uv-b).a);"
    " float inner=min(min(texture(u_texture,v_uv+dx).a,texture(u_texture,v_uv-dx).a),"
    "                 min(texture(u_texture,v_uv+dy).a,texture(u_texture,v_uv-dy).a));"
    " color=vec4(mix(vec3(.984,.812,.910),v_color.rgb,.33+.67*inner),mask*v_color.a);"
    " }else if(shape==2){"
    /* The caption quad is axis aligned. Keep a one-pixel edge at any size. */
    " vec2 size=1./max(fwidth(v_uv),vec2(.0001));"
    " vec2 p=abs((v_uv-.5)*size); p.x=max(0.,p.x-.5*(size.x-size.y));"
    " float d=length(p)-.5*size.y;"
    " color=vec4(mix(v_color.rgb,vec3(.984,.812,.910),smoothstep(-1.5,-.5,d)),"
    " (1.-smoothstep(-.8,.2,d))*v_color.a);"
    " }else color=texture(u_texture,v_uv)*v_color;}\n";

static float clamp01(float value) {
    return value < 0.0f ? 0.0f : value > 1.0f ? 1.0f : value;
}

static float ease_out_back(float value) {
    const float c1 = 1.70158f, c3 = c1 + 1.0f;
    float u = value - 1.0f;
    return 1.0f + c3 * u * u * u + c1 * u * u;
}

static float ease_out_cubic(float value) {
    float u = 1.0f - value;
    return 1.0f - u * u * u;
}

static void emit_quad(RadialVertex *buffer, int *count, float center_x,
    float center_y, float half_width, float half_height, float rotation,
    float u0, float v0, float u1, float v1, float r, float g, float b,
    float a) {
    static const int order[6] = {0, 1, 2, 0, 2, 3};
    const float local_x[4] = {-half_width, half_width, half_width, -half_width};
    const float local_y[4] = {-half_height, -half_height, half_height, half_height};
    const float local_u[4] = {u0, u1, u1, u0};
    const float local_v[4] = {v0, v0, v1, v1};
    float cosine = cosf(rotation), sine = sinf(rotation);
    RadialVertex *vertex = buffer + *count;
    for (int i = 0; i < 6; ++i) {
        int corner = order[i];
        vertex[i].x = center_x + local_x[corner] * cosine -
            local_y[corner] * sine;
        vertex[i].y = center_y + local_x[corner] * sine +
            local_y[corner] * cosine;
        vertex[i].u = local_u[corner];
        vertex[i].v = local_v[corner];
        vertex[i].r = r; vertex[i].g = g; vertex[i].b = b; vertex[i].a = a;
    }
    *count += 6;
}

static unsigned int load_label_font(void) {
    static const nk_rune ranges[] = {
        0x4fdd, 0x4fdd, 0x5165, 0x5165, 0x51fa, 0x51fa,
        0x5355, 0x5355, 0x539f, 0x539f, 0x53c2, 0x53c2, 0x53d6, 0x53d6,
        0x5668, 0x5668, 0x5b58, 0x5b58, 0x5bfc, 0x5bfc, 0x5c4f, 0x5c4f, 0x5de5, 0x5de5, 0x5e55, 0x5e55, 0x5e76, 0x5e76,
        0x5feb, 0x5feb, 0x5fae, 0x5fae, 0x6392, 0x6392, 0x641c, 0x641c, 0x65f6, 0x65f6, 0x675f, 0x675f, 0x677f, 0x677f, 0x6e05, 0x6e05, 0x7d22, 0x7d22, 0x7ed3, 0x7ed3, 0x7f51, 0x7f51,
        0x7f6e, 0x7f6e, 0x8003, 0x8003, 0x8272, 0x8272, 0x85cf, 0x85cf,
        0x89d2, 0x89d2, 0x8ba1, 0x8ba1, 0x8bbe, 0x8bbe, 0x8c03, 0x8c03,
        0x8fd8, 0x8fd8, 0x9000, 0x9000, 0x901f, 0x901f,
        0x949f, 0x949f, 0x95f9, 0x95f9, 0x9690, 0x9690, 0x96f6, 0x96f6, 0x9875, 0x9875, 0
    };
    char path[YOKIPET_PATH_CAP];
    if (!yokipet_ui_system_heading_font(path, sizeof(path), true)) return 0;
    if (label_atlas_initialized) {
        nk_font_atlas_clear(&label_atlas);
        memset(&label_atlas, 0, sizeof(label_atlas));
        label_atlas_initialized = false;
        label_font = NULL;
    }
    nk_font_atlas_init_default(&label_atlas);
    label_atlas_initialized = true;
    nk_font_atlas_begin(&label_atlas);
    struct nk_font_config config = nk_font_config(64.0f);
    config.range = ranges;
    config.oversample_h = 2;
    config.oversample_v = 2;
    label_font = nk_font_atlas_add_from_file(&label_atlas, path, 64.0f, &config);
    if (!label_font) {
        nk_font_atlas_clear(&label_atlas);
        label_atlas_initialized = false;
        return 0;
    }
    int width = 0, height = 0;
    const void *pixels = nk_font_atlas_bake(&label_atlas, &width, &height,
        NK_FONT_ATLAS_RGBA32);
    if (!pixels || width <= 0 || height <= 0) {
        nk_font_atlas_clear(&label_atlas);
        label_atlas_initialized = false;
        label_font = NULL;
        return 0;
    }
    unsigned int texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0,
        GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    nk_font_atlas_end(&label_atlas, nk_handle_id((int)texture), NULL);
    nk_font_atlas_cleanup(&label_atlas);
    return texture;
}

static void destroy_label_font(void) {
    if (label_atlas_initialized) nk_font_atlas_clear(&label_atlas);
    memset(&label_atlas, 0, sizeof(label_atlas));
    label_atlas_initialized = false;
    label_font = NULL;
}

static float emit_label(RadialVertex *buffer, int *count,
    float center_x, float top, float pixel_height, const YokiPetRadialItem *item,
    float alpha) {
    if (!label_font) return 0;
    const char *text = item->label;
    int remaining = (int)strlen(text);
    float scale = pixel_height / label_font->handle.height;
    float width = label_font->handle.width(label_font->handle.userdata,
        label_font->handle.height, text, remaining) * scale;
    float pen_x = center_x - width * 0.5f;
    const char *cursor = text;
    while (remaining > 0 && *count + 6 <= RADIAL_LABEL_VERTEX_CAPACITY) {
        nk_rune unicode = 0;
        int length = nk_utf_decode(cursor, &unicode, remaining);
        if (length <= 0) break;
        const struct nk_font_glyph *glyph = nk_font_find_glyph(label_font, unicode);
        if (glyph) {
            float x = pen_x + glyph->x0 * scale;
            float y = top + glyph->y0 * scale;
            float glyph_width = (glyph->x1 - glyph->x0) * scale;
            float glyph_height = (glyph->y1 - glyph->y0) * scale;
            emit_quad(buffer, count, x + glyph_width * 0.5f,
                y + glyph_height * 0.5f, glyph_width * 0.5f,
                glyph_height * 0.5f, 0.0f, glyph->u0, glyph->v0,
                glyph->u1, glyph->v1, .341f, .325f, .306f, alpha);
            pen_x += glyph->xadvance * scale;
        }
        cursor += length;
        remaining -= length;
    }
    return width;
}

typedef enum RadialShape { RADIAL_TEXTURE, RADIAL_PETAL, RADIAL_CAPTION } RadialShape;

static void draw_batch(YokiPetRadialMenu *menu, RadialShape shape, unsigned int texture,
    RadialVertex *vertices, int count, int pixel_width, int pixel_height) {
    if (!count || !texture) return;
    for (int i = 0; i < count; ++i) {
        vertices[i].x = vertices[i].x / (float)pixel_width * 2.0f - 1.0f;
        vertices[i].y = 1.0f - vertices[i].y / (float)pixel_height * 2.0f;
    }
    menu->gl.use_program(menu->program);
    menu->gl.uniform_1i(menu->shape_uniform,shape);
    menu->gl.bind_vertex_array(menu->vao);
    menu->gl.bind_buffer(GL_ARRAY_BUFFER, menu->vbo);
    menu->gl.buffer_data(GL_ARRAY_BUFFER,
        count * (int)sizeof(RadialVertex), vertices, GL_STREAM_DRAW);
    menu->gl.active_texture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glDrawArrays(GL_TRIANGLES, 0, count);
}

static unsigned int load_texture(YokiPetApp *app, const char *name,
    int *width, int *height) {
    char path[YOKIPET_PATH_CAP];
    if (!yokipet_path_join(path, sizeof(path), app->asset_root, name))
        return 0;
    YokiPetError error = {0};
    unsigned int texture = yokipet_image_texture(path, width, height, &error);
    if (!texture && error.message[0])
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "%s", error.message);
    if (!texture) return 0;
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return texture;
}

#ifdef _WIN32
static void create_overlay(YokiPetRadialMenu *menu) {
    YokiPetApp *app = menu->app;
    SDL_Window *window = SDL_CreateWindow("YokiPet - Radial Menu", 1, 1,
        SDL_WINDOW_OPENGL | SDL_WINDOW_TRANSPARENT | SDL_WINDOW_HIGH_PIXEL_DENSITY |
        SDL_WINDOW_BORDERLESS | SDL_WINDOW_UTILITY | SDL_WINDOW_NOT_FOCUSABLE |
        SDL_WINDOW_HIDDEN | (app->config.window.always_on_top ? SDL_WINDOW_ALWAYS_ON_TOP : 0));
    if (window && SDL_SetWindowParent(window, app->window) &&
        SDL_GL_SetAttribute(SDL_GL_SHARE_WITH_CURRENT_CONTEXT, 1)) {
        menu->overlay_context = SDL_GL_CreateContext(window);
        SDL_GL_SetAttribute(SDL_GL_SHARE_WITH_CURRENT_CONTEXT, 0);
        if (menu->overlay_context) {
            menu->overlay = window;
            SDL_GL_SetSwapInterval(0);
            return;
        }
    }
    SDL_LogWarn(SDL_LOG_CATEGORY_VIDEO, "Radial overlay unavailable: %s", SDL_GetError());
    if (window) SDL_DestroyWindow(window);
    SDL_GL_MakeCurrent(app->window, app->gl_context);
}
#endif

/* Distances in a 24-unit icon grid. Reuse only the radial atlas cells so the
 * model preview matches the menu and dialog close buttons retain their X. */
static float pipette_distance(float x, float y) {
    const float u = (x - y) * .70710678f, v = (x + y) * .70710678f;
    float bulb = hypotf(u - SDL_clamp(u, 4.f, 8.3f), v) - 3.4f;
    float guard = hypotf(u - 2.6f, v - SDL_clamp(v, -4.8f, 4.8f)) - 1.15f;
    float tube = hypotf(u - SDL_clamp(u, -7.f, 3.f), v);
    float outline = fabsf(tube - 2.8f) - .95f;
    float tip = hypotf(u + 10.5f, v) - 1.35f;
    float level = hypotf(u - SDL_clamp(u, -7.f, -4.4f), v) - 1.1f;
    return SDL_min(SDL_min(bulb, guard), SDL_min(outline, SDL_min(tip, level)));
}

static float palette_distance(float x, float y) {
    /* Round the two corners where the thumb cutout joins the rim. */
    float disc = hypotf(x, y) - 10.7f;
    float thumb = 6.1f - hypotf(x - 6.8f, y - 7.2f);
    float blend = SDL_max(2.4f - fabsf(disc - thumb), 0.f) / 2.4f;
    float rim = fabsf(SDL_max(disc, thumb) + .6f * blend * blend + .85f) - .95f;
    float dabs = SDL_min(hypotf(x + 5.8f, y - 1.7f), hypotf(x + 4.8f, y + 3.5f));
    dabs = SDL_min(dabs, SDL_min(hypotf(x + .1f, y + 6.f), hypotf(x - 4.8f, y + 3.5f)));
    return SDL_min(rim, dabs - 1.55f);
}

static float search_distance(float x, float y) {
    float lens = fabsf(hypotf(x+2.2f,y+2.2f)-7.2f)-1.12f;
    float t = SDL_clamp((x+y)*.5f,3.15f,9.2f);
    float handle = hypotf(x-t,y-t)-1.45f;
    return SDL_min(lens,handle);
}

static float eyelid_distance(float x, float y) {
    x = fabsf(x);
    float t = SDL_clamp(x, 0.f, 9.8f);
    float lid = hypotf(x - t, y - (1.6f - .047f * t * t)) - 1.03f;
    float center = hypotf(x, y - SDL_clamp(y, 1.6f, 4.8f)) - .9f;
    float step = SDL_clamp(((x - 6.2f)*1.8f + y*3.f) / 12.24f, 0.f, 1.f);
    float lash = hypotf(x - 6.2f - step*1.8f, y - step*3.f) - .9f;
    return SDL_min(lid, SDL_min(center, lash));
}

static void install_radial_icon(int size, int cell, float (*distance)(float,float)) {
    if (size < 1 || size > 256) return;
    Uint8 *rgba = SDL_malloc((size_t)size * size * 4);
    if (!rgba) return;
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            float d = distance((x + .5f) * 24.f / size - 12.f, (y + .5f) * 24.f / size - 12.f);
            Uint8 *pixel = rgba + 4 * (y * size + x);
            pixel[0] = pixel[1] = pixel[2] = 255;
            pixel[3] = (Uint8)(255 * clamp01(.5f - d * size / 24.f));
        }
    }
    glTexSubImage2D(GL_TEXTURE_2D, 0, cell * size, 0, size, size,
        GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    SDL_free(rgba);
}

YokiPetRadialMenu *yokipet_radial_menu_create(YokiPetApp *app) {
    YokiPetRadialMenu *menu = calloc(1, sizeof(*menu));
    if (!menu) return NULL;
    menu->app = app;
    menu->selected = -1;
    menu->pending_action = -1;
    YokiPetError error = {0};
    if (!yokipet_gl_load(&menu->gl, &error)) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "%s", error.message);
        free(menu);
        return NULL;
    }
    menu->program = yokipet_gl_program(&menu->gl, vertex_source,
        fragment_source, &error);
    if (!menu->program) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "%s", error.message);
        free(menu);
        return NULL;
    }
#ifdef _WIN32
    // Keep the pet drawable fixed while the transparent tool window animates.
    create_overlay(menu);
#endif
    menu->gl.gen_vertex_arrays(1, &menu->vao);
    menu->gl.gen_buffers(1, &menu->vbo);
    menu->gl.bind_vertex_array(menu->vao);
    menu->gl.bind_buffer(GL_ARRAY_BUFFER, menu->vbo);
    const int stride = (int)sizeof(RadialVertex);
    menu->gl.enable_attribute(0);
    menu->gl.attribute_pointer(0, 2, GL_FLOAT, GL_FALSE, stride, NULL);
    menu->gl.enable_attribute(1);
    menu->gl.attribute_pointer(1, 2, GL_FLOAT, GL_FALSE, stride,
        (const void *)(sizeof(float) * 2));
    menu->gl.enable_attribute(2);
    menu->gl.attribute_pointer(2, 4, GL_FLOAT, GL_FALSE, stride,
        (const void *)(sizeof(float) * 4));
    menu->gl.use_program(menu->program);
    menu->shape_uniform = menu->gl.uniform_location(menu->program, "shape");
    int sampler = menu->gl.uniform_location(menu->program, "u_texture");
    if (sampler >= 0) menu->gl.uniform_1i(sampler, 0);
    menu->gl.bind_vertex_array(0);

    int width = 0, height = 0;
    menu->petal = load_texture(app, "radial-petal.png", &width, &height);
    if (menu->petal && width > 0 && height > 0) {
        menu->petal_ratio_x = (float)width /
            ((float)width - RADIAL_TEXTURE_PAD);
        menu->petal_ratio_y = (float)height /
            ((float)height - RADIAL_TEXTURE_PAD);
    }
    menu->shadow = load_texture(app, "radial-petal-shadow.png",
        &width, &height);
    if (menu->shadow) {
        /* The shadow artwork contains black RGB. Use only its coverage. */
        glBindTexture(GL_TEXTURE_2D,menu->shadow);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_SWIZZLE_R,GL_ONE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_SWIZZLE_G,GL_ONE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_SWIZZLE_B,GL_ONE);
    }
    menu->icons = load_texture(app, "ui-symbols@4x.png", &width, &height);
    if (!menu->icons)
        menu->icons = load_texture(app, "ui-symbols.png", &width, &height);
    if (menu->icons && width > 0 && height > 0) {
        menu->icon_cells = width / height;
        glBindTexture(GL_TEXTURE_2D, menu->icons);
        if (menu->icon_cells > YOKIPET_UI_ICON_WEB)
            install_radial_icon(height, YOKIPET_UI_ICON_WEB, search_distance);
        if (menu->icon_cells > YOKIPET_UI_ICON_PICKER)
            install_radial_icon(height, YOKIPET_UI_ICON_PICKER, pipette_distance);
        if (menu->icon_cells > YOKIPET_UI_ICON_PALETTE)
            install_radial_icon(height, YOKIPET_UI_ICON_PALETTE, palette_distance);
        if (menu->icon_cells > YOKIPET_UI_ICON_CLOSE)
            install_radial_icon(height, YOKIPET_UI_ICON_CLOSE, eyelid_distance);
    }
    menu->tile = load_texture(app, "radial-tile.png", &width, &height);
    menu->labels = load_label_font();
    if (!menu->labels) SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
        "Radial menu system font is unavailable");
    menu->ready = menu->petal && menu->shadow && menu->icons &&
        menu->icon_cells > 0;
    if (!menu->ready)
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
            "Radial menu assets are unavailable");
    if (menu->overlay) SDL_GL_MakeCurrent(app->window, app->gl_context);
    return menu;
}

void yokipet_radial_menu_destroy(YokiPetRadialMenu *menu) {
    if (!menu) return;
    if (menu->captured) SDL_CaptureMouse(false);
    if (menu->overlay) SDL_GL_MakeCurrent(menu->overlay, menu->overlay_context);
    if (menu->tile) glDeleteTextures(1, &menu->tile);
    if (menu->petal) glDeleteTextures(1, &menu->petal);
    if (menu->shadow) glDeleteTextures(1, &menu->shadow);
    if (menu->icons) glDeleteTextures(1, &menu->icons);
    if (menu->labels) glDeleteTextures(1, &menu->labels);
    destroy_label_font();
    if (menu->vbo) menu->gl.delete_buffers(1, &menu->vbo);
    if (menu->vao) menu->gl.delete_vertex_arrays(1, &menu->vao);
    if (menu->program) menu->gl.delete_program(menu->program);
    if (menu->overlay) {
        SDL_GL_MakeCurrent(menu->app->window, menu->app->gl_context);
        SDL_GL_DestroyContext(menu->overlay_context);
        SDL_DestroyWindow(menu->overlay);
    }
    free(menu);
}

static void draw_subring(YokiPetRadialMenu *menu, int w, int h, float scale, float alpha) {
    int slots = yokipet_subring_slots(menu);
    int count = menu->subring->count(menu->app);
    for (int i = 0; i < slots; ++i) {
        SDL_FRect tile = yokipet_subring_tile(menu, i);
        float x = (tile.x + tile.w * .5f) * scale, y = (tile.y + tile.h * .5f) * scale;
        float half = tile.w * scale * .5f;
        RadialVertex quad[12];
        int n = 0;
        bool more = i == slots - 1 && count > YOKIPET_RING_PAGE;
        YokiPetRingEntry entry = {0};
        if (i >= YOKIPET_RING_FIRST_ENTRY && !more)
            entry = menu->subring->entry(menu->app, menu->page * YOKIPET_RING_PAGE + i - YOKIPET_RING_FIRST_ENTRY);
        float green = i == menu->child ? .80f : (entry.locked ? .91f : 1.f);
        emit_quad(quad,&n,x,y,half,half,0,0,0,1,1,
            entry.locked ? .94f : 1.f,green,i==menu->child ? .91f : 1.f,alpha);
        draw_batch(menu, RADIAL_TEXTURE, menu->tile, quad,n,w,h);
        n = 0;
        if (entry.texture) {
            float c = fabsf(cosf(entry.angle)), s = fabsf(sinf(entry.angle));
            float fit = half * .83f / SDL_max(c * entry.width + s * entry.height, s * entry.width + c * entry.height);
            emit_quad(quad, &n, x, y, entry.width * fit, entry.height * fit, entry.angle,
                entry.flip_x ? 1.f : 0.f, entry.flip_y ? 1.f : 0.f,
                entry.flip_x ? 0.f : 1.f, entry.flip_y ? 0.f : 1.f, 1, 1, 1, alpha);
            draw_batch(menu, RADIAL_TEXTURE, entry.texture,quad,n,w,h);
        } else if (i < YOKIPET_RING_FIRST_ENTRY || more) {
            float rotation = more ? .68f : (i == YOKIPET_RING_CLOSE ? RADIAL_PI * .25f : 0);
            float offset = more ? half * .13f : 0;
            emit_quad(quad,&n,x,y-offset,half*.30f,half*.055f,rotation,0,0,1,1,.68f,.37f,.63f,alpha);
            emit_quad(quad,&n,x,y+offset,half*.30f,half*.055f,more ? -rotation : rotation + RADIAL_PI*.5f,0,0,1,1,.68f,.37f,.63f,alpha);
            draw_batch(menu, RADIAL_TEXTURE, menu->tile,quad,n,w,h);
        } else {
            float cells = (float)menu->icon_cells;
            emit_quad(quad,&n,x,y,half*.48f,half*.48f,0,YOKIPET_UI_ICON_REFERENCE/cells,0,
                (YOKIPET_UI_ICON_REFERENCE+1)/cells,1,.62f,.44f,.72f,alpha);
            draw_batch(menu, RADIAL_TEXTURE, menu->icons,quad,n,w,h);
        }
        if (entry.locked) {
            float bx = x + half * .70f, by = y + half * .70f;
            n = 0;
            emit_quad(quad, &n, bx, by, half*.32f, half*.32f, 0, 0,0,1,1, .42f,.32f,.68f,alpha);
            draw_batch(menu, RADIAL_TEXTURE, menu->tile, quad, n, w, h);
            n = 0;
            float cells = (float)menu->icon_cells;
            emit_quad(quad, &n, bx, by, half*.24f, half*.24f, 0, YOKIPET_UI_ICON_PASSTHROUGH/cells,0,
                (YOKIPET_UI_ICON_PASSTHROUGH+1)/cells,1, 1,1,1,alpha);
            draw_batch(menu, RADIAL_TEXTURE, menu->icons, quad, n, w, h);
        }
    }
}

static void draw_ring(YokiPetApp *app, int pixel_width,
    int pixel_height) {
    YokiPetRadialMenu *menu = app ? app->radial : NULL;
    if (!menu || !menu->ready || pixel_width < 2 || pixel_height < 2) return;
    if (!menu->open && !menu->closing) return;
    int window_width = 0, window_height = 0;
    if (!SDL_GetWindowSize(menu->overlay ? menu->overlay : app->window, &window_width, &window_height) ||
        window_width < 2 || window_height < 2) return;
    float pixel_scale = (float)pixel_width / (float)window_width;
    uint64_t now = SDL_GetTicksNS();
    bool motion = yokipet_ui_motion_enabled();
    if (!menu->closing) menu->last_open_draw_ns = now;
    float open_elapsed = (float)(menu->last_open_draw_ns - menu->open_ns) / 1000000000.0f;
    if (!motion) open_elapsed = 1.f;
    float remaining = 1.0f;
    if (menu->closing) {
        float elapsed = (float)(now - menu->close_ns) / 1000000000.0f;
        float t = clamp01(elapsed / YOKIPET_RADIAL_CLOSE_SECONDS);
        remaining = 1.0f - t * t * (3.0f - 2.0f * t);
    }
    // Contract positions and sizes together so adjacent petals keep their spacing.
    float ring_scale = 0.65f + 0.35f * remaining;
    float rotation = -0.35f * (1.0f - ease_out_cubic(clamp01(open_elapsed / 0.3f)));
    float radius = menu->radius;
    float step = 2.0f * RADIAL_PI / YOKIPET_RADIAL_COUNT;
    float petal_height = radius * YOKIPET_RADIAL_PETAL_HEIGHT;
    float outer_radius = radius + petal_height * 0.5f;
    float petal_width = 2.0f * outer_radius * sinf(step * 0.5f) * YOKIPET_RADIAL_PETAL_WIDTH_FACTOR;
    float center_x = menu->center_x * pixel_scale;
    float center_y = menu->center_y * pixel_scale;
    radius *= pixel_scale * ring_scale;
    petal_width *= pixel_scale * ring_scale;
    petal_height *= pixel_scale * ring_scale;

    RadialVertex shadows[RADIAL_VERTEX_CAPACITY];
    RadialVertex petals[RADIAL_VERTEX_CAPACITY];
    RadialVertex icons[RADIAL_ICON_VERTEX_CAPACITY];
    RadialVertex badge[6];
    RadialVertex label[RADIAL_LABEL_VERTEX_CAPACITY];
    int shadow_count = 0, petal_count = 0, icon_count = 0;
    int badge_count = 0, label_count = 0;
    int center_index = -1;
    float center_highlight = 0.0f;
    const YokiPetRadialItem *items = yokipet_radial_items();
    for (int i = 0; i < YOKIPET_RADIAL_COUNT; ++i) {
        if (menu->highlight[i] > center_highlight) {
            center_highlight = menu->highlight[i];
            center_index = i;
        }
    }
    for (int i = 0; i < YOKIPET_RADIAL_COUNT; ++i) {
        float delay = (float)i * 0.012f;
        float progress = clamp01((open_elapsed - delay) / YOKIPET_RADIAL_OPEN_SECONDS);
        float eased = ease_out_back(progress);
        float alpha = clamp01(progress * 2.5f) * remaining;
        if (alpha <= 0.0f) continue;
        float highlight = menu->highlight[i];
        float lift = motion ? highlight : 0.f;
        float placement = 0.15f + 0.85f * eased;
        float size_scale = 0.55f + 0.45f * eased;
        float width = petal_width * size_scale * (1.f + .05f * lift);
        float height = petal_height * size_scale * (1.f + .05f * lift);
        float angle = -RADIAL_PI * 0.5f + (float)i * step + rotation;
        float direction_x = cosf(angle), direction_y = sinf(angle);
        float center_x_i = center_x + direction_x *
            (radius * placement + 2.f * lift * pixel_scale * ring_scale);
        float center_y_i = center_y + direction_y *
            (radius * placement + 2.f * lift * pixel_scale * ring_scale);
        float quad_rotation = angle + RADIAL_PI * 0.5f;
        float half_width = width * 0.5f * menu->petal_ratio_x;
        float half_height = height * 0.5f * menu->petal_ratio_y;
        emit_quad(shadows, &shadow_count, center_x_i,
            center_y_i + 4.0f * pixel_scale * ring_scale, half_width, half_height,
            quad_rotation, 0.f, 0.f, 1.f, 1.f, .976f, .659f, .831f,
            .60f * alpha);
        emit_quad(petals, &petal_count, center_x_i, center_y_i,
            half_width, half_height, quad_rotation, 0.0f, 0.0f, 1.0f, 1.0f,
            1.f, 1.f - .18f * highlight, 1.f - .085f * highlight,
            0.97f * alpha);
        float icon_alpha = clamp01((progress - 0.25f) / 0.6f) * remaining;
        if (icon_alpha > 0.0f) {
            float icon_size = petal_width * YOKIPET_RADIAL_ICON_FACTOR * size_scale *
                (1.f + .05f * lift);
            float u0 = (float)items[i].icon / (float)menu->icon_cells;
            float u1 = (float)(items[i].icon + 1) / (float)menu->icon_cells;
            emit_quad(icons, &icon_count, center_x_i, center_y_i,
                icon_size * 0.5f, icon_size * 0.5f,
                yokipet_ui_radial_icon_upright(items[i].icon) ? rotation : quad_rotation,
                u0,0, u1,1, items[i].red * (1.f-.09f*highlight),
                items[i].green * (1.f-.20f*highlight),
                items[i].blue * (1.f-.09f*highlight),icon_alpha);
        }
    }
    float center_alpha = clamp01(center_highlight * 1.4f) * remaining * remaining;
    if (center_index >= 0 && center_alpha > 0.001f &&
        menu->tile && menu->labels) {
        YokiPetRadialItem center = items[center_index];
        if (center.icon == YOKIPET_UI_ICON_STOPWATCH && app->timer_bar.visible)
            center.label = app->work.order_id ? "保存工时" : "结束并清零";
        const YokiPetRadialItem *item = &center;
        float mid = center_y + radius * .435f;
        float text_width = emit_label(label,&label_count,center_x+radius*.068f,
            mid-radius*.066f,radius*.12f,item,center_alpha);
        emit_quad(badge,&badge_count,center_x,mid,
            text_width*.5f+radius*.155f,radius*.102f,0,0,0,1,1,1,1,1,.97f*center_alpha);
        float u0 = ((float)item->icon + .04f) / (float)menu->icon_cells;
        float u1 = ((float)item->icon + .96f) / (float)menu->icon_cells;
        emit_quad(icons,&icon_count,center_x-text_width*.5f-radius*.013f,mid,
            radius*.064f,radius*.064f,0,u0,.04f,u1,.96f,
            item->red,item->green,item->blue,center_alpha);
    }
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    menu->gl.blend_func_separate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA,
        GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    draw_batch(menu, RADIAL_TEXTURE, menu->shadow, shadows, shadow_count,
        pixel_width, pixel_height);
    draw_batch(menu, RADIAL_PETAL, menu->petal, petals, petal_count, pixel_width, pixel_height);
    draw_batch(menu, RADIAL_CAPTION, menu->tile,badge,badge_count,pixel_width,pixel_height);
    draw_batch(menu, RADIAL_TEXTURE, menu->icons, icons, icon_count, pixel_width, pixel_height);
    draw_batch(menu, RADIAL_TEXTURE, menu->labels, label, label_count, pixel_width, pixel_height);
    if (menu->subring) draw_subring(menu,pixel_width,pixel_height,pixel_scale,remaining);
}

void yokipet_radial_menu_draw(YokiPetApp *app, int pixel_width, int pixel_height) {
    if (!yokipet_radial_menu_active(app)) return;
    YokiPetRadialMenu *menu = app->radial;
    if (!menu->overlay) {
        draw_ring(app, pixel_width, pixel_height);
        return;
    }
    if (!SDL_GetWindowSizeInPixels(menu->overlay, &pixel_width, &pixel_height) ||
        !SDL_GL_MakeCurrent(menu->overlay, menu->overlay_context)) return;
    glViewport(0, 0, pixel_width, pixel_height);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    draw_ring(app, pixel_width, pixel_height);
    if (SDL_GL_SwapWindow(menu->overlay) &&
        (SDL_GetWindowFlags(menu->overlay) & SDL_WINDOW_HIDDEN))
        SDL_ShowWindow(menu->overlay);
    SDL_GL_MakeCurrent(app->window, app->gl_context);
}
