#include "web_search_internal.h"
#include <string.h>

void web_notice(YokiPetWebSearch *s, const char *key) {
    s->toast=key;
    s->toast_until=SDL_GetTicks()+2700;
    s->dirty=true;
}

int web_filter(const YokiPetWebSearch *s, int *results) {
    const char *q=s->fields[WF_FILTER].text;
    int count=0;
    for (int i=s->book.count-1; i>=0; --i) {
        const WebBookmark *b=s->book.items+i;
        if (!*q || SDL_strcasestr(b->title,q) || SDL_strcasestr(b->url,q)) {
            if (results) results[count]=i;
            ++count;
        }
    }
    return count;
}

int web_browser(const YokiPetWebSearch *s) {
    if (!s->book.browser[0]) return 0;
    for (int i=0;i<s->browser_count;++i)
        if (!strcmp(s->browsers[i].id,s->book.browser)) return i+1;
    return -1;
}

void web_cancel_voice(YokiPetWebSearch *s) {
    if (!s->voice) return;
    s->canceled=true;
    yokipet_web_stop_voice(s->voice);
    s->dirty=true;
}

void web_panel(YokiPetWebSearch *s, WebPanel panel) {
    web_cancel_voice(s);
    if (panel!=s->panel) {
        s->discard_photo=true;
        s->reveal=panel==WP_BAR ? 0 : SDL_GetTicks();
        s->count=0;
    }
    s->panel=panel;
    s->confirming=-1;
    s->toast_until=0;
    WebField field=panel==WP_LINKS ? WF_FILTER : panel==WP_VISUAL ? WF_IMAGE :
        panel==WP_EDITOR ? WF_URL : WF_QUERY;
    web_focus(s,field,false);
}

static bool persist(YokiPetWebSearch *s, const YokiPetWebBook *value) {
    if (s->locked || (!s->preview && !s->path[0])) {web_notice(s,"readError");return false;}
    if (s->path[0] && !yokipet_web_save(value,s->path)) {web_notice(s,"saveError");return false;}
    return true;
}

static void edit(YokiPetWebSearch *s, int index) {
    char url[WEB_INPUT_CAP]={0};
    const char *title="";
    if (index>=0 && index<s->book.count) {
        SDL_strlcpy(url,s->book.items[index].url,sizeof(url));
        title=s->book.items[index].title;
    } else if (index==-1) {
        const char *q=s->fields[s->field].text;
        /* The visible Add button should keep a pasted URL when the user
           switches from the search field into the bookmark list. */
        if (s->field==WF_FILTER && !*q) q=s->fields[WF_QUERY].text;
        if (*q && !yokipet_web_address(q,url,sizeof(url))) {
            url[0]=0;
            if (s->field==WF_QUERY && strlen(q)<WEB_TITLE_CAP &&
                yokipet_web_query(q,s->book.engine,s->site,url,sizeof(url))) title=q;
            else url[0]=0;
        }
    } else return;
    s->edit=index;
    web_set_text(s,WF_URL,url);
    web_set_text(s,WF_TITLE,title);
    web_panel(s,WP_EDITOR);
    if (url[0]) web_focus(s,WF_TITLE,true);
}

/* A failed save never removes a bookmark from the live collection or
   dismisses an edited draft. */
static void save_bookmark(YokiPetWebSearch *s, bool remove) {
    YokiPetWebBook *next=SDL_malloc(sizeof(*next));
    if (!next) {web_notice(s,"saveError");return;}
    *next=s->book;
    WebResult result=WEB_OK;
    if (remove) {
        if (!yokipet_web_remove(next,s->confirming)) {SDL_free(next);return;}
    } else {
        result=yokipet_web_bookmark(next,s->edit,s->fields[WF_TITLE].text,s->fields[WF_URL].text);
    }
    if (result!=WEB_OK) {
        static const char *const errors[]={"","badAddress","badTitle","duplicate","full"};
        web_notice(s,errors[result]);
    } else if (persist(s,next)) {
        s->book=*next;
        if (!remove) {
            web_set_text(s,WF_FILTER,"");
            s->page=s->edit<0 ? 0 : (s->book.count-1-s->edit)/WEB_PAGE;
        }
        web_panel(s,WP_LINKS);
        int n=web_filter(s,NULL);
        if (s->page*WEB_PAGE>=n) s->page=n ? (n-1)/WEB_PAGE : 0;
    }
    SDL_free(next);
}

void web_open_url(YokiPetWebSearch *s, const char *url) {
    if (web_browser(s)<0) {
        web_panel(s,WP_OPTIONS);
        web_notice(s,"missingBrowser");
    } else if (!s->launch || !s->launch(s->book.browser,url)) {
        web_notice(s,"openError");
    } else {
        /* Only collapse the drawer. Pinning controls Z order, never lifetime.
           Do not raise the search window over the newly opened browser. */
        web_panel(s,WP_BAR);
    }
}

static void search(YokiPetWebSearch *s) {
    char url[WEB_URL_CAP];
    if (s->panel==WP_VISUAL) {
        if (!yokipet_web_site(s->fields[WF_IMAGE].text,s->visual_site,url,sizeof(url))) {
            web_notice(s,"badAddress");
            return;
        }
    } else if (!yokipet_web_query(s->fields[WF_QUERY].text,s->book.engine,s->site,url,sizeof(url))) {
        web_panel(s,WP_BAR);
        return;
    }
    web_open_url(s,url);
}

void web_voice_result(YokiPetWebSearch *s, WebSpeech status, const char *words) {
    if (status==SPEECH_READY && words && words[0]) {
        if (s->panel!=WP_LINKS) web_panel(s,WP_BAR);
        web_set_text(s,s->field,words);
        web_focus(s,s->field,false);
        s->page=0;
    } else if (status!=SPEECH_CANCELED)
        web_notice(s,status==SPEECH_EMPTY ? "notHeard" : "voiceError");
}

static void mic(YokiPetWebSearch *s) {
    if (s->voice) {web_cancel_voice(s);return;}
    if (s->panel!=WP_LINKS && s->panel!=WP_BAR) web_panel(s,WP_BAR);
    s->speech=SPEECH_PREPARING;
    s->canceled=false;
    if (!s->preview) s->voice=yokipet_web_listen();
    if (!s->voice) web_notice(s,"voiceError");
}

void web_activate(YokiPetWebSearch *s, WebAction action, int index) {
    if (action==WA_NONE || action==WA_TEXT) return;
    if (action==WA_GO && s->voice && !s->canceled) return;
    if (s->photo && action!=WA_CLOSE) return;
    if (action!=WA_MIC) web_cancel_voice(s);
    s->toast_until=0;
    s->dirty=true;
    switch (action) {
    case WA_CLEAR:
        web_set_text(s,s->field,"");
        s->page=0;
        s->confirming=-1;
        break;
    case WA_PIN:
        s->book.pinned=!s->book.pinned;
        if (!s->preview && !SDL_SetWindowAlwaysOnTop(s->window,s->book.pinned))
            s->book.pinned=!s->book.pinned;
        persist(s,&s->book);
        break;
    case WA_CLOSE: web_hide(s);break;
    case WA_EXPAND: web_panel(s,s->panel==WP_SITES ? WP_BAR : WP_SITES);break;
    case WA_IMAGE:
        if (s->panel==WP_VISUAL) web_panel(s,WP_BAR);
        else {
            char address[WEB_INPUT_CAP];
            bool url=yokipet_web_address(s->fields[WF_QUERY].text,address,sizeof(address));
            web_set_text(s,WF_IMAGE,url ? address : "");
            web_panel(s,WP_VISUAL);
            web_focus(s,WF_IMAGE,true);
        }
        break;
    case WA_FILE: web_image_browse(s);break;
    case WA_SNIP: web_screenshot(s);break;
    case WA_MIC: mic(s);break;
    case WA_GO:
        if (s->panel==WP_EDITOR) save_bookmark(s,false);
        else if (s->panel==WP_LINKS) {
            int list[WEB_BOOKMARK_CAP];
            if (s->page*WEB_PAGE < web_filter(s,list))
                web_open_url(s,s->book.items[list[s->page*WEB_PAGE]].url);
            else {
                char address[WEB_INPUT_CAP];
                if (yokipet_web_address(s->fields[WF_FILTER].text,address,sizeof(address))) edit(s,-1);
            }
        } else search(s);
        break;
    case WA_LINKS:
        if (s->panel==WP_LINKS) web_panel(s,WP_BAR);
        else {
            web_set_text(s,WF_FILTER,"");
            s->page=0;
            web_panel(s,WP_LINKS);
        }
        break;
    case WA_OPTIONS:
        if (s->panel==WP_OPTIONS) web_panel(s,WP_SITES);
        else {
            if (!s->preview) s->browser_count=yokipet_web_browsers(s->browsers,SDL_arraysize(s->browsers));
            web_panel(s,WP_OPTIONS);
        }
        break;
    case WA_ENGINE:
        if ((unsigned)index<WEB_ENGINES) {
            s->book.engine=(WebEngine)index;
            s->site=WEB_DEFAULT;
            persist(s,&s->book);
        }
        break;
    case WA_BROWSER:
        if (index>=0 && index<=s->browser_count) {
            SDL_strlcpy(s->book.browser,index ? s->browsers[index-1].id : "",sizeof(s->book.browser));
            web_panel(s,WP_BAR);
            persist(s,&s->book);
        }
        break;
    case WA_SITE:
        if (s->panel==WP_SITES && index>=WEB_DEFAULT && index<WEB_LENS) {
            s->site=(WebSite)index;
            web_panel(s,WP_BAR);
        } else if (s->panel==WP_VISUAL && index>=WEB_LENS && index<WEB_SITES) {
            s->visual_site=(WebSite)index;
        }
        break;
    case WA_OPEN: if (index>=0 && index<s->book.count) web_open_url(s,s->book.items[index].url);break;
    case WA_EDIT: edit(s,index);break;
    case WA_ADD: edit(s,-1);break;
    case WA_SAVE: save_bookmark(s,false);break;
    case WA_CANCEL:
        if (s->panel==WP_EDITOR) web_panel(s,WP_LINKS);
        else s->confirming=-1;
        break;
    case WA_REMOVE: s->confirming=index;break;
    case WA_CONFIRM: if (s->confirming==index) save_bookmark(s,true);break;
    case WA_PAGE:
        if (s->page+index>=0 && (s->page+index)*WEB_PAGE<web_filter(s,NULL)) {
            s->page+=index;
            s->confirming=-1;
        }
        break;
    default: break;
    }
}
