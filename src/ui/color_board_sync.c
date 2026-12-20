#include "color_board_view.h"
#include <string.h>

/* An incoming sample is deliberately not a normal swatch click. In
   particular, it must not send a command, change Recents or copy text. */
void yokipet_board_receive(YokiPetColorBoard *b) {
    if (!yokipet_sync_snapshot(b->sync,&b->link)) return;
    b->dirty = true;
    if (b->link.status != LINK_READY) return;
    YokiPetColorPair p = b->link.pair;
    if (p.foreground != b->book.foreground) {
        yokipet_board_record_color(b,p.foreground,false);
        b->mixer.tone.anchor.ready = b->mixer.harmony.ready = false;
    }
    if (b->link.target == COLOR_CSP) b->hsb = p.hsb;
    else if (p.foreground != b->book.foreground)
        b->hsb = yokipet_palette_hsb(p.foreground,b->hsb.h);
    if (p.foreground != b->book.foreground) {
        b->choice = (BoardChoice){0};
        b->copied_until = 0;
        b->book.foreground = p.foreground;
        yokipet_board_dirty(b,false);
    }
    if (p.has_background && b->book.background != p.background) {
        b->book.background = p.background;
        yokipet_board_dirty(b,false);
    }
}

void yokipet_board_send(YokiPetColorBoard *b, bool both) {
    if (!b->sync || b->link.status != LINK_READY) return;
    YokiPetColorPair pair = b->link.pair;
    pair.foreground = b->book.foreground;
    pair.hsb = b->hsb;
    pair.transparent = false;
    if (both) pair.background = b->book.background;
    yokipet_sync_send(b->sync,&b->link,&pair,both);
}

void yokipet_board_select_link(YokiPetColorBoard *b, YokiPetColorTarget mode) {
    if (mode < COLOR_OFF || mode > COLOR_CSP) return;
    if (b->link.mode == mode && (mode == COLOR_OFF || b->link.status == LINK_READY)) return;
    if (!b->preview && !b->sync && mode != COLOR_OFF) b->sync = yokipet_sync_create();
    if (b->sync) {
        yokipet_sync_select(b->sync,mode);
        yokipet_board_receive(b);
    } else {
        b->link = (YokiPetColorView){.mode=mode,.target=mode,
            .status=!mode ? LINK_OFF : b->preview ? LINK_WAITING : LINK_FAILED};
    }
    b->dirty = true;
}

static struct nk_color status_color(BoardView *v) {
    switch (v->b->link.status) {
    case LINK_READY: return v->b->dark ? nk_rgb(136,225,190) : nk_rgb(47,155,121);
    case LINK_BUSY: case LINK_WAITING: case LINK_CONNECTING: return nk_rgb(227,157,66);
    case LINK_LOST: case LINK_REJECTED: case LINK_FAILED: return v->p.danger;
    default: return v->p.violet;
    }
}

static const char *short_name(YokiPetColorTarget target) {
    return target == COLOR_CSP ? "CSP" : target == COLOR_PS ? "PS" : "";
}

void board_sync_button(BoardView *v) {
    YokiPetColorBoard *b = v->b;
    struct nk_rect r = nk_rect(144,10,72,34);
    if (!b->link.mode || b->link.target == COLOR_OFF) {
        board_button(v,r,BC_SYNC,0,b->link.mode ? BTN_LILAC : BTN_OUTLINE,BI_SYNC,"sync");
        return;
    }
    bool hover = board_hit(v,r,BC_SYNC,0);
    struct nk_color ink = yokipet_ui_button_face(v->ctx,r,v->p,BTN_LILAC,hover,1);
    nk_fill_circle(v->canvas,nk_rect(156,23,8,8),status_color(v));
    board_text(v,nk_rect(166,10,42,34),short_name(b->link.target),17,true,true,ink);
}

static const char *status_name(YokiPetColorBoard *b) {
    const char *key;
    switch (b->link.status) {
    case LINK_CONNECTING: key = "syncConnecting"; break;
    case LINK_READY: key = b->link.pair.transparent ? "syncTransparent" : "syncReady"; break;
    case LINK_BUSY: key = "syncBusy"; break;
    case LINK_NEEDS_QR: key = "syncUnpaired"; break;
    case LINK_REJECTED: key = "syncRejected"; break;
    case LINK_LOST: key = "syncLost"; break;
    case LINK_FAILED: key = "syncFailed"; break;
    default: key = "syncWaiting"; break;
    }
    return yokipet_board_word(b,key);
}

static void mode_row(BoardView *v, YokiPetColorTarget mode, float top) {
    YokiPetColorBoard *b = v->b;
    YokiPetUIPalette p = v->p;
    struct nk_rect r = nk_rect(51,top,350,50);
    bool selected = b->link.mode == mode;
    bool hover = board_hit(v,r,BC_LINK,(int)mode);
    if (selected || hover) yokipet_ui_paint_rounded_surface(v->ctx,r,13,
        selected ? p.hover_pink : p.lavender_wash);
    float mid = top+25;
    struct nk_color ink = selected ? p.accent : p.text;
    if (mode == COLOR_PS || mode == COLOR_CSP) {
        bool ps = mode == COLOR_PS;
        struct nk_color fill = ps ? nk_rgb(24,51,85) : nk_rgb(83,80,101);
        yokipet_ui_paint_rounded_surface(v->ctx,nk_rect(61,top+9,32,32),9,fill);
        board_text(v,nk_rect(61,top+9,32,32),ps ? "Ps" : "CSP",ps ? 18 : 13,true,true,
            ps ? nk_rgb(125,209,255) : nk_rgb(255,255,255));
    } else {
        yokipet_ui_paint_rounded_surface(v->ctx,nk_rect(61,top+9,32,32),9,p.lavender_wash);
        if (mode == COLOR_AUTO) board_icon(v,BI_SYNC,77,mid,21,p.violet);
        else {
            nk_stroke_circle(v->canvas,nk_rect(69,mid-8,16,16),1.65f,p.muted);
            nk_stroke_line(v->canvas,71,mid+6,83,mid-6,1.65f,p.muted);
        }
    }
    const char *title = mode == COLOR_PS ? "Photoshop" : mode == COLOR_CSP ? "CLIP STUDIO PAINT" :
        yokipet_board_word(b,mode == COLOR_AUTO ? "syncAuto" : "syncOff");
    board_text(v,nk_rect(104,top,mode == COLOR_CSP ? 155.f : 138.f,50),title,17,true,false,ink);
    if (!selected) return;
    if (mode) {
        char state[128];
        const char *app = mode == COLOR_AUTO ? short_name(b->link.target) : "";
        SDL_snprintf(state,sizeof(state),"%s%s%s",app,*app ? " · " : "",status_name(b));
        float left = mode == COLOR_CSP ? 264.f : 236.f;
        board_text(v,nk_rect(left,top,362-left,50),state,15,false,true,p.muted);
    }
    board_icon(v,BI_CHECK,379,mid,20,p.accent);
}

void board_sync_dialog(BoardView *v) {
    YokiPetColorBoard *b = v->b;
    YokiPetUIPalette p = v->p;
    bool pair = b->link.mode == COLOR_AUTO || b->link.mode == COLOR_CSP;
    board_panel(v,nk_rect(36,156,380,pair ? 352.f : 296.f));
    board_icon(v,BI_SYNC,71,191,24,p.violet);
    board_text(v,nk_rect(94,171,250,40),yokipet_board_word(b,"syncTitle"),22,true,false,p.text);
    board_button(v,nk_rect(365,173,34,34),BC_CANCEL,0,BTN_QUIET,BI_CLOSE,NULL);
    for (int i = COLOR_OFF; i <= COLOR_CSP; ++i)
        mode_row(v,(YokiPetColorTarget)i,219.f+55*i);
    if (pair) board_button(v,nk_rect(54,449,344,41),BC_QR,0,
        b->job || b->link.status == LINK_CONNECTING ? BTN_DISABLED : BTN_LILAC,BI_QR,
        b->link.paired ? "syncRePair" : "syncPair");
}
