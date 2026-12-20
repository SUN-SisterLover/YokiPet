#include "color_picker.h"
#include "color_board.h"
#include "color_magnifier.h"

#ifndef __APPLE__
#include "reference_snip.h"
#include "ui_backend.h"
#include "floating_views.h"
#include "ui_catime.h"
#include "ui_font.h"
#include "ui_paint.h"
#include "yokipet/i18n.h"
#include <SDL3/SDL_opengl.h>
#include <math.h>
#include <stdlib.h>

enum { CELL = 12, CARD_WIDTH = 208, CARD_HEIGHT = 194,
    RECEIPT_HEIGHT = 66, INSET = 14 };

bool yokipet_color_sample(SDL_Surface *snapshot, SDL_Point point,
    SDL_Color *color, char hex[7]) {
    if (!snapshot || !color || !hex || point.x < 0 || point.y < 0 ||
        point.x >= snapshot->w || point.y >= snapshot->h) return false;
    if (!SDL_ReadSurfacePixel(snapshot, point.x, point.y, &color->r, &color->g,
        &color->b, &color->a)) return false;
    SDL_snprintf(hex, 7, "%02X%02X%02X", color->r, color->g, color->b);
    return true;
}

static int place_axis(int origin, int span, int cursor, int size, int gap) {
    if (span <= size) return origin;
    int end = origin + span - size;
    int pos = cursor + gap <= end ? cursor + gap : cursor - gap - size;
    return SDL_clamp(pos, origin, end);
}

SDL_Point yokipet_color_position(SDL_Rect screen, SDL_Point cursor,
    int width, int height, int gap) {
    return (SDL_Point){place_axis(screen.x, screen.w, cursor.x, width, gap),
        place_axis(screen.y, screen.h, cursor.y, height, gap)};
}

static struct nk_color screen_pixel(const void *state, int dx, int dy) {
    const YokiPetColorPicker *p = state;
    int x = SDL_clamp(p->point.x+dx,0,p->snapshot->w-1);
    int y = SDL_clamp(p->point.y+dy,0,p->snapshot->h-1);
    Uint8 r = 0, g = 0, b = 0;
    SDL_ReadSurfacePixel(p->snapshot,x,y,&r,&g,&b,NULL);
    return nk_rgb(r,g,b);
}

static void draw_hint(struct nk_context *ctx, const struct nk_user_font *font,
    float center, const char *text, bool right, YokiPetUIPalette colors) {
    struct nk_command_buffer *cv = nk_window_get_canvas(ctx);
    int len = nk_strlen(text);
    float tw = font->width(font->userdata, font->height, text, len);
    float x = floorf(center - (tw + 20)*.5f);
    yokipet_ui_paint_rounded_surface(ctx, nk_rect(x,163,13,18), 6.5f, colors.muted);
    yokipet_ui_paint_rounded_surface(ctx, nk_rect(x+1,164,11,16), 5.5f, colors.surface_glass);
    yokipet_ui_paint_rounded_surface(ctx, nk_rect(x + (right ? 7 : 2),166,4,6), 2,
        right ? colors.lavender : colors.pink_hover);
    nk_draw_text(cv, nk_rect(x + 19, 160, tw + 2, 23), text, len, font,
        nk_rgba(0,0,0,0), colors.muted);
}

void yokipet_color_draw_frame(YokiPetApp *app, YokiPetColorPicker *p) {
    yokipet_ui_paint_begin_frame(&p->ui);
    struct nk_context *ctx = &p->ui.context;
    bool receipt = p->receipt_until != 0;
    float height = (float)(receipt ? RECEIPT_HEIGHT : CARD_HEIGHT);
    bool dark = app->config.app.theme == YOKIPET_THEME_DARK ||
        (app->config.app.theme == YOKIPET_THEME_AUTO && SDL_GetSystemTheme() == SDL_SYSTEM_THEME_DARK);
    YokiPetUIPalette colors = yokipet_ui_palette(dark);
    struct nk_user_font small = *yokipet_ui_caption_font(ctx);
    small.height = 15.f;
    struct nk_color clear = nk_rgba(0,0,0,0);
    ctx->style.window.fixed_background = nk_style_item_color(clear);
    ctx->style.window.padding = nk_vec2(0,0);
    ctx->style.window.border = 0;
    struct nk_rect view = nk_rect(0,0,CARD_WIDTH,height);
    if (nk_begin(ctx, receipt ? "receipt" : "picker", view, NK_WINDOW_NO_SCROLLBAR)) {
        struct nk_command_buffer *cv = nk_window_get_canvas(ctx);
        struct nk_rect card = nk_rect(1,1,CARD_WIDTH-2,height-2);
        yokipet_ui_paint_panel(ctx,card,24,colors.surface,colors.border);
        if (!receipt) yokipet_color_grid(cv,INSET,INSET,CELL,p,screen_pixel);
        float top = receipt ? 12.f : 109.f;
        struct nk_rect swatch = nk_rect(INSET, top, 42, 42);
        yokipet_ui_paint_pill(ctx,swatch,nk_rgb(p->color.r,p->color.g,p->color.b),
            colors.border_subtle);
        char label[32];
        SDL_snprintf(label, sizeof(label), "#%s", p->hex);
        const struct nk_user_font *heading = yokipet_ui_heading_font(ctx);
        nk_draw_text(cv, nk_rect(67,top-3,129,25), label, nk_strlen(label), heading, clear, colors.text);
        SDL_snprintf(label, sizeof(label), "RGB   %u, %u, %u", p->color.r, p->color.g, p->color.b);
        const char *sub = receipt ? yokipet_i18n_get(app->i18n, "picker.copied", "Copied") : label;
        nk_draw_text(cv, nk_rect(67,top+21,131,21), sub, nk_strlen(sub),
            &small, clear, colors.muted);
        if (receipt) {
            yokipet_ui_paint_rounded_surface(ctx, nk_rect(166,21,24,24), 12, colors.selection);
            nk_stroke_line(cv,172,33,176,37,2,colors.accent);
            nk_stroke_line(cv,176,37,184,29,2,colors.accent);
        } else if (p->copy_failed) {
            const char *error = yokipet_i18n_get(app->i18n, "picker.failed", "Copy failed. Retry.");
            nk_draw_text(cv, nk_rect(14,160,180,24), error, nk_strlen(error), &small, clear, colors.danger);
        } else {
            draw_hint(ctx, &small, 55, yokipet_i18n_get(app->i18n,"picker.copy","Copy"), false, colors);
            draw_hint(ctx, &small, 153, yokipet_i18n_get(app->i18n,"picker.cancel","Cancel"), true, colors);
        }
    }
    nk_end(ctx);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0,0,0,0);
    glClear(GL_COLOR_BUFFER_BIT);
    yokipet_ui_render(&p->ui);
}

static void release_screen(YokiPetColorPicker *p) {
    if (p->cursor) {
        if (SDL_GetCursor() == p->cursor) SDL_SetCursor(SDL_GetDefaultCursor());
        SDL_DestroyCursor(p->cursor);
        p->cursor = NULL;
    }
    if (p->overlay) SDL_DestroyWindow(p->overlay);
    p->overlay = NULL;
    SDL_DestroySurface(p->snapshot);
    p->snapshot = NULL;
}

bool yokipet_color_active(const YokiPetApp *app) {
    return app->color_picker && app->color_picker->overlay;
}

void yokipet_color_close(YokiPetApp *app) {
    YokiPetColorPicker *p = app->color_picker;
    if (!p) return;
    app->color_picker = NULL;
    release_screen(p);
    if (p->gl) {
        SDL_GL_MakeCurrent(p->panel, p->gl);
        if (p->ready) yokipet_ui_destroy(&p->ui);
        SDL_GL_DestroyContext(p->gl);
    }
    if (p->panel) SDL_DestroyWindow(p->panel);
    free(p);
    SDL_GL_MakeCurrent(app->window, app->gl_context);
    app->dirty = true;
}

/* The overlay displays the original, unmodified pixels. Moving the loupe only
 * redraws its small non-activating window, not the entire virtual desktop. */
static bool show_desktop(YokiPetColorPicker *p) {
    SDL_Surface *frame = SDL_GetWindowSurface(p->overlay);
    if (!frame) return false;
    return SDL_BlitSurfaceScaled(p->snapshot, NULL, frame, NULL, SDL_SCALEMODE_NEAREST) &&
        SDL_UpdateWindowSurface(p->overlay);
}

static bool render_panel(YokiPetApp *app, YokiPetColorPicker *p) {
    SDL_Point cursor = {p->bounds.x + p->point.x, p->bounds.y + p->point.y};
    SDL_DisplayID display = SDL_GetDisplayForPoint(&cursor);
    SDL_Rect area;
    if (!display || !SDL_GetDisplayBounds(display, &area)) area = p->bounds;
    float scale = yokipet_ui_display_layout_scale(display);
    int width = (int)ceilf(CARD_WIDTH * scale);
    int height = (int)ceilf((p->receipt_until ? RECEIPT_HEIGHT : CARD_HEIGHT) * scale);
    SDL_Point pos = yokipet_color_position(area, cursor, width, height, (int)ceilf(22 * scale));
    int w, h;
    if (!SDL_GetWindowSize(p->panel, &w, &h)) return false;
    if ((w != width || h != height) && !SDL_SetWindowSize(p->panel, width, height)) return false;
    int x, y;
    if ((!SDL_GetWindowPosition(p->panel, &x, &y) || x != pos.x || y != pos.y) &&
        !SDL_SetWindowPosition(p->panel, pos.x, pos.y)) return false;
    if (!SDL_GL_MakeCurrent(p->panel, p->gl)) return false;
    p->ui.layout_scale = scale;
    yokipet_color_draw_frame(app, p);
    bool ok = SDL_GL_SwapWindow(p->panel);
    SDL_GL_MakeCurrent(app->window, app->gl_context);
    if (ok && (SDL_GetWindowFlags(p->panel) & SDL_WINDOW_HIDDEN)) {
        ok = SDL_ShowWindow(p->panel);
        if (p->overlay) yokipet_platform_stack_below(p->overlay, p->panel);
    }
    return ok;
}

static bool open_windows(YokiPetApp *app, YokiPetColorPicker *p) {
    SDL_SetSurfaceBlendMode(p->snapshot, SDL_BLENDMODE_NONE);
    float x, y;
    SDL_GetGlobalMouseState(&x, &y);
    p->point.x = SDL_clamp((int)x - p->bounds.x, 0, p->snapshot->w - 1);
    p->point.y = SDL_clamp((int)y - p->bounds.y, 0, p->snapshot->h - 1);
    SDL_WindowFlags flags = SDL_WINDOW_BORDERLESS | SDL_WINDOW_ALWAYS_ON_TOP |
        SDL_WINDOW_UTILITY | SDL_WINDOW_HIDDEN;
    p->overlay = SDL_CreateWindow("YokiPet - Color picker", p->bounds.w, p->bounds.h, flags);
    if (!p->overlay || !SDL_SetWindowPosition(p->overlay, p->bounds.x, p->bounds.y)) return false;
    flags |= SDL_WINDOW_OPENGL | SDL_WINDOW_NOT_FOCUSABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    p->panel = SDL_CreateWindow("YokiPet - Color", CARD_WIDTH, CARD_HEIGHT, flags | SDL_WINDOW_TRANSPARENT);
    if (!p->panel) p->panel = SDL_CreateWindow("YokiPet - Color", CARD_WIDTH, CARD_HEIGHT, flags);
    if (!p->panel) return false;
    p->gl = SDL_GL_CreateContext(p->panel);
    if (!p->gl) return false;
    SDL_GL_SetSwapInterval(0);
    char path[YOKIPET_PATH_CAP];
    const char *font = yokipet_ui_system_font(path, sizeof(path), true);
    static nk_rune ranges[512];
    if (!ranges[0]) yokipet_i18n_section_glyph_ranges(app->i18n, "picker", ranges, SDL_arraysize(ranges));
    float scale = yokipet_ui_display_layout_scale(SDL_GetDisplayForWindow(app->window));
    YokiPetError error = {0};
    p->ready = yokipet_ui_init(&p->ui, p->panel, font, NULL, NULL, NULL, NULL, NULL,
        ranges, scale, SDL_max(1.5f, scale), &error);
    SDL_GL_MakeCurrent(app->window, app->gl_context);
    if (!p->ready) return SDL_SetError("%s", error.message);
    yokipet_platform_reference_passthrough(p->panel, true);
    if (!show_desktop(p) || !SDL_ShowWindow(p->overlay)) return false;
    SDL_GL_MakeCurrent(app->window, app->gl_context);
    SDL_RaiseWindow(p->overlay);
    p->cursor = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_CROSSHAIR);
    if (p->cursor) SDL_SetCursor(p->cursor);
    p->dirty = true;
    return true;
}

bool yokipet_color_begin(YokiPetApp *app, SDL_Surface *snapshot, SDL_Rect bounds,
    bool (SDLCALL *copy_text)(const char *)) {
    if (!snapshot) return false;
    if (!app || !copy_text || bounds.w != snapshot->w || bounds.h != snapshot->h) {
        SDL_DestroySurface(snapshot);
        return SDL_SetError("Invalid screen capture");
    }
    yokipet_color_close(app);
    YokiPetColorPicker *p = calloc(1, sizeof(*p));
    if (!p) {
        SDL_DestroySurface(snapshot);
        return SDL_OutOfMemory();
    }
    app->color_picker = p;
    p->bounds = bounds;
    p->snapshot = snapshot;
    p->copy_text = copy_text;
    if (open_windows(app, p)) return true;
    SDL_LogWarn(SDL_LOG_CATEGORY_VIDEO, "Color picker: %s", SDL_GetError());
    yokipet_color_close(app);
    return false;
}

void yokipet_color_pick_start(YokiPetApp *app) {
    SDL_Rect bounds = {0};
    SDL_Surface *snapshot = yokipet_grab_desktop(app->window, &bounds);
    if (!yokipet_color_begin(app, snapshot, bounds, SDL_SetClipboardText)) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "YokiPet",
            yokipet_i18n_get(app->i18n, "picker.unavailable", "Cannot capture the screen."), app->window);
    }
}

bool yokipet_color_event(YokiPetApp *app, const SDL_Event *event) {
    YokiPetColorPicker *p = app->color_picker;
    if (!p) return false;
    SDL_Window *window = SDL_GetWindowFromEvent(event);
    if (window == p->panel) {
        if (event->type == SDL_EVENT_WINDOW_EXPOSED) p->dirty = true;
        return true;
    }
    if (!p->overlay) return false;
    if (event->type == SDL_EVENT_DISPLAY_REMOVED || event->type == SDL_EVENT_DISPLAY_ADDED ||
        event->type == SDL_EVENT_DISPLAY_CURRENT_MODE_CHANGED) p->cancelled = true;
    if (window != p->overlay) return false;
    if (p->accepted || p->cancelled) return true;
    switch (event->type) {
    case SDL_EVENT_WINDOW_FOCUS_LOST:
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        p->cancelled = true;
        break;
    case SDL_EVENT_WINDOW_EXPOSED:
        p->redraw_desktop = true;
        break;
    case SDL_EVENT_KEY_DOWN: {
        SDL_Keycode key = event->key.key;
        if (key == SDLK_ESCAPE) p->cancelled = true;
        else if (key == SDLK_RETURN || key == SDLK_KP_ENTER) p->accepted = true;
        else if (key == SDLK_LEFT || key == SDLK_RIGHT || key == SDLK_UP || key == SDLK_DOWN) {
            int dx = (key == SDLK_RIGHT) - (key == SDLK_LEFT);
            int dy = (key == SDLK_DOWN) - (key == SDLK_UP);
            p->point.x = SDL_clamp(p->point.x + dx, 0, p->snapshot->w - 1);
            p->point.y = SDL_clamp(p->point.y + dy, 0, p->snapshot->h - 1);
            SDL_WarpMouseInWindow(p->overlay, (float)p->point.x, (float)p->point.y);
            p->dirty = true;
        }
        break;
    }
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (event->button.button == SDL_BUTTON_RIGHT) p->cancelled = true;
        if (event->button.button == SDL_BUTTON_LEFT) p->pressed = true;
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (event->button.button == SDL_BUTTON_LEFT && p->pressed) p->accepted = true;
        p->pressed = false;
        break;
    default: break;
    }
    if (event->type == SDL_EVENT_MOUSE_MOTION || event->type == SDL_EVENT_MOUSE_BUTTON_UP ||
        event->type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
        bool motion = event->type == SDL_EVENT_MOUSE_MOTION;
        float x = motion ? event->motion.x : event->button.x;
        float y = motion ? event->motion.y : event->button.y;
        int w, h;
        if (SDL_GetWindowSize(p->overlay, &w, &h) && w > 0 && h > 0) {
            /* Multiplying two floats can round down a pixel on wide desktops. */
            int pixel_x = SDL_clamp((int)((double)x * p->snapshot->w / w), 0, p->snapshot->w - 1);
            int pixel_y = SDL_clamp((int)((double)y * p->snapshot->h / h), 0, p->snapshot->h - 1);
            if (p->point.x != pixel_x || p->point.y != pixel_y) {
                p->point = (SDL_Point){pixel_x, pixel_y};
                p->dirty = true;
            }
        }
    }
    return true;
}

void yokipet_color_update(YokiPetApp *app) {
    YokiPetColorPicker *p = app->color_picker;
    if (!p) return;
    if (p->cancelled || (p->receipt_until && SDL_GetTicks() >= p->receipt_until)) {
        yokipet_color_close(app);
        return;
    }
    if (p->overlay && p->redraw_desktop) {
        p->redraw_desktop = false;
        if (!show_desktop(p)) { yokipet_color_close(app); return; }
        SDL_GL_MakeCurrent(app->window, app->gl_context);
    }
    if (!p->dirty && !p->accepted) return;
    p->dirty = false;
    if (p->snapshot && !yokipet_color_sample(p->snapshot, p->point, &p->color, p->hex)) {
        yokipet_color_close(app);
        return;
    }
    if (p->accepted) {
        p->accepted = false;
        /* Photoshop's hexadecimal input already provides the # prefix. */
        p->copy_failed = !p->copy_text(p->hex);
        if (!p->copy_failed) {
            yokipet_color_board_picked(app, p->hex);
            release_screen(p);
            p->receipt_until = SDL_GetTicks() + 900;
        }
    }
    if (!render_panel(app, p)) yokipet_color_close(app);
}
#endif
