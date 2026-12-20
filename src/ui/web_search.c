#include "web_search_internal.h"
#include "color_picker.h"
#include "ui_font.h"
#include "ui_font_atlas.h"
#include "yokipet/path.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

const char *web_word(const YokiPetWebSearch *s, const char *key) {
    char path[72];
    SDL_snprintf(path,sizeof(path),"web.%s",key);
    return yokipet_i18n_get(s->app->i18n,path,key);
}

static bool dark(const YokiPetApp *app) {
    return app->config.app.theme==YOKIPET_THEME_DARK ||
        (app->config.app.theme==YOKIPET_THEME_AUTO && SDL_GetSystemTheme()==SDL_SYSTEM_THEME_DARK);
}

static YokiPetWebSearch *ensure_search(YokiPetApp *app, bool preview) {
    if (app->web_search) return app->web_search;
    YokiPetWebSearch *s=calloc(1,sizeof(*s));
    if (!s) return NULL;
    app->web_search=s;
    s->preview=preview;
    s->app=app;
    s->mx=s->my=-1;
    s->edit=s->confirming=-1;
    s->site=WEB_DEFAULT;
    s->visual_site=WEB_LENS;
    web_image_setup(s);
    if (!preview) {
        s->launch=yokipet_web_launch;
        s->browser_count=yokipet_web_browsers(s->browsers,SDL_arraysize(s->browsers));
    }
    if (app->data_root[0]) {
        s->locked=!yokipet_path_join(s->path,sizeof(s->path),app->data_root,"web-search.json") ||
            (!yokipet_path_is_missing(s->path) && !yokipet_web_load(&s->book,s->path));
    }
    return s;
}

static SDL_HitTestResult SDLCALL hit(SDL_Window *window, const SDL_Point *pt, void *userdata) {
    (void)window;
    YokiPetWebSearch *s=userdata;
    float x=pt->x/s->ui.layout_scale, y=pt->y/s->ui.layout_scale;
    /* Keep the full entry field selectable. Leave the recessed grip, the
       thin margins and the bookmark editor header available for dragging. */
    bool drag=x<6 || x>=WEB_WIDTH-6 || y<8 || y>=s->height-6;
    if (s->panel==WP_EDITOR) drag=drag || (y<39 && x<WEB_WIDTH-48);
    else drag=drag || (y>=s->bar_top && y<s->bar_top+WEB_CLOSED_HEIGHT && fabsf(x-WEB_GRIP_X)<8.f);
    return drag ? SDL_HITTEST_DRAGGABLE : SDL_HITTEST_NORMAL;
}

static bool fonts(YokiPetWebSearch *s, float scale) {
    char body[YOKIPET_PATH_CAP], title[YOKIPET_PATH_CAP];
    bool ko=s->app->config.app.language==YOKIPET_LANG_KO_KR;
    const char *name=ko ? yokipet_ui_system_korean_font(body,sizeof(body)) : NULL;
    if (!name) name=yokipet_ui_system_font(body,sizeof(body),true);
    if (!name) name=yokipet_ui_system_font(body,sizeof(body),false);
    const char *heading=ko ? yokipet_ui_system_korean_heading_font(title,sizeof(title)) :
        yokipet_ui_system_heading_font(title,sizeof(title),true);
    if (!yokipet_i18n_current_section_glyph_ranges(s->app->i18n,"web",s->ranges,SDL_arraysize(s->ranges)))
        return false;
    float raster=0;
    yokipet_ui_query_window_scale(s->window,NULL,&raster);
    if (s->ready) return yokipet_ui_font_atlas_reload(&s->ui,name,NULL,NULL,heading,NULL,NULL,s->ranges,raster);
    YokiPetError error={0};
    return yokipet_ui_init(&s->ui,s->window,name,NULL,NULL,heading,NULL,NULL,
        s->ranges,scale,raster,&error);
}

static void destroy_window(YokiPetWebSearch *s) {
    SDL_Window *old=SDL_GL_GetCurrentWindow();
    SDL_GLContext gl=SDL_GL_GetCurrentContext();
    if (s->gl) {
        if (s->ready && SDL_GL_MakeCurrent(s->window,s->gl)) {
            yokipet_schedule_font_reset(&s->font);
            yokipet_schedule_font_reset(&s->korean);
            yokipet_ui_destroy(&s->ui);
        }
        if (gl!=s->gl) SDL_GL_MakeCurrent(old,gl);
        SDL_GL_DestroyContext(s->gl);
        s->gl=NULL;
    }
    if (s->window) SDL_DestroyWindow(s->window);
    s->window=NULL;
    s->ready=false;
    s->height=s->count=0;
}

static SDL_DisplayID display_for(YokiPetWebSearch *s) {
    if (s->positioned) {
        SDL_Point point={s->x,s->y};
        SDL_DisplayID display=SDL_GetDisplayForPoint(&point);
        if (display) return display;
    }
    return s->app->window ? SDL_GetDisplayForWindow(s->app->window) : SDL_GetPrimaryDisplay();
}

static float scale_for(YokiPetWebSearch *s, SDL_DisplayID display) {
    float scale=yokipet_ui_display_layout_scale(display);
    SDL_Rect bounds;
    if (!s->preview && SDL_GetDisplayUsableBounds(display,&bounds))
        scale=fmaxf(.5f,fminf(scale,fminf((bounds.w-10.f)/WEB_WIDTH,(bounds.h-10.f)/WEB_MAX_HEIGHT)));
    return scale;
}

/* Anchor the input, not the outer window. Near the taskbar, let the
   drawer grow upward so picking a source doesn't displace the bar. */
SDL_Rect web_fit_window(SDL_Rect bounds, SDL_Point anchor, float scale, int height, int *bar_top) {
    int w=(int)ceilf(WEB_WIDTH*scale), h=(int)ceilf(height*scale);
    int bottom=bounds.y+bounds.h;
    int offset=height-WEB_CLOSED_HEIGHT;
    int above_y=anchor.y-(int)roundf(offset*scale);
    bool above=offset>0 && above_y>=bounds.y && (*bar_top>0 || anchor.y+h>bottom);
    *bar_top=above ? offset : 0;
    int x=SDL_max(bounds.x,SDL_min(anchor.x,bounds.x+bounds.w-w));
    int y=SDL_max(bounds.y,SDL_min(above ? above_y : anchor.y,bottom-h));
    return (SDL_Rect){x,y,w,h};
}

static void size_bar(YokiPetWebSearch *s) {
    int height=web_height(s);
    if (height==s->height) return;
    float scale=s->ui.layout_scale;
    int w=(int)ceilf(WEB_WIDTH*scale), h=(int)ceilf(height*scale);
    SDL_Rect bounds;
    if (!s->preview && SDL_GetDisplayUsableBounds(display_for(s),&bounds)) {
        SDL_Point anchor=s->positioned ? (SDL_Point){s->x,s->y} :
            (SDL_Point){bounds.x+(bounds.w-w)/2,bounds.y+bounds.h/5};
        SDL_Rect r=web_fit_window(bounds,anchor,scale,height,&s->bar_top);
        int last_x=0,last_y=0;
        SDL_GetWindowPosition(s->window,&last_x,&last_y);
        if (last_x!=r.x || last_y!=r.y) {
            SDL_SetWindowPosition(s->window,r.x,r.y);
            s->mx=s->my=-1;
        }
        s->x=r.x;
        s->y=r.y+(int)roundf(s->bar_top*scale);
        s->positioned=true;
    } else s->bar_top=0;
    SDL_SetWindowSize(s->window,w,h);
    s->height=height;
}

bool web_create(YokiPetApp *app, bool preview) {
    YokiPetWebSearch *s=ensure_search(app,preview);
    if (!s || s->ready) return s && s->ready;
    SDL_Window *old=SDL_GL_GetCurrentWindow();
    SDL_GLContext gl=SDL_GL_GetCurrentContext();
    float scale=scale_for(s,display_for(s));
    SDL_WindowFlags flags=SDL_WINDOW_OPENGL|SDL_WINDOW_BORDERLESS|SDL_WINDOW_HIDDEN|
        SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (s->preview) flags|=SDL_WINDOW_NOT_FOCUSABLE;
    else if (s->book.pinned) flags|=SDL_WINDOW_ALWAYS_ON_TOP;
    int w=(int)ceilf(WEB_WIDTH*scale), h=(int)ceilf(WEB_CLOSED_HEIGHT*scale);
    s->window=SDL_CreateWindow(web_word(s,"title"),w,h,flags|SDL_WINDOW_TRANSPARENT);
    s->transparent=s->window!=NULL;
    if (!s->window) s->window=SDL_CreateWindow(web_word(s,"title"),w,h,flags);
    if (s->window) {
        if (!s->preview && s->positioned) SDL_SetWindowPosition(s->window,s->x,s->y);
        s->gl=SDL_GL_CreateContext(s->window);
    }
    if (s->gl) {
        SDL_GL_SetSwapInterval(0);
        s->ready=fonts(s,scale);
    }
    if (!s->preview && s->ready) SDL_SetWindowHitTest(s->window,hit,s);
    SDL_GL_MakeCurrent(old,gl);
    if (!s->ready) destroy_window(s);
    s->language=app->config.app.language;
    s->dark=dark(app);
    return s->ready;
}

static void render(YokiPetWebSearch *s) {
    SDL_Window *old=SDL_GL_GetCurrentWindow();
    SDL_GLContext gl=SDL_GL_GetCurrentContext();
    if (!SDL_GL_MakeCurrent(s->window,s->gl)) return;
    size_bar(s);
    if (s->language!=s->app->config.app.language) {
        s->language=s->app->config.app.language;
        fonts(s,s->ui.layout_scale);
        SDL_SetWindowTitle(s->window,web_word(s,"title"));
    }
    s->dark=dark(s->app);
    s->dirty=false;
    web_draw(s);
    if (!s->preview) SDL_GL_SwapWindow(s->window);
    SDL_GL_MakeCurrent(old,gl);
}

void yokipet_web_open(YokiPetApp *app) {
    if (!app || yokipet_color_active(app)) return;
    if (!web_create(app,false)) {
        SDL_LogWarn(SDL_LOG_CATEGORY_VIDEO,"Web search: %s",SDL_GetError());
        return;
    }
    YokiPetWebSearch *s=app->web_search;
    if (s->snip) return;
    if (!s->visible) {
        s->visible=true;
        s->height=0;
        s->retire_at=s->reveal=s->toast_until=0;
        web_panel(s,WP_BAR);
        if (s->locked) web_notice(s,"readError");
        else if (web_browser(s)<0) web_notice(s,"missingBrowser");
    }
    render(s);
    if (!s->preview) {
        SDL_ShowWindow(s->window);
        SDL_RaiseWindow(s->window);
    }
    web_focus(s,s->field,true);
}

void web_hide(YokiPetWebSearch *s) {
    web_cancel_voice(s);
    if (!s->preview) {
        SDL_StopTextInput(s->window);
        SDL_HideWindow(s->window);
    }
    s->visible=s->focused=false;
    s->discard_photo=true;
    s->down=(WebHit){0};
    s->mx=s->my=-1;
    s->retire_at=SDL_GetTicks()+20000;
}

bool yokipet_web_event(YokiPetApp *app, const SDL_Event *e) {
    YokiPetWebSearch *s=app->web_search;
    if (s && web_image_event(s,e)) return true;
    if (!s || !s->ready) return false;
    if (s->snip && yokipet_snip_event(s->snip,e)) return true;
    if (SDL_GetWindowFromEvent(e)!=s->window) return false;
    if (!s->visible || s->snip) return true;
    if (e->type==SDL_EVENT_WINDOW_CLOSE_REQUESTED) web_hide(s);
    else if (e->type==SDL_EVENT_WINDOW_MOVED && !s->preview) {
        SDL_GetWindowPosition(s->window,&s->x,&s->y);
        s->y+=(int)roundf(s->bar_top*s->ui.layout_scale);
        s->positioned=true;
    } else if (e->type==SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED && !s->preview) {
        s->ui.layout_scale=scale_for(s,SDL_GetDisplayForWindow(s->window));
        s->height=0;
        s->language=(YokiPetLanguage)-1;
        s->dirty=true;
    } else web_input(s,e);
    return true;
}

void yokipet_web_update(YokiPetApp *app) {
    YokiPetWebSearch *s=app->web_search;
    if (!s) return;
    if (s->photo) web_image_update(s,false);
    if (s->voice) {
        char text[WEB_INPUT_CAP]={0};
        WebSpeech state=yokipet_web_transcript(s->voice,text,sizeof(text));
        if (state>=SPEECH_READY) {
            yokipet_web_free_voice(s->voice);
            s->voice=NULL;
            if (s->visible && !s->canceled) web_voice_result(s,state,text);
        }
        s->speech=state;
        s->dirty=true;
    }
    Uint64 now=SDL_GetTicks();
    if (!s->visible) {
        if (s->ready && !s->browsing && s->retire_at && now>=s->retire_at) destroy_window(s);
        return;
    }
    if (s->snip) {web_screenshot_update(s); return;}
    if (s->toast_until && now>=s->toast_until) {s->toast_until=0;s->dirty=true;}
    if (s->reveal) {
        s->dirty=true;
        if (now-s->reveal>=WEB_REVEAL_MS) s->reveal=0;
    }
    if (s->focused && now>=s->caret_at) {
        s->caret=!s->caret;
        s->caret_at=now+500;
        s->dirty=true;
    }
    if (s->dark!=dark(app) || s->language!=app->config.app.language) s->dirty=true;
    if (s->dirty) render(s);
}

bool yokipet_web_focused(const YokiPetApp *app) {
    const YokiPetWebSearch *s=app ? app->web_search : NULL;
    return s && s->visible && (s->snip || s->browsing || (s->window && SDL_GetKeyboardFocus()==s->window));
}

bool yokipet_web_needs_frame(const YokiPetApp *app) {
    const YokiPetWebSearch *s=app->web_search;
    return s && s->visible && (s->dirty || s->reveal || s->snip || s->photo || (s->voice && !s->canceled));
}

void yokipet_web_shutdown(YokiPetApp *app) {
    YokiPetWebSearch *s=app->web_search;
    if (!s) return;
    yokipet_web_free_voice(s->voice);
    if (s->snip) yokipet_snip_destroy(s->snip);
    web_image_update(s,true);
    destroy_window(s);
    free(s);
    app->web_search=NULL;
}
