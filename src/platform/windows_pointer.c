#include "yokipet/platform.h"
#include "windows_borderless.h"
#include "windows_capture.h"
#include "windows_layered.h"

#ifdef _WIN32
#include <SDL3/SDL.h>
#include <SDL3/SDL_properties.h>
#include <windows.h>

static HWND native_window(YokiPetPlatform *platform) {
    return (HWND)SDL_GetPointerProperty(SDL_GetWindowProperties(platform->window),
        SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
}

bool yokipet_platform_pointer_local(YokiPetPlatform *platform, double screen_x,
    double screen_y, float *local_x, float *local_y) {
    if (!platform || !local_x || !local_y) return false;
    HWND window = native_window(platform);
    POINT point = {(LONG)screen_x, (LONG)screen_y};
    RECT client;
    if (!window || !ScreenToClient(window, &point) || !GetClientRect(window, &client))
        return false;
    *local_x = (float)point.x; *local_y = (float)point.y;
    return point.x >= client.left && point.x < client.right &&
        point.y >= client.top && point.y < client.bottom;
}

void yokipet_platform_stack_below(SDL_Window *window, SDL_Window *above) {
    HWND lower = SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
    HWND upper = SDL_GetPointerProperty(SDL_GetWindowProperties(above), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
    if (lower && upper) SetWindowPos(lower, upper, 0, 0, 0, 0,
        SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
}

bool yokipet_platform_reference_passthrough(SDL_Window *window, bool enabled) {
    HWND hwnd = SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
    if (!hwnd) return false;
    LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    LONG_PTR next = enabled ? style | WS_EX_LAYERED | WS_EX_TRANSPARENT : style & ~WS_EX_TRANSPARENT;
    float opacity = SDL_GetWindowOpacity(window);
    if (!enabled && opacity >= 1.f) next &= ~WS_EX_LAYERED;
    SetLastError(0);
    if (!SetWindowLongPtrW(hwnd, GWL_EXSTYLE, next) && GetLastError()) return false;
    if (enabled && !SetLayeredWindowAttributes(hwnd, 0, (BYTE)(opacity * 255.f + .5f), LWA_ALPHA)) {
        SetWindowLongPtrW(hwnd, GWL_EXSTYLE, style);
        return false;
    }
    SetWindowPos(hwnd, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    return true;
}

void yokipet_platform_set_click_through(YokiPetPlatform *platform,
    bool forced, bool pointer_transparent) {
    HWND window = native_window(platform);
    yokipet_windows_layered_set_click_through(platform, forced);
    yokipet_windows_borderless_set_click_through(window,
        forced || pointer_transparent);
}

void yokipet_platform_raise_window(SDL_Window *window) {
    if (!window) return;
    SDL_ShowWindow(window);
    HWND handle = (HWND)SDL_GetPointerProperty(SDL_GetWindowProperties(window),
        SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
    if (!handle) { SDL_RaiseWindow(window); return; }
    HWND proxy = yokipet_windows_layered_proxy(handle);
    if (IsIconic(handle)) ShowWindow(handle, SW_RESTORE);
    HWND foreground = GetForegroundWindow();
    DWORD foreground_thread = foreground ? GetWindowThreadProcessId(foreground, NULL) : 0;
    DWORD current_thread = GetCurrentThreadId();
    bool attached = foreground_thread && foreground_thread != current_thread &&
        AttachThreadInput(current_thread, foreground_thread, TRUE);
    BringWindowToTop(handle); SetForegroundWindow(handle); SetActiveWindow(handle);
    if (proxy) BringWindowToTop(proxy);
    if (attached) AttachThreadInput(current_thread, foreground_thread, FALSE);
    yokipet_windows_capture_configure(handle);
}

bool yokipet_platform_set_geometry(YokiPetPlatform *platform,
    int x, int y, int width, int height) {
    if (!platform || !platform->window) return false;
    int current_width, current_height;
    bool size_known = SDL_GetWindowSize(platform->window,
        &current_width, &current_height);
    int current_x, current_y;
    bool position_known = SDL_GetWindowPosition(platform->window,
        &current_x, &current_y);
    bool size_changed = !size_known || current_width != width || current_height != height;
    bool position_changed = !position_known || current_x != x || current_y != y;
    if (!size_changed && !position_changed) return true;
    HWND window = native_window(platform);
    if (!window) return false;
    if (size_changed &&
        !(SDL_GetWindowFlags(platform->window) & SDL_WINDOW_RESIZABLE) &&
        !SDL_SetWindowResizable(platform->window, true))
        return false;
    bool changed = SetWindowPos(window, NULL, position_changed ? x : current_x,
        position_changed ? y : current_y, size_changed ? width : current_width,
        size_changed ? height : current_height,
        SWP_NOZORDER | SWP_NOACTIVATE) != 0;
    if (!changed) return false;
    return SDL_SyncWindow(platform->window);
}
#endif
