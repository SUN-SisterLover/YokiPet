#include "windows_reference_hotkeys.h"
#include "../ui/quick_reference.h"
#include "../ui/color_picker.h"
#include "../ui/color_board.h"
#include "../ui/web_search.h"
#include "yokipet/preferences.h"
#include <windows.h>
#include <stdlib.h>
#include <string.h>

typedef struct HotkeyChord { UINT mods, vk; } HotkeyChord;
enum { VARIANTS = 4, PROBE_ID = 1000, REPEAT_TIMER = 1 };
enum { CLAIMED_KEY = WM_APP + 107, REPEAT_FLAG = 0x100 };
static const wchar_t class_name[] = L"YokiPet.ReferenceHotkeys";
static struct {
    HWND window;
    YokiPetApp *app;
    Uint32 event;
    Uint32 generation;
    SDL_WindowID target;
    bool enabled, initialized, blocked, wanted, has_picture;
    HotkeyChord live[YOKIPET_HOTKEY_SLOTS][VARIANTS];
    HotkeyChord contested[YOKIPET_HOTKEY_SLOTS][VARIANTS];
    YokiPetShortcutOptions previous;
    int held_id;
} keys;
/* Published by the UI thread. The input thread only claims a chord when
 * Windows refused its ordinary hotkey registration due to another owner. */
static SRWLOCK claim_lock = SRWLOCK_INIT;
static struct {
    HWND window;
    Uint32 generation;
    HotkeyChord chords[YOKIPET_HOTKEY_SLOTS][VARIANTS];
} claims;

static void publish_claims(HWND window) {
    AcquireSRWLockExclusive(&claim_lock);
    claims.window = window;
    claims.generation = keys.generation;
    memcpy(claims.chords, keys.contested, sizeof(claims.chords));
    ReleaseSRWLockExclusive(&claim_lock);
}

static UINT virtual_key(const char *name) {
    static const struct { const char *name; UINT vk; } names[] = {
        {"Enter",VK_RETURN},{"Escape",VK_ESCAPE},{"Tab",VK_TAB},{"Space",VK_SPACE},
        {"Pause",VK_PAUSE},{"PrintScreen",VK_SNAPSHOT},{"Insert",VK_INSERT},{"Home",VK_HOME},
        {"End",VK_END},{"PageUp",VK_PRIOR},{"PageDown",VK_NEXT},{"ArrowUp",VK_UP},
        {"ArrowDown",VK_DOWN},{"ArrowLeft",VK_LEFT},{"ArrowRight",VK_RIGHT},
        {"CapsLock",VK_CAPITAL},{"NumLock",VK_NUMLOCK},{"ScrollLock",VK_SCROLL},
        {"BackQuote",VK_OEM_3},{"-",VK_OEM_MINUS},{"=",VK_OEM_PLUS},{"BracketLeft",VK_OEM_4},
        {"BracketRight",VK_OEM_6},{"Backslash",VK_OEM_5},{"Semicolon",VK_OEM_1},
        {"Quote",VK_OEM_7},{"Comma",VK_OEM_COMMA},{"Period",VK_OEM_PERIOD},{"Slash",VK_OEM_2},
        {"KpMultiply",VK_MULTIPLY},{"KpPlus",VK_ADD},{"KpMinus",VK_SUBTRACT},
        {"KpDecimal",VK_DECIMAL},{"KpDivide",VK_DIVIDE}
    };
    if (name[0] && !name[1] && ((name[0] >= 'A' && name[0] <= 'Z') ||
        (name[0] >= '0' && name[0] <= '9'))) return (unsigned char)name[0];
    if (name[0] == 'F') {
        char *end; long n = strtol(name + 1, &end, 10);
        if (!*end && n >= 1 && n <= 24) return VK_F1 + (UINT)n - 1;
    }
    if (!strncmp(name, "Kp", 2) && name[2] >= '0' && name[2] <= '9' && !name[3])
        return (UINT)(VK_NUMPAD0 + name[2] - '0');
    for (size_t i = 0; i < SDL_arraysize(names); ++i)
        if (!SDL_strcasecmp(name, names[i].name)) return names[i].vk;
    return 0;
}

static int variants(const char *binding, bool reference, HotkeyChord out[VARIANTS]) {
    UINT mods = 0;
    const char *plus;
    while ((plus = strchr(binding, '+')) != NULL) {
        size_t n = (size_t)(plus - binding);
        if (n == 7 && !SDL_strncasecmp(binding,"Control",n)) mods |= MOD_CONTROL;
        else if (n == 4 && !SDL_strncasecmp(binding,"Ctrl",n)) mods |= MOD_CONTROL;
        else if (n == 5 && !SDL_strncasecmp(binding,"Shift",n)) mods |= MOD_SHIFT;
        else if (n == 3 && !SDL_strncasecmp(binding,"Alt",n)) mods |= MOD_ALT;
        else if (n == 4 && !SDL_strncasecmp(binding,"Meta",n)) mods |= MOD_WIN;
        else return 0;
        binding = plus + 1;
    }
    UINT vk = virtual_key(binding);
    if (!vk || vk == VK_F12) return 0;
    out[0] = (HotkeyChord){mods, vk};
    if (reference && mods == MOD_CONTROL && vk == VK_OEM_PLUS) {
        out[1] = (HotkeyChord){mods | MOD_SHIFT, vk};
        out[2] = (HotkeyChord){mods, VK_ADD};
        out[3] = (HotkeyChord){mods | MOD_SHIFT, VK_ADD};
        return 4;
    }
    if (reference && (mods & ~MOD_SHIFT) == MOD_CONTROL && vk == VK_OEM_MINUS) {
        out[1] = (HotkeyChord){mods, VK_SUBTRACT};
        return 2;
    }
    return 1;
}

static bool same(HotkeyChord a, HotkeyChord b) { return a.mods == b.mods && a.vk == b.vk; }
static int native_id(int slot, int index) { return 1 + slot * VARIANTS + index; }

static bool overlaps(const char *binding, bool aliases, const HotkeyChord *candidate, int count) {
    HotkeyChord other[VARIANTS];
    int n = variants(binding, aliases, other);
    for (int i = 0; i < count; ++i)
        for (int j = 0; j < n; ++j)
            if (same(candidate[i], other[j])) return true;
    return false;
}

bool yokipet_hotkey_matches_menu(const char *binding, bool reference, const char *menu_key) {
    char chord[64];
    size_t n = 0;
    for (; *menu_key && n + 1 < sizeof(chord); ++menu_key)
        if (*menu_key != ' ') chord[n++] = *menu_key;
    if (*menu_key || !n) return false;
    chord[n] = 0;
    if (!SDL_strcasecmp(chord, binding)) return true;
    /* Drawing apps commonly display Ctrl++ for the zoom-in chord. */
    bool plus_symbol = chord[n-1] == '+' && (n == 1 || chord[n-2] == '+');
    if (plus_symbol) chord[n-1] = '=';
    char *key = strrchr(chord, '+');
    key = key ? key + 1 : chord;
    static const struct { const char *menu, *binding; } aliases[] = {
        {"Up","ArrowUp"},{"Down","ArrowDown"},{"Left","ArrowLeft"},{"Right","ArrowRight"},
        {"Esc","Escape"},{"PgUp","PageUp"},{"PgDn","PageDown"},{"Del","Delete"},
        {"[","BracketLeft"},{"]","BracketRight"}
    };
    for (size_t i = 0; i < SDL_arraysize(aliases); ++i) {
        if (!SDL_strcasecmp(key, aliases[i].menu)) {
            SDL_strlcpy(key, aliases[i].binding, sizeof(chord) - (key - chord));
            break;
        }
    }
    HotkeyChord candidate[VARIANTS];
    int count = variants(chord, false, candidate);
    if (count && plus_symbol) candidate[0].mods |= MOD_SHIFT;
    return count && overlaps(binding, reference, candidate, count);
}

static bool app_conflict(const YokiPetShortcutOptions *options, const char *binding,
    const HotkeyChord *candidate, int count) {
    const char *fixed[] = {options->reference_switch, options->visible_cat,
        options->visible_preferences, options->mirror, options->pass_through, options->always_on_top};
    for (size_t i = 0; i < SDL_arraysize(fixed); ++i)
        if (binding != fixed[i] && overlaps(fixed[i], false, candidate, count)) return true;
    for (int i = 0; i < YOKIPET_REF_ACTION_COUNT; ++i)
        if (binding != options->reference[i] && overlaps(options->reference[i], true, candidate, count)) return true;
    return false;
}

bool yokipet_hotkey_available(const YokiPetShortcutOptions *options, const char *binding) {
    if (!binding[0]) return true;
    bool reference = false;
    for (int i = 0; i < YOKIPET_REF_ACTION_COUNT; ++i)
        if (binding == options->reference[i]) reference = true;
    HotkeyChord candidate[VARIANTS];
    int count = variants(binding, reference, candidate);
    if (!count || app_conflict(options, binding, candidate, count)) return false;
    for (int i = 0; i < count; ++i) {
        bool ours = false;
        for (int s = 0; s < YOKIPET_HOTKEY_SLOTS; ++s)
            for (int j = 0; j < VARIANTS; ++j)
                if (same(candidate[i], keys.live[s][j])) ours = true;
        if (ours) continue;
        /* With no message window, Windows can still probe on the calling thread. */
        if (!RegisterHotKey(keys.window, PROBE_ID, candidate[i].mods | MOD_NOREPEAT, candidate[i].vk))
            return false;
        UnregisterHotKey(keys.window, PROBE_ID);
    }
    return true;
}

static void release_slot(int slot) {
    for (int i = 0; i < VARIANTS; ++i) {
        if (keys.live[slot][i].vk) UnregisterHotKey(keys.window, native_id(slot, i));
        keys.live[slot][i] = (HotkeyChord){0};
        keys.contested[slot][i] = (HotkeyChord){0};
    }
}

static void install(int slot, const char *binding) {
    HotkeyChord chords[VARIANTS];
    int count = variants(binding, slot < YOKIPET_HOTKEY_SWITCH, chords);
    if (!count || app_conflict(&keys.app->config.shortcuts, binding, chords, count)) return;
    for (int i = 0; i < count; ++i) {
        if (!RegisterHotKey(keys.window, native_id(slot,i), chords[i].mods | MOD_NOREPEAT, chords[i].vk)) {
            if (slot != YOKIPET_HOTKEY_SWITCH && GetLastError() == ERROR_HOTKEY_ALREADY_REGISTERED) {
                keys.contested[slot][i] = chords[i];
                continue;
            }
            release_slot(slot);
            return;
        }
        keys.live[slot][i] = chords[i];
    }
}

static void stop_repeat(void) {
    if (keys.held_id) KillTimer(keys.window, REPEAT_TIMER);
    keys.held_id = 0;
}

static void post_action(int slot, bool repeat) {
    SDL_Event e = {0};
    e.type = keys.event;
    e.user.windowID = keys.target;
    e.user.code = slot + (repeat ? YOKIPET_REF_ACTION_COUNT : 0);
    e.user.data1 = (void *)(uintptr_t)keys.generation;
    SDL_PushEvent(&e);
}

static bool external_foreground(void) {
    DWORD pid = 0;
    HWND foreground = GetForegroundWindow();
    return foreground && GetWindowThreadProcessId(foreground, &pid) && pid != GetCurrentProcessId();
}

static UINT current_modifiers(void) {
    UINT mods = 0;
    if (GetAsyncKeyState(VK_CONTROL) & 0x8000) mods |= MOD_CONTROL;
    if (GetAsyncKeyState(VK_SHIFT) & 0x8000) mods |= MOD_SHIFT;
    if (GetAsyncKeyState(VK_MENU) & 0x8000) mods |= MOD_ALT;
    if ((GetAsyncKeyState(VK_LWIN) | GetAsyncKeyState(VK_RWIN)) & 0x8000) mods |= MOD_WIN;
    return mods;
}

static bool held(HotkeyChord c) {
    return current_modifiers() == c.mods && (GetAsyncKeyState((int)c.vk) & 0x8000);
}

static bool repeatable(int slot) {
    return slot < YOKIPET_REF_ACTION_COUNT && slot != YOKIPET_REF_FLIP_X &&
        slot != YOKIPET_REF_FLIP_Y && slot != YOKIPET_REF_SNIP && slot != YOKIPET_REF_UNDO;
}

bool yokipet_hotkey_claim_key(unsigned vk, uintptr_t message) {
    /* Only the input thread accesses held keys. Consume the matching release
     * even if focus or mode changes between press and release. */
    static struct { int slot_plus_one; Uint32 generation; } pressed[256];
    if (vk == 0 || vk >= 256) return false;
    bool was_down = pressed[vk].slot_plus_one != 0;
    if (message == WM_KEYUP || message == WM_SYSKEYUP) {
        pressed[vk].slot_plus_one = 0;
        return was_down;
    }
    if (message != WM_KEYDOWN && message != WM_SYSKEYDOWN) return false;
    bool claimed = was_down;
    AcquireSRWLockShared(&claim_lock);
    if (claims.window && external_foreground()) {
        UINT mods = current_modifiers();
        for (int slot = 0; slot < YOKIPET_HOTKEY_SLOTS; ++slot) {
            for (int i = 0; i < VARIANTS; ++i) {
                if (!same(claims.chords[slot][i], (HotkeyChord){mods,vk})) continue;
                if (was_down && (pressed[vk].generation != claims.generation ||
                    pressed[vk].slot_plus_one != slot+1 || !repeatable(slot))) goto done;
                if (PostMessageW(claims.window, CLAIMED_KEY, slot | (was_down ? REPEAT_FLAG : 0),
                    claims.generation)) {
                    pressed[vk].slot_plus_one = slot+1;
                    pressed[vk].generation = claims.generation;
                    claimed = true;
                }
                goto done;
            }
        }
    }
done:
    ReleaseSRWLockShared(&claim_lock);
    return claimed;
}

static LRESULT CALLBACK hotkey_proc(HWND window, UINT msg, WPARAM w, LPARAM l) {
    if (msg == CLAIMED_KEY) {
        int slot = (int)(w & ~REPEAT_FLAG);
        if (!keys.enabled || (Uint32)l != keys.generation || !external_foreground()) return 0;
        if (slot >= 0 && slot < YOKIPET_REF_ACTION_COUNT)
            post_action(slot, (w & REPEAT_FLAG) != 0);
        else if (slot >= YOKIPET_DESKTOP_SLOT && slot < YOKIPET_HOTKEY_SLOTS)
            post_action(-1 - (slot - YOKIPET_DESKTOP_SLOT), false);
        return 0;
    }
    if (msg == WM_HOTKEY && w >= 1 && w <= YOKIPET_HOTKEY_SLOTS * VARIANTS) {
        int slot = ((int)w - 1) / VARIANTS;
        HotkeyChord chord = keys.live[slot][((int)w - 1) % VARIANTS];
        if (!chord.vk || !same(chord, (HotkeyChord){LOWORD(l), HIWORD(l)})) return 0;
        if (slot == YOKIPET_HOTKEY_SWITCH) {
            yokipet_hotkeys_toggle(keys.app);
            return 0;
        }
        /* Desktop commands already consume the app's existing hardware input queue. */
        if (slot >= YOKIPET_DESKTOP_SLOT || !keys.enabled || !external_foreground()) return 0;
        stop_repeat();
        post_action(slot, false);
        if (repeatable(slot)) {
            keys.held_id = (int)w;
            SetTimer(window, REPEAT_TIMER, 350, NULL);
        }
        return 0;
    }
    if (msg == WM_TIMER && w == REPEAT_TIMER && keys.held_id) {
        int index = keys.held_id - 1;
        HotkeyChord chord = keys.live[index / VARIANTS][index % VARIANTS];
        if (keys.enabled && external_foreground() && held(chord)) {
            post_action(index / VARIANTS, true);
            SetTimer(window, REPEAT_TIMER, 40, NULL);
        } else stop_repeat();
        return 0;
    }
    return DefWindowProcW(window, msg, w, l);
}

void yokipet_hotkeys_sync(YokiPetApp *app) {
    if (app->smoke) return;
    if (!keys.initialized) {
        WNDCLASSW wc = {0};
        wc.lpfnWndProc = hotkey_proc;
        wc.hInstance = GetModuleHandleW(NULL);
        wc.lpszClassName = class_name;
        keys.initialized = true;
        keys.app = app;
        keys.event = SDL_RegisterEvents(1);
        if (!keys.event || !RegisterClassW(&wc)) return;
        keys.window = CreateWindowExW(0,class_name,L"",0,0,0,0,0,HWND_MESSAGE,NULL,wc.hInstance,NULL);
    }
    if (!keys.window) return;
    const YokiPetShortcutOptions *options = &app->config.shortcuts;
    bool blocked = yokipet_color_active(app) || yokipet_color_board_focused(app) || yokipet_web_focused(app) ||
        yokipet_preferences_shortcuts_blocked(app->preferences);
    bool changed = memcmp(options, &keys.previous, sizeof(*options)) != 0;
    bool refresh_switch = changed || blocked != keys.blocked;
    bool wanted = keys.enabled && !blocked && external_foreground();
    bool has_picture = false;
    SDL_WindowID target = wanted ? yokipet_reference_global_target(app, &has_picture) : 0;
    if (!refresh_switch && keys.wanted == wanted && keys.target == target &&
        keys.has_picture == has_picture) return;
    stop_repeat();
    ++keys.generation;
    for (int i = 0; i < YOKIPET_HOTKEY_SLOTS; ++i)
        if (i != YOKIPET_HOTKEY_SWITCH) release_slot(i);
    if (refresh_switch) {
        release_slot(YOKIPET_HOTKEY_SWITCH);
        if (!blocked) install(YOKIPET_HOTKEY_SWITCH, options->reference_switch);
        if (!blocked && !keys.live[YOKIPET_HOTKEY_SWITCH][0].vk) keys.enabled = false;
    }
    if (keys.enabled && wanted) {
        const char *desktop[] = {options->visible_cat, options->visible_preferences,
            options->mirror, options->pass_through, options->always_on_top};
        for (int i = 0; i < YOKIPET_DESKTOP_KEY_COUNT; ++i)
            install(YOKIPET_DESKTOP_SLOT + i, desktop[i]);
    }
    if (keys.enabled && target)
        for (int i = 0; i < YOKIPET_REF_ACTION_COUNT; ++i)
            if (has_picture || i == YOKIPET_REF_SNIP) install(i, options->reference[i]);
    keys.previous = *options;
    keys.blocked = blocked;
    keys.wanted = wanted;
    keys.target = target;
    keys.has_picture = has_picture;
    bool contested = false;
    for (int slot = 0; slot < YOKIPET_HOTKEY_SLOTS; ++slot)
        for (int i = 0; i < VARIANTS; ++i)
            contested |= keys.contested[slot][i].vk != 0;
    publish_claims(contested ? keys.window : NULL);
}

void yokipet_hotkeys_retry(YokiPetApp *app) {
    keys.blocked = !yokipet_preferences_shortcuts_blocked(app->preferences);
    yokipet_hotkeys_sync(app);
}

bool yokipet_hotkeys_desktop_allowed(YokiPetDesktopShortcut action) {
    return !external_foreground() || (keys.enabled && keys.live[YOKIPET_DESKTOP_SLOT + action][0].vk);
}

bool yokipet_hotkeys_enabled(void) { return keys.enabled; }

bool yokipet_hotkeys_toggle(YokiPetApp *app) {
    if (!keys.live[YOKIPET_HOTKEY_SWITCH][0].vk) return false;
    keys.enabled = !keys.enabled;
    yokipet_hotkeys_sync(app);
    app->hotkey_hint_until_ms = SDL_GetTicks() + 1250;
    app->alarm_check_ms = 0;
    yokipet_preferences_invalidate(app->preferences);
    return true;
}

bool yokipet_hotkeys_event(YokiPetApp *app, const SDL_Event *event) {
    if (!keys.event || event->type != keys.event) return false;
    if (keys.enabled && keys.generation == (Uint32)(uintptr_t)event->user.data1 &&
        external_foreground()) {
        int code = event->user.code;
        if (code < 0) yokipet_desktop_action(app, -1 - code);
        else yokipet_reference_global_action(app, event->user.windowID,
            (YokiPetReferenceAction)(code % YOKIPET_REF_ACTION_COUNT), code >= YOKIPET_REF_ACTION_COUNT);
    }
    return true;
}

void yokipet_hotkeys_close(void) {
    publish_claims(NULL);
    if (keys.window) {
        stop_repeat();
        for (int i = 0; i < YOKIPET_HOTKEY_SLOTS; ++i) release_slot(i);
        DestroyWindow(keys.window);
    }
    if (keys.initialized) UnregisterClassW(class_name, GetModuleHandleW(NULL));
    memset(&keys, 0, sizeof(keys));
}
