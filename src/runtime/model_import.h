#ifndef YOKIPET_MODEL_IMPORT_H
#define YOKIPET_MODEL_IMPORT_H

#include "yokipet/common.h"
#include "yokipet/model.h"

#define YOKIPET_IMPORT_CANDIDATE_CAP 16

typedef struct YokiPetImportReceipt {
    char ids[YOKIPET_IMPORT_CANDIDATE_CAP][YOKIPET_ID_CAP];
    size_t count;
} YokiPetImportReceipt;

YokiPetResult yokipet_import_install(const char *source,
    const char *data_root, YokiPetImportReceipt *receipt,
    YokiPetError *error);

#endif
