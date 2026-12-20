#include "test.h"
#include "yokipet/file.h"
#include "web_search_internal.h"
#include "radial_menu.h"
#include <SDL3/SDL_opengl.h>
#include <stdlib.h>
#include <stb_image_write.h>
#include <string.h>

/* The preview only feeds events to an unfocusable hidden SDL window.
   Routes terminate in this recorder. No browser, audio input or clipboard. */
static char destination[WEB_URL_CAP],browser_id[WEB_BROWSER_ID_CAP];
static int launches;
static bool record(const char *browser, const char *url) {
    ++launches;
    SDL_strlcpy(destination,url,sizeof(destination));
    SDL_strlcpy(browser_id,browser,sizeof(browser_id));
    return true;
}

static void frame(YokiPetWebSearch *s, const char *file) {
    CHECK(s->ready && s->visible && s->preview);
    if (!s->ready || !s->visible) return;
    CHECK(SDL_GetWindowFlags(s->window)&SDL_WINDOW_HIDDEN);
    CHECK(SDL_GetWindowFlags(s->window)&SDL_WINDOW_NOT_FOCUSABLE);
    if (file && strcmp(file,"search-hint.png")) s->mx=s->my=-1;
    s->reveal=0;
    s->dirty=true;
    s->caret=true;
    s->caret_at=SDL_GetTicks()+500;
    yokipet_web_update(s->app);
    CHECK(yokipet_ui_frame_valid(&s->ui));
    CHECK(s->count>0 && s->count<(int)SDL_arraysize(s->hits));
    for (int i=0;i<s->count;i++) {
        struct nk_rect r=s->hits[i].rect;
        CHECK(r.x>=6 && r.x+r.w<=WEB_WIDTH-6 && r.y>=8 && r.y+r.h<=s->height-6);
        for (int j=0;j<i;++j) {
            struct nk_rect b=s->hits[j].rect;
            CHECK(r.x+r.w<=b.x || b.x+b.w<=r.x || r.y+r.h<=b.y || b.y+b.h<=r.y);
        }
    }
    if (!file) return;
    CHECK(SDL_GL_MakeCurrent(s->window,s->gl));
    int w,h;
    CHECK(SDL_GetWindowSizeInPixels(s->window,&w,&h));
    SDL_Surface *out=SDL_CreateSurface(w,h,SDL_PIXELFORMAT_RGBA32);
    CHECK(out);
    if (out) {
        glReadPixels(0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,out->pixels);
        CHECK(glGetError()==GL_NO_ERROR);
        CHECK(SDL_FlipSurface(out,SDL_FLIP_VERTICAL));
        CHECK(stbi_write_png(file,w,h,4,out->pixels,out->pitch));
        SDL_DestroySurface(out);
    }
    CHECK(SDL_GL_MakeCurrent(NULL,NULL));
}

static void send_event(YokiPetWebSearch *s, SDL_Event *e) {
    CHECK(yokipet_web_event(s->app,e));
    if (s->visible) frame(s,NULL);
}

static void tap(YokiPetWebSearch *s, WebAction action, int id) {
    if (s->dirty) frame(s,NULL);
    for (int i=0;i<s->count;++i) {
        WebHit h=s->hits[i];
        if (h.action!=action || h.index!=id) continue;
        SDL_Event e={0};
        e.type=SDL_EVENT_MOUSE_BUTTON_DOWN;
        e.button.windowID=SDL_GetWindowID(s->window);
        e.button.button=SDL_BUTTON_LEFT;
        e.button.x=(h.rect.x+h.rect.w*.5f)*s->ui.layout_scale;
        e.button.y=(h.rect.y+h.rect.h*.5f)*s->ui.layout_scale;
        send_event(s,&e);
        e.type=SDL_EVENT_MOUSE_BUTTON_UP;
        send_event(s,&e);
        return;
    }
    fprintf(stderr,"Missing control %d/%d in panel %d\n",(int)action,id,(int)s->panel);
    CHECK(false);
}

static void key(YokiPetWebSearch *s, SDL_Keycode k, SDL_Keymod mods) {
    SDL_Event e={0};
    e.type=SDL_EVENT_KEY_DOWN;
    e.key.key=k;
    e.key.mod=mods;
    e.key.windowID=SDL_GetWindowID(s->window);
    send_event(s,&e);
}

static void enter_text(YokiPetWebSearch *s, const char *text, bool ime) {
    SDL_Event e={0};
    if (ime) {
        e.type=SDL_EVENT_TEXT_EDITING;
        e.edit.windowID=SDL_GetWindowID(s->window);
        e.edit.text=text;
    } else {
        e.type=SDL_EVENT_TEXT_INPUT;
        e.text.windowID=SDL_GetWindowID(s->window);
        e.text.text=text;
    }
    send_event(s,&e);
}

static void search_actions(YokiPetWebSearch *s) {
    s->focused=true;
    CHECK(s->panel==WP_BAR && s->site==WEB_DEFAULT && !s->book.pinned);
    frame(s,"search-bar.png");
    CHECK(s->height==WEB_CLOSED_HEIGHT);
    tap(s,WA_EXPAND,0);
    CHECK(s->panel==WP_SITES);
    tap(s,WA_EXPAND,0);
    CHECK(s->panel==WP_BAR);
    tap(s,WA_TEXT,WF_QUERY);
    CHECK(s->panel==WP_BAR);
    enter_text(s,"shui",true);
    key(s,SDLK_RETURN,0);
    CHECK(!launches);
    enter_text(s,"水下光影",false);
    CHECK(!strcmp(s->fields[WF_QUERY].text,"水下光影"));
    key(s,SDLK_LEFT,0);
    key(s,SDLK_BACKSPACE,0);
    CHECK(!strcmp(s->fields[WF_QUERY].text,"水下影"));
    enter_text(s,"光",false);
    key(s,SDLK_END,0);
    CHECK(s->panel==WP_BAR);
    frame(s,"search-typed.png");
    tap(s,WA_EXPAND,0);
    frame(s,"search-sites.png");
    tap(s,WA_SITE,WEB_PIXIV);
    CHECK(!launches && s->panel==WP_BAR && s->site==WEB_PIXIV);
    frame(s,"search-selected.png");
    tap(s,WA_GO,0);
    CHECK(s->visible && s->panel==WP_BAR && !s->book.pinned && launches==1 &&
        strstr(destination,"pixiv.net/tags/%E6") && !strcmp(s->fields[WF_QUERY].text,"水下光影"));
    key(s,SDLK_RETURN,0);
    CHECK(s->visible && s->site==WEB_PIXIV && launches==2);
    tap(s,WA_EXPAND,0);
    frame(s,"search-current.png");
    s->bar_top=s->height-WEB_CLOSED_HEIGHT;
    frame(s,"search-above.png");
    key(s,SDLK_ESCAPE,0);
    key(s,SDLK_TAB,0);
    CHECK(s->panel==WP_BAR && s->site==WEB_PIXIV && s->bar_top==0);
    SDL_Event focus={0};
    focus.type=SDL_EVENT_WINDOW_FOCUS_LOST;
    focus.window.windowID=SDL_GetWindowID(s->window);
    send_event(s,&focus);
    CHECK(s->visible && !s->focused && s->site==WEB_PIXIV && !strcmp(s->fields[WF_QUERY].text,"水下光影"));
    frame(s,"search-after.png");
    focus.type=SDL_EVENT_WINDOW_FOCUS_GAINED;
    send_event(s,&focus);
    key(s,SDLK_D,SDL_KMOD_CTRL);
    CHECK(s->panel==WP_EDITOR && !strcmp(s->fields[WF_URL].text,destination));
    key(s,SDLK_ESCAPE,0);
    tap(s,WA_LINKS,0);
    CHECK(s->panel==WP_BAR && !s->book.count);

    for (int i=0;i<WEB_LENS;++i) {
        int prev=launches;
        char expected[WEB_URL_CAP];
        tap(s,WA_EXPAND,0);
        tap(s,WA_SITE,i);
        CHECK(s->site==(WebSite)i && s->panel==WP_BAR && launches==prev);
        CHECK(yokipet_web_site("水下光影",(WebSite)i,expected,sizeof(expected)));
        if (i%2) key(s,SDLK_RETURN,0);
        else tap(s,WA_GO,0);
        CHECK(launches==prev+1 && !strcmp(destination,expected));
        CHECK(s->visible && s->panel==WP_BAR && s->height==WEB_CLOSED_HEIGHT);
    }
    tap(s,WA_EXPAND,0);
    tap(s,WA_SITE,WEB_HUABAN);
    tap(s,WA_CLEAR,0);
    frame(s,"search-source.png");
    tap(s,WA_GO,0);
    CHECK(s->visible && s->site==WEB_HUABAN && !strcmp(destination,"https://huaban.com/"));
    int before=launches;
    enter_text(s,"光影练习，城市清晨，逆光下的人物剪影和街景",false);
    CHECK(s->fields[WF_QUERY].scroll>0);
    frame(s,"search-long.png");
    key(s,SDLK_HOME,0);
    CHECK(s->fields[WF_QUERY].scroll==0);
    key(s,SDLK_L,SDL_KMOD_CTRL);
    enter_text(s,"水下光影",false);
    tap(s,WA_EXPAND,0);
    tap(s,WA_SITE,WEB_DEFAULT);
    CHECK(s->site==WEB_DEFAULT && s->panel==WP_BAR && launches==before);
    tap(s,WA_GO,0);
    CHECK(s->visible && launches==before+1 && strstr(destination,"https://www.bing.com/search?q=")==destination);
    before=launches;
    tap(s,WA_PIN,0);
    tap(s,WA_EXPAND,0);
    tap(s,WA_OPTIONS,0);
    frame(s,"search-options.png");
    tap(s,WA_ENGINE,WEB_BAIDU);
    tap(s,WA_BROWSER,2);
    CHECK(web_browser(s)==2 && s->book.engine==WEB_BAIDU && s->panel==WP_BAR);
    YokiPetWebBook *restored=calloc(1,sizeof(*restored));
    CHECK(restored && yokipet_web_load(restored,s->path));
    if (restored) CHECK(restored->pinned && !strcmp(restored->browser,"chrome") &&
        restored->engine==WEB_BAIDU && !restored->count);
    free(restored);
    key(s,SDLK_RETURN,0);
    CHECK(s->visible && s->book.pinned && launches==before+1 &&
        strstr(destination,"https://www.baidu.com/s?wd=")==destination && !strcmp(browser_id,"chrome"));
    tap(s,WA_IMAGE,0);
    CHECK(s->panel==WP_VISUAL && s->field==WF_IMAGE);
    frame(s,"search-visual.png");
    enter_text(s,"not an image",false);
    key(s,SDLK_RETURN,0);
    CHECK(launches==before+1 && s->toast_until && !strcmp(s->toast,"badAddress"));
    key(s,SDLK_A,SDL_KMOD_CTRL);
    enter_text(s,"example.net/img.png",false);
    tap(s,WA_SITE,WEB_YANDEX);
    CHECK(launches==before+1 && s->visual_site==WEB_YANDEX);
    tap(s,WA_GO,0);
    CHECK(launches==before+2 && strstr(destination,"yandex.com/images/search") && s->panel==WP_BAR);
    tap(s,WA_IMAGE,0);
    tap(s,WA_SITE,WEB_LENS);
    enter_text(s,"example.net/img.png",false);
    key(s,SDLK_RETURN,0);
    CHECK(launches==before+3 && strstr(destination,"lens.google.com/uploadbyurl?url=https%3A%2F%2Fexample.net"));
    CHECK(s->visible && s->panel==WP_BAR && !strcmp(s->fields[WF_QUERY].text,"水下光影"));
    web_voice_result(s,SPEECH_READY,"水下光影");
    CHECK(launches==before+3 && s->panel==WP_BAR && !strcmp(s->fields[WF_QUERY].text,"水下光影"));
    web_voice_result(s,SPEECH_EMPTY,"");
    CHECK(s->toast_until && !strcmp(s->toast,"notHeard"));
    web_voice_result(s,SPEECH_CANCELED,"unused");
    CHECK(launches==before+3 && !strcmp(s->fields[WF_QUERY].text,"水下光影"));
}

#ifdef _WIN32
static int copies;
static bool mock_copy(SDL_Window *window, SDL_Surface *image) {
    CHECK(SDL_GetWindowFlags(window)&SDL_WINDOW_HIDDEN);
    CHECK(image && image->w>0 && image->h>0 && image->pixels);
    ++copies;
    return true;
}

static void finish_loading(YokiPetWebSearch *s) {
    Uint64 timeout=SDL_GetTicks()+5000;
    while (s->photo && SDL_GetTicks()<timeout) {
        web_image_update(s,false);
        if (s->photo) SDL_Delay(1);
    }
    CHECK(!s->photo);
}

static void local_images(YokiPetWebSearch *s) {
    CHECK(s->preview && !s->copy_image && !s->snip && !s->browsing);
    s->copy_image=mock_copy;
    int before=launches;
    SDL_Event drop={0};
    drop.type=SDL_EVENT_DROP_FILE;
    drop.drop.windowID=SDL_GetWindowID(s->window);
    drop.drop.data=YOKIPET_TEST_ASSETS "/windows-icon.png";
    CHECK(yokipet_web_event(s->app,&drop));
    CHECK(!s->photo && s->panel!=WP_VISUAL);
    tap(s,WA_IMAGE,0);
    s->mx=377;
    s->my=77;
    frame(s,"search-hint.png");
    CHECK(yokipet_web_event(s->app,&drop) && s->photo);
    web_panel(s,WP_BAR);
    finish_loading(s);
    CHECK(copies==0 && launches==before);
    web_panel(s,WP_VISUAL);
    CHECK(yokipet_web_event(s->app,&drop) && s->photo);
    finish_loading(s);
    CHECK(copies==1 && launches==before+1 && !strcmp(destination,"https://saucenao.com/"));
    CHECK(s->visible && s->panel==WP_BAR);
    tap(s,WA_IMAGE,0);
    drop.drop.data=YOKIPET_TEST_ASSETS "/missing-file.png";
    CHECK(yokipet_web_event(s->app,&drop));
    finish_loading(s);
    CHECK(copies==1 && launches==before+1 && s->toast_until && !strcmp(s->toast,"badImage"));
    s->copy_image=NULL;
    web_panel(s,WP_BAR);
}
#endif

static void saved_links(YokiPetWebSearch *s) {
    key(s,SDLK_D,SDL_KMOD_CTRL);
    CHECK(s->panel==WP_EDITOR && s->field==WF_TITLE &&
        strstr(s->fields[WF_URL].text,"https://www.baidu.com/s?wd=")==s->fields[WF_URL].text);
    key(s,SDLK_RETURN,0);
    CHECK(s->book.count==1 && s->panel==WP_LINKS && !strcmp(s->book.items[0].title,"水下光影"));
    tap(s,WA_ADD,0);
    CHECK(s->field==WF_URL);
    enter_text(s,"https://www.posemaniacs.com/",false);
    key(s,SDLK_TAB,0);
    enter_text(s,"人体动态练习",false);
    frame(s,"search-edit.png");
    tap(s,WA_SAVE,0);
    CHECK(s->book.count==2);
    CHECK(yokipet_web_bookmark(&s->book,-1,"街角与建筑","unsplash.com/s/photos/street")==WEB_OK);
    CHECK(yokipet_web_bookmark(&s->book,-1,"服饰与褶皱","www.pinterest.com/search/pins/?q=drapery")==WEB_OK);
    CHECK(yokipet_web_bookmark(&s->book,-1,"光影与构图","www.artstation.com/artwork")==WEB_OK);
    frame(s,"search-books.png");
    tap(s,WA_PAGE,1);
    CHECK(s->page==1);
    key(s,SDLK_PAGEUP,0);
    CHECK(s->page==0);
    tap(s,WA_EDIT,2);
    enter_text(s,"冬日街景",false);
    tap(s,WA_SAVE,0);
    CHECK(s->book.count==5 && !strcmp(s->book.items[2].title,"冬日街景"));
    tap(s,WA_REMOVE,2);
    frame(s,"search-remove.png");
    key(s,SDLK_ESCAPE,0);
    CHECK(s->confirming==-1 && s->book.count==5);
    enter_text(s,"unsPLASH",false);
    CHECK(web_filter(s,NULL)==1);
    tap(s,WA_OPEN,2);
    CHECK(strstr(destination,"unsplash.com/s/photos/street") && s->visible && s->panel==WP_BAR);
    tap(s,WA_LINKS,0);
    enter_text(s,"unsPLASH",false);
    tap(s,WA_REMOVE,2);
    tap(s,WA_CONFIRM,2);
    CHECK(s->book.count==4 && web_filter(s,NULL)==0);
    tap(s,WA_CLEAR,0);
    CHECK(web_filter(s,NULL)==4);
    tap(s,WA_ADD,0);
    enter_text(s,"https://www.posemaniacs.com",false);
    tap(s,WA_SAVE,0);
    CHECK(s->panel==WP_EDITOR && !strcmp(s->toast,"duplicate"));
    key(s,SDLK_ESCAPE,0);
    CHECK(s->panel==WP_LINKS);
    s->locked=true;
    tap(s,WA_REMOVE,0);
    tap(s,WA_CONFIRM,0);
    CHECK(s->book.count==4 && !strcmp(s->toast,"readError"));
    s->locked=false;
    key(s,SDLK_ESCAPE,0);
    tap(s,WA_LINKS,0);
    CHECK(s->panel==WP_BAR);
    SDL_strlcpy(s->book.browser,"removed",sizeof(s->book.browser));
    tap(s,WA_GO,0);
    CHECK(s->panel==WP_OPTIONS && !strcmp(s->toast,"missingBrowser"));
    tap(s,WA_BROWSER,0);
    tap(s,WA_PIN,0);
    CHECK(!s->book.pinned);
    key(s,SDLK_L,SDL_KMOD_CTRL);
    enter_text(s,"example.org/paint",false);
    tap(s,WA_LINKS,0);
    tap(s,WA_ADD,0);
    CHECK(s->panel==WP_EDITOR && s->field==WF_TITLE);
    CHECK(!strcmp(s->fields[WF_URL].text,"https://example.org/paint"));
    tap(s,WA_CANCEL,1);
    tap(s,WA_LINKS,0);
    tap(s,WA_GO,0);
    CHECK(s->visible && !strcmp(destination,"https://example.org/paint") && !*browser_id);
    tap(s,WA_CLOSE,0);
    CHECK(!s->visible);
    yokipet_web_open(s->app);
    CHECK(s->visible && s->book.count==4 && s->fields[WF_QUERY].anchor==0);
    key(s,SDLK_ESCAPE,0);
    CHECK(!s->visible);
    s->retire_at=1;
    yokipet_web_update(s->app);
    CHECK(!s->ready && !s->window && s->book.count==4);
    yokipet_radial_menu_activate(s->app,6);
    CHECK(s->ready && s->visible && s->preview && s->book.count==4);
    frame(s,NULL);
    s->browsers[3]=(WebBrowser){"360se","360 安全浏览器"};
    s->browser_count=4;
    tap(s,WA_EXPAND,0);
    tap(s,WA_OPTIONS,0);
    frame(s,"search-browser-names.png");
    tap(s,WA_CLOSE,0);
    CHECK(!s->visible);
}

int test_web_view(void) {
    if (!SDL_Init(SDL_INIT_VIDEO)) return 2;
    YokiPetApp *app=calloc(1,sizeof(*app));
    if (!app) return 3;
    YokiPetError error={0};
    YokiPetLanguage language=YOKIPET_LANG_ZH_CN;
    const char *code=SDL_getenv("YOKIPET_TEST_LANGUAGE");
    for (int i=0; code && i<YOKIPET_LANG_COUNT; ++i)
        if (!strcmp(code,yokipet_language_name((YokiPetLanguage)i))) language=(YokiPetLanguage)i;
    app->config.app.language=language;
    app->i18n=yokipet_i18n_create(YOKIPET_TEST_ASSETS "/locales",language,&error);
    if (!app->i18n) return 4;
    app->config.app.theme=SDL_getenv("YOKIPET_TEST_DARK") ? YOKIPET_THEME_DARK : YOKIPET_THEME_LIGHT;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE,8);
    if (!web_create(app,true)) {
        fprintf(stderr,"Search GL initialization failed: %s\n",SDL_GetError());
        return 5;
    }
    YokiPetWebSearch *s=app->web_search;
    s->launch=record;
    SDL_snprintf(s->path,sizeof(s->path),"web-preview-%llu.json",
        (unsigned long long)SDL_GetPerformanceCounter());
    s->browsers[0]=(WebBrowser){"edge","Microsoft Edge"};
    s->browsers[1]=(WebBrowser){"chrome","Google Chrome"};
    s->browsers[2]=(WebBrowser){"firefox","Firefox"};
    s->browser_count=3;
    yokipet_radial_menu_activate(app,6);
    CHECK(s->ready && s->preview && s->visible);
    if (s->visible && s->preview) {
        search_actions(s);
#ifdef _WIN32
        if (s->visible) local_images(s);
#endif
        if (s->visible) saved_links(s);
    }
    YokiPetWebBook *saved=calloc(1,sizeof(*saved));
    CHECK(saved && yokipet_web_load(saved,s->path));
    if (saved) CHECK(saved->count==4 && !saved->pinned && !saved->browser[0] &&
        !strcmp(saved->items[1].title,"人体动态练习"));
    free(saved);
    CHECK(yokipet_file_remove(s->path));
    yokipet_web_shutdown(app);
    CHECK(!app->web_search);
    yokipet_i18n_destroy(app->i18n);
    free(app);
    SDL_Quit();
    return yokipet_test_failures ? 1 : 0;
}
