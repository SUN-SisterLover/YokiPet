#ifndef YOKIPET_WINDOWS_CAPTURE_H
#define YOKIPET_WINDOWS_CAPTURE_H

#ifdef _WIN32
#include <stdbool.h>
#include <windows.h>

bool yokipet_windows_capture_configure(HWND window);
bool yokipet_windows_capture_handle_message(
    HWND window, UINT message, WPARAM wparam);
#endif

#endif
