#ifndef YOKIPET_WEB_SEARCH_H
#define YOKIPET_WEB_SEARCH_H

#include "yokipet/common.h"

#define WEB_INPUT_CAP 2048
#define WEB_URL_CAP (WEB_INPUT_CAP * 3 + 256)
#define WEB_TITLE_CAP 160
#define WEB_BOOKMARK_CAP 128
#define WEB_BROWSER_ID_CAP 64

typedef enum WebEngine { WEB_BING, WEB_BAIDU, WEB_GOOGLE, WEB_ENGINES } WebEngine;
typedef enum WebSite {
    WEB_DEFAULT = -1,
    WEB_HUABAN, WEB_REDBOOK, WEB_ZCOOL, WEB_PIXIV, WEB_PINTEREST,
    WEB_ARTSTATION, WEB_BEHANCE, WEB_UNSPLASH,
    WEB_BILIBILI, WEB_YOUTUBE, WEB_PEXELS, WEB_VIMEO,
    WEB_LENS, WEB_YANDEX, WEB_SAUCENAO, WEB_SITES
} WebSite;

typedef struct WebBookmark {
    char title[WEB_TITLE_CAP], url[WEB_INPUT_CAP];
} WebBookmark;

typedef struct YokiPetWebBook {
    WebBookmark items[WEB_BOOKMARK_CAP];
    int count;
    WebEngine engine;
    char browser[WEB_BROWSER_ID_CAP];
    bool pinned;
} YokiPetWebBook;

typedef enum WebResult {
    WEB_OK, WEB_INVALID_URL, WEB_INVALID_NAME, WEB_DUPLICATE, WEB_FULL
} WebResult;

/* These functions operate on UTF-8 strings. Queries are never persisted. */
bool yokipet_web_address(const char *input, char *url, size_t cap);
bool yokipet_web_query(const char *input, WebEngine engine, WebSite site, char *url, size_t cap);
bool yokipet_web_site(const char *input, WebSite site, char *url, size_t cap);
WebResult yokipet_web_bookmark(YokiPetWebBook *book, int index, const char *title, const char *url);
bool yokipet_web_remove(YokiPetWebBook *book, int index);
bool yokipet_web_load(YokiPetWebBook *book, const char *path);
bool yokipet_web_save(const YokiPetWebBook *book, const char *path);

#endif
