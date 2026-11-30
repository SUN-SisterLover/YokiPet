#include "windows_update.h"
#include "../core/windows_utf8.h"
#include "yokipet/path.h"

#include <stdio.h>
#include <stdlib.h>
#include <windows.h>
#include <wchar.h>

static HANDLE worker;
static HANDLE quit_event;

void yokipet_update_close(void) {
    if (worker) CloseHandle(worker);
    if (quit_event) CloseHandle(quit_event);
    worker = NULL;
    quit_event = NULL;
}

bool yokipet_update_requested_exit(void) {
    if (!worker) return false;
    if (WaitForSingleObject(quit_event, 0) == WAIT_OBJECT_0) return true;
    if (WaitForSingleObject(worker, 0) == WAIT_OBJECT_0) yokipet_update_close();
    return false;
}

static bool write_helper(const wchar_t *path) {
    HRSRC res = FindResourceW(NULL, MAKEINTRESOURCEW(102), MAKEINTRESOURCEW(10));
    HGLOBAL loaded = res ? LoadResource(NULL, res) : NULL;
    const void *bytes = loaded ? LockResource(loaded) : NULL;
    DWORD size = res ? SizeofResource(NULL, res) : 0;
    if (!bytes || !size) return false;
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return false;
    /* Windows PowerShell 5.1 needs a BOM for the Chinese dialog text. */
    DWORD n = 0;
    bool ok = WriteFile(f, "\xef\xbb\xbf", 3, &n, NULL) && n == 3 &&
        WriteFile(f, bytes, size, &n, NULL) && n == size;
    CloseHandle(f);
    return ok;
}

bool yokipet_update_check(const char *data_root, bool chinese) {
    if (worker && WaitForSingleObject(worker, 0) == WAIT_TIMEOUT) return true;
    yokipet_update_close();
    char file[YOKIPET_PATH_CAP];
    if (!yokipet_path_join(file, sizeof(file), data_root, "release-update.ps1")) return false;
    wchar_t *path = yokipet_windows_wide(file);
    if (!path) return false;
    wchar_t system[MAX_PATH], shell[MAX_PATH], event_name[80], command[2048];
    UINT n = GetSystemDirectoryW(system, MAX_PATH);
    bool ok = false;
    if (!n || n >= MAX_PATH ||
        swprintf(shell, MAX_PATH, L"%ls\\WindowsPowerShell\\v1.0\\powershell.exe", system) < 0 ||
        !write_helper(path)) goto done;
    DWORD pid = GetCurrentProcessId();
    swprintf(event_name, 80, L"Local\\YokiPet.Update.%lu", pid);
    quit_event = CreateEventW(NULL, FALSE, FALSE, event_name);
    if (!quit_event || swprintf(command, 2048,
        L"\"%ls\" -NoLogo -NoProfile -NonInteractive -STA -ExecutionPolicy RemoteSigned "
        L"-File \"%ls\" -ParentId %lu -CurrentVersion %hs -Language %ls",
        shell, path, pid, YOKIPET_VERSION, chinese ? L"zh" : L"en") < 0) goto done;
    STARTUPINFOW start = {0};
    PROCESS_INFORMATION process = {0};
    start.cb = sizeof(start);
    if (CreateProcessW(shell, command, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, system, &start, &process)) {
        CloseHandle(process.hThread);
        worker = process.hProcess;
        ok = true;
    }
done:
    free(path);
    if (!ok) yokipet_update_close();
    return ok;
}
