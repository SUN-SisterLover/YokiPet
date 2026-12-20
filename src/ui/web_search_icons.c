#include "web_search_view.h"
#include <math.h>

/* A common 24-unit grid keeps the search and window controls aligned. */
void web_icon(WebView *v, WebGlyph icon, float x, float y, float size, struct nk_color ink) {
    struct nk_command_buffer *cv=v->cv;
    float scale=size/24.f, w=fmaxf(1.45f,scale*2.15f);
#define X(u) (x+(u)*scale)
#define Y(u) (y+(u)*scale)
#define LINE(a,b,c,d) nk_stroke_line(cv,X(a),Y(b),X(c),Y(d),w,ink)
#define RECT(a,b,c,d) nk_rect(X(a),Y(b),(c)*scale,(d)*scale)
    switch (icon) {
    case WG_PLUS: LINE(0,-8,0,8);LINE(-8,0,8,0);break;
    case WG_MINUS: LINE(-8,0,8,0);break;
    case WG_CLOSE: LINE(-7,-7,7,7);LINE(-7,7,7,-7);break;
    case WG_CHECK: LINE(-9,0,-3,6);LINE(-3,6,9,-7);break;
    case WG_SEARCH:
        nk_stroke_circle(cv,RECT(-10,-10,15,15),w,ink);
        nk_stroke_line(cv,X(3),Y(3),X(9),Y(9),w+.45f,ink);
        break;
    case WG_MIC:
        nk_stroke_rect(cv,RECT(-4,-11,8,14),4*scale,w,ink);
        nk_stroke_curve(cv,X(-8),Y(-1),X(-8),Y(10),X(8),Y(10),X(8),Y(-1),w,ink);
        LINE(0,7,0,11);LINE(-4,11,4,11);
        break;
    case WG_STOP: nk_fill_rect(cv,RECT(-6,-6,12,12),3,ink);break;
    case WG_CAMERA:
        nk_stroke_rect(cv,RECT(-10,-7,20,16),4*scale,w,ink);
        LINE(-5,-7,-3,-10);LINE(-3,-10,3,-10);LINE(3,-10,5,-7);
        nk_stroke_circle(cv,RECT(-4,-3,8,8),w,ink);
        break;
    case WG_PHOTO:
        nk_stroke_rect(cv,RECT(-11,-9,22,18),4*scale,w,ink);
        nk_fill_circle(cv,RECT(-7,-5,5,5),ink);
        LINE(-9,7,1,-3);LINE(1,-3,6,2);LINE(6,2,10,-1);
        break;
    case WG_MARK:
        LINE(-7,10,-7,-8);LINE(-7,-8,-5,-10);LINE(-5,-10,5,-10);
        LINE(5,-10,7,-8);LINE(7,-8,7,10);LINE(7,10,0,6);LINE(0,6,-7,10);
        break;
    case WG_DOWN:LINE(-6,-3,0,3);LINE(0,3,6,-3);break;
    case WG_PREV:LINE(3,-7,-4,0);LINE(-4,0,3,7);break;
    case WG_NEXT:LINE(-3,-7,4,0);LINE(4,0,-3,7);break;
    case WG_PIN:
        LINE(-7,-10,7,-10);LINE(-5,-10,-5,-2);LINE(5,-10,5,-2);
        LINE(-5,-2,-9,3);LINE(5,-2,9,3);LINE(-9,3,9,3);LINE(0,3,0,11);
        break;
    case WG_EDIT:
        LINE(-9,9,-7,2);LINE(-7,2,5,-10);LINE(5,-10,10,-5);
        LINE(10,-5,-2,7);LINE(-2,7,-9,9);LINE(2,-7,7,-2);break;
    case WG_BIN:
        LINE(-10,-7,10,-7);LINE(-4,-10,4,-10);LINE(-7,-6,-6,9);
        LINE(7,-6,6,9);LINE(-6,9,6,9);LINE(-2,-3,-2,5);LINE(2,-3,2,5);break;
    case WG_SNIP:
        nk_stroke_circle(cv,RECT(-11,-10,7,7),w,ink);
        nk_stroke_circle(cv,RECT(-11,3,7,7),w,ink);
        LINE(-5,-4,10,9);LINE(-5,4,10,-9);break;
    case WG_BROWSER:
        nk_stroke_rect(cv,RECT(-11,-9,22,18),4*scale,w,ink);
        LINE(-10,-3,10,-3);
        nk_fill_circle(cv,RECT(-7,-7,2,2),ink);
        break;
    }
#undef X
#undef Y
#undef LINE
#undef RECT
}

const char *web_site_name(WebView *v, WebSite site) {
    static const char *const names[WEB_SITES]={
        NULL,NULL,"ZCOOL","pixiv","Pinterest","ArtStation","Behance","Unsplash",
        "bilibili","YouTube","Pexels","Vimeo","Google Lens","Yandex","SauceNAO"
    };
    if ((unsigned)site>=WEB_SITES) return "";
    if (site==WEB_HUABAN) return web_word(v->s,"huaban");
    if (site==WEB_REDBOOK) return web_word(v->s,"redbook");
    if (site==WEB_ZCOOL) return web_word(v->s,"zcool");
    return names[site];
}

/* Draw a small local mark for each reference source. Opening the panel
   doesn't request favicons or contact any reference site. */
void web_site_mark(WebView *v, WebSite site, float x, float y) {
    static const unsigned colors[]={
        0xffe6ed,0xf64f68,0xffd363,0x45aeef,0xe9475b,0x253952,0x426df4,0x302e36,
        0x55bde6,0xf34758,0x12ad99,0x46b3e9
    };
    if ((unsigned)site>=SDL_arraysize(colors)) return;
    struct nk_command_buffer *cv=v->cv;
    unsigned hex=v->s->dark && site==WEB_UNSPLASH ? 0x14131a : colors[site];
    struct nk_color fill=nk_rgb((hex>>16)&255,(hex>>8)&255,hex&255), white=nk_rgb(255,255,255);
    struct nk_rect box=nk_rect(x-15,y-15,30,30);
    yokipet_ui_paint_rounded_surface(v->ctx,box,site==WEB_PINTEREST ? 15.f : 10.f,fill);
    switch (site) {
    case WEB_HUABAN:
        for (int i=0;i<5;++i) {
            float a=i*1.256637f-1.571f;
            yokipet_ui_paint_rounded_surface(v->ctx,nk_rect(x+cosf(a)*6-5,y+sinf(a)*6-5,10,10),5,
                nk_rgb(238,83,115));
        }
        nk_fill_circle(cv,nk_rect(x-3,y-3,6,6),white);
        break;
    case WEB_REDBOOK:
        if (v->s->language==YOKIPET_LANG_ZH_CN || v->s->language==YOKIPET_LANG_ZH_TW)
            web_text(v,nk_rect(x-14,y-9,28,18),web_site_name(v,site),12,true,true,white);
        else web_text(v,box,"RED",13,true,true,white);
        break;
    case WEB_ZCOOL:
        web_text(v,nk_rect(x-14,y-14,28,25),"Z",21,true,true,nk_rgb(68,52,28));
        nk_fill_rect(cv,nk_rect(x-6,y+8,12,2),1,nk_rgb(68,52,28));break;
    case WEB_PIXIV:
        nk_stroke_circle(cv,nk_rect(x-6,y-8,14,14),2.8f,white);
        nk_stroke_line(cv,x-6,y-2,x-6,y+10,3,white);
        break;
    case WEB_PINTEREST:
        nk_stroke_curve(cv,x-6,y+3,x-13,y-13,x+11,y-14,x+7,y-2,2.7f,white);
        nk_stroke_curve(cv,x+7,y-2,x+6,y+6,x-3,y+7,x-1,y-3,2.7f,white);
        nk_stroke_line(cv,x,y-5,x-4,y+11,2.7f,white);break;
    case WEB_ARTSTATION: {
        struct nk_color c=nk_rgb(71,192,246);
        nk_fill_triangle(cv,x-4,y-4,x-9,y+3,x,y+3,c);
        nk_stroke_line(cv,x-8,y+6,x+3,y+6,3.5f,c);
        nk_stroke_line(cv,x-3,y-8,x+6,y+8,3.5f,c);
        nk_fill_triangle(cv,x,y-9,x+4,y-9,x+10,y+3,c);
        break;
    }
    case WEB_BEHANCE:
        web_text(v,box,"Be",18,true,true,white);
        nk_fill_rect(cv,nk_rect(x+2,y-7,6,2),1,white);break;
    case WEB_UNSPLASH:
        nk_fill_rect(cv,nk_rect(x-3,y-8,6,5),0,white);
        nk_fill_rect(cv,nk_rect(x-8,y-1,16,9),0,white);
        nk_fill_rect(cv,nk_rect(x-3,y-2,6,6),0,fill);break;
    case WEB_BILIBILI:
        nk_stroke_rect(cv,nk_rect(x-9,y-5,18,13),3,2,white);
        nk_stroke_line(cv,x-6,y-10,x-1,y-5,2,white);
        nk_stroke_line(cv,x+6,y-10,x+1,y-5,2,white);
        for (int d=-1;d<=1;d+=2) nk_fill_rect(cv,nk_rect(x+d*4-1,y-2,2,5),1,white);
        break;
    case WEB_YOUTUBE: nk_fill_triangle(cv,x-4,y-7,x-4,y+7,x+8,y,white);break;
    case WEB_PEXELS: web_text(v,box,"P",21,true,true,white);break;
    case WEB_VIMEO: web_text(v,box,"v",21,true,true,white);break;
    default:break;
    }
}
