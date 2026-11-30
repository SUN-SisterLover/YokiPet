#ifndef YOKIPET_WINDOWS_BORDERLESS_H
#define YOKIPET_WINDOWS_BORDERLESS_H

#ifdef _WIN32
#include "yokipet/platform.h"
#include <windows.h>

void yokipet_windows_borderless_install(HWND window);
void yokipet_windows_borderless_uninstall(HWND window);
void yokipet_windows_borderless_set_click_through(HWND window, bool enabled);
void yokipet_windows_menu_preview(HWND window, YokiPetMenuPreview preview,
    void (*tick)(void *userdata), void *userdata);
void yokipet_windows_begin_drag(HWND window, YokiPetModalTick modal_tick,
    void *userdata);
#endif

#endif
