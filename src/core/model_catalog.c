#include "yokipet/file.h"
#include "yokipet/json.h"
#include "yokipet/model.h"
#include "yokipet/path.h"

#include <stdio.h>
#include <string.h>
#include <yyjson.h>

#ifdef _WIN32
#include "windows_utf8.h"
#include <stdlib.h>
#include <windows.h>
#else
#include <dirent.h>
#endif

void yokipet_models_init(YokiPetModelCatalog *catalog) {
    if (catalog) memset(catalog, 0, sizeof(*catalog));
}

static bool add_model(YokiPetModelCatalog *catalog, const char *directory, bool preset) {
    char image[YOKIPET_PATH_CAP];
    if (!yokipet_path_join(image, sizeof(image), directory, "pet.png") ||
        !yokipet_path_is_file(image)) return true;
    if (catalog->count >= YOKIPET_MODEL_CAP) return false;
    YokiPetModelEntry *entry = &catalog->entries[catalog->count++];
    snprintf(entry->id, sizeof(entry->id), "%s", yokipet_path_name(directory));
    snprintf(entry->display_name, sizeof(entry->display_name), "%s", entry->id);
    snprintf(entry->directory, sizeof(entry->directory), "%s", directory);
    snprintf(entry->image_path, sizeof(entry->image_path), "%s", image);
    entry->preset = preset;

    char descriptor[YOKIPET_PATH_CAP];
    if (yokipet_path_join(descriptor, sizeof(descriptor), directory, "model.json") &&
        yokipet_path_is_file(descriptor)) {
        yyjson_doc *document = yokipet_json_read_file(descriptor, 0, NULL);
        yyjson_val *root = document ? yyjson_doc_get_root(document) : NULL;
        const char *name = yyjson_get_str(yyjson_obj_get(root, "name"));
        if (name && name[0]) snprintf(entry->display_name,
            sizeof(entry->display_name), "%s", name);
        yyjson_doc_free(document);
    }
    return true;
}

#ifdef _WIN32
static YokiPetResult scan_windows(YokiPetModelCatalog *catalog, const char *root,
    bool preset, YokiPetError *error) {
    char pattern[YOKIPET_PATH_CAP];
    yokipet_path_join(pattern, sizeof(pattern), root, "*");
    wchar_t *wide = yokipet_windows_wide(pattern);
    WIN32_FIND_DATAW data = {0};
    HANDLE find = wide ? FindFirstFileW(wide, &data) : INVALID_HANDLE_VALUE;
    free(wide);
    if (find == INVALID_HANDLE_VALUE) return YOKIPET_OK;
    do {
        if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
        if (wcscmp(data.cFileName, L".") == 0 || wcscmp(data.cFileName, L"..") == 0)
            continue;
        char filename[YOKIPET_PATH_CAP];
        if (!yokipet_windows_utf8(data.cFileName, filename, sizeof(filename))) continue;
        char directory[YOKIPET_PATH_CAP];
        if (!yokipet_path_join(directory, sizeof(directory), root, filename) ||
            !add_model(catalog, directory, preset)) {
            FindClose(find);
            yokipet_error_set(error, YOKIPET_ERROR_FORMAT,
                "Too many models or a path is too long");
            return YOKIPET_ERROR_FORMAT;
        }
    } while (FindNextFileW(find, &data));
    FindClose(find);
    return YOKIPET_OK;
}
#else
static YokiPetResult scan_posix(YokiPetModelCatalog *catalog, const char *root,
    bool preset, YokiPetError *error) {
    DIR *handle = opendir(root);
    if (!handle) return YOKIPET_OK;
    struct dirent *item;
    while ((item = readdir(handle))) {
        if (item->d_name[0] == '.') continue;
        char directory[YOKIPET_PATH_CAP];
        if (!yokipet_path_join(directory, sizeof(directory), root, item->d_name) ||
            !yokipet_path_is_dir(directory)) continue;
        if (!add_model(catalog, directory, preset)) {
            closedir(handle);
            yokipet_error_set(error, YOKIPET_ERROR_FORMAT, "Too many models");
            return YOKIPET_ERROR_FORMAT;
        }
    }
    closedir(handle);
    return YOKIPET_OK;
}
#endif

YokiPetResult yokipet_models_scan(YokiPetModelCatalog *catalog, const char *root,
    bool preset, YokiPetError *error) {
    if (!catalog || !root) return YOKIPET_ERROR_ARGUMENT;
#ifdef _WIN32
    return scan_windows(catalog, root, preset, error);
#else
    return scan_posix(catalog, root, preset, error);
#endif
}

const YokiPetModelEntry *yokipet_models_find(const YokiPetModelCatalog *catalog,
    const char *id) {
    if (!catalog || !id) return NULL;
    for (size_t i = 0; i < catalog->count; ++i)
        if (strcmp(catalog->entries[i].id, id) == 0) return &catalog->entries[i];
    return NULL;
}
