#ifndef YOKIPET_MODEL_STORAGE_H
#define YOKIPET_MODEL_STORAGE_H

#include "yokipet/common.h"

bool yokipet_model_remove_tree(const char *path, YokiPetError *error);
bool yokipet_model_cleanup_imports(const char *root, YokiPetError *error);

#endif
