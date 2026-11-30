#ifndef YOKIPET_LINUX_INTERNAL_H
#define YOKIPET_LINUX_INTERNAL_H

#include "yokipet/platform.h"

bool yokipet_linux_x11_start(YokiPetPlatform *platform, YokiPetError *error);
void yokipet_linux_x11_stop(YokiPetPlatform *platform);
bool yokipet_linux_x11_supported(const YokiPetPlatform *platform);
void yokipet_linux_x11_click_through(YokiPetPlatform *platform, bool enabled);
void yokipet_linux_x11_configure_capture_window(YokiPetPlatform *platform);
void yokipet_linux_x11_begin_drag(YokiPetPlatform *platform);
YokiPetMenuAction yokipet_linux_context_menu(YokiPetPlatform *platform,
    const YokiPetMenuLabels *labels);

#endif
