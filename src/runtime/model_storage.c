#include "model_storage.h"
#include "yokipet/path.h"

#include <SDL3/SDL.h>
#include <ctype.h>
#include <string.h>

#define MODEL_REMOVE_DEPTH_CAP 32

typedef struct RemoveContext { YokiPetError *error; unsigned depth; } RemoveContext;
static bool remove_tree(const char *path, unsigned depth, YokiPetError *error);

static YokiPetPathVisit remove_item(void *userdata,
    const char *dirname, const char *name) {
    RemoveContext *context = userdata;
    char path[YOKIPET_PATH_CAP];
    return yokipet_path_join(path, sizeof(path), dirname, name) &&
        remove_tree(path, context->depth + 1, context->error)
        ? YOKIPET_PATH_CONTINUE : YOKIPET_PATH_FAILURE;
}

static bool remove_tree(const char *path, unsigned depth, YokiPetError *error) {
    if (!path || !path[0]) return true;
    bool directory = yokipet_path_is_dir(path);
    if (!directory && !yokipet_path_is_file(path)) return true;
    if (depth > MODEL_REMOVE_DEPTH_CAP) {
        yokipet_error_set(error, YOKIPET_ERROR_FORMAT,
            "Model directory nesting exceeds %u levels", MODEL_REMOVE_DEPTH_CAP);
        return false;
    }
    RemoveContext context = {error, depth};
    if (directory &&
        !yokipet_path_enumerate(path, remove_item, &context)) return false;
    if (yokipet_path_remove(path)) return true;
    if (error) yokipet_error_set(error, YOKIPET_ERROR_IO,
        "Cannot remove %s: %s", path, SDL_GetError());
    return false;
}

bool yokipet_model_remove_tree(const char *path, YokiPetError *error) {
    return remove_tree(path, 0, error);
}

static bool temporary_name(const char *name) {
    static const char prefix[] = ".import-", suffix[] = ".tmp";
    if (!name || strncmp(name, prefix, sizeof(prefix) - 1) != 0) return false;
    const char *cursor = name + sizeof(prefix) - 1;
    const char *dash = strchr(cursor, '-');
    if (!dash || dash == cursor) return false;
    for (const char *value = cursor; value < dash; ++value)
        if (!isxdigit((unsigned char)*value)) return false;
    cursor = dash + 1;
    const char *end = name + strlen(name) - (sizeof(suffix) - 1);
    if (end <= cursor || strcmp(end, suffix) != 0) return false;
    for (const char *value = cursor; value < end; ++value)
        if (!isdigit((unsigned char)*value)) return false;
    return true;
}

static YokiPetPathVisit cleanup_item(void *userdata,
    const char *dirname, const char *name) {
    YokiPetError *error = userdata;
    if (!temporary_name(name)) return YOKIPET_PATH_CONTINUE;
    char path[YOKIPET_PATH_CAP];
    if (!yokipet_path_join(path, sizeof(path), dirname, name) ||
        !yokipet_path_is_dir(path)) return YOKIPET_PATH_CONTINUE;
    return yokipet_model_remove_tree(path, error)
        ? YOKIPET_PATH_CONTINUE : YOKIPET_PATH_FAILURE;
}

bool yokipet_model_cleanup_imports(const char *root, YokiPetError *error) {
    return root && yokipet_path_is_dir(root) &&
        yokipet_path_enumerate(root, cleanup_item, error);
}
