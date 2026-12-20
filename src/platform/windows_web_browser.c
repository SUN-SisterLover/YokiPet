#include "web_tools.h"

#include <windows.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <string.h>

/* Store a stable browser ID, never a command line or an executable supplied
   by an imported JSON file. Resolve the installed browser again on launch. */
typedef struct WindowsBrowser {
    WebBrowser info;
    const wchar_t *exe;
} WindowsBrowser;
static const WindowsBrowser known[] = {
    {{"edge","Microsoft Edge"},L"msedge.exe"},
    {{"chrome","Google Chrome"},L"chrome.exe"},
    {{"firefox","Firefox"},L"firefox.exe"},
    {{"brave","Brave"},L"brave.exe"},
    {{"vivaldi","Vivaldi"},L"vivaldi.exe"},
    {{"opera","Opera"},L"opera.exe"},
    {{"360se","360 安全浏览器"},L"360se.exe"},
    {{"360chrome","360 极速浏览器"},L"360chrome.exe"},
    {{"qq","QQ 浏览器"},L"QQBrowser.exe"},
    {{"quark","夸克"},L"quark.exe"},
    {{"sogou","搜狗高速浏览器"},L"SogouExplorer.exe"},
    {{"arc","Arc"},L"Arc.exe"},
    {{"waterfox","Waterfox"},L"waterfox.exe"},
    {{"zen","Zen Browser"},L"zen.exe"}
};

static bool existing(const wchar_t *path, const wchar_t *exe) {
    if (!path[0] || path[1]!=L':' || path[2]!=L'\\') return false;
    const wchar_t *tail=wcsrchr(path,L'\\');
    if (!tail || _wcsicmp(tail+1,exe)) return false;
    DWORD attributes=GetFileAttributesW(path);
    return attributes!=INVALID_FILE_ATTRIBUTES && !(attributes&FILE_ATTRIBUTE_DIRECTORY);
}

static bool locate(const WindowsBrowser *app, wchar_t *path) {
    const HKEY roots[] = {HKEY_CURRENT_USER,HKEY_LOCAL_MACHINE};
    const REGSAM views[] = {KEY_WOW64_64KEY,KEY_WOW64_32KEY};
    wchar_t key[256];
    swprintf(key,SDL_arraysize(key),L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\%ls",app->exe);
    for (size_t r=0;r<SDL_arraysize(roots);++r) {
        for (size_t v=0;v<SDL_arraysize(views);++v) {
            DWORD bytes=YOKIPET_PATH_CAP*sizeof(wchar_t);
            HKEY entry=NULL;
            if (RegOpenKeyExW(roots[r],key,0,KEY_QUERY_VALUE|views[v],&entry)!=ERROR_SUCCESS) continue;
            LONG status=RegGetValueW(entry,NULL,NULL,RRF_RT_REG_SZ|RRF_RT_REG_EXPAND_SZ,NULL,path,&bytes);
            RegCloseKey(entry);
            if (status!=ERROR_SUCCESS) continue;
            if (path[0]==L'"') PathUnquoteSpacesW(path);
            if (existing(path,app->exe)) return true;
        }
    }
    return false;
}

int yokipet_web_browsers(WebBrowser *out, int cap) {
    wchar_t path[YOKIPET_PATH_CAP];
    int count=0;
    for (size_t i=0;i<SDL_arraysize(known) && count<cap;++i)
        if (locate(&known[i],path)) out[count++]=known[i].info;
    return count;
}

bool yokipet_web_launch(const char *browser, const char *url) {
    if (!url || (strncmp(url,"https://",8) && strncmp(url,"http://",7)) ||
        strlen(url)>=WEB_URL_CAP || strpbrk(url,"\"\\ \t\n\r")) return false;
    if (!browser || !*browser) return SDL_OpenURL(url);
    for (size_t i=0; i<SDL_arraysize(known); ++i) {
        if (strcmp(browser,known[i].info.id)) continue;
        wchar_t path[YOKIPET_PATH_CAP], args[WEB_URL_CAP+2];
        if (!locate(&known[i],path)) return false;
        int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,url,-1,args+1,WEB_URL_CAP);
        if (n<=1) return false;
        args[0]=L'"';
        args[n]=L'"';
        args[n+1]=0;
        /* A single, quoted argument. No command processor or shell script. */
        return (INT_PTR)ShellExecuteW(NULL,L"open",path,args,NULL,SW_SHOWNORMAL)>32;
    }
    return false;
}
