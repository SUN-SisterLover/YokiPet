#include "runtime.h"
#include "model_storage.h"
#include "yokipet/path.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

static bool custom_root(YokiPetApp *app, char *path, size_t capacity) {
    return app->data_root[0] &&
        yokipet_path_join(path, capacity, app->data_root, "custom-models") &&
        yokipet_path_create_directory(path);
}

static void apply_model_aspect(YokiPetApp *app) {
    if (!app || !app->window || !yokipet_pet_ready(app->pet)) return;
    int x = 0, y = 0;
    SDL_GetWindowPosition(app->window, &x, &y);
    int height = (int)(YOKIPET_PET_BASE_SIZE *
        app->config.window.scale_percent / 100.0f + 0.5f);
    int width = (int)((double)height * app->pet->width / app->pet->height + 0.5f);
    yokipet_window_apply_geometry(app, x, y,
        app->config.window.scale_percent, SDL_max(64, width), SDL_max(64, height));
}

static void commit_model(YokiPetApp *app, const YokiPetModelEntry *entry) {
    snprintf(app->config.current_model, sizeof(app->config.current_model), "%s",
        entry->id);
    app->model_selection_serial++;
    if (app->window && app->config.window.visible &&
        (SDL_GetWindowFlags(app->window) & SDL_WINDOW_HIDDEN))
        yokipet_window_set_visible(app, true);
    yokipet_window_mark_hit_dirty(app);
    app->dirty = true;
}

bool yokipet_app_select_model_with_error(YokiPetApp *app, const char *id,
    YokiPetError *error) {
    YokiPetError local = {0};
    YokiPetError *failure = error ? error : &local;
    *failure = (YokiPetError){0};
    if (!app || !app->pet || !id) return false;
    const YokiPetModelEntry *entry = yokipet_models_find(&app->models, id);
    if (!entry) {
        yokipet_error_set(failure, YOKIPET_ERROR_ARGUMENT,
            "Character is not installed: %s", id);
        return false;
    }
    if (app->loaded_model[0] && strcmp(app->loaded_model, entry->id) == 0) {
        commit_model(app, entry);
        return true;
    }
    SDL_Window *previous_window = SDL_GL_GetCurrentWindow();
    SDL_GLContext previous_context = SDL_GL_GetCurrentContext();
    bool restore_context = previous_window != app->window ||
        previous_context != app->gl_context;
    if (restore_context && !SDL_GL_MakeCurrent(app->window, app->gl_context)) {
        yokipet_error_set(failure, YOKIPET_ERROR_PLATFORM,
            "Cannot activate the main OpenGL context: %s", SDL_GetError());
        return false;
    }
    if (yokipet_pet_load(app->pet, entry->image_path, failure) != YOKIPET_OK) {
        if (restore_context && previous_window && previous_context)
            SDL_GL_MakeCurrent(previous_window, previous_context);
        return false;
    }
    snprintf(app->loaded_model, sizeof(app->loaded_model), "%s", entry->id);
    apply_model_aspect(app);
    if (restore_context && previous_window && previous_context)
        SDL_GL_MakeCurrent(previous_window, previous_context);
    yokipet_memory_policy_model_loaded();
    commit_model(app, entry);
    return true;
}

bool yokipet_app_select_model(YokiPetApp *app, const char *id) {
    return yokipet_app_select_model_with_error(app, id, NULL);
}

void yokipet_app_rescan_models(YokiPetApp *app) {
    if (!app) return;
    YokiPetError error = {0};
    char root[YOKIPET_PATH_CAP];
    yokipet_models_init(&app->models);
    if (yokipet_path_join(root, sizeof(root), app->asset_root, "models"))
        yokipet_models_scan(&app->models, root, true, &error);
    if (custom_root(app, root, sizeof(root))) {
        yokipet_model_cleanup_imports(root, &error);
        yokipet_models_scan(&app->models, root, false, &error);
    }
}

YokiPetResult yokipet_app_remove_model(YokiPetApp *app, const char *id,
    YokiPetError *error) {
    if (!app || !id) return YOKIPET_ERROR_ARGUMENT;
    const YokiPetModelEntry *entry = yokipet_models_find(&app->models, id);
    if (!entry) return YOKIPET_ERROR_ARGUMENT;
    if (entry->preset) {
        yokipet_error_set(error, YOKIPET_ERROR_ARGUMENT,
            "Built-in characters cannot be removed: %s", id);
        return YOKIPET_ERROR_ARGUMENT;
    }
    bool selected = strcmp(id, app->config.current_model) == 0;
    char directory[YOKIPET_PATH_CAP];
    snprintf(directory, sizeof(directory), "%s", entry->directory);
    if (!yokipet_model_remove_tree(directory, error)) return YOKIPET_ERROR_IO;
    yokipet_config_remove_adjustment(&app->config, id);
    if (selected) app->loaded_model[0] = '\0';
    yokipet_app_rescan_models(app);
    if (selected) {
        YokiPetError load_error = {0};
        if (yokipet_app_select_model_with_error(app, "standard", &load_error))
            return YOKIPET_OK;
        for (size_t i = 0; i < app->models.count; ++i)
            if (yokipet_app_select_model_with_error(app,
                app->models.entries[i].id, &load_error)) return YOKIPET_OK;
        yokipet_error_set(error, YOKIPET_ERROR_FORMAT,
            "The character was removed, but no replacement could be displayed");
        return YOKIPET_ERROR_FORMAT;
    }
    return YOKIPET_OK;
}
