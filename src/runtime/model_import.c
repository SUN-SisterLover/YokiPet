#include "model_import.h"
#include "model_storage.h"
#include "runtime.h"
#include "yokipet/file.h"
#include "yokipet/image.h"
#include "yokipet/json.h"
#include "yokipet/path.h"

#include <SDL3/SDL.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <yyjson.h>

typedef struct ImportSources {
    char paths[YOKIPET_IMPORT_CANDIDATE_CAP][YOKIPET_PATH_CAP];
    size_t count;
} ImportSources;

static bool png_extension(const char *path) {
    const char *dot = strrchr(path, '.');
    return dot && strlen(dot) == 4 &&
        tolower((unsigned char)dot[1]) == 'p' &&
        tolower((unsigned char)dot[2]) == 'n' &&
        tolower((unsigned char)dot[3]) == 'g';
}

static bool add_source(ImportSources *sources, const char *path) {
    if (!png_extension(path) || sources->count >= YOKIPET_IMPORT_CANDIDATE_CAP)
        return false;
    snprintf(sources->paths[sources->count++], YOKIPET_PATH_CAP, "%s", path);
    return true;
}

static YokiPetPathVisit collect_source(void *userdata, const char *dirname,
    const char *name) {
    ImportSources *sources = userdata;
    char path[YOKIPET_PATH_CAP];
    if (!yokipet_path_join(path, sizeof(path), dirname, name) ||
        yokipet_path_is_dir(path)) return YOKIPET_PATH_CONTINUE;
    add_source(sources, path);
    return YOKIPET_PATH_CONTINUE;
}

static bool valid_png(const char *path) {
    YokiPetError ignored = {0};
    YokiPetImage image;
    if (yokipet_image_load(path, &image, &ignored) != YOKIPET_OK) return false;
    bool valid = image.width > 0 && image.height > 0;
    yokipet_image_free(&image);
    return valid;
}

static bool write_name(const char *directory, const char *source) {
    const char *name = yokipet_path_name(source);
    char display[YOKIPET_ID_CAP];
    snprintf(display, sizeof(display), "%s", name);
    char *dot = strrchr(display, '.');
    if (dot) *dot = '\0';
    yyjson_mut_doc *doc = yyjson_mut_doc_new(NULL);
    if (!doc) return false;
    yyjson_mut_val *root = yyjson_mut_obj(doc);
    yyjson_mut_doc_set_root(doc, root);
    yyjson_mut_obj_add_strcpy(doc, root, "name", display);
    char path[YOKIPET_PATH_CAP];
    bool ok = yokipet_path_join(path, sizeof(path), directory, "model.json") &&
        yokipet_json_write_file(path, doc, 0, NULL);
    yyjson_mut_doc_free(doc);
    return ok;
}

static bool custom_root(const char *data_root, char *path, size_t capacity) {
    return data_root && data_root[0] &&
        yokipet_path_join(path, capacity, data_root, "custom-models") &&
        yokipet_path_create_directory(path);
}

YokiPetResult yokipet_import_install(const char *source,
    const char *data_root, YokiPetImportReceipt *receipt,
    YokiPetError *error) {
    if (receipt) memset(receipt, 0, sizeof(*receipt));
    if (!source || !data_root) return YOKIPET_ERROR_ARGUMENT;
    ImportSources sources = {0};
    if (yokipet_path_is_dir(source)) {
        if (!yokipet_path_enumerate(source, collect_source, &sources))
            return YOKIPET_ERROR_IO;
    } else if (yokipet_path_is_file(source)) add_source(&sources, source);
    if (!sources.count) {
        yokipet_error_set(error, YOKIPET_ERROR_FORMAT,
            "Select a PNG image or a folder containing PNG images");
        return YOKIPET_ERROR_FORMAT;
    }
    char root[YOKIPET_PATH_CAP];
    if (!custom_root(data_root, root, sizeof(root)) ||
        !yokipet_model_cleanup_imports(root, error)) return YOKIPET_ERROR_IO;
    unsigned long long stamp = (unsigned long long)SDL_GetTicksNS();
    for (size_t i = 0; i < sources.count; ++i) {
        if (!valid_png(sources.paths[i])) {
            yokipet_error_set(error, YOKIPET_ERROR_FORMAT,
                "Cannot decode PNG: %s", sources.paths[i]);
            return YOKIPET_ERROR_FORMAT;
        }
        char id[YOKIPET_ID_CAP], temporary_name[YOKIPET_ID_CAP + 8];
        char temporary[YOKIPET_PATH_CAP], target[YOKIPET_PATH_CAP];
        char image[YOKIPET_PATH_CAP];
        snprintf(id, sizeof(id), "pet-%llx-%zu", stamp, i + 1);
        snprintf(temporary_name, sizeof(temporary_name), ".import-%llx-%zu.tmp",
            stamp, i + 1);
        bool ok = yokipet_path_join(temporary, sizeof(temporary), root,
            temporary_name) && yokipet_path_join(target, sizeof(target), root, id) &&
            yokipet_path_create_directory(temporary) &&
            yokipet_path_join(image, sizeof(image), temporary, "pet.png") &&
            yokipet_path_copy_file(sources.paths[i], image) &&
            write_name(temporary, sources.paths[i]);
        if (ok && !yokipet_path_rename(temporary, target)) ok = false;
        if (!ok) {
            yokipet_model_remove_tree(temporary, NULL);
            yokipet_model_remove_tree(target, NULL);
            yokipet_error_set(error, YOKIPET_ERROR_IO,
                "Cannot install PNG character: %s", SDL_GetError());
            return YOKIPET_ERROR_IO;
        }
        if (receipt) snprintf(receipt->ids[receipt->count++],
            YOKIPET_ID_CAP, "%s", id);
    }
    return YOKIPET_OK;
}

YokiPetResult yokipet_app_import_model(YokiPetApp *app, const char *source,
    YokiPetError *error) {
    if (!app || !source) return YOKIPET_ERROR_ARGUMENT;
    YokiPetImportReceipt receipt;
    YokiPetResult result = yokipet_import_install(source, app->data_root,
        &receipt, error);
    if (result != YOKIPET_OK) return result;
    char previous[YOKIPET_PATH_CAP];
    snprintf(previous, sizeof(previous), "%s", app->config.current_model);
    yokipet_app_rescan_models(app);
    if (receipt.count && yokipet_app_select_model(app, receipt.ids[0]))
        return YOKIPET_OK;
    if (previous[0]) yokipet_app_select_model(app, previous);
    yokipet_error_set(error, YOKIPET_ERROR_FORMAT,
        "The PNG was imported but could not be displayed");
    return YOKIPET_ERROR_FORMAT;
}
