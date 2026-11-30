#include "runtime.h"
#include "radial_menu.h"
#include "yokipet/preferences.h"

#include <SDL3/SDL_opengl.h>

bool yokipet_window_visible_at_pointer(YokiPetApp *app, float x, float y) {
    int width, height, pixel_width, pixel_height;
    if (!SDL_GetWindowSize(app->window, &width, &height) ||
        !SDL_GetWindowSizeInPixels(app->window, &pixel_width, &pixel_height) ||
        width <= 0 || height <= 0 || pixel_width <= 0 || pixel_height <= 0) return false;
    int pixel_x = SDL_clamp((int)(x * pixel_width / width), 0, pixel_width - 1);
    int pixel_y = pixel_height - 1 -
        SDL_clamp((int)(y * pixel_height / height), 0, pixel_height - 1);
    uint8_t presented_alpha = 0;
    if (yokipet_platform_frame_alpha(&app->platform, pixel_width, pixel_height,
        pixel_x, pixel_y, &presented_alpha)) return presented_alpha > 8;
    SDL_Window *previous_window = SDL_GL_GetCurrentWindow();
    SDL_GLContext previous_context = SDL_GL_GetCurrentContext();
    if (!SDL_GL_MakeCurrent(app->window, app->gl_context)) return false;
    GLint previous_buffer;
    GLubyte pixel[4] = {0};
    glGetIntegerv(GL_READ_BUFFER, &previous_buffer);
    glReadBuffer(GL_FRONT);
    glReadPixels(pixel_x, pixel_y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    if (pixel[3] <= 8) {
        glReadBuffer(GL_BACK);
        glReadPixels(pixel_x, pixel_y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    }
    glReadBuffer((GLenum)previous_buffer);
    if (previous_window && previous_context)
        SDL_GL_MakeCurrent(previous_window, previous_context);
    return pixel[3] > 8;
}

void yokipet_window_capture_pointer_hit(YokiPetApp *app) {
    if (!app || !app->window || !app->pointer_known ||
        yokipet_radial_menu_active(app) || app->config.window.pass_through ||
        app->hover_hidden || app->left_mouse_down || app->right_mouse_down) return;
    float local_x, local_y;
    bool inside = yokipet_platform_pointer_local(&app->platform,
        app->pointer_x, app->pointer_y, &local_x, &local_y);
    app->pointer_transparent = inside &&
        !yokipet_window_visible_at_pointer(app, local_x, local_y);
    app->pointer_hit_dirty = false;
    app->pointer_hit_deadline_ns = 0;
}

void yokipet_window_mark_hit_dirty(YokiPetApp *app) {
    if (!app) return;
    app->pointer_hit_dirty = true;
    app->pointer_hit_deadline_ns = 0;
}

void yokipet_window_set_visible(YokiPetApp *app, bool visible) {
    if (!app || !app->window) return;
    app->config.window.visible = visible;
    if (!visible) {
        yokipet_platform_set_visible(&app->platform, false);
        return;
    }
    if (SDL_GetWindowFlags(app->window) & SDL_WINDOW_MINIMIZED)
        SDL_RestoreWindow(app->window);
    app->window_minimized = false;
    app->hover_hidden = false;
    yokipet_app_reset_pointer_tracking(app);
    yokipet_platform_set_opacity(&app->platform,
        app->config.window.opacity_percent / 100.0f);
    if (app->config.window.keep_in_screen) yokipet_window_clamp_to_display(app);
    else yokipet_window_recover_to_display(app);
    yokipet_platform_set_visible(&app->platform, true);
    yokipet_window_mark_hit_dirty(app);
    app->dirty = true;
}

void yokipet_window_raise_when_due(YokiPetApp *app, uint64_t now) {
    if (!app || !app->startup_raise_due_ns || now < app->startup_raise_due_ns) return;
    app->startup_raise_due_ns = 0;
    yokipet_window_set_visible(app, true);
    yokipet_platform_raise_window(app->window);
}

void yokipet_window_schedule_pointer_hit(YokiPetApp *app) {
    if (!app || yokipet_radial_menu_active(app)) return;
    uint64_t deadline = SDL_GetTicksNS() + 8000000ull;
    if (!app->pointer_hit_dirty) {
        app->pointer_hit_dirty = true;
        app->pointer_hit_deadline_ns = deadline;
    } else if (app->pointer_hit_deadline_ns &&
        app->pointer_hit_deadline_ns > deadline) {
        app->pointer_hit_deadline_ns = deadline;
    }
}

void yokipet_window_schedule_hit_check(YokiPetApp *app) {
    if (!app || yokipet_radial_menu_active(app) ||
        app->pointer_hit_dirty || !app->pointer_known) return;
    app->pointer_hit_dirty = true;
    app->pointer_hit_deadline_ns = SDL_GetTicksNS() + 100000000ull;
}

void yokipet_window_sync_click_through(YokiPetApp *app) {
    if (!app || !app->window) return;
    if (yokipet_radial_menu_active(app)) {
        if (!app->click_through_valid || app->click_through_applied ||
            app->click_through_forced_applied) {
            yokipet_platform_set_click_through(&app->platform, false, false);
            app->click_through_applied = false;
            app->click_through_forced_applied = false;
            app->click_through_valid = true;
        }
        app->pointer_hit_dirty = false;
        app->pointer_hit_deadline_ns = 0;
        return;
    }
    bool forced = app->config.window.pass_through || app->hover_hidden;
    if (!forced && !yokipet_platform_dynamic_hit_supported()) {
        app->pointer_transparent = false;
        app->pointer_hit_dirty = false;
    }
    if (!forced && (app->left_mouse_down || app->right_mouse_down)) return;
    if (!forced && app->config.window.visible && app->pointer_known &&
        app->pointer_hit_dirty &&
        (!app->pointer_hit_deadline_ns || SDL_GetTicksNS() >= app->pointer_hit_deadline_ns)) {
        float local_x, local_y;
        bool inside = yokipet_platform_pointer_local(&app->platform,
            app->pointer_x, app->pointer_y, &local_x, &local_y);
        app->pointer_transparent = inside && !yokipet_window_visible_at_pointer(app,
            local_x, local_y);
        app->pointer_hit_dirty = false;
        app->pointer_hit_deadline_ns = 0;
    }
    bool pointer_transparent = !forced && app->pointer_known && app->pointer_transparent;
    bool forced_changed = !app->click_through_valid ||
        app->click_through_forced_applied != forced;
    if (app->click_through_valid && !forced_changed &&
        app->click_through_applied == pointer_transparent) return;
    yokipet_platform_set_click_through(&app->platform, forced, pointer_transparent);
    app->click_through_applied = pointer_transparent;
    app->click_through_forced_applied = forced;
    app->click_through_valid = true;
    if (forced_changed) app->dirty = true;
}

void yokipet_window_apply_pending_resize(YokiPetApp *app) {
    if (!app || !app->resize_pending) return;
    if (yokipet_radial_menu_expanded(app)) {
        app->resize_pending = false;
        return;
    }
    app->resize_pending = false;
    app->dirty = true;
    yokipet_window_mark_hit_dirty(app);
}
