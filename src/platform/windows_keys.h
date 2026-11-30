#ifndef YOKIPET_WINDOWS_KEYS_H
#define YOKIPET_WINDOWS_KEYS_H

#ifdef _WIN32
#include "yokipet/input.h"
#include <windows.h>

typedef struct YokiPetWindowsKeyboard {
    bool down[YOKIPET_INPUT_KEY_STATE_CAP];
    uint64_t changed_ms[YOKIPET_INPUT_KEY_STATE_CAP];
    char name[YOKIPET_INPUT_KEY_STATE_CAP][YOKIPET_ID_CAP];
} YokiPetWindowsKeyboard;

typedef void (*YokiPetWindowsKeyEmit)(bool down, const char *name,
    void *userdata);

const char *yokipet_windows_key_name(const KBDLLHOOKSTRUCT *key, char output[16]);
bool yokipet_windows_keyboard_event(YokiPetWindowsKeyboard *state,
    const KBDLLHOOKSTRUCT *key, WPARAM message, UINT *drop_key_up,
    YokiPetWindowsKeyEmit emit, void *userdata);
void yokipet_windows_keyboard_reconcile(YokiPetWindowsKeyboard *state,
    uint64_t now_ms, YokiPetWindowsKeyEmit emit, void *userdata);
#endif

#endif
