#define COBJMACROS
#include "windows_photoshop.h"
#include "windows_color_sync.h"
#include "yokipet/config.h"
#include <windows.h>
#include <oleauto.h>
#include <SDL3/SDL.h>
#include <yyjson.h>
#include <stdio.h>
#include <string.h>

/* Attach only to a running Photoshop instance. The script queries the live menu
   descriptor without opening a document or invoking a menu command. */
static const wchar_t query[] =
    L"(function(){var s=stringIDToTypeID,r=new ActionReference();"
    L"r.putProperty(s('property'),s('menuBarInfo'));"
    L"r.putEnumerated(s('application'),s('ordinal'),s('targetEnum'));"
    L"var d=new ActionDescriptor();d.putObject(s('object'),s('null'),"
    L"executeActionGet(r).getObjectValue(s('menuBarInfo')));"
    L"return executeAction(s('convertJSONdescriptor'),d,DialogModes.NO).getString(s('json'));})()";

typedef struct PsMenuKey {
    char chord[YOKIPET_SHORTCUT_CAP];
    char title[256];
} PsMenuKey;
static struct {
    DWORD pid, worker_pid;
    HANDLE worker;
    BSTR response;
    YokiPetPhotoshopStatus status;
    PsMenuKey *keys;
    size_t count, capacity;
} ps;

/* Both tasks run on their own COM apartment. Only attach to the running
   editor. Creating an instance here could open a second Photoshop. */
static BSTR evaluate(const wchar_t *script) {
    BSTR response = NULL;
    CLSID cls; IUnknown *object = NULL; IDispatch *app = NULL;
    VARIANT argument, result; VariantInit(&argument); VariantInit(&result);
    EXCEPINFO error = {0};
    if (SUCCEEDED(CLSIDFromProgID(L"Photoshop.Application",&cls)) &&
        SUCCEEDED(GetActiveObject(&cls,NULL,&object)) &&
        SUCCEEDED(IUnknown_QueryInterface(object,&IID_IDispatch,(void **)&app))) {
        wchar_t *name = L"DoJavaScript"; DISPID id;
        if (SUCCEEDED(IDispatch_GetIDsOfNames(app,&IID_NULL,&name,1,LOCALE_USER_DEFAULT,&id))) {
            argument.vt = VT_BSTR; argument.bstrVal = SysAllocString(script);
            DISPPARAMS params = {&argument,NULL,1,0};
            if (argument.bstrVal && SUCCEEDED(IDispatch_Invoke(app,id,&IID_NULL,LOCALE_USER_DEFAULT,
                DISPATCH_METHOD,&params,&result,&error,NULL)) && result.vt == VT_BSTR) {
                response = result.bstrVal;
                result.vt = VT_EMPTY;
            }
        }
    }
    SysFreeString(error.bstrSource); SysFreeString(error.bstrDescription);
    SysFreeString(error.bstrHelpFile);
    VariantClear(&argument); VariantClear(&result);
    if (app) IDispatch_Release(app);
    if (object) IUnknown_Release(object);
    return response;
}

static DWORD WINAPI read_menu(void *unused) {
    (void)unused;
    if (FAILED(CoInitializeEx(NULL,COINIT_APARTMENTTHREADED))) return 1;
    ps.response = evaluate(query);
    CoUninitialize();
    return 0;
}

/* Only numeric color literals enter ExtendScript. Read back the actual RGB
   values, including any color profile conversion performed by Photoshop. */
bool yokipet_ps_color_script(wchar_t *script, size_t capacity,
        const YokiPetColorPair *write, bool both) {
    static const wchar_t read[] =
        L"function rgb(c){var v=c.rgb;"
        L"return (16777216+65536*Math.round(v.red)+256*Math.round(v.green)+"
        L"Math.round(v.blue)).toString(16).slice(-6);}"
        L"return rgb(app.foregroundColor)+':'+rgb(app.backgroundColor);"
        L"}catch(e){return '';}})()";
    static const wchar_t set[] =
        L"function put(n,back){var r=n>>16,g=(n>>8)&255,b=n&255;"
        L"try{var id=charIDToTypeID,a=new ActionDescriptor(),"
        L"v=new ActionDescriptor(),t=new ActionReference();"
        L"t.putProperty(id('Clr '),id(back?'BckC':'FrgC'));a.putReference(id('null'),t);"
        L"v.putDouble(id('Rd  '),r);v.putDouble(id('Grn '),g);v.putDouble(id('Bl  '),b);"
        L"a.putObject(id('T   '),id('RGBC'),v);a.putString(id('Srce'),'photoshopPicker');"
        L"executeAction(id('setd'),a,DialogModes.NO);}"
        L"catch(e){var c=new SolidColor();c.rgb.red=r;c.rgb.green=g;c.rgb.blue=b;"
        L"if(back)app.backgroundColor=c;else app.foregroundColor=c;}}";
    if (!script || capacity < 2) return false;
    int n;
    if (write) {
        wchar_t background[48] = {0};
        if (both) swprintf(background,SDL_arraysize(background),L"put(%u,true);",
            (unsigned)(write->background & 0xffffffu));
        n = swprintf(script,capacity,L"(function(){try{%lsput(%u,false);%ls%ls",
            set,(unsigned)(write->foreground & 0xffffffu),background,read);
    } else n = swprintf(script,capacity,L"(function(){try{%ls",read);
    return n > 0 && (size_t)n < capacity;
}

bool yokipet_ps_color_result(const wchar_t *response, YokiPetColorPair *result) {
    if (!response || !result || wcslen(response) != 13 || response[6] != L':') return false;
    uint32_t values[2] = {0};
    for (int i = 0; i < 13; ++i) {
        if (i == 6) continue;
        wchar_t c = response[i];
        unsigned digit;
        if (c >= L'0' && c <= L'9') digit = (unsigned)(c-L'0');
        else if (c >= L'A' && c <= L'F') digit = (unsigned)(c-L'A')+10;
        else if (c >= L'a' && c <= L'f') digit = (unsigned)(c-L'a')+10;
        else return false;
        values[i/7] = (values[i/7] << 4) | digit;
    }
    *result = (YokiPetColorPair){.foreground=values[0],.background=values[1],
        .has_background=true,.hsb=yokipet_palette_hsb(values[0],0)};
    return true;
}

bool yokipet_ps_exchange(const YokiPetColorPair *write, bool both, YokiPetColorPair *result) {
    wchar_t script[1400];
    if (!yokipet_ps_color_script(script,SDL_arraysize(script),write,both)) return false;
    BSTR response = evaluate(script);
    bool ok = response && SysStringLen(response) == 13 && yokipet_ps_color_result(response,result);
    SysFreeString(response);
    return ok;
}

static void clear_menu(void) {
    SDL_free(ps.keys); ps.keys = NULL; ps.count = ps.capacity = 0;
}
static bool add_item(yyjson_val *item) {
    yyjson_val *key = yyjson_obj_get(item,"menuShortcut");
    const char *title = yyjson_get_str(yyjson_obj_get(item,"title"));
    const char *primary = yyjson_get_str(yyjson_obj_get(key,"keyChar"));
    int fn = yyjson_get_int(yyjson_obj_get(key,"functionKey"));
    if (!title || !*title || ((!primary || !*primary) && (fn < 1 || fn > 24))) return true;
    char function[8];
    if (!primary || !*primary) { snprintf(function,sizeof(function),"F%d",fn); primary = function; }
    bool shift = yyjson_is_true(yyjson_obj_get(key,"shiftKey"));
    bool ctrl = yyjson_is_true(yyjson_obj_get(key,"commandKey")) || yyjson_is_true(yyjson_obj_get(key,"controlKey"));
    bool alt = yyjson_is_true(yyjson_obj_get(key,"optionKey"));
    static const struct { char symbol; const char *name; bool shifted; } names[] = {
        {'+',"=",true},{',',"Comma",false},{'.',"Period",false},{';',"Semicolon",false},
        {39,"Quote",false},{'/',"Slash",false},{92,"Backslash",false},{'[',"BracketLeft",false},
        {']',"BracketRight",false},{96,"BackQuote",false},{'{',"BracketLeft",true},
        {'}',"BracketRight",true},{'<',"Comma",true},{'>',"Period",true}
    };
    if (!primary[1]) for (size_t i = 0; i < SDL_arraysize(names); ++i) {
        if (primary[0] != names[i].symbol) continue;
        shift = shift || names[i].shifted; primary = names[i].name; break;
    }
    if (ps.count == ps.capacity) {
        size_t cap = ps.capacity ? 2 * ps.capacity : 128;
        if (cap > 16384) return false;
        PsMenuKey *p = SDL_realloc(ps.keys,cap * sizeof(*p));
        if (!p) return false;
        ps.keys = p; ps.capacity = cap;
    }
    PsMenuKey *entry = &ps.keys[ps.count];
    int n = snprintf(entry->chord,sizeof(entry->chord),"%s%s%s%s",
        ctrl ? "Control+" : "",shift ? "Shift+" : "",alt ? "Alt+" : "",primary);
    if (n > 0 && (size_t)n < sizeof(entry->chord)) {
        SDL_utf8strlcpy(entry->title,title,sizeof(entry->title));
        char *access_key = strstr(entry->title,"(&");
        if (access_key && access_key[2] && access_key[3] == ')')
            memmove(access_key,access_key+4,strlen(access_key+4)+1);
        ++ps.count;
    }
    return true;
}

static bool collect(yyjson_val *parent,unsigned depth) {
    if (depth > 32) return false;
    yyjson_val *item, *items = yyjson_obj_get(parent,"submenu");
    size_t i, n;
    yyjson_arr_foreach(items,i,n,item) {
        if (!add_item(item) || !collect(item,depth+1)) return false;
    }
    return true;
}
static bool parse_response(BSTR text) {
    UINT len = SysStringLen(text);
    if (!len || len > 8000000) return false;
    int size = WideCharToMultiByte(CP_UTF8,0,text,(int)len,NULL,0,NULL,NULL);
    if (size <= 0) return false;
    char *utf8 = SDL_malloc((size_t)size);
    if (!utf8) return false;
    yyjson_doc *document = NULL;
    if (WideCharToMultiByte(CP_UTF8,0,text,(int)len,utf8,size,NULL,NULL) == size)
        document = yyjson_read(utf8,(size_t)size,0);
    SDL_free(utf8);
    yyjson_val *root = yyjson_doc_get_root(document);
    bool ok = yyjson_is_arr(yyjson_obj_get(root,"submenu")) && collect(root,0);
    yyjson_doc_free(document);
    return ok;
}

bool yokipet_photoshop_refresh(bool requested) {
    bool changed = false;
    if (requested) {
        HWND window = FindWindowW(L"Photoshop",NULL);
        ps.pid = 0;
        if (window) GetWindowThreadProcessId(window,&ps.pid);
        ps.worker_pid = 0; /* Ignore a pending response from the previous check. */
        clear_menu();
        ps.status = ps.pid ? YOKIPET_PS_READING : YOKIPET_PS_CLOSED;
        changed = true;
    }
    if (ps.worker && WaitForSingleObject(ps.worker,0) == WAIT_OBJECT_0) {
        CloseHandle(ps.worker); ps.worker = NULL;
        if (ps.pid && ps.worker_pid == ps.pid) {
            bool ok = ps.response && parse_response(ps.response);
            if (!ok) clear_menu();
            ps.status = ok ? YOKIPET_PS_READY : YOKIPET_PS_BUSY;
            changed = true;
        }
        SysFreeString(ps.response); ps.response = NULL;
    }
    if (ps.status == YOKIPET_PS_READING && !ps.worker) {
        ps.worker_pid = ps.pid;
        ps.worker = CreateThread(NULL,0,read_menu,NULL,0,NULL);
        if (!ps.worker) ps.status = YOKIPET_PS_BUSY;
        changed = true;
    }
    return changed;
}

const char *yokipet_photoshop_command(const char *binding, bool reference) {
    if (ps.status != YOKIPET_PS_READY || !*binding) return NULL;
    for (size_t i = 0; i < ps.count; ++i) {
        const char *key = ps.keys[i].chord;
        if (!SDL_strcasecmp(binding,key)) return ps.keys[i].title;
        if (reference && !SDL_strcasecmp(binding,"Control+=") && !SDL_strcasecmp(key,"Control+Shift+="))
            return ps.keys[i].title;
        if (!SDL_strcasecmp(binding,"Control+KpPlus") &&
            !SDL_strcasecmp(key,"Control+Shift+=")) return ps.keys[i].title;
        if (!SDL_strcasecmp(binding,"Control+KpMinus") && !SDL_strcasecmp(key,"Control+-")) return ps.keys[i].title;
    }
    return NULL;
}
