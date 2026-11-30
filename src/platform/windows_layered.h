#ifndef YOKIPET_WINDOWS_LAYERED_H
#define YOKIPET_WINDOWS_LAYERED_H

#include "yokipet/platform.h"

#ifdef _WIN32
#include <windows.h>
void *yokipet_windows_layered_create(void);
void yokipet_windows_layered_destroy(YokiPetPlatform *platform);
void yokipet_windows_layered_set_click_through(
    YokiPetPlatform *platform, bool enabled);
void yokipet_windows_layered_set_always_on_top(
    YokiPetPlatform *platform, bool enabled);
HWND yokipet_windows_layered_proxy(HWND source);
#endif

#endif
