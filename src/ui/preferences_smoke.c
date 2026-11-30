#include "preferences_state.h"
#include "ui_paint_cache.h"
#include "yokipet/file.h"
#include "yokipet/path.h"

#include <SDL3/SDL_opengl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void send_key(YokiPetPreferences *value, Uint32 type, bool down) {
    SDL_Event event;
    SDL_zero(event);
    event.type = type;
    event.key.windowID = SDL_GetWindowID(value->window);
    event.key.down = down;
    event.key.scancode = SDL_SCANCODE_B;
    event.key.key = SDLK_B;
    event.key.mod = SDL_KMOD_CTRL | SDL_KMOD_SHIFT;
    yokipet_preferences_event(value, &event);
}

void yokipet_preferences_shortcut_smoke(YokiPetPreferences *value) {
    if (!value || !value->window || !value->app->smoke_preference_shortcut ||
        !value->shortcut_recording ||
        value->ui.context.input.mouse.buttons[NK_BUTTON_LEFT].down) return;
    value->app->smoke_preference_shortcut = false;
    send_key(value, SDL_EVENT_KEY_DOWN, true);
    send_key(value, SDL_EVENT_KEY_UP, false);
}

static float font_height(const struct nk_user_font *font) {
    return font ? font->height : 0.0f;
}

static void write_window_handle(YokiPetPreferences *value) {    if (!value->app->smoke_preferences) return;
    uintptr_t native = 0;
#ifdef _WIN32
    native = (uintptr_t)SDL_GetPointerProperty(
        SDL_GetWindowProperties(value->window),
        SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
#endif
    char path[YOKIPET_PATH_CAP];
    if (!yokipet_path_join(path, sizeof(path), value->app->data_root,
        "preferences-window.txt")) return;
    FILE *file = yokipet_file_open(path, "wb");
    if (!file) return;
    fprintf(file, "handle=%llu window_id=%u page=%d recording=%d shortcut_smoke=%d\n",
        (unsigned long long)native, (unsigned)SDL_GetWindowID(value->window),
        value->page, value->shortcut_recording,
        value->app->smoke_preference_shortcut);
    fclose(file);
}

static bool save_frame_bmp(YokiPetPreferences *value, const char *name) {
    int width = 0, height = 0;
    SDL_GetWindowSizeInPixels(value->window, &width, &height);
    if (width < 2 || height < 2) return false;
    size_t pitch = (size_t)width * 4, bytes = pitch * (size_t)height;
    unsigned char *pixels = malloc(bytes);
    if (!pixels) return false;
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    unsigned char *row = malloc(pitch);
    if (!row) {
        free(pixels);
        return false;
    }
    for (int y = 0; y < height / 2; ++y) {
        unsigned char *top = pixels + (size_t)y * pitch;
        unsigned char *bottom = pixels + (size_t)(height - 1 - y) * pitch;
        memcpy(row, top, pitch);
        memcpy(top, bottom, pitch);
        memcpy(bottom, row, pitch);
    }
    char path[YOKIPET_PATH_CAP];
    bool saved = false;
    if (yokipet_path_join(path, sizeof(path), value->app->data_root, name)) {
        SDL_Surface *surface = SDL_CreateSurfaceFrom(width, height,
            SDL_PIXELFORMAT_RGBA32, pixels, (int)pitch);
        if (surface) {
            saved = SDL_SaveBMP(surface, path);
            SDL_DestroySurface(surface);
        }
    }
    free(row);
    free(pixels);
    return saved;
}

void yokipet_preferences_smoke_frame(YokiPetPreferences *value) {
    if (!value) return;
    write_window_handle(value);
    if (!value->app->smoke) return;
    uint64_t now = SDL_GetTicksNS();
    if (!value->smoke_started_ns) value->smoke_started_ns = now;
    bool dialog = yokipet_schedule_dialog_active(&value->schedule);
    bool pending = dialog ? !value->dialog_captured : !value->frame_captured;
    if (pending && now - value->smoke_started_ns >= 700000000ull) {
        if (dialog)
            value->dialog_captured = save_frame_bmp(value,
                "preferences-dialog.bmp");
        else
            value->frame_captured = save_frame_bmp(value,
                "preferences-frame.bmp");
        pending = dialog ? !value->dialog_captured : !value->frame_captured;
    }
    if (pending) value->render_dirty = true;
    bool valid = yokipet_ui_frame_valid(&value->ui);
    if (!value->frame_checked) {
        value->frame_checked = true;
        if (!valid) value->app->exit_code = 1;
    }
    int window_width = 0, window_height = 0;
    int pixel_width = 0, pixel_height = 0;
    float logical_width = 0.0f, logical_height = 0.0f;
    SDL_GetWindowSize(value->window, &window_width, &window_height);
    SDL_GetWindowSizeInPixels(value->window, &pixel_width, &pixel_height);
    yokipet_ui_logical_size(&value->ui, &logical_width, &logical_height);
    unsigned char corners[4][4] = {{0}};
    if (pixel_width > 0 && pixel_height > 0) {
        const int points[4][2] = {{0, 0}, {pixel_width - 1, 0},
            {0, pixel_height - 1}, {pixel_width - 1, pixel_height - 1}};
        for (int i = 0; i < 4; ++i) glReadPixels(points[i][0], points[i][1],
            1, 1, GL_RGBA, GL_UNSIGNED_BYTE, corners[i]);
    }
    unsigned corner_alpha = 0;
    for (int i = 0; i < 4; ++i)
        if (corners[i][3] > corner_alpha) corner_alpha = corners[i][3];
    char path[YOKIPET_PATH_CAP];
    yokipet_path_join(path, sizeof(path), value->app->data_root,
        "ui-frame.txt");
    FILE *file = yokipet_file_open(path, "wb");
    if (!file) return;
    size_t paint_count = 0;
    size_t paint_bytes = yokipet_ui_paint_cache_usage(&value->ui,
        &paint_count);
    fprintf(file, "valid=%d page=%d convert=%d vertices=%zu elements=%zu "
        "commands=%u draw_elements=%u gl_error=%u alpha_vertices=%u "
        "max_alpha=%u font_path=%d font_file=%d custom_font=%d font_probe=%d "
        "layout_scale=%.3f raster_scale=%.3f window=%dx%d pixels=%dx%d "
        "logical=%.2fx%.2f atlas=%dx%d transparent=%d corner_alpha=%u "
        "resize_cached=%u resize_failures=%u resize_layout=%u "
        "fonts=%.1f,%.1f,%.1f,%.1f,%.1f "
        "paint_textures=%zu paint_bytes=%zu\n",
        valid, value->page, value->ui.last_convert_result,
        value->ui.last_vertex_bytes, value->ui.last_element_bytes,
        value->ui.last_draw_commands, value->ui.last_draw_elements,
        (unsigned)value->ui.last_gl_error, value->ui.nonzero_alpha_vertices,
        value->ui.max_alpha, value->ui.font_path_found,
        value->ui.font_file_loaded, value->ui.custom_font_loaded,
        value->ui.font_probe_loaded, value->ui.layout_scale,
        value->ui.raster_scale, window_width, window_height,
        pixel_width, pixel_height, logical_width, logical_height,
        value->ui.font_atlas_width, value->ui.font_atlas_height,
        value->transparent_window, corner_alpha,
        value->ui.resize_cache_presentations, value->ui.resize_cache_failures,
        value->live_resize_layout_frames,
        font_height(value->ui.caption_font), font_height(value->ui.body_font),
        font_height(value->ui.label_font), font_height(value->ui.heading_font),
        font_height(value->ui.hero_font), paint_count, paint_bytes);
    fclose(file);
}
