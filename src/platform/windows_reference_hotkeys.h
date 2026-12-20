#ifndef YOKIPET_WINDOWS_REFERENCE_HOTKEYS_H
#define YOKIPET_WINDOWS_REFERENCE_HOTKEYS_H
#include "../runtime/runtime.h"
#define YOKIPET_HOTKEY_SWITCH YOKIPET_REF_ACTION_COUNT
#define YOKIPET_DESKTOP_SLOT (YOKIPET_REF_ACTION_COUNT + 1)
#define YOKIPET_HOTKEY_SLOTS (YOKIPET_DESKTOP_SLOT + YOKIPET_DESKTOP_KEY_COUNT)
bool yokipet_hotkeys_desktop_allowed(YokiPetDesktopShortcut action);
void yokipet_hotkeys_sync(YokiPetApp *app);
void yokipet_hotkeys_retry(YokiPetApp *app);
void yokipet_hotkeys_close(void);
bool yokipet_hotkeys_event(YokiPetApp *app, const SDL_Event *event);
bool yokipet_hotkeys_enabled(void);
bool yokipet_hotkey_claim_key(unsigned vk, uintptr_t message);
void yokipet_desktop_action(YokiPetApp *app, YokiPetDesktopShortcut action);
bool yokipet_hotkey_matches_menu(const char *binding, bool reference, const char *menu_key);
bool yokipet_hotkeys_toggle(YokiPetApp *app);
bool yokipet_hotkey_available(const YokiPetShortcutOptions *options, const char *binding);
#endif
