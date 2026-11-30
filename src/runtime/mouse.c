#include "runtime.h"
#include "radial_menu.h"
#include "yokipet/file.h"
#include "yokipet/path.h"

#include <SDL3/SDL.h>
#include <stdio.h>

static void audit_mouse(YokiPetApp *app, double x, double y) {
    if (!app->smoke_input_audit) return;
    char path[YOKIPET_PATH_CAP];
    yokipet_path_join(path, sizeof(path), app->data_root, "input-audit.txt");
    FILE *file = yokipet_file_open(path, "ab");
    if (file) {
        fprintf(file, "mouse x=%.2f y=%.2f\n", x, y);
        fclose(file);
    }
}

void yokipet_app_reset_pointer_tracking(YokiPetApp *app) {
    if (!app) return;
    app->pointer_known = false;
    app->dirty = true;
    yokipet_window_mark_hit_dirty(app);
}

void yokipet_app_track_hover(YokiPetApp *app, double x, double y) {
    int window_x, window_y, width, height;
    SDL_GetWindowPosition(app->window, &window_x, &window_y);
    SDL_GetWindowSize(app->window, &width, &height);
    bool inside = x >= window_x && x <= window_x + width &&
        y >= window_y && y <= window_y + height;
    app->pointer_known = true;
    app->pointer_x = x;
    app->pointer_y = y;
    yokipet_window_schedule_pointer_hit(app);
    if (inside == app->hover_inside) return;
    app->hover_inside = inside;
    app->hover_deadline_ns = inside ? SDL_GetTicksNS() +
        (uint64_t)(app->config.window.hide_delay_seconds * 1000000000.0) : 0;
    if (!inside && app->hover_hidden) {
        yokipet_platform_set_opacity(&app->platform,
            app->config.window.opacity_percent / 100.0f);
        app->hover_hidden = false;
        yokipet_window_sync_click_through(app);
    }
}

void yokipet_app_update_hover(YokiPetApp *app, uint64_t now) {
    if (yokipet_radial_menu_active(app)) return;
    if (!app->config.window.hide_on_hover || !app->hover_inside || app->hover_hidden ||
        !app->hover_deadline_ns || now < app->hover_deadline_ns) return;
    yokipet_platform_set_opacity(&app->platform, 0.0f);
    app->hover_hidden = true;
    yokipet_window_sync_click_through(app);
}

static bool reconcile_button(YokiPetApp *app, bool *current, bool pressed) {
    if (*current == pressed) return false;
    *current = pressed;
    if (!pressed) yokipet_window_mark_hit_dirty(app);
    app->dirty = true;
    return true;
}

void yokipet_app_apply_mouse(YokiPetApp *app) {
    if (!app) return;
    double target_x, target_y;
    bool received = yokipet_input_take_mouse(&app->input, &target_x, &target_y);
    float global_x = 0.0f, global_y = 0.0f;
    SDL_MouseButtonFlags buttons = SDL_GetGlobalMouseState(&global_x, &global_y);
    reconcile_button(app, &app->left_mouse_down, (buttons & SDL_BUTTON_LMASK) != 0);
    reconcile_button(app, &app->right_mouse_down, (buttons & SDL_BUTTON_RMASK) != 0);
    bool side_down = (buttons & (SDL_BUTTON_X1MASK | SDL_BUTTON_X2MASK)) != 0;
    if (app->side_mouse_down != side_down) {
        app->side_mouse_down = side_down;
        app->dirty = true;
    }
    if (!received || target_x != global_x || target_y != global_y) {
        target_x = global_x;
        target_y = global_y;
    }
    bool moved = !app->pointer_known || app->pointer_x != target_x ||
        app->pointer_y != target_y;
    if (moved) {
        audit_mouse(app, target_x, target_y);
        yokipet_app_track_hover(app, target_x, target_y);
        if (app->click_through_applied && !app->left_mouse_down &&
            !app->right_mouse_down) yokipet_window_capture_pointer_hit(app);
    }
    yokipet_window_sync_click_through(app);
    app->mouse_last_ns = SDL_GetTicksNS();
}
