#ifndef YOKIPET_SHA256_H
#define YOKIPET_SHA256_H

#include "yokipet/common.h"

void yokipet_sha256_bytes(const void *data, size_t size, char output[65]);
YokiPetResult yokipet_sha256_file(const char *path, char output[65], YokiPetError *error);

#endif
