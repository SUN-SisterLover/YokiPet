#include "windows_paint_menus.h"
#include "windows_reference_hotkeys.h"
#include <tlhelp32.h>
#include <wchar.h>

typedef struct MenuCommand {
    char binding[64];
    char *title;
} MenuCommand;

typedef struct PaintMenu {
    YokiPetPaintMenuStatus status;
    MenuCommand *commands;
    size_t count, capacity;
} PaintMenu;
static PaintMenu menus[YOKIPET_PAINT_COUNT];

static void collect_menu(PaintMenu *out, HMENU menu, int depth) {
    if (!menu || depth > 16) return;
    int count = GetMenuItemCount(menu);
    for (int i = 0; i < count; ++i) {
        HMENU sub = GetSubMenu(menu, i);
        if (sub) { collect_menu(out, sub, depth + 1); continue; }
        wchar_t label[512];
        int len = GetMenuStringW(menu, i, label, SDL_arraysize(label), MF_BYPOSITION);
        if (len <= 0 || len >= (int)SDL_arraysize(label) - 1) continue;
        wchar_t *tab = wcschr(label, L'\t');
        if (!tab) continue;
        *tab++ = 0;
        char binding[64];
        if (!WideCharToMultiByte(CP_UTF8, 0, tab, -1, binding, sizeof(binding), NULL, NULL)) continue;
        /* Strip menu mnemonics, retaining literal double ampersands. */
        size_t n = 0;
        for (size_t j = 0; label[j]; ++j) {
            if (label[j] == '&' && label[++j] == 0) break;
            label[n++] = label[j];
        }
        label[n] = 0;
        if (!n || !binding[0]) continue;
        char *title = SDL_iconv_string("UTF-8", "UTF-16LE", (const char *)label,
            (n + 1) * sizeof(wchar_t));
        if (!title) continue;
        if (out->count == out->capacity) {
            size_t next = out->capacity ? out->capacity * 2 : 32;
            MenuCommand *commands = SDL_realloc(out->commands, next * sizeof(*commands));
            if (!commands) { SDL_free(title); return; }
            out->capacity = next;
            out->commands = commands;
        }
        MenuCommand *entry = &out->commands[out->count++];
        SDL_strlcpy(entry->binding, binding, sizeof(entry->binding));
        entry->title = title;
    }
}

typedef struct PaintProcess { DWORD pid; PaintMenu *menu; } PaintProcess;
static BOOL CALLBACK read_window(HWND window, LPARAM data) {
    PaintProcess *process = (PaintProcess *)data;
    DWORD pid = 0;
    GetWindowThreadProcessId(window, &pid);
    if (pid == process->pid && IsWindowVisible(window))
        collect_menu(process->menu, GetMenu(window), 0);
    return TRUE;
}

void yokipet_paint_menus_refresh(void) {
    for (int i = 0; i < YOKIPET_PAINT_COUNT; ++i) {
        PaintMenu *m = &menus[i];
        for (size_t j = 0; j < m->count; ++j) SDL_free(m->commands[j].title);
        m->count = 0;
        m->status = YOKIPET_PAINT_CLOSED;
    }
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        for (int i = 0; i < YOKIPET_PAINT_COUNT; ++i) menus[i].status = YOKIPET_PAINT_UNAVAILABLE;
        return;
    }
    PROCESSENTRY32W p = {sizeof(p)};
    if (Process32FirstW(snapshot, &p)) do {
        PaintMenu *m = NULL;
        if (!_wcsicmp(p.szExeFile, L"sai.exe") || !_wcsicmp(p.szExeFile, L"sai2.exe"))
            m = &menus[YOKIPET_PAINT_SAI];
        else if (!_wcsicmp(p.szExeFile, L"CLIPStudioPaint.exe"))
            m = &menus[YOKIPET_PAINT_CSP];
        if (!m) continue;
        PaintProcess process = {p.th32ProcessID, m};
        EnumWindows(read_window, (LPARAM)&process);
        m->status = m->count ? YOKIPET_PAINT_READABLE : YOKIPET_PAINT_UNAVAILABLE;
    } while (Process32NextW(snapshot, &p));
    CloseHandle(snapshot);
}

YokiPetPaintMenuStatus yokipet_paint_menu_status(YokiPetPaintApp app) { return menus[app].status; }

const char *yokipet_paint_menu_command(YokiPetPaintApp app, const char *binding, bool reference) {
    if (!*binding) return NULL;
    const PaintMenu *m = &menus[app];
    for (size_t i = 0; i < m->count; ++i) {
        if (yokipet_hotkey_matches_menu(binding, reference, m->commands[i].binding))
            return m->commands[i].title;
    }
    return NULL;
}
