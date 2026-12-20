#include "web_search_view.h"
#include <math.h>
#include <string.h>

void web_text(WebView *v, struct nk_rect r, const char *text, int size, bool bold,
        bool center, struct nk_color ink) {
    if (!text || !*text || r.w<=1) return;
    int n=(int)strlen(text);
    const struct nk_user_font *font;
    float width;
    do {
        font=&v->fonts[bold ? 1 : 0][size];
        width=font->width(font->userdata,font->height,text,n);
    } while (width>r.w && --size>=12);
    float x=r.x+(center ? fmaxf(0,(r.w-width)*.5f) : 0);
    nk_draw_text(v->cv,nk_rect(roundf(x),roundf(r.y+(r.h-font->height)*.5f),r.w+2,font->height),
        text,n,font,nk_rgba(0,0,0,0),ink);
}

static YokiPetScheduleFont *dynamic_font(YokiPetWebSearch *s, const char *text) {
    int n=(int)strlen(text);
    for (int pos=0;pos<n;) {
        nk_rune cp;
        int bytes=nk_utf_decode(text+pos,&cp,n-pos);
        if (bytes<=0) break;
        if ((cp>=0xac00 && cp<=0xd7ff) || (cp>=0x3130 && cp<=0x318f) || (cp>=0x1100 && cp<=0x11ff)) {
            s->korean.prefer_korean=true;
            return &s->korean;
        }
        pos+=bytes;
    }
    return &s->font;
}

/* Textures for typed text and bookmarks share one scale within a frame.
   A small oversample keeps thin strokes sharp at fractional display scales. */
static float text_raster(const YokiPetWebSearch *s) {
    return fminf(2.5f,fmaxf(1.5f,1.25f*s->ui.raster_scale));
}

/* A locally installed browser can have a Chinese name even when the
   interface uses a different language and its atlas lacks these glyphs. */
void web_browser_text(WebView *v,struct nk_rect r,const char *name,int size,bool bold,struct nk_color ink) {
    if (SDL_utf8strlen(name)==strlen(name)) {
        web_text(v,r,name,size,bold,true,ink);
        return;
    }
    YokiPetScheduleFont *font=dynamic_font(v->s,name);
    float raster=text_raster(v->s);
    float width=yokipet_schedule_text_width(font,name,(float)size,raster);
    float height=(float)size*(width>r.w ? r.w/width : 1.f);
    yokipet_schedule_text_draw(font,v->cv,r,name,height,raster,ink,true);
}

void web_dynamic(WebView *v, struct nk_rect r, const char *text, int size, struct nk_color ink) {
    YokiPetScheduleFont *font=dynamic_font(v->s,text);
    float scale=text_raster(v->s);
    char clipped[WEB_INPUT_CAP+4];
    yokipet_schedule_text_fit(font,text,(float)size,scale,r.w,clipped,sizeof(clipped));
    yokipet_schedule_text_draw(font,v->cv,r,clipped,(float)size,scale,ink,false);
}

static void measure_line(WebInput *line, YokiPetScheduleFont *font, float size, float raster) {
    const char *text=line->text;
    int n=(int)strlen(text);
    line->position[0]=0;
    for (int pos=0;pos<n;) {
        nk_rune cp;
        int bytes=nk_utf_decode(text+pos,&cp,n-pos);
        if (bytes<=0 || bytes>4) break;
        char piece[5]={0};
        memcpy(piece,text+pos,(size_t)bytes);
        line->position[pos+bytes]=line->position[pos]+yokipet_schedule_text_width(font,piece,size,raster);
        pos+=bytes;
    }
}

/* Keep input transient and draw user text with a dynamic glyph cache. The
   UI atlas does not have to include every possible artist name or tag. */
void web_line(WebView *v,WebField field,struct nk_rect r,const char *placeholder,float size) {
    YokiPetWebSearch *s=v->s;
    WebInput *line=s->fields+field;
    bool active=s->field==field && s->focused;
    bool composing=active && s->composition[0];
    int a=SDL_min(line->anchor,line->cursor), b=SDL_max(line->anchor,line->cursor);
    int split=composing ? a : line->cursor, after=composing ? b : split;
    int n=(int)strlen(line->text);
    float raster=text_raster(s);
    YokiPetScheduleFont *font=dynamic_font(s,line->text);
    YokiPetScheduleFont *ime=composing ? dynamic_font(s,s->composition) : font;
    measure_line(line,font,size,raster);
    float extra=composing ? yokipet_schedule_text_width(ime,s->composition,size,raster) : 0;
    float caret=line->position[split]+extra;
    float total=caret+line->position[n]-line->position[after];
    float room=r.w-6;
    line->scroll=fmaxf(0,fminf(line->scroll,total-room));
    if (caret<line->scroll) line->scroll=caret;
    if (caret>line->scroll+room) line->scroll=caret-room;
    if (!active) line->scroll=0;
    float left=roundf(r.x+2-line->scroll);
    float x=left+caret;
    web_hit(v,r,WA_TEXT,field);
    struct nk_rect saved=v->cv->clip;
    nk_push_scissor(v->cv,r);
    if (!n && !composing) {
        const char *label=web_word(s,placeholder);
        char hint[128];
        if (field==WF_QUERY && s->site!=WEB_DEFAULT) {
            const char *format=web_word(s,"sitePlaceholder");
            const char *token=strstr(format,"{site}");
            if (token) {
                SDL_snprintf(hint,sizeof(hint),"%.*s%s%s",(int)(token-format),format,
                    web_site_name(v,s->site),token+strlen("{site}"));
                label=hint;
            }
        }
        web_text(v,nk_rect(r.x+8,r.y,r.w-9,r.h),label,(int)size-3,false,false,v->p.muted);
    } else {
        if (active && !composing && a!=b)
            nk_fill_rect(v->cv,nk_rect(left+line->position[a],r.y+(r.h-size-5)*.5f,
                line->position[b]-line->position[a],size+5),3,v->p.selection);
        if (composing) {
            char prefix[WEB_INPUT_CAP];
            memcpy(prefix,line->text,(size_t)split);
            prefix[split]=0;
            yokipet_schedule_text_draw(font,v->cv,nk_rect(left,r.y,r.w,r.h),prefix,size,raster,v->p.text,false);
            yokipet_schedule_text_draw(ime,v->cv,nk_rect(x-extra,r.y,r.w,r.h),s->composition,size,raster,v->p.violet,false);
            nk_stroke_line(v->cv,x-extra,r.y+r.h-5,x,r.y+r.h-5,1.5f,v->p.lavender);
            yokipet_schedule_text_draw(font,v->cv,nk_rect(x,r.y,r.w,r.h),line->text+after,size,raster,v->p.text,false);
        } else yokipet_schedule_text_draw(font,v->cv,nk_rect(left,r.y,r.w,r.h),line->text,size,raster,v->p.text,false);
    }
    if (active && (s->caret || composing) && (a==b || composing)) {
        float top=r.y+(r.h-size)*.5f;
        nk_fill_rect(v->cv,nk_rect(roundf(x),top,2,size),1,v->p.accent);
    }
    nk_push_scissor(v->cv,saved);
    if (active && !s->preview) {
        float scale=s->ui.layout_scale;
        SDL_Rect area={(int)(r.x*scale),(int)(r.y*scale),(int)(r.w*scale),(int)(r.h*scale)};
        SDL_SetTextInputArea(s->window,&area,(int)((x-r.x)*scale));
    }
}
