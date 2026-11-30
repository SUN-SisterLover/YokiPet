#ifndef YOKIPET_WINDOWS_POPUP_H
#define YOKIPET_WINDOWS_POPUP_H

#ifdef _WIN32
#include <windows.h>

UINT yokipet_windows_popup_track(HWND owner, HMENU menu, UINT flags,
    int x, int y);
void yokipet_windows_popup_complete(HWND owner);
#endif

#endif
