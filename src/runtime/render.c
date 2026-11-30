#include "runtime.h"
#include "radial_menu.h"

#include <SDL3/SDL_opengl.h>

void yokipet_app_render_frame(YokiPetApp *app) {
    uint64_t now = SDL_GetTicksNS();
    if (app->render_retry_ns > now) return;
    if (app->resize_pending) {
        app->dirty = true;
        return;
    }
    if (!SDL_GL_MakeCurrent(app->window, app->gl_context)) {
        app->dirty = true;
        app->render_retry_ns = now + 1000000000ull;
        SDL_LogError(SDL_LOG_CATEGORY_VIDEO,
            "Main GL context could not be activated: %s", SDL_GetError());
        return;
    }
    app->render_retry_ns = 0;
    int width = 0, height = 0;
    SDL_GetWindowSizeInPixels(app->window, &width, &height);
    glViewport(0, 0, width, height);
    glEnable(GL_MULTISAMPLE);
    glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    int viewport_x = 0, viewport_y = 0, viewport_w = width, viewport_h = height;
    if (yokipet_radial_menu_content_viewport(app, &viewport_x,
        &viewport_y, &viewport_w, &viewport_h))
        glViewport(viewport_x, viewport_y, viewport_w, viewport_h);
    const YokiPetModelAdjustment *adjustment =
        yokipet_config_find_adjustment(&app->config, app->loaded_model);
    yokipet_pet_draw(app->pet, viewport_w, viewport_h,
        app->config.model.mirror, adjustment, app->pet_press, &app->timer_bar, app->timer.running);
    glViewport(0, 0, width, height);
    yokipet_radial_menu_draw(app, width, height);
    yokipet_frame_audit(app, width, height);
    yokipet_window_capture_pointer_hit(app);
    if (!yokipet_platform_present(&app->platform, width, height)) {
        app->dirty = true;
        app->render_retry_ns = now + 1000000000ull;
        SDL_LogError(SDL_LOG_CATEGORY_VIDEO,
            "Main frame presentation failed: %s", SDL_GetError());
        return;
    }
    yokipet_startup_ready(app);
    yokipet_memory_policy_frame_presented();
    app->dirty = false;
    yokipet_window_sync_click_through(app);
    yokipet_window_schedule_hit_check(app);
}

void yokipet_app_render_now(YokiPetApp *app) {
    if (app && app->window && app->config.window.visible &&
        !app->window_minimized) yokipet_app_render_frame(app);
}
