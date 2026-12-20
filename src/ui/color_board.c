#include "color_board_internal.h"
#include "color_picker.h"
#include "ui_font.h"
#include "ui_font_atlas.h"
#include "yokipet/path.h"
#include <SDL3/SDL_opengl.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static Uint32 board_file_event;

const char *yokipet_board_word(YokiPetColorBoard *b, const char *key) {
    char path[80];
    SDL_snprintf(path, sizeof(path), "palette.%s", key);
    return yokipet_i18n_get(b->app->i18n, path, key);
}

void yokipet_board_toast(YokiPetColorBoard *b, const char *key) {
    SDL_strlcpy(b->toast, yokipet_board_word(b, key), sizeof(b->toast));
    b->toast_until = SDL_GetTicks() + 1500;
    b->dirty = true;
}

static bool dark(const YokiPetApp *app) {
    return app->config.app.theme == YOKIPET_THEME_DARK ||
        (app->config.app.theme == YOKIPET_THEME_AUTO && SDL_GetSystemTheme() == SDL_SYSTEM_THEME_DARK);
}

static YokiPetColorBoard *ensure_board(YokiPetApp *app) {
    if (app->color_board) return app->color_board;
    YokiPetColorBoard *b = calloc(1, sizeof(*b));
    if (!b) return NULL;
    app->color_board = b;
    b->app = app;
    b->pinned = true;
    b->variant = 1;
    b->selected = -1;
    b->mx = b->my = -1;
    b->copy_text = SDL_SetClipboardText;
    b->pad.diameter = 22;
    b->pad.tool = BC_BRUSH;
    yokipet_palette_defaults(&b->book);
    if (app->i18n) {
        yokipet_palette_rename(&b->book, 1, yokipet_board_word(b, "portrait"));
        yokipet_palette_rename(&b->book, 2, yokipet_board_word(b, "garden"));
    }
    if (app->data_root[0]) {
        bool valid = yokipet_path_join(b->path, sizeof(b->path), app->data_root, "palette.json");
        b->locked = !valid || (!yokipet_path_is_missing(b->path) &&
            !yokipet_palette_load(&b->book, b->path));
        b->pad.locked = !yokipet_path_join(b->pad.path, sizeof(b->pad.path),
            app->data_root, "palette-pad.png");
    }
    b->list_page = b->book.active / BOARD_LIST_ROWS;
    b->hsb = yokipet_palette_hsb(b->book.foreground, 0);
    return b;
}

static void flush(YokiPetColorBoard *b) {
    if (!b->app->data_root[0]) return;
    bool old_error = b->save_failed;
    if (b->changed && !b->locked && yokipet_palette_save(&b->book, b->path)) b->changed = false;
    if (b->pad.changed && !b->pad.locked && !b->pad.painting) yokipet_board_pad_save(&b->pad);
    b->save_failed = (b->changed && !b->locked) ||
        (b->pad.changed && !b->pad.locked && !b->pad.painting);
    b->save_at = b->save_failed ? SDL_GetTicks() + 10000 : 0;
    if (old_error != b->save_failed) b->dirty = true;
}

void yokipet_board_dirty(YokiPetColorBoard *b, bool pad) {
    if (pad) b->pad.changed = true;
    else b->changed = true;
    b->save_at = SDL_GetTicks() + 650;
    b->dirty = true;
}

/* The native desktop sampler has already copied the text. Do not write to
   the clipboard twice or open a floating window after a direct screen pick. */
void yokipet_color_board_picked(YokiPetApp *app, const char *hex) {
    uint32_t rgb;
    if (!app || (!app->color_board && !app->data_root[0]) || !yokipet_palette_parse(hex, &rgb)) return;
    YokiPetColorBoard *b = ensure_board(app);
    if (b) {
        yokipet_board_use(b, rgb, false);
        yokipet_palette_remember(&b->book, rgb);
        if (b->visible) b->copied_until = SDL_GetTicks() + 1400;
    }
}

static SDL_HitTestResult SDLCALL hit(SDL_Window *window, const SDL_Point *pt, void *userdata) {
    (void)window;
    YokiPetColorBoard *b = userdata;
    float scale = b->ui.layout_scale;
    return !b->modal && pt->y < 52 * scale && pt->x < BOARD_DRAG_WIDTH * scale ?
        SDL_HITTEST_DRAGGABLE : SDL_HITTEST_NORMAL;
}

static void position(YokiPetColorBoard *b, const SDL_Rect *bounds) {
    int x = b->saved_x, y = b->saved_y, w, h;
    SDL_GetWindowSize(b->window, &w, &h);
    if (!b->positioned) {
        int pw = 0;
        SDL_GetWindowPosition(b->app->window, &x, &y);
        SDL_GetWindowSize(b->app->window, &pw, NULL);
        x = x + pw + w + 12 <= bounds->x + bounds->w ? x + pw + 12 : x - w - 12;
    }
    SDL_SetWindowPosition(b->window,
        SDL_max(bounds->x, SDL_min(x, bounds->x + bounds->w - w)),
        SDL_max(bounds->y, SDL_min(y, bounds->y + bounds->h - h)));
}

static void destroy_window(YokiPetColorBoard *b) {
    SDL_Window *previous = SDL_GL_GetCurrentWindow();
    SDL_GLContext context = SDL_GL_GetCurrentContext();
    if (b->gl) {
        if (b->ready && SDL_GL_MakeCurrent(b->window, b->gl)) {
            yokipet_schedule_font_reset(&b->names);
            yokipet_schedule_font_reset(&b->korean_names);
            glDeleteTextures(1, &b->wheel_texture);
            glDeleteTextures(1, &b->mixer.texture);
            glDeleteTextures(1, &b->pad_texture);
            glDeleteTextures(1, &b->image_texture);
            yokipet_ui_destroy(&b->ui);
        }
        if (context != b->gl) SDL_GL_MakeCurrent(previous, context);
        SDL_GL_DestroyContext(b->gl);
    }
    if (b->window) SDL_DestroyWindow(b->window);
    b->gl = NULL;
    b->window = NULL;
    b->wheel_texture = b->pad_texture = b->image_texture = 0;
    b->image_upload = b->image.pixels != NULL;
    b->pad.upload = b->pad.pixels != NULL;
    free(b->mixer.pixels);
    b->mixer.pixels = NULL;
    b->mixer.texture = 0;
    free(b->wheel_pixels);
    b->wheel_pixels = NULL;
    b->region_count = 0;
    b->ready = false;
}

/* Include only the active language and fallback. A multilingual atlas for
   this small panel alone can otherwise reach 16384 pixels at 200% DPI. */
static bool load_fonts(YokiPetColorBoard *b, float scale) {
    char body[YOKIPET_PATH_CAP], heading[YOKIPET_PATH_CAP];
    bool korean = b->app->config.app.language == YOKIPET_LANG_KO_KR;
    const char *font = korean ? yokipet_ui_system_korean_font(body, sizeof(body)) : NULL;
    const char *title = korean ? yokipet_ui_system_korean_heading_font(heading, sizeof(heading)) : NULL;
    if (!font) font = yokipet_ui_system_font(body, sizeof(body), true);
    if (!font) font = yokipet_ui_system_font(body, sizeof(body), false);
    if (!title) title = korean ? font : yokipet_ui_system_heading_font(heading, sizeof(heading), true);
    if (!yokipet_i18n_current_section_glyph_ranges(b->app->i18n, "palette",
            b->ranges, SDL_arraysize(b->ranges))) return false;
    float raster;
    yokipet_ui_query_window_scale(b->window, NULL, &raster);
    if (b->ready)
        return yokipet_ui_font_atlas_reload(&b->ui, font, NULL, NULL, title, NULL, NULL, b->ranges, raster);
    YokiPetError error = {0};
    bool ok = yokipet_ui_init(&b->ui, b->window, font, NULL, NULL, title, NULL, NULL,
        b->ranges, scale, raster, &error);
    if (!ok) SDL_LogWarn(SDL_LOG_CATEGORY_VIDEO, "Palette: %s", error.message);
    return ok;
}

bool yokipet_board_create_window(YokiPetApp *app, bool preview) {
    YokiPetColorBoard *b = ensure_board(app);
    if (!b || b->ready) return b && b->ready;
    b->preview = preview;
    if (preview) b->copy_text = NULL;
    SDL_Window *previous = SDL_GL_GetCurrentWindow();
    SDL_GLContext context = SDL_GL_GetCurrentContext();
    SDL_DisplayID display = app->window ? SDL_GetDisplayForWindow(app->window) : SDL_GetPrimaryDisplay();
    if (b->positioned) {
        SDL_Point at = {b->saved_x, b->saved_y};
        SDL_DisplayID saved = SDL_GetDisplayForPoint(&at);
        if (saved) display = saved;
    }
    float scale = yokipet_ui_display_layout_scale(display);
    SDL_Rect bounds = {0};
    bool fit = !preview && SDL_GetDisplayUsableBounds(display, &bounds);
    if (fit) {
        float max_scale = fminf((bounds.w - 12.f) / BOARD_WIDTH, (bounds.h - 12.f) / BOARD_HEIGHT);
        scale = fmaxf(.5f, fminf(scale, max_scale));
    }
    SDL_WindowFlags flags = SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN |
        SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_BORDERLESS;
    if (!board_file_event) board_file_event = SDL_RegisterEvents(1);
    b->window = SDL_CreateWindow(yokipet_board_word(b, "title"),
        (int)ceilf(BOARD_WIDTH * scale), (int)ceilf(BOARD_HEIGHT * scale),
        flags | (preview ? SDL_WINDOW_NOT_FOCUSABLE : b->pinned ? SDL_WINDOW_ALWAYS_ON_TOP : 0));
    if (b->window) {
        if (fit) position(b, &bounds);
        b->gl = SDL_GL_CreateContext(b->window);
    }
    if (b->gl) {
        SDL_GL_SetSwapInterval(0);
        b->ready = load_fonts(b, scale);
    }
    if (!preview && b->ready) SDL_SetWindowHitTest(b->window, hit, b);
    SDL_GL_MakeCurrent(previous, context);
    if (!b->ready) destroy_window(b);
    b->dirty = b->ready;
    b->dark = dark(app);
    b->language = app->config.app.language;
    return b->ready;
}

static void render(YokiPetColorBoard *b) {
    SDL_Window *previous = SDL_GL_GetCurrentWindow();
    SDL_GLContext context = SDL_GL_GetCurrentContext();
    if (SDL_GL_MakeCurrent(b->window, b->gl)) {
        if (b->language != b->app->config.app.language) {
            b->language = b->app->config.app.language;
            if (!load_fonts(b, b->ui.layout_scale))
                SDL_LogWarn(SDL_LOG_CATEGORY_VIDEO, "Could not refresh palette fonts");
            SDL_SetWindowTitle(b->window, yokipet_board_word(b, "title"));
        }
        b->dark = dark(b->app);
        b->dirty = false;
        yokipet_board_draw(b);
        SDL_GL_SwapWindow(b->window);
        SDL_GL_MakeCurrent(previous, context);
    }
}

static void show(YokiPetColorBoard *b) {
    b->visible = b->dirty = true;
    b->retire_at = 0;
    if (b->preview) return;
    render(b);
    SDL_ShowWindow(b->window);
    SDL_RaiseWindow(b->window);
}

void yokipet_color_board_open(YokiPetApp *app) {
    if (!app || yokipet_color_active(app) || (app->color_board && app->color_board->sampling)) return;
    if (!yokipet_board_create_window(app, false)) {
        SDL_LogWarn(SDL_LOG_CATEGORY_VIDEO, "Palette window unavailable: %s", SDL_GetError());
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,
            yokipet_i18n_get(app->i18n, "palette.title", "Palette"), SDL_GetError(), app->window);
        return;
    }
    show(app->color_board);
}

static void end_sampling(YokiPetColorBoard *b) {
    if (!b->sampling) return;
    b->sampling = false;
    yokipet_snip_destroy(b->snip);
    b->snip = NULL;
    /* On Windows a failed alpha change can leave WS_EX_LAYERED set even
       though SDL still reports full opacity. Always restore the native style. */
    SDL_SetWindowOpacity(b->window, 1.f);
}

void yokipet_board_hide(YokiPetColorBoard *b) {
    yokipet_board_motion_stop(b);
    yokipet_board_pad_end(b);
    yokipet_board_stop_edit(b);
    end_sampling(b);
    b->editing = b->visible = false;
    b->toast_until = b->copied_until = 0;
    b->modal = b->down.action = BC_NONE;
    b->mx = b->my = -1;
    if (!b->preview) {
        b->positioned = SDL_GetWindowPosition(b->window, &b->saved_x, &b->saved_y);
        SDL_HideWindow(b->window);
        b->retire_at = SDL_GetTicks() + 20000;
    }
    flush(b);
}

void yokipet_board_finish_sampling(YokiPetColorBoard *b, SDL_Surface *selection, bool failed) {
    end_sampling(b);
#ifdef _WIN32
    if (b->modal == BC_SYNC && selection) {
        if (b->preview || !yokipet_sync_pair(b->sync,selection))
            yokipet_board_toast(b,"syncInvalid");
        else yokipet_board_receive(b);
        SDL_DestroySurface(selection);
    } else
#endif
    if (selection) yokipet_board_request_image(b, NULL, selection);
    else if (failed) yokipet_board_toast(b, "snipFailed");
    show(b);
}

/* Both the single-pixel picker and the region selector need a clean desktop. */
static bool begin_sampling(YokiPetApp *app) {
    if (!app || yokipet_color_active(app)) return false;
    YokiPetColorBoard *b = app->color_board;
    if (b && (b->sampling || b->browsing)) return false;
    yokipet_color_close(app);
    if (!b || !b->visible) return true;
    yokipet_board_motion_stop(b);
    yokipet_board_pad_end(b);
    b->down.action = BC_NONE;
    b->mx = b->my = -1;
    b->sampling = true;
    if (yokipet_snip_hide(b->window)) return true;
    yokipet_board_finish_sampling(b, NULL, true);
    return false;
}

void yokipet_color_pick(YokiPetApp *app) {
    if (!begin_sampling(app)) return;
    if (!app->color_board || !app->color_board->preview) yokipet_color_pick_start(app);
}

void yokipet_board_snip(YokiPetColorBoard *b) {
    if (!b->visible || b->job || (b->modal && b->modal != BC_SYNC) ||
        !begin_sampling(b->app)) return;
    if (b->preview) return;
    b->snip = yokipet_snip_start(b->window);
    if (!b->snip) yokipet_board_finish_sampling(b, NULL, true);
}

static void SDLCALL file_picked(void *userdata, const char *const *files, int filter) {
    (void)filter;
    SDL_Event event = {0};
    event.type = board_file_event;
    event.user.windowID = (SDL_WindowID)(uintptr_t)userdata;
    event.user.data1 = files && files[0] ? SDL_strdup(files[0]) : NULL;
    if (!SDL_PushEvent(&event)) SDL_free(event.user.data1);
}

void yokipet_board_browse(YokiPetColorBoard *b) {
    if (b->browsing || b->sampling || b->job || b->preview || !board_file_event) return;
    static const SDL_DialogFileFilter types[] = {
#ifdef _WIN32
        {"Images", "png;jpg;jpeg;bmp;webp;tif;tiff;gif"}
#else
        {"Images", "png;jpg;jpeg"}
#endif
    };
    b->browsing = true;
    SDL_ShowOpenFileDialog(file_picked, (void *)(uintptr_t)SDL_GetWindowID(b->window),
        b->window, types, 1, NULL, false);
}

bool yokipet_color_board_event(YokiPetApp *app, const SDL_Event *event) {
    YokiPetColorBoard *b = app->color_board;
    if (board_file_event && event->type == board_file_event) {
        if (b && b->window && event->user.windowID == SDL_GetWindowID(b->window)) {
            b->browsing = false;
            b->dirty = true;
            if (b->visible) yokipet_board_request_image(b, event->user.data1, NULL);
        }
        SDL_free(event->user.data1);
        return true;
    }
    if (b && b->snip && yokipet_snip_event(b->snip, event)) return true;
    if (!b || !b->ready || SDL_GetWindowFromEvent(event) != b->window) return false;
    if (event->type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) yokipet_board_hide(b);
    else if (b->visible && !b->sampling) {
        if (event->type == SDL_EVENT_DROP_FILE) yokipet_board_request_image(b, event->drop.data, NULL);
        else yokipet_board_input(b, event);
    }
    return true;
}

void yokipet_color_board_update(YokiPetApp *app) {
    YokiPetColorBoard *b = app->color_board;
    if (!b) return;
    uint64_t now = SDL_GetTicks();
#ifdef _WIN32
    if (b->sync && !b->sampling && !b->field && !b->down.action && !b->sort.phase)
        yokipet_board_receive(b);
#endif
    if (b->save_at && now >= b->save_at) flush(b);
    if (b->job) yokipet_board_check_image(b);
    if (!b->visible) {
        /* Keep the last image and undo stack in RAM, but release the GPU
           context after a short grace period when the tool is closed. */
        if (b->ready && !b->browsing && b->retire_at && now >= b->retire_at) {
            destroy_window(b);
            b->retire_at = 0;
        }
        return;
    }
    if (b->sampling) {
        if (yokipet_color_active(app)) return;
        SDL_Surface *selection = NULL;
        YokiPetError error = {0};
        if (b->snip && !yokipet_snip_update(b->snip, &selection, &error)) return;
        yokipet_board_finish_sampling(b, selection, error.message[0] != 0);
    }
    yokipet_board_motion_tick(b,now);
    if (b->copied_until && now >= b->copied_until) {
        b->copied_until = 0;
        b->dirty = true;
    }
    if (b->toast_until && now >= b->toast_until) {
        b->toast_until = 0;
        b->dirty = true;
    }
    if (dark(app) != b->dark || b->language != app->config.app.language) b->dirty = true;
    if (b->dirty && !b->preview) render(b);
}

bool yokipet_color_board_focused(const YokiPetApp *app) {
    const YokiPetColorBoard *b = app ? app->color_board : NULL;
    return b && b->visible && (b->sampling || b->browsing || SDL_GetKeyboardFocus() == b->window);
}

bool yokipet_color_board_needs_frame(const YokiPetApp *app) {
    const YokiPetColorBoard *b = app ? app->color_board : NULL;
    return b && b->visible && (b->dirty || b->job || b->sampling ||
        b->sort.phase != SORT_IDLE || b->turn.kind != BC_NONE);
}

void yokipet_color_board_shutdown(YokiPetApp *app) {
    YokiPetColorBoard *b = app->color_board;
    if (!b) return;
    if (b->visible) yokipet_board_hide(b);
    else flush(b);
#ifdef _WIN32
    yokipet_sync_destroy(b->sync);
#endif
    yokipet_board_drop_image(b);
    destroy_window(b);
    yokipet_board_pad_free(&b->pad);
    free(b);
    app->color_board = NULL;
}
