#include "quick_reference.h"
#include "reference_snip.h"
#include "ui_backend.h"
#include "ui_catime.h"
#include "ui_font.h"
#include "ui_icons.h"
#include "yokipet/i18n.h"
#include "yokipet/image.h"
#include <math.h>
#include <limits.h>
#include <stdlib.h>

/* The pet, wheel and reference windows share texture objects, but own their UI contexts. */
typedef struct YokiPetReference {
    struct YokiPetReference *next;
    YokiPetApp *app;
    SDL_Window *window;
    SDL_GLContext gl;
    YokiPetUIBackend ui;
    GLuint picture, pending_picture;
    int pending_width, pending_height;
    SDL_Keycode prompt_key;
    YokiPetSnip *snip;
    bool scissors_pressed;
    int width, height, opacity, rank;
    struct nk_user_font small_font;
    float angle, rotation_start, rotation_pointer;
    struct nk_vec2 rotation_offset;
    Uint64 rotation_tick;
    bool flip_x, flip_y, rotating, rotation_drag;
    float zoom, pan_x, pan_y;
    struct nk_rect view;
    bool ready, dirty, input, locked, panning, browsing, opacity_open, sliding;
    bool watching_resize, rendering;
} YokiPetReference;

static Uint32 file_event;
static bool SDLCALL redraw_on_resize(void *userdata, SDL_Event *event);

enum { REF_FLIP_X, REF_FLIP_Y, REF_ROTATE, REF_PIN, REF_RANK, REF_PASS, REF_OPACITY, REF_FILE, REF_SNIP, REF_MINIMIZE, REF_MAXIMIZE, REF_CLOSE, REF_TOOLS };
enum { TOOL_SIZE = 22, TOOL_INSET = 6, RANK_EXTRA = 28, SLIDER_WIDTH = 136, SLIDER_HEIGHT = 23 };

static struct nk_rect tool_bounds(float width, int tool) {
    float left = width - TOOL_INSET - (REF_TOOLS - tool) * TOOL_SIZE;
    if (tool <= REF_RANK) left -= RANK_EXTRA;
    return nk_rect(left, TOOL_INSET, (float)(TOOL_SIZE + (tool == REF_RANK ? RANK_EXTRA : 0)), TOOL_SIZE);
}

static struct nk_rect opacity_bounds(float width) {
    struct nk_rect button = tool_bounds(width, REF_OPACITY);
    float left = SDL_clamp(button.x + (button.w - SLIDER_WIDTH) * .5f,
        (float)TOOL_INSET, width - SLIDER_WIDTH - TOOL_INSET);
    return nk_rect(left, button.y + button.h + 4, SLIDER_WIDTH, SLIDER_HEIGHT);
}

static void set_opacity(YokiPetReference *r, int opacity) {
    if (opacity != r->opacity && SDL_SetWindowOpacity(r->window, opacity / 100.f))
        r->opacity = opacity;
}

static void slide_opacity(YokiPetReference *r, float pointer_x) {
    struct nk_rect panel = opacity_bounds(r->view.w);
    float fraction = SDL_clamp((pointer_x - panel.x - 9) / (panel.w - 51), 0.f, 1.f);
    int opacity = 20 + (int)lroundf(80 * fraction);
    set_opacity(r, opacity);
}

static SDL_HitTestResult SDLCALL reference_hit(SDL_Window *window, const SDL_Point *pt, void *userdata) {
    YokiPetReference *r = userdata;
    int width, height;
    SDL_GetWindowSize(window, &width, &height);
    float scale = r->ui.layout_scale;
    if (!(SDL_GetWindowFlags(window) & SDL_WINDOW_MAXIMIZED)) {
        SDL_HitTestResult edge = yokipet_ui_resize_hit(pt, width, height, (int)ceilf(4 * scale));
        if (edge != SDL_HITTEST_NORMAL) return edge;
    }
    if (pt->y < (TOOL_SIZE + TOOL_INSET) * scale &&
        pt->x < tool_bounds(width / scale, REF_FLIP_X).x * scale)
        return SDL_HITTEST_DRAGGABLE;
    return SDL_HITTEST_NORMAL;
}

static const char *word(YokiPetApp *app, const char *key, const char *fallback) {
    return yokipet_i18n_get(app->i18n, key, fallback);
}

static void report(YokiPetReference *r, const char *message) {
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "YokiPet", message, r ? r->window : NULL);
}

static void finish_replacement(YokiPetReference *r, bool accept) {
    if (accept) {
        if (r->picture) glDeleteTextures(1, &r->picture);
        r->picture = r->pending_picture;
        r->width = r->pending_width;
        r->height = r->pending_height;
        r->angle = 0;
        r->flip_x = r->flip_y = false;
        r->zoom = 1;
        r->pan_x = r->pan_y = 0;
    } else glDeleteTextures(1, &r->pending_picture);
    r->pending_picture = 0;
    r->prompt_key = 0;
    r->dirty = r->app->dirty = true;
}

static void replace_picture(YokiPetReference *r, const char *path, SDL_Surface *selection) {
    YokiPetError error = {0};
    int w, h;
    yokipet_gl_clear_errors();
    GLuint picture = selection ? yokipet_image_surface_thumbnail(selection, 4096, 4096, &w, &h, &error) :
        yokipet_image_texture_thumbnail(path, 4096, 4096, &w, &h, &error);
    GLenum upload_error = glGetError();
    if (picture && upload_error != GL_NO_ERROR) {
        glDeleteTextures(1, &picture);
        yokipet_error_set(&error, YOKIPET_ERROR_PLATFORM, "Image upload failed (0x%x)", (unsigned)upload_error);
        picture = 0;
    }
    if (!picture) { report(r,error.message[0] ? error.message : SDL_GetError()); return; }
    r->pending_picture = picture;
    r->pending_width = w;
    r->pending_height = h;
    if (!r->picture) finish_replacement(r, true);
    else {
        r->opacity_open = false;
        r->panning = r->scissors_pressed = false;
        if (r->sliding || r->rotating) SDL_CaptureMouse(false);
        r->sliding = r->rotating = false;
        r->dirty = true;
    }
}

static void destroy_reference(YokiPetReference *r) {
    yokipet_snip_destroy(r->snip);
    if (r->watching_resize) SDL_RemoveEventWatch(redraw_on_resize, r);
    if (r->gl) {
        SDL_GL_MakeCurrent(r->window,r->gl);
        if (r->picture) glDeleteTextures(1,&r->picture);
        if (r->pending_picture) glDeleteTextures(1, &r->pending_picture);
        if (r->ready) yokipet_ui_destroy(&r->ui);
        SDL_GL_DestroyContext(r->gl);
    }
    if (r->window) SDL_DestroyWindow(r->window);
    free(r);
}

static int ref_count(YokiPetApp *app) {
    int n = 0;
    for (YokiPetReference *r=app->references; r; r=r->next) ++n;
    return n;
}

static YokiPetReference *reference_at_rank(YokiPetApp *app, int rank) {
    for (YokiPetReference *r = app->references; r; r = r->next)
        if (r->rank == rank) return r;
    return NULL;
}

static int first_free_rank(YokiPetApp *app) {
    int rank = 1;
    while (rank < INT_MAX && reference_at_rank(app, rank)) ++rank;
    return rank;
}

static void stack_references(YokiPetApp *app) {
    int previous_rank = 0;
    SDL_Window *above = NULL;
    for (;;) {
        YokiPetReference *next = NULL;
        for (YokiPetReference *r = app->references; r; r = r->next) {
            if (r->rank <= previous_rank || (next && r->rank >= next->rank)) continue;
            if (SDL_GetWindowFlags(r->window) & (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED)) continue;
            next = r;
        }
        if (!next) break;
        if (above) yokipet_platform_stack_below(next->window, above);
        above = next->window;
        previous_rank = next->rank;
    }
}

static void set_rank(YokiPetReference *r, int rank) {
    if (rank == r->rank) return;
    if (rank > 0) {
        YokiPetReference *other = reference_at_rank(r->app, rank);
        if (other) {
            other->rank = r->rank;
            other->dirty = true;
        }
    }
    r->rank = rank;
    r->dirty = r->app->dirty = true;
    stack_references(r->app);
}

void yokipet_reference_open(YokiPetApp *app, const char *path) {
    YokiPetReference *r = calloc(1,sizeof(*r));
    if (!r) return;
    r->app = app;
    SDL_Window *previous = SDL_GL_GetCurrentWindow();
    SDL_GLContext context = SDL_GL_GetCurrentContext();
    float scale = yokipet_ui_display_layout_scale(SDL_GetDisplayForWindow(app->window));
    if (!file_event) file_event = SDL_RegisterEvents(1);
    r->window = SDL_CreateWindow(word(app,"reference.title","Quick reference"),
        (int)(365*scale),(int)(300*scale), SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE |
        SDL_WINDOW_BORDERLESS | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN);
    if (r->window && SDL_GL_MakeCurrent(app->window,app->gl_context) &&
        SDL_GL_SetAttribute(SDL_GL_SHARE_WITH_CURRENT_CONTEXT,1)) {
        r->gl = SDL_GL_CreateContext(r->window);
        SDL_GL_SetAttribute(SDL_GL_SHARE_WITH_CURRENT_CONTEXT,0);
    }
    if (r->gl) {
        SDL_GL_SetSwapInterval(0);
        char font_path[YOKIPET_PATH_CAP];
        const char *font = yokipet_ui_system_font(font_path,sizeof(font_path),true);
        static nk_rune ranges[1024];
        if (!ranges[0]) yokipet_i18n_section_glyph_ranges(app->i18n,"reference",ranges,SDL_arraysize(ranges));
        float raster;
        yokipet_ui_query_window_scale(r->window,NULL,&raster);
        YokiPetError error = {0};
        r->ready = yokipet_ui_init(&r->ui,r->window,font,NULL,NULL,NULL,NULL,NULL,ranges,scale,raster,&error);
    }
    if (r->ready) {
        int x,y,w,h; SDL_Rect bounds;
        SDL_GetWindowPosition(app->window,&x,&y);
        SDL_GetWindowSize(app->window,&w,NULL);
        int pet_right = x+w;
        SDL_GetWindowSize(r->window,&w,&h);
        if (SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(app->window),&bounds)) {
            int offset = (ref_count(app)%6)*20;
            int left = pet_right+w+12 <= bounds.x+bounds.w ? pet_right+12 : x-w-12;
            SDL_SetWindowPosition(r->window,SDL_max(bounds.x,SDL_min(left+offset,bounds.x+bounds.w-w)),
                SDL_max(bounds.y+32,SDL_min(y+offset,bounds.y+bounds.h-h)));
        }
        SDL_SetWindowHitTest(r->window, reference_hit, r);
        SDL_SetWindowMinimumSize(r->window,(int)(330*scale),(int)(175*scale));
        r->dirty = true;
        r->small_font = *yokipet_ui_caption_font(&r->ui.context);
        r->small_font.height = 13.0f;
        r->opacity = 100;
        r->zoom = 1;
        if (path) replace_picture(r,path,NULL);
        YokiPetReference **tail = &app->references;
        while (*tail) tail = &(*tail)->next;
        *tail = r;
        r->watching_resize = SDL_AddEventWatch(redraw_on_resize, r);
        SDL_ShowWindow(r->window);
        SDL_RaiseWindow(r->window);
        stack_references(app);
    } else {
        report(NULL,SDL_GetError());
        destroy_reference(r);
    }
    if (previous) SDL_GL_MakeCurrent(previous,context);
    app->dirty = true;
}

static YokiPetRingEntry ref_entry(YokiPetApp *app,int index) {
    YokiPetReference *r = app->references;
    while (r && index-- > 0) r = r->next;
    if (!r) return (YokiPetRingEntry){0};
    return (YokiPetRingEntry){SDL_GetWindowID(r->window),r->picture,r->width,r->height,
        r->locked, r->flip_x, r->flip_y, r->angle};
}

static void activate(YokiPetApp *app,unsigned id) {
    if (!id) { yokipet_reference_open(app,NULL); return; }
    for (YokiPetReference *r=app->references; r; r=r->next) {
        if (SDL_GetWindowID(r->window)!=id) continue;
        if (r->locked && yokipet_platform_reference_passthrough(r->window,false)) r->locked = false;
        if (SDL_GetWindowFlags(r->window) & SDL_WINDOW_MINIMIZED) {
            SDL_RestoreWindow(r->window);
        }
        SDL_RaiseWindow(r->window);
        stack_references(app);
        r->dirty = true;
        return;
    }
}

const YokiPetSubring yokipet_reference_ring = {ref_count,ref_entry,activate};

/* SDL may complete a picker after its original window closes, on another thread. */
static void SDLCALL picked(void *userdata,const char *const *files,int filter) {
    (void)filter;
    SDL_Event e = {0};
    e.type = file_event;
    e.user.windowID = (SDL_WindowID)(uintptr_t)userdata;
    e.user.data1 = files && files[0] ? SDL_strdup(files[0]) : NULL;
    if (!SDL_PushEvent(&e)) SDL_free(e.user.data1);
}

static void browse(YokiPetReference *r) {
    if (r->browsing || !file_event) return;
    static const SDL_DialogFileFilter images[] = {{"Images","png;jpg;jpeg;webp;bmp"}};
    r->browsing = true;
    SDL_ShowOpenFileDialog(picked,(void *)(uintptr_t)SDL_GetWindowID(r->window),r->window,images,1,NULL,false);
}

static float base_fit(const YokiPetReference *r) {
    return SDL_min(r->view.w / r->width, r->view.h / r->height);
}

static struct nk_vec2 rotated_size(const YokiPetReference *r) {
    float c = fabsf(cosf(r->angle)), s = fabsf(sinf(r->angle));
    return nk_vec2(c * r->width + s * r->height, s * r->width + c * r->height);
}

static void constrain_pan(YokiPetReference *r) {
    struct nk_vec2 size = rotated_size(r);
    float scale = base_fit(r) * r->zoom;
    float limit_x = SDL_max(0.f, (size.x * scale - r->view.w) * .5f);
    float limit_y = SDL_max(0.f, (size.y * scale - r->view.h) * .5f);
    r->pan_x = SDL_clamp(r->pan_x, -limit_x, limit_x);
    r->pan_y = SDL_clamp(r->pan_y, -limit_y, limit_y);
}

static void rotate_about_view_center(YokiPetReference *r, float angle) {
    /* The image center may have been panned away from the window center.
     * Rotate that offset along with the pixels, from the start of the gesture. */
    float delta = angle - r->rotation_start;
    float c = cosf(delta), s = sinf(delta);
    r->pan_x = c * r->rotation_offset.x - s * r->rotation_offset.y;
    r->pan_y = s * r->rotation_offset.x + c * r->rotation_offset.y;
    r->angle = remainderf(angle, 6.2831853f);
}

static void draw_picture(void *list, short x, short y, unsigned short w,
    unsigned short h, nk_handle data) {
    YokiPetReference *r = data.ptr;
    float fit = base_fit(r) * r->zoom;
    yokipet_ui_image_quad(list, (int)r->picture, x + w*.5f + r->pan_x, y + h*.5f + r->pan_y,
        r->width * fit, (r->flip_y ? -r->height : r->height) * fit, r->angle,
        r->flip_x ? 1.f : 0.f, r->flip_x ? 0.f : 1.f, nk_rgb(255,255,255));
}

static void draw_empty(YokiPetApp *app, struct nk_context *ctx, struct nk_rect view) {
    struct nk_command_buffer *canvas = nk_window_get_canvas(ctx);
    const struct nk_user_font *font = ctx->style.font;
    const char *hint = word(app, "pages.preference.schedule.imagesDrop", "Click / drop");
    float width = font->width(font->userdata, font->height, hint, nk_strlen(hint));
    float cx = view.w * .5f, cy = view.h * .5f;
    struct nk_color blue = nk_rgb(78, 157, 234);
    struct nk_rect icon = nk_rect(cx - 21, cy - 34, 42, 42);
    if (app->radial && app->radial->icons) {
        struct nk_image image = nk_subimage_id((int)app->radial->icons,
            (nk_ushort)app->radial->icon_cells, 1, nk_recti(YOKIPET_UI_ICON_UPLOAD, 0, 1, 1));
        nk_draw_image(canvas, icon, &image, blue);
    } else {
        yokipet_ui_fallback_icon(canvas, YOKIPET_UI_ICON_UPLOAD, icon, blue);
    }
    nk_draw_text(canvas, nk_rect(cx - width * .5f, cy + 17, width + 2, font->height),
        hint, nk_strlen(hint), font, nk_rgba(0, 0, 0, 0), blue);
}

static void toolbar(YokiPetReference *r, float width) {
    struct nk_context *ctx = &r->ui.context;
    struct nk_command_buffer *canvas = nk_window_get_canvas(ctx);
    struct nk_rect strip = tool_bounds(width, REF_FLIP_X);
    strip.w = TOOL_SIZE * REF_TOOLS + RANK_EXTRA;
    nk_fill_rect(canvas, strip, 8, nk_rgba(247, 248, 250, 230));
    for (int i = 0; i < REF_TOOLS; ++i) {
        struct nk_rect bounds = tool_bounds(width, i);
        bool hover = nk_input_is_mouse_hovering_rect(&ctx->input, bounds);
        struct nk_color ink = nk_rgb(75, 83, 95);
        if (hover) {
            nk_fill_rect(canvas, bounds, 7, i == REF_CLOSE ? nk_rgb(252, 218, 224) : nk_rgb(220, 230, 240));
            if (i == REF_CLOSE) ink = nk_rgb(159, 43, 65);
        }
        bool active = (i == REF_PIN || i == REF_RANK) ? r->rank > 0 :
            (i == REF_PASS && r->locked) || (i == REF_OPACITY && r->opacity_open) ||
            (i == REF_FLIP_X && r->flip_x) || (i == REF_FLIP_Y && r->flip_y) || (i == REF_ROTATE && r->rotating);
        if (active) {
            nk_fill_rect(canvas, bounds, 6, nk_rgb(232, 223, 249));
            ink = nk_rgb(105, 65, 157);
        }
        if (i <= REF_ROTATE && !r->picture) ink = nk_rgb(162, 168, 177);
        float x = bounds.x + bounds.w * .5f, y = bounds.y + bounds.h * .5f;
        if (i == REF_PIN || i == REF_PASS || i == REF_FILE) {
            int symbol = i == REF_PIN ? YOKIPET_UI_ICON_PIN :
                (i == REF_PASS ? YOKIPET_UI_ICON_PASSTHROUGH : YOKIPET_UI_ICON_FOLDER);
            YokiPetRadialMenu *wheel = r->app->radial;
            if (wheel && wheel->icons) {
                struct nk_image icon = nk_subimage_id((int)wheel->icons, (nk_ushort)wheel->icon_cells,
                    1, nk_recti(symbol, 0, 1, 1));
                nk_draw_image(canvas, nk_rect(x-8, y-8, 16, 16), &icon, ink);
            }
        } else if (i == REF_RANK) {
            struct nk_color muted = nk_rgb(164, 161, 169);
            struct nk_color minus = r->rank > 1 ? ink : muted;
            struct nk_color plus = r->rank && r->rank < INT_MAX ? ink : muted;
            nk_stroke_line(canvas, bounds.x+4, y, bounds.x+11, y, 1.3f, minus);
            nk_stroke_line(canvas, bounds.x+bounds.w-11, y, bounds.x+bounds.w-4, y, 1.3f, plus);
            nk_stroke_line(canvas, bounds.x+bounds.w-7.5f, y-3.5f, bounds.x+bounds.w-7.5f, y+3.5f, 1.3f, plus);
            char number[16];
            SDL_snprintf(number, sizeof(number), "%d", r->rank);
            const char *label = r->rank ? number : "-";
            const struct nk_user_font *font = &r->small_font;
            float tw = font->width(font->userdata, font->height, label, nk_strlen(label));
            nk_draw_text(canvas, nk_rect(x-tw*.5f, y-font->height*.5f, tw+1, font->height),
                label, nk_strlen(label), font, nk_rgba(0,0,0,0), ink);
        } else if (i == REF_FLIP_X) {
            nk_stroke_line(canvas, x, y-7, x, y+7, 1, ink);
            nk_fill_triangle(canvas, x-6,y+5, x-2,y+5, x-2,y-4, ink);
            nk_stroke_triangle(canvas, x+6,y+5, x+2,y+5, x+2,y-4, 1, ink);
        } else if (i == REF_FLIP_Y) {
            nk_stroke_line(canvas, x-7, y, x+7, y, 1, ink);
            nk_fill_triangle(canvas, x-5,y-6, x-5,y-2, x+4,y-2, ink);
            nk_stroke_triangle(canvas, x-5,y+6, x-5,y+2, x+4,y+2, 1, ink);
        } else if (i == REF_ROTATE) {
            float arc[26];
            for (int j = 0; j < 13; ++j) {
                float angle = .62f + j * .40f;
                arc[2*j] = x + 5.7f*cosf(angle);
                arc[2*j+1] = y + 5.7f*sinf(angle);
            }
            nk_stroke_polyline(canvas, arc, 13, 1.5f, ink);
            nk_fill_triangle(canvas, x+1, y-3, x+6, y-2, x+6, y-7, ink);
        } else if (i == REF_SNIP) {
            nk_stroke_circle(canvas, nk_rect(x-7, y-6, 5, 5), 1.4f, ink);
            nk_stroke_circle(canvas, nk_rect(x-7, y+1, 5, 5), 1.4f, ink);
            nk_stroke_line(canvas, x-3, y-2, x+6, y+5, 1.5f, ink);
            nk_stroke_line(canvas, x-3, y+2, x+6, y-5, 1.5f, ink);
        } else if (i == REF_OPACITY) {
            nk_stroke_circle(canvas, nk_rect(x-6, y-6, 12, 12), 1.5f, ink);
            nk_fill_arc(canvas, x, y, 5.5f, 1.5708f, 4.7124f, ink);
        } else if (i == REF_MINIMIZE) {
            nk_stroke_line(canvas, x - 5, y + 3, x + 5, y + 3, 1.5f, ink);
        } else if (i == REF_MAXIMIZE) {
            if (SDL_GetWindowFlags(r->window) & SDL_WINDOW_MAXIMIZED) {
                nk_stroke_rect(canvas, nk_rect(x - 2, y - 5, 8, 8), 1, 1.3f, ink);
                nk_fill_rect(canvas, nk_rect(x - 5, y - 2, 8, 8), 1, nk_rgb(242, 245, 248));
                nk_stroke_rect(canvas, nk_rect(x - 5, y - 2, 8, 8), 1, 1.3f, ink);
            } else nk_stroke_rect(canvas, nk_rect(x - 5, y - 5, 10, 10), 1, 1.4f, ink);
        } else {
            nk_stroke_line(canvas, x - 4, y - 4, x + 4, y + 4, 1.5f, ink);
            nk_stroke_line(canvas, x + 4, y - 4, x - 4, y + 4, 1.5f, ink);
        }
    }
}

static void draw_opacity(YokiPetReference *r, float width) {
    struct nk_command_buffer *canvas = nk_window_get_canvas(&r->ui.context);
    struct nk_rect panel = opacity_bounds(width);
    float y = panel.y + panel.h * .5f;
    float start = panel.x + 9, end = panel.x + panel.w - 42;
    float knob = start + (end - start) * (r->opacity - 20) / 80.f;
    struct nk_color accent = nk_rgb(112, 81, 163);
    nk_fill_rect(canvas, panel, 8, nk_rgba(247, 248, 250, 245));
    nk_stroke_line(canvas, start, y, end, y, 2, nk_rgb(204, 204, 215));
    nk_stroke_line(canvas, start, y, knob, y, 2, accent);
    nk_fill_circle(canvas, nk_rect(knob-4, y-4, 8, 8), accent);
    char percent[12];
    SDL_snprintf(percent, sizeof(percent), "%d%%", r->opacity);
    const struct nk_user_font *font = &r->small_font;
    nk_draw_text(canvas, nk_rect(end+7, y-font->height*.5f, 35, font->height),
        percent, nk_strlen(percent), font, nk_rgba(0,0,0,0), nk_rgb(75,83,95));
}

static void draw_replacement_prompt(YokiPetReference *r) {
    struct nk_context *ctx = &r->ui.context;
    struct nk_command_buffer *canvas = nk_window_get_canvas(ctx);
    const struct nk_user_font *font = &r->small_font;
    const char *title = word(r->app, "reference.replacePrompt", "Replace the current reference image?");
    const char *labels[] = {word(r->app, "reference.cancel", "Cancel"), word(r->app, "reference.replace", "Replace")};
    float text_width = font->width(font->userdata, font->height, title, nk_strlen(title));
    float width = SDL_clamp(text_width + 28, 168.f, r->view.w - 2 * TOOL_INSET);
    struct nk_rect card = nk_rect(r->view.w - TOOL_INSET - width, TOOL_INSET + TOOL_SIZE + 5, width, 67);
    struct nk_rect shadow = card;
    shadow.y += 2;
    nk_fill_rect(canvas, shadow, 10, nk_rgba(48, 52, 64, 35));
    nk_fill_rect(canvas, card, 10, nk_rgb(247, 248, 250));
    nk_stroke_rect(canvas, card, 10, 1, nk_rgb(214, 218, 226));
    nk_draw_text(canvas, nk_rect(card.x + 12, card.y + 9, width - 24, font->height + 2),
        title, nk_strlen(title), font, nk_rgba(0,0,0,0), nk_rgb(65, 72, 85));

    nk_style_push_font(ctx, font);
    nk_layout_space_begin(ctx, NK_STATIC, r->view.h, 2);
    float button_width = (width - 26) * .5f;
    bool chosen = r->prompt_key != 0;
    bool accept = chosen && r->prompt_key != SDLK_ESCAPE;
    for (int i = 0; i < 2; ++i) {
        struct nk_style_button style = ctx->style.button;
        style.rounding = 7;
        style.border = 0;
        style.normal = nk_style_item_color(i ? nk_rgb(232, 223, 249) : nk_rgb(232, 235, 240));
        style.hover = nk_style_item_color(i ? nk_rgb(220, 204, 244) : nk_rgb(220, 230, 240));
        style.active = style.hover;
        style.text_normal = style.text_hover = style.text_active = i ? nk_rgb(99, 62, 149) : nk_rgb(75, 83, 95);
        nk_layout_space_push(ctx, nk_rect(card.x + 10 + i * (button_width + 6), card.y + 32, button_width, 25));
        if (nk_button_label_styled(ctx, &style, labels[i])) {
            chosen = true;
            accept = i == 1;
        }
    }
    nk_layout_space_end(ctx);
    nk_style_pop_font(ctx);
    if (chosen) finish_replacement(r, accept);
}

static void paint(YokiPetApp *app, YokiPetReference *r) {
    struct nk_context *ctx = &r->ui.context;
    float w, h;
    yokipet_ui_logical_size(&r->ui, &w, &h);
    bool dark = app->config.app.theme == YOKIPET_THEME_DARK ||
        (app->config.app.theme == YOKIPET_THEME_AUTO && SDL_GetSystemTheme() == SDL_SYSTEM_THEME_DARK);
    yokipet_ui_apply_theme(ctx, dark);
    ctx->style.window.padding = ctx->style.window.spacing = nk_vec2(0, 0);
    ctx->style.window.border = 0;
    ctx->style.window.fixed_background = nk_style_item_color(nk_rgb(231, 233, 236));
    ctx->style.button.padding = nk_vec2(2, 2);
    if (r->view.w != w || r->view.h != h) {
        r->view = nk_rect(0, 0, w, h);
        if (r->picture) constrain_pan(r);
    }
    if (nk_begin(ctx, "reference", r->view, NK_WINDOW_NO_SCROLLBAR)) {
        if (r->picture) nk_push_custom(nk_window_get_canvas(ctx), r->view, draw_picture, nk_handle_ptr(r));
        else draw_empty(app, ctx, r->view);
        toolbar(r, w);
        if (r->pending_picture) draw_replacement_prompt(r);
        else if (r->opacity_open) draw_opacity(r, w);
    }
    nk_end(ctx);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(.906f, .914f, .925f, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    yokipet_ui_render(&r->ui);
    SDL_GL_SwapWindow(r->window);
}

static void render_reference(YokiPetReference *r) {
    if (r->rendering) return;
    SDL_Window *previous = SDL_GL_GetCurrentWindow();
    SDL_GLContext context = SDL_GL_GetCurrentContext();
    r->rendering = true;
    if (SDL_GL_MakeCurrent(r->window, r->gl)) {
        if (!r->input) yokipet_ui_input_begin(&r->ui);
        yokipet_ui_input_end(&r->ui);
        r->input = r->dirty = false;
        paint(r->app, r);
        SDL_GL_MakeCurrent(previous, context);
    }
    r->rendering = false;
}

/* The Windows sizing loop dispatches native messages while SDL_PollEvent
 * is blocked. Draw once the drawable has its new size, inside that loop. */
static bool SDLCALL redraw_on_resize(void *userdata, SDL_Event *event) {
    YokiPetReference *r = userdata;
    if (event->type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED && SDL_IsMainThread() &&
        event->window.windowID == SDL_GetWindowID(r->window) &&
        event->window.data1 > 0 && event->window.data2 > 0) {
        render_reference(r);
    }
    return true;
}

bool yokipet_reference_animating(const YokiPetApp *app) {
    for (YokiPetReference *r = app->references; r; r = r->next)
        if (r->rotating && !r->rotation_drag) return true;
    return false;
}

void yokipet_reference_render(YokiPetApp *app) {
    for (YokiPetReference *r = app->references; r; r = r->next) {
        if (r->snip) {
            YokiPetError error = {0};
            SDL_Surface *selection = NULL;
            if (!yokipet_snip_update(r->snip, &selection, &error)) continue;
            yokipet_snip_destroy(r->snip);
            r->snip = NULL;
            SDL_RaiseWindow(r->window);
            stack_references(app);
            if (selection && SDL_GL_MakeCurrent(r->window, r->gl)) {
                replace_picture(r, NULL, selection);
                SDL_GL_MakeCurrent(app->window, app->gl_context);
            }
            SDL_DestroySurface(selection);
            if (error.message[0]) report(r, error.message);
            r->dirty = app->dirty = true;
        }
        if (r->rotating && !r->rotation_drag) {
            Uint64 now = SDL_GetTicksNS();
            float elapsed = (float)(now - r->rotation_tick) / 1.e9f;
            rotate_about_view_center(r, r->angle + elapsed * 1.05f);
            r->rotation_tick = now;
            r->dirty = true;
        }
        if (r->dirty) render_reference(r);
    }
}

static void start_snip(YokiPetReference *r) {
    r->snip = yokipet_snip_start(r->window);
    if (!r->snip) report(r, SDL_GetError());
}

static void reference_action(YokiPetReference *r, YokiPetReferenceAction action) {
    if (!r->picture) return;
    switch (action) {
    case YOKIPET_REF_ZOOM_IN: case YOKIPET_REF_ZOOM_OUT:
        r->zoom = SDL_clamp(r->zoom + (action == YOKIPET_REF_ZOOM_IN ? .05f : -.05f), .1f, 16.f);
        constrain_pan(r);
        break;
    case YOKIPET_REF_ROTATE:
        r->rotation_start = r->angle;
        r->rotation_offset = nk_vec2(r->pan_x, r->pan_y);
        rotate_about_view_center(r, r->angle + 0.26179939f); /* 15 degrees */
        break;
    case YOKIPET_REF_FLIP_X: case YOKIPET_REF_FLIP_Y:
        if (action == YOKIPET_REF_FLIP_X) r->flip_x = !r->flip_x;
        else r->flip_y = !r->flip_y;
        r->angle = -r->angle;
        break;
    default: break;
    }
}

static void reference_key(YokiPetReference *r, const SDL_KeyboardEvent *event) {
    if (r->locked || r->snip || r->browsing || r->rotating || r->sliding || r->panning) return;
    char chord[YOKIPET_SHORTCUT_CAP];
    if (!yokipet_ui_shortcut_name(event, true, chord)) return;
    for (int i = 0; i < YOKIPET_REF_ACTION_COUNT; ++i) {
        if (SDL_strcasecmp(r->app->config.shortcuts.reference[i], chord) != 0) continue;
        if (event->repeat && (i == YOKIPET_REF_FLIP_X || i == YOKIPET_REF_FLIP_Y)) return;
        reference_action(r, (YokiPetReferenceAction)i);
        return;
    }
}

bool yokipet_reference_event(YokiPetApp *app,const SDL_Event *e) {
    bool dialog = file_event && e->type==file_event;
    SDL_Window *target = dialog ? SDL_GetWindowFromID(e->user.windowID) : SDL_GetWindowFromEvent(e);
    YokiPetReference **slot = &app->references;
    for (YokiPetReference *item = app->references; item; item = item->next) {
        if (item->snip && yokipet_snip_event(item->snip, e)) return true;
    }
    while (*slot && (*slot)->window!=target) slot=&(*slot)->next;
    YokiPetReference *r = *slot;
    if (!r) {
        if (dialog) SDL_free(e->user.data1);
        return dialog;
    }
    if (dialog || e->type==SDL_EVENT_DROP_FILE) {
        const char *path = dialog ? e->user.data1 : e->drop.data;
        if (dialog) r->browsing=false;
        if (!r->locked && !r->snip && !r->pending_picture && path && SDL_GL_MakeCurrent(r->window,r->gl)) {
            replace_picture(r,path,NULL);
            SDL_GL_MakeCurrent(app->window,app->gl_context);
            app->dirty=true;
        }
        if (dialog) SDL_free(e->user.data1);
        return true;
    }
    if (e->type==SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
        set_rank(r, 0);
        *slot=r->next;
        destroy_reference(r);
        SDL_GL_MakeCurrent(app->window,app->gl_context);
        app->dirty=true;
        return true;
    }
    if (r->rank && (e->type == SDL_EVENT_WINDOW_FOCUS_GAINED || e->type == SDL_EVENT_WINDOW_RESTORED))
        stack_references(app);
    if (!r->input) { yokipet_ui_input_begin(&r->ui); r->input=true; }
    yokipet_ui_event(&r->ui,e);
    r->dirty=true;
    if (r->pending_picture) {
        if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat &&
            (e->key.key == SDLK_ESCAPE || e->key.key == SDLK_RETURN || e->key.key == SDLK_KP_ENTER))
            r->prompt_key = e->key.key;
        /* The frame controls stay accessible while the image choice is pending. */
        struct nk_rect minimize = tool_bounds(r->view.w, REF_MINIMIZE);
        if (e->type != SDL_EVENT_MOUSE_BUTTON_DOWN || e->button.x / r->ui.layout_scale < minimize.x ||
            e->button.y / r->ui.layout_scale < minimize.y ||
            e->button.y / r->ui.layout_scale >= minimize.y + minimize.h) return true;
    }
    if (e->type == SDL_EVENT_KEY_DOWN) {
        reference_key(r, &e->key);
        return true;
    }
    if (e->type==SDL_EVENT_MOUSE_BUTTON_DOWN && e->button.button==SDL_BUTTON_LEFT) {
        struct nk_vec2 at = nk_vec2(e->button.x/r->ui.layout_scale,e->button.y/r->ui.layout_scale);
        for (int i = 0; i < REF_TOOLS; ++i) {
            struct nk_rect bounds = tool_bounds(r->view.w, i);
            if (!NK_INBOX(at.x, at.y, bounds.x, bounds.y, bounds.w, bounds.h)) continue;
            if (i == REF_PIN) {
                if (SDL_SetWindowAlwaysOnTop(r->window, !r->rank))
                    set_rank(r, r->rank ? 0 : first_free_rank(app));
            } else if (i == REF_RANK) {
                if (at.x < bounds.x + 16 && r->rank > 1) set_rank(r, r->rank - 1);
                if (at.x > bounds.x + bounds.w - 16 && r->rank > 0 && r->rank < INT_MAX)
                    set_rank(r, r->rank + 1);
            } else if (i == REF_PASS) {
                if (yokipet_platform_reference_passthrough(r->window, true)) {
                    r->locked = true;
                    r->opacity_open = false;
                    app->dirty = true;
                } else report(r, word(app, "reference.unsupported", "Click-through is unavailable on this display."));
            } else if (i == REF_OPACITY) r->opacity_open = !r->opacity_open;
            else if (i == REF_FILE) browse(r);
            else if (i == REF_SNIP) r->scissors_pressed = true;
            else if (i == REF_FLIP_X || i == REF_FLIP_Y) {
                reference_action(r, i == REF_FLIP_X ? YOKIPET_REF_FLIP_X : YOKIPET_REF_FLIP_Y);
            } else if (i == REF_ROTATE) {
                if (r->picture) {
                    r->rotating = true;
                    r->rotation_drag = false;
                    r->rotation_start = r->angle;
                    r->rotation_offset = nk_vec2(r->pan_x, r->pan_y);
                    r->rotation_pointer = at.x;
                    r->rotation_tick = SDL_GetTicksNS();
                    SDL_CaptureMouse(true);
                }
            }
            else if (i == REF_MINIMIZE) SDL_MinimizeWindow(r->window);
            else if (i == REF_MAXIMIZE) {
                if (SDL_GetWindowFlags(r->window) & SDL_WINDOW_MAXIMIZED) SDL_RestoreWindow(r->window);
                else SDL_MaximizeWindow(r->window);
            } else {
                SDL_Event close = {0};
                close.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
                close.window.windowID = SDL_GetWindowID(r->window);
                SDL_PushEvent(&close);
            }
            return true;
        }
        struct nk_rect slider = opacity_bounds(r->view.w);
        if (r->opacity_open && NK_INBOX(at.x, at.y, slider.x, slider.y, slider.w, slider.h)) {
            if (at.x <= slider.x + slider.w - 36) {
                r->sliding = true;
                SDL_CaptureMouse(true);
                slide_opacity(r, at.x);
            }
            return true;
        }
        if (at.x>=r->view.x && at.x<r->view.x+r->view.w && at.y>=r->view.y && at.y<r->view.y+r->view.h) {
            if (!r->picture) browse(r);
            else if (e->button.clicks == 2) {
                struct nk_vec2 size = rotated_size(r);
                r->zoom = SDL_min(r->view.w / size.x, r->view.h / size.y) / base_fit(r);
                r->pan_x = r->pan_y = 0;
            }
            else r->panning=true;
        }
    } else if (e->type==SDL_EVENT_MOUSE_WHEEL && r->picture && !r->sliding &&
        !(r->opacity_open && nk_input_is_mouse_hovering_rect(&r->ui.context.input, opacity_bounds(r->view.w))) &&
        nk_input_is_mouse_hovering_rect(&r->ui.context.input,r->view)) {
        float steps = e->wheel.direction==SDL_MOUSEWHEEL_FLIPPED ? -e->wheel.y : e->wheel.y;
        r->zoom=SDL_clamp(r->zoom*powf(1.15f,steps),.1f,16.f);
        constrain_pan(r);
    } else if (e->type == SDL_EVENT_MOUSE_MOTION && r->sliding) {
        slide_opacity(r, e->motion.x / r->ui.layout_scale);
    } else if (e->type == SDL_EVENT_MOUSE_MOTION && r->rotating) {
        float distance = e->motion.x / r->ui.layout_scale - r->rotation_pointer;
        if (fabsf(distance) > 3) r->rotation_drag = true;
        if (r->rotation_drag) rotate_about_view_center(r, r->rotation_start + distance * .015f);
    } else if (e->type==SDL_EVENT_MOUSE_MOTION && r->panning) {
        r->pan_x+=e->motion.xrel/r->ui.layout_scale; r->pan_y+=e->motion.yrel/r->ui.layout_scale;
        constrain_pan(r);
    } else if ((e->type == SDL_EVENT_MOUSE_BUTTON_UP && e->button.button == SDL_BUTTON_LEFT) ||
        e->type == SDL_EVENT_WINDOW_FOCUS_LOST) {
        if (r->scissors_pressed && e->type == SDL_EVENT_MOUSE_BUTTON_UP && !r->browsing && !r->snip && !r->locked) {
            struct nk_rect button = tool_bounds(r->view.w, REF_SNIP);
            float x = e->button.x / r->ui.layout_scale, y = e->button.y / r->ui.layout_scale;
            if (NK_INBOX(x, y, button.x, button.y, button.w, button.h)) {
                start_snip(r);
            }
        }
        r->scissors_pressed = false;
        r->panning = false;
        if (r->rotating || r->sliding) SDL_CaptureMouse(false);
        r->sliding = false;
        r->rotating = false;
    }
    return true;
}

void yokipet_reference_shutdown(YokiPetApp *app) {
    while (app->references) {
        YokiPetReference *r=app->references;
        app->references=r->next;
        destroy_reference(r);
    }
    if (app->window && app->gl_context) SDL_GL_MakeCurrent(app->window,app->gl_context);
}
