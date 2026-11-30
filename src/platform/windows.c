#include "yokipet/platform.h"
#include "windows_borderless.h"
#include "windows_capture.h"
#include "windows_direct_input.h"
#include "windows_input.h"
#include "windows_layered.h"
#include "windows_startup.h"
#ifdef _WIN32
#include <SDL3/SDL.h>
#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_video.h>
#include <dwmapi.h>
#include <string.h>
#include <windows.h>
static HWND native_window(YokiPetPlatform *platform) {
    return (HWND)SDL_GetPointerProperty(SDL_GetWindowProperties(platform->window),
        SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
}

YokiPetResult yokipet_platform_init(YokiPetPlatform *platform, SDL_Window *window,
    YokiPetInputState *input, YokiPetError *error) {
    if (!platform || !window || !input) return YOKIPET_ERROR_ARGUMENT;
    memset(platform, 0, sizeof(*platform));
    platform->window = window; platform->input = input;
    platform->window_opacity = 1.0f; platform->presenter = yokipet_windows_layered_create();
    if (!platform->presenter) {
        yokipet_error_set(error, YOKIPET_ERROR_MEMORY,
            "Cannot allocate the Windows layered presenter");
        return YOKIPET_ERROR_MEMORY;
    }
    platform->wake_event_type = SDL_RegisterEvents(1);
    if (platform->wake_event_type == (Uint32)-1) {
        yokipet_windows_layered_destroy(platform);
        yokipet_error_set(error, YOKIPET_ERROR_PLATFORM,
            "Cannot reserve the Windows input wake event");
        return YOKIPET_ERROR_PLATFORM;
    }
    if (!yokipet_windows_input_start(platform)) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
            "Global input hooks are unavailable; the window will continue without global input");
    }
    HWND hwnd = native_window(platform);
    if (!yokipet_windows_direct_input_create(platform, hwnd))
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
            "DirectInput mouse tracking is unavailable");
    SetWindowTextW(hwnd, yokipet_windows_instance_title());
    yokipet_windows_borderless_install(hwnd);
    yokipet_windows_capture_configure(hwnd);
    if (!SDL_SetWindowResizable(window, true)) {
        SDL_LogWarn(SDL_LOG_CATEGORY_VIDEO,
            "Borderless resize is unavailable: %s", SDL_GetError());
    }
    if (SDL_GetWindowFlags(window) & SDL_WINDOW_TRANSPARENT) {
        MARGINS margins = {-1, -1, -1, -1};
        DwmExtendFrameIntoClientArea(hwnd, &margins);
    }
    SetWindowPos(hwnd, NULL, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE |
        SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    return YOKIPET_OK;
}
void yokipet_platform_shutdown(YokiPetPlatform *platform) {
    if (!platform) return;
    HWND window = native_window(platform);
    if (window) yokipet_windows_borderless_uninstall(window);
    yokipet_windows_direct_input_destroy(platform);
    yokipet_windows_input_stop(platform);
    yokipet_windows_layered_destroy(platform);
}

static HWND desktop_anchor(void) {
    HWND program_manager = FindWindowW(L"Progman", NULL);
    if (!program_manager) return NULL;
    HWND worker = NULL;
    while ((worker = FindWindowExW(NULL, worker, L"WorkerW", NULL)) != NULL)
        if (FindWindowExW(worker, NULL, L"SHELLDLL_DefView", NULL))
            return worker;
    return program_manager;
}

static void apply_window_level(HWND window, bool topmost) {
    if (!window) return;
    RECT before = {0};
    bool positioned = GetWindowRect(window, &before) != FALSE;
    HWND owner = topmost ? NULL : desktop_anchor();
    SetWindowLongPtrW(window, GWLP_HWNDPARENT, (LONG_PTR)owner);
    SetWindowPos(window, topmost ? HWND_TOPMOST : HWND_NOTOPMOST,
        0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE |
        SWP_FRAMECHANGED);
    if (!topmost)
        SetWindowPos(window, HWND_TOP, 0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    if (positioned) {
        RECT after = {0};
        if (GetWindowRect(window, &after) &&
            (after.left != before.left || after.top != before.top))
            SetWindowPos(window, NULL, before.left, before.top, 0, 0,
                SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

void yokipet_platform_set_always_on_top(YokiPetPlatform *platform, bool enabled) {
    if (!platform || !platform->window) return;
    bool applied = SDL_SetWindowAlwaysOnTop(platform->window, enabled);
    HWND window = native_window(platform);
    if (!applied && window)
        SetWindowPos(window, enabled ? HWND_TOPMOST : HWND_NOTOPMOST,
            0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    apply_window_level(window, enabled);
    yokipet_windows_layered_set_always_on_top(platform, enabled);
    yokipet_windows_capture_configure(window);
}
void yokipet_platform_begin_drag(YokiPetPlatform *platform,
    YokiPetModalTick modal_tick, void *userdata) {
    HWND hwnd = native_window(platform);
    yokipet_windows_begin_drag(hwnd, modal_tick, userdata);
}
bool yokipet_platform_dynamic_hit_supported(void) { return true; }
void yokipet_platform_relative_pointer_reset(YokiPetPlatform *platform) {
    yokipet_windows_direct_input_reset(platform);
}
#endif
