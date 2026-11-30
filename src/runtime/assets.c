#include "runtime.h"
#include "yokipet/path.h"
#include "yokipet/platform.h"

#include <stdio.h>

static bool required_assets(const char *root) {
    if (!root || !root[0]) return false;
    const char *files[] = {"locales/en-US.json", "models/standard/pet.png",
#ifdef _WIN32
        "windows-icon.png", "windows-tray.png",
#endif
        "radial-petal.png", "ui-symbols.png"};
    for (size_t i = 0; i < sizeof(files) / sizeof(files[0]); ++i) {
        char path[YOKIPET_PATH_CAP];
        if (!yokipet_path_join(path, sizeof(path), root, files[i]) ||
            !yokipet_path_is_file(path)) return false;
    }
    return true;
}

static bool asset_directory(char *output, size_t capacity, const char *root) {
    return yokipet_path_join(output, capacity, root, "assets") &&
        yokipet_path_is_dir(output) && required_assets(output);
}

YokiPetResult yokipet_app_locate_assets(YokiPetApp *app,
    YokiPetError *error) {
    app->asset_root[0] = '\0'; app->locale_root[0] = '\0';
    const char *base = SDL_GetBasePath();
    if (!asset_directory(app->asset_root, sizeof(app->asset_root), base ? base : "")) {
        char cache[YOKIPET_PATH_CAP], name[64];
        snprintf(name, sizeof(name), "embedded-assets-%s", YOKIPET_VERSION);
        if (yokipet_path_join(cache, sizeof(cache), app->data_root, name)) {
            YokiPetError embedded = {0};
            if (yokipet_platform_embedded_assets(cache, &embedded) == YOKIPET_OK) {
                asset_directory(app->asset_root, sizeof(app->asset_root), cache);
            } else if (embedded.message[0]) {
                SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "%s", embedded.message);
            }
        }
    }
#ifndef NDEBUG
    if (!required_assets(app->asset_root) && required_assets(YOKIPET_DEV_ASSET_ROOT))
        snprintf(app->asset_root, sizeof(app->asset_root), "%s", YOKIPET_DEV_ASSET_ROOT);
#endif
    if (!required_assets(app->asset_root)) {
        yokipet_error_set(error, YOKIPET_ERROR_IO,
            "Required application assets are missing or incomplete");
        return YOKIPET_ERROR_IO;
    }
    if (!yokipet_path_join(app->locale_root, sizeof(app->locale_root),
        app->asset_root, "locales") || !yokipet_path_is_dir(app->locale_root)) {
        yokipet_error_set(error, YOKIPET_ERROR_IO,
            "Application locale assets are missing");
        return YOKIPET_ERROR_IO;
    }
    yokipet_window_set_icon(app, app->window);
    return YOKIPET_OK;
}
