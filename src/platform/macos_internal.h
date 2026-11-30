#ifndef YOKIPET_MACOS_INTERNAL_H
#define YOKIPET_MACOS_INTERNAL_H

#include "yokipet/platform.h"

bool yokipet_macos_input_start(YokiPetPlatform *platform, YokiPetError *error);
void yokipet_macos_input_stop(YokiPetPlatform *platform);
bool yokipet_macos_input_supported(void);
YokiPetMenuAction yokipet_macos_context_menu(YokiPetPlatform *platform,
    const YokiPetMenuLabels *labels);

#endif
