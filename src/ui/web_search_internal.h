#ifndef YOKIPET_WEB_SEARCH_INTERNAL_H
#define YOKIPET_WEB_SEARCH_INTERNAL_H

#include "web_search.h"
#include "../platform/web_tools.h"
#include "ui_backend.h"
#include "schedule_text.h"
#include "reference_snip.h"
#include "yokipet/i18n.h"

#define WEB_WIDTH 424
#define WEB_CLOSED_HEIGHT 52
#define WEB_PANEL_TOP 54
#define WEB_GRIP_X 360
#define WEB_MAX_HEIGHT 420
#define WEB_PAGE 4
#define WEB_REVEAL_MS 160

typedef enum WebPanel {
    WP_BAR, WP_SITES, WP_LINKS, WP_EDITOR, WP_OPTIONS, WP_VISUAL
} WebPanel;
typedef enum WebField {
    WF_QUERY, WF_FILTER, WF_IMAGE, WF_TITLE, WF_URL, WF_COUNT
} WebField;
typedef enum WebAction {
    WA_NONE, WA_TEXT, WA_CLEAR, WA_PIN, WA_CLOSE, WA_EXPAND, WA_IMAGE, WA_MIC,
    WA_GO, WA_LINKS, WA_OPTIONS, WA_SITE, WA_ENGINE, WA_BROWSER,
    WA_ADD, WA_EDIT, WA_SAVE, WA_CANCEL, WA_OPEN, WA_REMOVE, WA_CONFIRM, WA_PAGE,
    WA_SNIP, WA_FILE
} WebAction;
typedef struct WebHit {
    struct nk_rect rect;
    WebAction action;
    int index;
} WebHit;

typedef struct WebInput {
    char text[WEB_INPUT_CAP];
    int cursor, anchor;
    float scroll;
    /* Glyph positions are measured in the search window's own GL context. */
    float position[WEB_INPUT_CAP];
} WebInput;

typedef struct YokiPetWebSearch {
    YokiPetApp *app;
    SDL_Window *window;
    SDL_GLContext gl;
    YokiPetUIBackend ui;
    YokiPetScheduleFont font, korean;
    nk_rune ranges[2048];
    YokiPetLanguage language;
    bool dark, ready, visible, dirty, preview, positioned, locked, transparent;
    int x,y; /* Screen coordinates of the compact bar, even when a panel opens above it. */
    int bar_top, height, count, page, edit, confirming;
    Uint64 retire_at, reveal, toast_until, caret_at;
    const char *toast;
    char path[YOKIPET_PATH_CAP];
    YokiPetWebBook book;
    WebBrowser browsers[16];
    int browser_count;
    /* A temporary source choice survives repeated searches and window reuse. */
    WebSite site, visual_site;
    WebPanel panel;
    WebField field;
    WebInput fields[WF_COUNT];
    char composition[WEB_INPUT_CAP];
    WebHit hits[64], down;
    float mx,my;
    bool caret, focused;
    WebVoice *voice;
    WebSpeech speech;
    bool canceled;
    YokiPetSnip *snip;
    struct WebPhoto *photo;
    bool browsing, discard_photo;
    bool (*copy_image)(SDL_Window *owner, SDL_Surface *image);
    bool (*launch)(const char *browser,const char *url);
} YokiPetWebSearch;

bool web_create(YokiPetApp *app, bool preview);
void web_hide(YokiPetWebSearch *s);
const char *web_word(const YokiPetWebSearch *s, const char *key);
int web_height(const YokiPetWebSearch *s);
SDL_Rect web_fit_window(SDL_Rect bounds, SDL_Point anchor, float scale, int height, int *bar_top);
void web_draw(YokiPetWebSearch *s);
void web_notice(YokiPetWebSearch *s, const char *key);
void web_panel(YokiPetWebSearch *s, WebPanel panel);
void web_focus(YokiPetWebSearch *s, WebField field, bool select_all);
void web_set_text(YokiPetWebSearch *s, WebField field, const char *text);
void web_input(YokiPetWebSearch *s, const SDL_Event *event);
void web_activate(YokiPetWebSearch *s, WebAction action, int index);
void web_cancel_voice(YokiPetWebSearch *s);
void web_voice_result(YokiPetWebSearch *s, WebSpeech status, const char *words);
int web_filter(const YokiPetWebSearch *s, int *results);
int web_browser(const YokiPetWebSearch *s);
void web_open_url(YokiPetWebSearch *s, const char *url);
#ifdef _WIN32
size_t web_image_dib(const SDL_Surface *image,void *out,size_t capacity);
#endif
void web_image_setup(YokiPetWebSearch *s);
void web_image_browse(YokiPetWebSearch *s);
bool web_image_event(YokiPetWebSearch *s, const SDL_Event *e);
void web_image_update(YokiPetWebSearch *s, bool shutdown);
void web_screenshot(YokiPetWebSearch *s);
void web_screenshot_update(YokiPetWebSearch *s);

#endif
