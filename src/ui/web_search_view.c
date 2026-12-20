#include "web_search_view.h"
#include "ui_animation.h"
#include <SDL3/SDL_opengl.h>
#include <math.h>

int web_height(const YokiPetWebSearch *s) {
    switch (s->panel) {
    case WP_SITES: return WEB_PANEL_TOP+184;
    case WP_VISUAL: return WEB_PANEL_TOP+52;
    case WP_LINKS: return WEB_PANEL_TOP+52+46*SDL_clamp(web_filter(s,NULL),1,WEB_PAGE);
    case WP_EDITOR: return 174;
    case WP_OPTIONS: return WEB_PANEL_TOP+106+36*((s->browser_count+3)/3);
    default: return WEB_CLOSED_HEIGHT;
    }
}

bool web_hit(WebView *v, struct nk_rect r, WebAction action, int index) {
    YokiPetWebSearch *s=v->s;
    if (s->count<(int)SDL_arraysize(s->hits)) s->hits[s->count++]=(WebHit){r,action,index};
    return s->mx>=r.x && s->my>=r.y && s->mx<r.x+r.w && s->my<r.y+r.h;
}

struct nk_color web_button(WebView *v, struct nk_rect r, WebAction action, int index, YokiPetButtonStyle style) {
    bool hover=web_hit(v,r,action,index);
    return yokipet_ui_button_face(v->ctx,r,v->p,style,hover,1.f);
}

void web_icon_button(WebView *v,struct nk_rect r,WebAction action,int index,WebGlyph icon,
        YokiPetButtonStyle style,float size) {
    struct nk_color ink=web_button(v,r,action,index,style);
    web_icon(v,icon,r.x+r.w*.5f,r.y+r.h*.5f,size,ink);
}

static void speech(WebView *v,float y) {
    float time=(float)(SDL_GetTicks()%5000)*.009f;
    bool ready=v->s->speech==SPEECH_LISTENING;
    for (int i=0;i<5;++i) {
        float h=ready ? 4+11*(1+sinf(time+i*1.65f))*.5f : 4;
        yokipet_ui_paint_rounded_surface(v->ctx,nk_rect(51.f+i*4,y+26-h*.5f,2,h),1,v->p.accent);
    }
    web_text(v,nk_rect(78,y+10,153,32),web_word(v->s,ready ? "listening" : "preparing"),
        16,true,false,v->p.accent);
}

static void source_button(WebView *v,float y) {
    YokiPetWebSearch *s=v->s;
    bool hover=web_hit(v,nk_rect(10,y+9,36,34),WA_EXPAND,0);
    bool active=s->panel==WP_SITES || s->panel==WP_OPTIONS;
    if (s->site!=WEB_DEFAULT) {
        if (active || hover) yokipet_ui_paint_rounded_surface(v->ctx,nk_rect(10,y+8,36,36),13,
            active ? v->p.selection : v->p.lavender_wash);
        web_site_mark(v,s->site,28,y+26);
    } else {
        struct nk_color tone=hover || active ?
            yokipet_ui_color_mix(v->p.lavender_wash,v->p.lavender,.2f) : v->p.lavender_wash;
        yokipet_ui_paint_rounded_surface(v->ctx,nk_rect(12,y+10,32,32),16,tone);
        web_icon(v,active ? WG_MINUS : WG_PLUS,28,y+26,20,v->p.violet);
    }
}

static void search_bar(WebView *v,float y) {
    YokiPetWebSearch *s=v->s;
    YokiPetUIPalette p=v->p;
    struct nk_rect box=nk_rect(4,y+4,WEB_WIDTH-8,44);
    if (p.effects) yokipet_ui_paint_shadow(v->ctx,box,22,0,2,4,0,nk_rgba(62,36,65,65));
    yokipet_ui_paint_pill(v->ctx,box,p.surface,s->focused ? p.border : p.border_subtle);

    source_button(v,y);
    bool talking=s->voice && !s->canceled;
    bool filter=s->panel==WP_LINKS, camera=s->panel==WP_VISUAL;
    const char *placeholder=filter ? "filter" : camera ? "imageUrl" : "placeholder";
    bool has_text=s->fields[s->field].text[0]!=0;
    if (talking) speech(v,y);
    else {
#ifdef _WIN32
        float right=236;
#else
        float right=263;
#endif
        web_line(v,s->field,nk_rect(49,y+10,right-49-(has_text ? 23.f : 0.f),32),placeholder,19);
        if (has_text) web_icon_button(v,nk_rect(right-22,y+15,22,22),WA_CLEAR,0,WG_CLOSE,BTN_QUIET,14);
    }
#ifdef _WIN32
    web_icon_button(v,nk_rect(237,y+12,26,28),WA_MIC,0,talking ? WG_STOP : WG_MIC,
        talking ? BTN_ROSE : BTN_QUIET,18);
#endif
    web_icon_button(v,nk_rect(264,y+12,26,28),WA_IMAGE,0,WG_CAMERA,camera ? BTN_LILAC : BTN_QUIET,19);
    web_icon_button(v,nk_rect(291,y+12,26,28),WA_LINKS,0,WG_MARK,filter ? BTN_ROSE : BTN_QUIET,18);

    struct nk_rect go=nk_rect(319,y+10,32,32);
    bool hover=web_hit(v,go,WA_GO,0);
    struct nk_color fill=hover ? p.accent_hover : p.accent;
    if (p.effects && !s->dark && !hover) fill=nk_rgb(212,86,145);
    if (talking) fill=p.border;
    yokipet_ui_paint_rounded_surface(v->ctx,go,16,fill);
    web_icon(v,WG_SEARCH,335,y+26,18,s->dark ? p.surface : p.accent_text);

    /* The divider doubles as a drag target, keeping the window one row high. */
    struct nk_color grip=yokipet_ui_color_mix(p.border_subtle,p.muted,.38f);
    for (int i=-1;i<=1;++i)
        nk_fill_circle(v->cv,nk_rect(WEB_GRIP_X-1,y+25.f+5*i,2,2),grip);
    web_icon_button(v,nk_rect(369,y+12,24,28),WA_PIN,0,WG_PIN,s->book.pinned ? BTN_ROSE : BTN_QUIET,17);
    web_icon_button(v,nk_rect(394,y+12,23,28),WA_CLOSE,0,WG_CLOSE,BTN_QUIET,16);
}

void web_draw(YokiPetWebSearch *s) {
    yokipet_ui_input_begin(&s->ui);
    yokipet_ui_input_end(&s->ui);
    yokipet_ui_paint_begin_frame(&s->ui);
    struct nk_context *ctx=&s->ui.context;
    yokipet_ui_apply_theme(ctx,s->dark);
    WebView view={.s=s,.ctx=ctx,.p=yokipet_ui_palette(s->dark)};
    for (int i=12;i<=26;++i) {
        view.fonts[0][i]=*yokipet_ui_caption_font(ctx);
        view.fonts[1][i]=*yokipet_ui_label_font(ctx);
        view.fonts[0][i].height=view.fonts[1][i].height=(float)i;
    }
    YokiPetUIPalette p=view.p;
    float h=(float)s->height;
    ctx->style.window.padding=ctx->style.window.spacing=nk_vec2(0,0);
    ctx->style.window.border=ctx->style.window.rounding=0;
    ctx->style.window.fixed_background=nk_style_item_color(s->transparent ? nk_rgba(0,0,0,0) : p.background);
    s->count=0;
    if (nk_begin(ctx,"web-search",nk_rect(0,0,WEB_WIDTH,h),NK_WINDOW_NO_SCROLLBAR)) {
        view.cv=nk_window_get_canvas(ctx);
        if (s->panel==WP_EDITOR) web_editor(&view);
        else {
            search_bar(&view,(float)s->bar_top);
            if (s->panel!=WP_BAR) {
                float offset=0;
                if (s->reveal && yokipet_ui_motion_enabled()) {
                    float t=fminf(1,(float)(SDL_GetTicks()-s->reveal)/WEB_REVEAL_MS);
                    offset=roundf(4*(1-yokipet_ui_ease(YOKIPET_UI_EASE_OUT_CUBIC,t)));
                }
                web_more(&view,s->bar_top ? 6-offset : WEB_PANEL_TOP+offset);
            }
        }
        if (s->toast_until && s->toast) {
            struct nk_rect area=s->panel==WP_EDITOR ? nk_rect(14,130,218,30) : nk_rect(47,s->bar_top+10.f,267,32);
            yokipet_ui_paint_rounded_surface(ctx,area,14,p.danger_background);
            area.x+=6; area.w-=12;
            web_text(&view,area,web_word(s,s->toast),15,true,true,p.danger);
        }
    }
    nk_end(ctx);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0,0,0,0);
    glClear(GL_COLOR_BUFFER_BIT);
    yokipet_ui_render(&s->ui);
}
