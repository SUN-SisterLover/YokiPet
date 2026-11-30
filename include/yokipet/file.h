#ifndef YOKIPET_FILE_H
#define YOKIPET_FILE_H

#include "yokipet/common.h"
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

FILE *yokipet_file_open(const char *path, const char *mode);
bool yokipet_file_remove(const char *path);
bool yokipet_file_replace(const char *source, const char *target, bool durable);

#ifdef __cplusplus
}
#endif

#endif
