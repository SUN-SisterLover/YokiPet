#ifndef YOKIPET_CONFIG_INTERNAL_H
#define YOKIPET_CONFIG_INTERNAL_H

#include "yokipet/config.h"
#include <yyjson.h>

#define YOKIPET_CONFIG_VERSION 2

yyjson_doc *yokipet_config_read_document(const char *path,
    const char *format, YokiPetError *error);
YokiPetResult yokipet_config_write_document(const char *path,
    yyjson_mut_doc *document, const char *description, YokiPetError *error);

#endif
