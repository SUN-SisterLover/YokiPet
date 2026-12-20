#include "color_board_view.h"
#include <math.h>

static void marker(BoardView *v, float x, float y, struct nk_color center) {
    x = roundf(x);
    y = roundf(y);
    yokipet_ui_paint_rounded_surface(v->ctx,nk_rect(x-9,y-9,18,18),9,nk_rgba(44,33,47,165));
    yokipet_ui_paint_rounded_surface(v->ctx,nk_rect(x-8,y-8,16,16),8,nk_rgb(255,255,255));
    yokipet_ui_paint_rounded_surface(v->ctx,nk_rect(x-5,y-5,10,10),5,center);
}

static struct nk_color slider_color(const YokiPetColorBoard *b, int channel, float t) {
    if (channel >= 3) {
        int shift = (5-channel)*8;
        uint32_t value = (uint32_t)lroundf(t*255);
        return board_rgb((yokipet_board_wheel_color(b).rgb & ~(255u<<shift)) | (value<<shift));
    }
    YokiPetHSB hsb = yokipet_board_wheel_color(b).hsb;
    if (channel == 0) hsb = (YokiPetHSB){t * 360, 1, 1};
    if (channel == 1) hsb.s = t;
    if (channel == 2) hsb.b = t;
    return board_rgb(yokipet_palette_rgb(hsb));
}

static void channel_slider(BoardView *v, int i, float y) {
    YokiPetColorBoard *b = v->b;
    YokiPetUIPalette p = v->p;
    const char *labels[] = {"H","S","B","R","G","B"};
    board_text(v,nk_rect(267,y,42,28),labels[i],18,true,false,p.text);
    struct nk_rect value = nk_rect(343,y,73,28);
    bool field = b->field == BC_HSB && b->channel == i;
    bool hover = board_hit(v,value,BC_HSB,i);
    yokipet_ui_paint_panel(v->ctx,value,10,field && b->select_all ? p.selection : p.hover,
        field || hover ? p.border : p.border_subtle);
    char input[28];
    if (field) board_field_text(b,input,sizeof(input));
    else SDL_snprintf(input,sizeof(input),"%d",yokipet_board_channel(b,i));
    board_text(v,nk_rect(value.x+3,y,i>=3 ? 67.f : 46.f,28),input,17,false,true,p.text);
    if (i < 3) board_text(v,nk_rect(value.x+47,y,21,28),i ? "%" : "°",16,false,true,p.muted);

    float x = 270, width = 144, cy = y + 46;
    int stops = i == 0 ? 6 : 1;
    float step = width / stops;
    board_hit(v,nk_rect(x,cy-13,width,26),BC_SLIDER,i);
    for (int j = 0; j < stops; ++j) {
        struct nk_color a = slider_color(b,i,(float)j/stops);
        struct nk_color z = slider_color(b,i,(float)(j+1)/stops);
        nk_fill_rect_multi_color(v->canvas,nk_rect(x+j*step,cy-5,step,10),a,z,z,a);
    }
    for (int j = 0; j < 2; ++j) {
        struct nk_color c = slider_color(b,i,(float)j);
        nk_fill_circle(v->canvas,nk_rect(x+j*width-5,cy-5,10,10),c);
    }
    YokiPetHSB hsb = yokipet_board_wheel_color(b).hsb;
    float t = i >= 3 ? yokipet_board_channel(b,i)/255.f : i == 0 ? hsb.h / 360 : i == 1 ? hsb.s : hsb.b;
    marker(v,x+width*t,cy,slider_color(b,i,t));
}

static void wheel(BoardView *v) {
    YokiPetColorBoard *b = v->b;
    struct nk_rect wheel = nk_rect(30,265,220,220);
    board_texture(v,wheel,b->wheel_texture);
    board_hit(v,wheel,BC_WHEEL,0);
    BoardWheelColor color = yokipet_board_wheel_color(b);
    float angle = color.hsb.h * (BOARD_PI / 180);
    float r = wheel.w * .5f, x = wheel.x+r, y = wheel.y+r;
    float rad = r * (1+BOARD_RING_INNER)*.5f;
    marker(v,x+cosf(angle)*rad,y-sinf(angle)*rad,slider_color(b,0,color.hsb.h/360));
    float tx, ty;
    yokipet_palette_point(color.hsb,&tx,&ty);
    marker(v,x+tx*r*BOARD_TRIANGLE,y+ty*r*BOARD_TRIANGLE,board_rgb(color.rgb));
    for (int i = 0; i < 3; ++i) channel_slider(v,i+(b->mixer.rgb ? 3 : 0),268.f+i*76);
}

static void options(BoardView *v, struct nk_rect track, BoardAction action,
        const char *const *keys, int count, int active) {
    YokiPetColorBoard *b = v->b;
    YokiPetUIPalette p = v->p;
    float selected = active + (b->turn.kind == action ? b->turn.offset : 0.f);
    float width = track.w/count;
    bool mode = action == BC_MIX_MODE;
    if (!mode) yokipet_ui_paint_rounded_surface(v->ctx,track,12,p.hover);
    struct nk_rect pill = nk_rect(track.x+width*selected,track.y,width,track.h);
    yokipet_ui_paint_rounded_surface(v->ctx,board_inset(pill,mode ? 0.f : 2.f),
        11,mode ? p.lavender_wash : p.surface);
    for (int i = 0; i < count; ++i) {
        struct nk_rect r = nk_rect(track.x+i*width,track.y,width,track.h);
        bool hover = board_hit(v,r,action,i);
        const char *label = action == BC_CHANNELS ? keys[i] : yokipet_board_word(b,keys[i]);
        struct nk_color ink = i == active || hover ? p.violet : mode ? p.text : p.muted;
        board_text(v,board_inset(r,3),label,mode ? 17 : 15,i==active,true,ink);
    }
}

static void original(BoardView *v, struct nk_rect r) {
    bool hover = board_hit(v,r,BC_ORIGINAL,0);
    BoardMixer *m = &v->b->mixer;
    board_swatch(v,r,m->mode == MIX_TONE ? m->tone.anchor.source : m->harmony.source,false,hover);
}

static void toolbar(BoardView *v) {
    const char *modes[] = {"wheel","tones","harmonies"};
    const char *channels[] = {"HSB","RGB"};
    const char *ranges[] = {"focused","fullGamut"};
    BoardMixer *m = &v->b->mixer;
    options(v,nk_rect(30,213,231,34),BC_MIX_MODE,modes,3,m->mode);
    struct nk_rect right = nk_rect(284,214,138,32);
    if (m->mode == MIX_WHEEL) options(v,right,BC_CHANNELS,channels,2,m->rgb);
    else if (m->mode == MIX_TONE) {
        board_button(v,nk_rect(265,214,32,32),BC_REBASE,0,BTN_LILAC,BI_SYNC,NULL);
        options(v,nk_rect(304,214,118,32),BC_RANGE,ranges,2,m->full);
    }
    else {
        original(v,nk_rect(278,216,30,28));
        board_button(v,nk_rect(318,214,104,32),BC_REBASE,0,BTN_LILAC,BI_NONE,"rebase");
    }
}

static void light_control(BoardView *v, YokiPetLab point) {
    BoardMixer *m = &v->b->mixer;
    float low, high;
    yokipet_board_light_bounds(m,&low,&high);
    YokiPetUIPalette p = v->p;
    board_text(v,nk_rect(30,456,58,34),yokipet_board_word(v->b,"lightness"),16,true,false,p.text);
    char text[12];
    struct nk_rect value = nk_rect(357,456,65,34);
    bool field = v->b->field == BC_LIGHT_VALUE;
    bool hover = board_hit(v,value,BC_LIGHT_VALUE,0);
    if (field) board_field_text(v->b,text,sizeof(text));
    else SDL_snprintf(text,sizeof(text),"%d%%",(int)lroundf(point.l*100));
    yokipet_ui_paint_panel(v->ctx,value,11,field && v->b->select_all ? p.selection : p.lavender_wash,
        field || hover ? p.border : p.lavender_wash);
    board_text(v,value,text,16,true,true,p.violet);
    const float x = 96, y = 473, width = 240;
    const int stops = 24;
    board_hit(v,nk_rect(x,y-17,width,34),BC_LIGHT,0);
    YokiPetLab ramp = m->tone.intent;
    struct nk_color last = p.surface;
    for (int i = 0; i <= stops; ++i) {
        ramp.l = low+(high-low)*i/stops;
        struct nk_color c = board_rgb(yokipet_lab_rgb(ramp));
        if (i == 0 || i == stops)
            nk_fill_circle(v->canvas,nk_rect(x+width*i/stops-6,y-6,12,12),c);
        if (i) nk_fill_rect_multi_color(v->canvas,
            nk_rect(x+width*(i-1)/stops,y-6,width/stops,12),last,c,c,last);
        last = c;
    }
    float t = SDL_clamp((point.l-low)/(high-low),0.f,1.f);
    marker(v,x+width*t,y,board_rgb(yokipet_lab_rgb(point)));
}

static void tones(BoardView *v) {
    YokiPetColorBoard *b = v->b;
    BoardMixer *m = &b->mixer;
    YokiPetUIPalette p = v->p;
    bool dragging = b->down.action == BC_LIGHT || b->down.action == BC_TONE_FIELD;
    YokiPetLab point = dragging ? m->preview : m->tone.point;
    struct nk_rect area = nk_rect(30,259,250,184);
    yokipet_ui_paint_rounded_surface(v->ctx,area,14,p.hover);
    if (m->texture) {
        board_texture(v,area,m->texture);
        board_hit(v,area,BC_TONE_FIELD,0);
        const YokiPetToneField *f = &m->field;
        float x = (point.a-f->left)/f->width, y = (f->top-point.b)/f->height;
        if (fabsf(point.l-f->center.l) < .001f && x>=0 && x<=1 && y>=0 && y<=1)
            marker(v,area.x+x*area.w,area.y+y*area.h,board_rgb(yokipet_lab_rgb(point)));
    }

    board_text(v,nk_rect(294,254,60,25),yokipet_board_word(b,"original"),15,false,true,p.muted);
    board_text(v,nk_rect(362,254,60,25),yokipet_board_word(b,"current"),15,false,true,p.muted);
    original(v,nk_rect(294,283,60,36));
    board_swatch(v,nk_rect(362,283,60,36),v->has_preview ? v->preview_rgb : b->book.foreground,false,false);
    for (int i = 0; i < YOKIPET_NEAR_COLORS; ++i) {
        struct nk_rect r = nk_rect(294.f+(i%3)*45,332.f+(i/3)*38,38,31);
        bool hover = board_hit(v,r,BC_NEAR,i);
        bool selected = !dragging && i == m->tone.anchor.picked && m->nearby[i] == b->book.foreground;
        board_swatch(v,r,m->nearby[i],selected,hover);
    }
    board_button(v,nk_rect(294,411,128,32),BC_STORE,-1,BTN_ROSE,BI_PLUS,"saveCard");
    light_control(v,dragging ? point : yokipet_board_focused_point(m));
}

static void harmonies(BoardView *v) {
    BoardMixer *m = &v->b->mixer;
    for (int i = 0; i < YOKIPET_HARMONIES; ++i) {
        float y = 260.f+48*i;
        const char *name = yokipet_board_word(v->b,yokipet_board_scheme_key(i));
        board_text(v,nk_rect(31,y,80,36),name,16,true,false,v->p.text);
        for (int j = 0; j < YOKIPET_HARMONY_COLORS; ++j) {
            struct nk_rect r = nk_rect(119.f+j*52,y,44,36);
            int index = i*YOKIPET_HARMONY_COLORS+j;
            bool hover = board_hit(v,r,BC_HARMONY,index);
            board_swatch(v,r,m->schemes[i][j],m->harmony.picked == index,hover);
        }
        board_button(v,nk_rect(386,y,36,36),BC_STORE,i,BTN_ROSE,BI_PLUS,NULL);
    }
}

void board_mixer(BoardView *v) {
    board_panel(v,nk_rect(16,201,420,305));
    toolbar(v);
    switch (v->b->mixer.mode) {
    case MIX_WHEEL: wheel(v); break;
    case MIX_TONE: tones(v); break;
    case MIX_HARMONY: harmonies(v); break;
    }
    board_cards_view(v,true);
}
