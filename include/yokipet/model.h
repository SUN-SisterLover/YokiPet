#ifndef YOKIPET_MODEL_H
#define YOKIPET_MODEL_H

#include "yokipet/config.h"

typedef struct YokiPetModelEntry {
    char id[YOKIPET_ID_CAP];
    char display_name[YOKIPET_ID_CAP];
    char directory[YOKIPET_PATH_CAP];
    char image_path[YOKIPET_PATH_CAP];
    bool preset;
} YokiPetModelEntry;

typedef struct YokiPetModelCatalog {
    YokiPetModelEntry entries[YOKIPET_MODEL_CAP];
    size_t count;
} YokiPetModelCatalog;

#ifdef __cplusplus
extern "C" {
#endif

void yokipet_models_init(YokiPetModelCatalog *catalog);
YokiPetResult yokipet_models_scan(YokiPetModelCatalog *catalog, const char *root,
    bool preset, YokiPetError *error);
const YokiPetModelEntry *yokipet_models_find(const YokiPetModelCatalog *catalog,
    const char *id);

#ifdef __cplusplus
}
#endif

#endif
