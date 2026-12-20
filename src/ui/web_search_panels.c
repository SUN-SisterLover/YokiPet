#include "web_search_view.h"

static const char *engine_name(YokiPetWebSearch *s, int engine) {
    return engine==WEB_BING ? web_word(s,"bing") :
        engine==WEB_BAIDU ? web_word(s,"baidu") : "Google";
}

static void sources(WebView *v,float top) {
    YokiPetWebSearch *s=v->s;
    /* All twelve reference sources are peers. Selecting one changes the
       badge in the bar; it never launches the browser on its own. */
    for (int i=0;i<WEB_LENS;++i) {
        WebSite site=(WebSite)i;
        float x=47.f+66*(i%6), y=top+7+62*(i/6);
        struct nk_rect r=nk_rect(x-32,y,64,60);
        bool hover=web_hit(v,r,WA_SITE,i);
        bool selected=site==s->site;
        if (hover || selected) yokipet_ui_paint_rounded_surface(v->ctx,r,12,
            selected ? v->p.selection : v->p.hover);
        web_site_mark(v,site,x,y+(hover && s->down.action!=WA_SITE ? 18 : 20));
        web_text(v,nk_rect(x-32,y+37,64,20),web_site_name(v,site),14,selected,true,
            selected ? v->p.accent : hover ? v->p.violet : v->p.text);
    }
    nk_fill_rect(v->cv,nk_rect(18,top+134,WEB_WIDTH-36,1),0,v->p.border_subtle);
    char label[128];
    SDL_snprintf(label,sizeof(label),"%s · %s",web_word(s,"basic"),engine_name(s,s->book.engine));
    struct nk_rect reset=nk_rect(15,top+140,178,31);
    struct nk_color ink=web_button(v,reset,WA_SITE,WEB_DEFAULT,
        s->site==WEB_DEFAULT ? BTN_LILAC : BTN_QUIET);
    web_icon(v,WG_PLUS,32,top+156,16,ink);
    web_text(v,nk_rect(47,top+140,137,31),label,15,false,false,ink);

    int id=web_browser(s);
    struct nk_rect browser=nk_rect(226,top+140,183,31);
    ink=web_button(v,browser,WA_OPTIONS,0,BTN_QUIET);
    web_icon(v,WG_BROWSER,245,top+156,17,ink);
    struct nk_rect text=nk_rect(260,top+140,116,31);
    if (id>0) web_browser_text(v,text,s->browsers[id-1].name,15,false,ink);
    else web_text(v,text,web_word(s,id<0 ? "missing" : "default"),15,false,true,ink);
    web_icon(v,WG_DOWN,392,top+156,15,ink);
}

static void visual(WebView *v,float top) {
    static const WebSite ids[]={WEB_LENS,WEB_YANDEX,WEB_SAUCENAO};
#ifdef _WIN32
    static const float left[]={12,107,179,269};
#else
    static const float left[]={12,145,278,411};
#endif
    for (int i=0;i<3;++i) {
        struct nk_rect r=nk_rect(left[i],top+7,left[i+1]-left[i]-3,32);
        bool active=v->s->visual_site==ids[i];
        struct nk_color ink=web_button(v,r,WA_SITE,ids[i],active ? BTN_LILAC : BTN_QUIET);
        web_text(v,r,web_site_name(v,ids[i]),15,active,true,ink);
    }
#ifdef _WIN32
    bool hint=false;
    for (int i=0;i<2;++i) {
        float x=271.f+73*i;
        struct nk_rect r=nk_rect(x,top+7,68,32);
        bool hover=web_hit(v,r,i ? WA_SNIP : WA_FILE,0);
        struct nk_color ink=yokipet_ui_button_face(v->ctx,r,v->p,i ? BTN_LILAC : BTN_ROSE,hover,1.f);
        web_icon(v,i ? WG_SNIP : WG_PHOTO,x+14,top+23,16,ink);
        web_text(v,nk_rect(x+24,top+7,40,32),web_word(v->s,i ? "snip" : "file"),15,true,true,ink);
        hint|=hover;
    }
    if (hint || v->s->photo) {
        yokipet_ui_paint_rounded_surface(v->ctx,nk_rect(46,v->s->bar_top+9.f,272,34),13,v->p.lavender_wash);
        web_text(v,nk_rect(51,v->s->bar_top+9.f,262,34),web_word(v->s,v->s->photo ? "reading" : "snipHint"),
            14,false,true,v->p.violet);
    }
#endif
}

static void option(WebView *v, struct nk_rect r, const char *name, WebAction action, int id, bool active) {
    bool hover=web_hit(v,r,action,id);
    if (active || hover) yokipet_ui_paint_rounded_surface(v->ctx,r,11,active ? v->p.lavender_wash : v->p.hover);
    else yokipet_ui_paint_panel(v->ctx,r,11,v->p.surface,v->p.border_subtle);
    struct nk_color color=active ? v->p.violet : v->p.text;
    if (active) web_icon(v,WG_CHECK,r.x+13,r.y+r.h*.5f,13,color);
    float inset=active ? 20.f : 6.f;
    struct nk_rect label=nk_rect(r.x+inset,r.y,r.w-inset-6,r.h);
    if (action==WA_BROWSER && id) web_browser_text(v,label,name,15,active,color);
    else web_text(v,label,name,15,active,true,color);
}

static void options(WebView *v,float y) {
    YokiPetWebSearch *s=v->s;
    web_icon_button(v,nk_rect(12,y+5,26,26),WA_OPTIONS,0,WG_PREV,BTN_QUIET,15);
    web_text(v,nk_rect(44,y+5,280,26),web_word(s,"engine"),15,true,false,v->p.text);
    for (int i=0;i<WEB_ENGINES;++i)
        option(v,nk_rect(17.f+132*i,y+35,126,31),engine_name(s,i),WA_ENGINE,i,(int)s->book.engine==i);
    web_text(v,nk_rect(20,y+70,280,26),web_word(s,"browser"),15,true,false,v->p.text);
    int selected=web_browser(s);
    for (int i=0;i<=s->browser_count;++i) {
        const char *title=i ? s->browsers[i-1].name : web_word(s,"default");
        option(v,nk_rect(17.f+132*(i%3),y+99+36*(i/3),126,31),title,WA_BROWSER,i,i==selected);
    }
}

static void link_row(WebView *v,int id,int row,float top) {
    YokiPetWebSearch *s=v->s;
    YokiPetUIPalette p=v->p;
    const WebBookmark *entry=s->book.items+id;
    bool confirming=s->confirming==id;
    struct nk_rect rect=nk_rect(12,top,400,43);
    bool hover=!confirming && web_hit(v,nk_rect(12,top,330,43),WA_OPEN,id);
    if (hover || confirming || !(row%2)) yokipet_ui_paint_rounded_surface(v->ctx,rect,12,
        confirming ? p.danger_background : hover ? p.hover_pink : p.hover);
    yokipet_ui_paint_rounded_surface(v->ctx,nk_rect(20,top+8,27,27),9,
        row%2 || hover ? p.lavender_wash : p.selection);
    web_icon(v,WG_MARK,34,top+22,15,row%2 || hover ? p.violet : p.accent);
    float width=confirming ? 201.f : 278.f;
    web_dynamic(v,nk_rect(56,top+2,width,20),entry->title,16,p.text);
    web_dynamic(v,nk_rect(56,top+22,width,18),entry->url,13,p.muted);
    if (confirming) {
        struct nk_rect cancel=nk_rect(265,top+7,68,29), remove=nk_rect(338,top+7,68,29);
        struct nk_color ink=web_button(v,cancel,WA_CANCEL,id,BTN_OUTLINE);
        web_text(v,cancel,web_word(s,"cancel"),14,false,true,ink);
        ink=web_button(v,remove,WA_CONFIRM,id,BTN_DANGER);
        web_text(v,remove,web_word(s,"delete"),14,true,true,ink);
    } else {
        web_icon_button(v,nk_rect(344,top+6,30,31),WA_EDIT,id,WG_EDIT,BTN_QUIET,16);
        web_icon_button(v,nk_rect(378,top+6,30,31),WA_REMOVE,id,WG_BIN,BTN_QUIET,16);
    }
}

static void links(WebView *v,float top) {
    YokiPetWebSearch *s=v->s;
    int list[WEB_BOOKMARK_CAP], count=web_filter(s,list);
    int pages=SDL_max(1,(count+WEB_PAGE-1)/WEB_PAGE);
    char heading[128];
    SDL_snprintf(heading,sizeof(heading),"%s  %d",web_word(s,"bookmarks"),count);
    web_text(v,nk_rect(21,top+6,160,29),heading,16,true,false,v->p.text);
    if (pages>1) {
        char page[24];
        SDL_snprintf(page,sizeof(page),"%d / %d",s->page+1,pages);
        web_text(v,nk_rect(211,top+6,56,29),page,14,false,true,v->p.muted);
        if (s->page>0) web_icon_button(v,nk_rect(184,top+7,27,27),WA_PAGE,-1,WG_PREV,BTN_QUIET,15);
        if (s->page+1<pages) web_icon_button(v,nk_rect(267,top+7,27,27),WA_PAGE,1,WG_NEXT,BTN_QUIET,15);
    }
    struct nk_rect add=nk_rect(303,top+6,106,29);
    struct nk_color ink=web_button(v,add,WA_ADD,0,BTN_LILAC);
    web_icon(v,WG_PLUS,320,top+21,14,ink);
    web_text(v,nk_rect(331,top+6,70,29),web_word(s,"add"),15,true,true,ink);
    if (!count) {
        web_text(v,nk_rect(24,top+40,376,39),web_word(s,s->book.count ? "notFound" : "empty"),
            15,false,true,v->p.muted);
    }
    for (int i=0; i<WEB_PAGE && s->page*WEB_PAGE+i<count; ++i)
        link_row(v,list[s->page*WEB_PAGE+i],i,top+40+46*i);
}

static void panel_face(WebView *v,struct nk_rect panel) {
    if (v->p.effects) yokipet_ui_paint_shadow(v->ctx,panel,17,0,2,4,0,nk_rgba(62,36,65,55));
    yokipet_ui_paint_panel(v->ctx,panel,17,v->p.surface,v->p.border_subtle);
}

void web_more(WebView *v,float top) {
    YokiPetWebSearch *s=v->s;
    panel_face(v,nk_rect(4,top,WEB_WIDTH-8,s->height-WEB_PANEL_TOP-6.f));
    switch (s->panel) {
    case WP_SITES:sources(v,top);break;
    case WP_LINKS:links(v,top);break;
    case WP_OPTIONS:options(v,top);break;
    case WP_VISUAL:visual(v,top);break;
    default:break;
    }
}

static void edit_line(WebView *v,WebField field,float y,const char *label,const char *placeholder) {
    YokiPetWebSearch *s=v->s;
    web_text(v,nk_rect(19,y,69,34),web_word(s,label),15,true,false,v->p.text);
    yokipet_ui_paint_panel(v->ctx,nk_rect(94,y,309,34),11,v->p.field,
        s->field==field ? v->p.pink : v->p.border_subtle);
    web_line(v,field,nk_rect(104,y+1,289,32),placeholder,17);
}

void web_editor(WebView *v) {
    YokiPetWebSearch *s=v->s;
    panel_face(v,nk_rect(4,4,WEB_WIDTH-8,s->height-10.f));
    web_icon(v,WG_MARK,27,24,17,v->p.accent);
    web_text(v,nk_rect(44,10,302,28),web_word(s,s->edit<0 ? "add" : "edit"),17,true,false,v->p.text);
    web_icon_button(v,nk_rect(382,10,27,28),WA_CANCEL,0,WG_CLOSE,BTN_QUIET,16);
    edit_line(v,WF_TITLE,44,"name","optional");
    edit_line(v,WF_URL,86,"address","url");
    struct nk_rect cancel=nk_rect(238,130,78,29),save=nk_rect(322,130,81,29);
    struct nk_color ink=web_button(v,cancel,WA_CANCEL,1,BTN_OUTLINE);
    web_text(v,cancel,web_word(s,"cancel"),15,false,true,ink);
    ink=web_button(v,save,WA_SAVE,0,BTN_ROSE);
    web_text(v,save,web_word(s,"save"),15,true,true,ink);
}
