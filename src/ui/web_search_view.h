#ifndef YOKIPET_WEB_VIEW_H
#define YOKIPET_WEB_VIEW_H

#include "web_search_internal.h"
#include "ui_catime.h"
#include "ui_paint.h"

typedef struct WebView {
    YokiPetWebSearch *s;
    struct nk_context *ctx;
    struct nk_command_buffer *cv;
    YokiPetUIPalette p;
    struct nk_user_font fonts[2][27];
} WebView;

typedef enum WebGlyph {
    WG_PLUS, WG_MINUS, WG_CLOSE, WG_CHECK, WG_SEARCH, WG_MIC, WG_CAMERA,
    WG_PHOTO, WG_MARK, WG_DOWN, WG_PREV, WG_NEXT, WG_PIN, WG_EDIT,
    WG_BIN, WG_SNIP, WG_BROWSER, WG_STOP
} WebGlyph;
void web_text(WebView *v,struct nk_rect r,const char *text,int size,bool bold,bool center,struct nk_color ink);
void web_icon(WebView *v,WebGlyph icon,float x,float y,float size,struct nk_color ink);
void web_site_mark(WebView *v,WebSite site,float x,float y);
const char *web_site_name(WebView *v, WebSite site);
void web_browser_text(WebView *v,struct nk_rect r,const char *name,int size,bool bold,struct nk_color ink);
void web_dynamic(WebView *v,struct nk_rect r,const char *text,int size,struct nk_color ink);
void web_line(WebView *v,WebField field,struct nk_rect r,const char *placeholder,float size);
bool web_hit(WebView *v,struct nk_rect r,WebAction action,int index);
struct nk_color web_button(WebView *v, struct nk_rect r, WebAction action, int index, YokiPetButtonStyle style);
void web_icon_button(WebView *v, struct nk_rect r, WebAction action, int index, WebGlyph icon,
    YokiPetButtonStyle style, float size);
void web_more(WebView *v, float top);
void web_editor(WebView *v);
#endif
