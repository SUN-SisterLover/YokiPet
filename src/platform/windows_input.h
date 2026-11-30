#ifndef YOKIPET_WINDOWS_INPUT_H
#define YOKIPET_WINDOWS_INPUT_H

#include "yokipet/platform.h"

#ifdef _WIN32
bool yokipet_windows_input_start(YokiPetPlatform *platform);
void yokipet_windows_input_stop(YokiPetPlatform *platform);
#endif

#endif
