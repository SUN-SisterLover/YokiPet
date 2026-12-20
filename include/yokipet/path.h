#ifndef YOKIPET_PATH_H
#define YOKIPET_PATH_H

#include "yokipet/common.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum YokiPetPathVisit {
    YOKIPET_PATH_CONTINUE,
    YOKIPET_PATH_SUCCESS,
    YOKIPET_PATH_FAILURE
} YokiPetPathVisit;

typedef YokiPetPathVisit (*YokiPetPathVisitor)(void *userdata,
    const char *directory, const char *name);

bool yokipet_path_join(char *output, size_t capacity, const char *left, const char *right);
const char *yokipet_path_name(const char *path);
bool yokipet_path_is_file(const char *path);
bool yokipet_path_is_missing(const char *path);
bool yokipet_path_is_dir(const char *path);
bool yokipet_path_file_size(const char *path, uint64_t *size);
bool yokipet_path_file_info(const char *path, uint64_t *size, uint64_t *modified);
bool yokipet_path_create_directory(const char *path);
bool yokipet_path_enumerate(const char *path,
    YokiPetPathVisitor visitor, void *userdata);
bool yokipet_path_copy_file(const char *source, const char *target);
bool yokipet_path_rename(const char *source, const char *target);
bool yokipet_path_remove(const char *path);
bool yokipet_path_find_suffix(const char *directory, const char *suffix,
    char *name, size_t capacity);
int yokipet_path_find_unique_suffix(const char *directory, const char *suffix,
    char *name, size_t capacity);

#ifdef __cplusplus
}
#endif

#endif
