#include "runtime.h"
#include "../ui/timer_mode.h"
#include "radial_menu.h"
#include "window_menu.h"
#include "yokipet/preferences.h"
#include "yokipet/image.h"
#include "yokipet/path.h"

#include <SDL3/SDL_opengl.h>
#include <stdio.h>

void yokipet_window_set_icon(YokiPetApp *app, SDL_Window *window) {
    char path[YOKIPET_PATH_CAP];
    YokiPetImage icon = {0};
    YokiPetError error = {0};
#ifdef _WIN32
    const char *filename = "windows-icon.png";
#else
    const char *filename = "logo.png";
#endif
    if (!window || !yokipet_path_join(path, sizeof(path), app->asset_root, filename)) return;
    if (yokipet_image_load(path, &icon, &error) != YOKIPET_OK) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "%s", error.message);
        return;
    }
    if (!SDL_SetWindowIcon(window, icon.surface))
        SDL_LogWarn(SDL_LOG_CATEGORY_VIDEO, "Window icon failed: %s", SDL_GetError());
    yokipet_image_free(&icon);
}

static bool set_gl_attributes(bool multisampling) {
    SDL_GL_ResetAttributes();
#ifdef __APPLE__
    const int major = 4, minor = 1, profile = SDL_GL_CONTEXT_PROFILE_CORE;
#else
    const int major = 3, minor = 3, profile = SDL_GL_CONTEXT_PROFILE_CORE;
#endif
    return SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, major) &&
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, minor) &&
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, profile) &&
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1) &&
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0) &&
        SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8) &&
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, multisampling ? 1 : 0) &&
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, multisampling ? 4 : 0);
}

static bool try_window(YokiPetApp *app, bool transparent, bool multisampling,
    char *failure, size_t capacity) {
    if (!set_gl_attributes(multisampling)) {
        snprintf(failure, capacity, "OpenGL attributes: %s", SDL_GetError()); return false;
    }
    SDL_WindowFlags flags = SDL_WINDOW_OPENGL | SDL_WINDOW_BORDERLESS |
        SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN;
    if (transparent) flags |= SDL_WINDOW_TRANSPARENT;
    app->window = SDL_CreateWindow(YOKIPET_PET_WINDOW_TITLE,
        app->config.window.width,
        app->config.window.height, flags);
    if (!app->window) {
        snprintf(failure, capacity, "Window creation: %s", SDL_GetError()); return false;
    }
    app->gl_context = SDL_GL_CreateContext(app->window);
    if (!app->gl_context || !SDL_GL_MakeCurrent(app->window, app->gl_context)) {
        snprintf(failure, capacity, "OpenGL context: %s", SDL_GetError());
        if (app->gl_context) SDL_GL_DestroyContext(app->gl_context);
        SDL_DestroyWindow(app->window); app->gl_context = NULL; app->window = NULL;
        return false;
    }
    return true;
}

YokiPetResult yokipet_window_create(YokiPetApp *app, YokiPetError *error) {
    SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        yokipet_error_set(error, YOKIPET_ERROR_PLATFORM,
            "SDL initialization failed: %s", SDL_GetError());
        return YOKIPET_ERROR_PLATFORM;
    }
    const bool options[][2] = {{true, true}, {true, false}, {false, false}};
    char failure[256] = {0};
    bool force_fallback = SDL_getenv("YOKIPET_TEST_GL_FALLBACK") != NULL;
    for (size_t i = 0; i < sizeof(options) / sizeof(options[0]); ++i) {
        if (force_fallback && i == 0) {
            SDL_LogWarn(SDL_LOG_CATEGORY_VIDEO, "Test requested OpenGL fallback"); continue;
        }
        if (try_window(app, options[i][0], options[i][1], failure, sizeof(failure))) {
            int sample_buffers = 0, sample_count = 0;
            SDL_GL_GetAttribute(SDL_GL_MULTISAMPLEBUFFERS, &sample_buffers);
            SDL_GL_GetAttribute(SDL_GL_MULTISAMPLESAMPLES, &sample_count);
            SDL_Log("OpenGL window ready (transparent=%d, MSAA=%d, "
                "sample_buffers=%d, sample_count=%d)", options[i][0], options[i][1],
                sample_buffers, sample_count);
            if (!SDL_GL_SetSwapInterval(1)) SDL_LogWarn(SDL_LOG_CATEGORY_VIDEO,
                "Vertical sync unavailable: %s", SDL_GetError());
            return YOKIPET_OK;
        }
        SDL_LogWarn(SDL_LOG_CATEGORY_VIDEO, "OpenGL attempt %llu failed: %s",
            (unsigned long long)(i + 1), failure);
    }
    yokipet_error_set(error, YOKIPET_ERROR_PLATFORM,
        "Window and OpenGL initialization failed after compatibility retries: %s", failure);
    return YOKIPET_ERROR_PLATFORM;
}

void yokipet_window_apply_always_on_top(YokiPetApp *app) {
    bool enabled = app->config.window.always_on_top;
    yokipet_platform_set_always_on_top(&app->platform, enabled);
    /* On Windows, lowering an owned window can also lower its owner. */
    if (app->radial && app->radial->overlay)
        SDL_SetWindowAlwaysOnTop(app->radial->overlay, enabled);
}

void yokipet_window_apply(YokiPetApp *app) {
    YokiPetWindowOptions *value = &app->config.window;
    yokipet_platform_set_opacity(&app->platform,
        value->opacity_percent / 100.0f);
    SDL_SetWindowSize(app->window, value->width, value->height);
    if (value->x || value->y) SDL_SetWindowPosition(app->window, value->x, value->y);
    SDL_SyncWindow(app->window);
    if (value->keep_in_screen) yokipet_window_clamp_to_display(app);
    else yokipet_window_recover_to_display(app);
    SDL_SyncWindow(app->window);
    yokipet_platform_set_visible(&app->platform, value->visible);
    yokipet_window_sync_click_through(app);
    yokipet_window_apply_always_on_top(app);
}

void yokipet_window_menu_action(YokiPetApp *app, YokiPetMenuAction action) {
    if (action == YOKIPET_MENU_PREFERENCES) yokipet_preferences_show(app->preferences);
    else if (action == YOKIPET_MENU_MODEL_ADD)
        yokipet_preferences_open_model_import(app->preferences, app->window);
    else if (action == YOKIPET_MENU_HIDE)
        yokipet_window_set_visible(app, false);
    else if (action == YOKIPET_MENU_PASS_THROUGH) {
        app->config.window.pass_through = !app->config.window.pass_through;
        yokipet_window_mark_hit_dirty(app);
        yokipet_window_sync_click_through(app);
    } else if (action == YOKIPET_MENU_ALWAYS_ON_TOP) {
        app->config.window.always_on_top = !app->config.window.always_on_top;
        yokipet_window_apply_always_on_top(app);
        yokipet_window_mark_hit_dirty(app);
        yokipet_window_sync_click_through(app);
    } else if (action >= YOKIPET_MENU_SCALE_50 && action <= YOKIPET_MENU_SCALE_200) {
        yokipet_window_cancel_wheel_animation(app);
        yokipet_window_set_scale(app,
            (float)(50 + 10 * (action - YOKIPET_MENU_SCALE_50)));
    } else if (action >= YOKIPET_MENU_OPACITY_10 && action <= YOKIPET_MENU_OPACITY_100) {
        yokipet_window_cancel_wheel_animation(app);
        app->config.window.opacity_percent = (float)(10 * (action-YOKIPET_MENU_OPACITY_10+1));
        yokipet_platform_set_opacity(&app->platform,
            app->config.window.opacity_percent / 100.0f);
    } else if (action >= YOKIPET_MENU_MODEL_FIRST &&
        action < YOKIPET_MENU_MODEL_FIRST + YOKIPET_MODEL_CAP) {
        size_t index = (size_t)(action - YOKIPET_MENU_MODEL_FIRST);
        if (index < app->models.count)
            yokipet_app_select_model(app, app->models.entries[index].id);
    } else if (action == YOKIPET_MENU_EXIT) app->running = false;
    yokipet_preferences_invalidate(app->preferences);
}

bool yokipet_window_menu_self_test(YokiPetApp *app) {
    if (!app || !app->preferences) return false;
    app->config.window.pass_through = false;
    app->config.window.always_on_top = false;
    app->config.window.scale_percent = 100.0f;
    app->config.window.opacity_percent = 100.0f;
    yokipet_window_menu_action(app, YOKIPET_MENU_PASS_THROUGH);
    yokipet_window_menu_action(app, YOKIPET_MENU_ALWAYS_ON_TOP);
    yokipet_window_menu_action(app, YOKIPET_MENU_SCALE_120);
    yokipet_window_menu_action(app, YOKIPET_MENU_OPACITY_50);
    yokipet_window_menu_action(app, YOKIPET_MENU_PREFERENCES);
    bool result = app->config.window.pass_through && app->config.window.always_on_top &&
        app->config.window.scale_percent == 120.0f &&
        app->config.window.opacity_percent == 50.0f &&
        yokipet_preferences_visible(app->preferences);
    yokipet_preferences_close(app->preferences);
    return result;
}

static void cancel_radial_for_window_event(YokiPetApp *app,
    const SDL_Event *event) {
    if (yokipet_radial_menu_cancelable(app, event->window.timestamp))
        yokipet_radial_menu_cancel(app);
}

bool yokipet_window_event(YokiPetApp *app, const SDL_Event *event) {
    yokipet_window_display_event(app, event);
    if (event->type >= SDL_EVENT_WINDOW_FIRST && event->type <= SDL_EVENT_WINDOW_LAST &&
        event->window.windowID != SDL_GetWindowID(app->window)) return true;
    if (yokipet_timer_mode_event(app, event)) return true;
    if (yokipet_radial_menu_event(app, event)) return true;
    if (event->type == SDL_EVENT_QUIT) return false;
    if (event->type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
        cancel_radial_for_window_event(app, event);
        yokipet_window_set_visible(app, false);
        return true;
    }
    if (event->type == SDL_EVENT_WINDOW_HIDDEN) {
        cancel_radial_for_window_event(app, event);
        yokipet_window_drag_end(app);
    }
    if (event->type == SDL_EVENT_WINDOW_MINIMIZED) {
        cancel_radial_for_window_event(app, event);
        app->window_minimized = true;
        yokipet_window_drag_end(app);
    }
    if (event->type == SDL_EVENT_WINDOW_RESIZED) {
        if (!yokipet_radial_menu_expanded(app)) {
            cancel_radial_for_window_event(app, event);
            app->config.window.width = event->window.data1;
            app->config.window.height = event->window.data2;
            yokipet_window_clamp_to_display(app);
            app->dirty = true;
        }
    }
    if (event->type == SDL_EVENT_WINDOW_EXPOSED ||
        event->type == SDL_EVENT_WINDOW_SHOWN ||
        event->type == SDL_EVENT_WINDOW_RESTORED) {
        if (event->type != SDL_EVENT_WINDOW_EXPOSED)
            app->window_minimized = false;
        yokipet_app_reset_pointer_tracking(app);
    }
    if (event->type == SDL_EVENT_WINDOW_FOCUS_GAINED ||
        event->type == SDL_EVENT_WINDOW_FOCUS_LOST) {
        if (event->type == SDL_EVENT_WINDOW_FOCUS_LOST) {
            cancel_radial_for_window_event(app, event);
            yokipet_app_pet_press(app, false);
        }
        yokipet_app_reset_pointer_tracking(app);
    }
    if (event->type == SDL_EVENT_WINDOW_RESIZED ||
        event->type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) {
        SDL_GetWindowSizeInPixels(app->window,
            &app->resize_pixel_width, &app->resize_pixel_height);
        app->resize_pending = true;
        yokipet_window_mark_hit_dirty(app);
    } else if (event->type == SDL_EVENT_WINDOW_MOVED) {
        app->pointer_known = false;
        if (!yokipet_radial_menu_expanded(app)) {
            app->config.window.x = event->window.data1;
            app->config.window.y = event->window.data2;
            if (!app->window_drag_active) yokipet_window_clamp_to_display(app);
        }
        yokipet_window_mark_hit_dirty(app);
    } else if (event->type == SDL_EVENT_WINDOW_DISPLAY_CHANGED ||
        event->type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED) {
        yokipet_app_reset_pointer_tracking(app);
    } else if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
        event->button.button == SDL_BUTTON_LEFT) {
        yokipet_window_drag_begin(app, &event->button);
        if (app->drag_candidate) yokipet_app_pet_press(app, true);
    } else if (event->type == SDL_EVENT_MOUSE_MOTION) {
        yokipet_window_resize_by_pointer(app, event);
        yokipet_window_drag_motion(app, &event->motion);
    } else if (event->type == SDL_EVENT_MOUSE_WHEEL) {
        yokipet_window_wheel(app, &event->wheel);
    } else if (event->type == SDL_EVENT_MOUSE_BUTTON_UP &&
        event->button.button == SDL_BUTTON_LEFT) {
        bool press_click = app->drag_candidate && !app->window_drag_active;
        yokipet_window_mark_hit_dirty(app);
        yokipet_window_drag_end(app);
        yokipet_app_pet_press(app, false);
        if (press_click) {
            YokiPetError error = {0};
            YokiPetResult result = yokipet_app_play_press_sound(app, false, &error);
            if (result != YOKIPET_OK && error.message[0])
                SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "%s", error.message);
            else if (result == YOKIPET_OK && app->smoke_input_audit)
                SDL_Log("Press sound playback started");
        }
    } else if (event->type == SDL_EVENT_MOUSE_BUTTON_UP &&
        event->button.button == SDL_BUTTON_RIGHT) {
        yokipet_window_mark_hit_dirty(app);
        app->resize_gesture = false;
    }
    return true;
}

void yokipet_window_destroy(YokiPetApp *app) {
    yokipet_window_drag_end(app);
    if (app->gl_context) SDL_GL_DestroyContext(app->gl_context);
    if (app->window) SDL_DestroyWindow(app->window);
    app->gl_context = NULL;
    app->window = NULL;
    SDL_Quit();
}
