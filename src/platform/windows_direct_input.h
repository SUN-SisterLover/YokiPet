#ifndef YOKIPET_WINDOWS_DIRECT_INPUT_H
#define YOKIPET_WINDOWS_DIRECT_INPUT_H

#include "yokipet/platform.h"

bool yokipet_windows_direct_input_create(YokiPetPlatform *platform,
    void *window);
void yokipet_windows_direct_input_destroy(YokiPetPlatform *platform);
void yokipet_windows_direct_input_reset(YokiPetPlatform *platform);

#endif
