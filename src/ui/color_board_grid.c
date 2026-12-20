#include "color_board_view.h"
#include "ui_animation.h"
#include <math.h>

static int checked_slot(const YokiPetColorBoard *b, const YokiPetSwatches *card, BoardAction action) {
    if (action == BC_COLOR) {
        if (card != &b->book.cards[b->book.active]) return -1;
        if (b->editing) return b->selected;
    }
    if (action == BC_SWATCH && card != &b->variants[b->variant]) return -1;
    return yokipet_board_foreground_slot(b,card);
}

static void checkmark(BoardView *v, struct nk_rect r, struct nk_color c) {
    struct nk_color ink = (c.r*3+c.g*6+c.b > 1540) ? nk_rgb(55,46,53) : nk_rgb(255,255,255);
    board_icon(v,BI_CHECK,r.x+r.w*.5f,r.y+r.h*.5f,16,ink);
}

void board_swatch(BoardView *v, struct nk_rect r, uint32_t rgb, bool active, bool hover) {
    if (r.x + r.w < 26 || r.x >= BOARD_WIDTH-26) return;
    struct nk_color c = board_rgb(rgb);
    if (active || hover) {
        yokipet_ui_paint_rounded_surface(v->ctx,board_inset(r,-3),11,active ? v->p.text : v->p.lavender);
        yokipet_ui_paint_rounded_surface(v->ctx,board_inset(r,-1),9,v->p.surface);
    }
    if (c.r > 243 && c.g > 243 && c.b > 243 && !v->b->dark)
        yokipet_ui_paint_panel(v->ctx,r,8,c,v->p.border_subtle);
    else yokipet_ui_paint_rounded_surface(v->ctx,r,8,c);
    if (active) checkmark(v,r,c);
}

/* Use native floating point vertices for a smooth ring, even at 150% DPI. */
static void ring_arc(void *buffer, short x, short y, unsigned short w, unsigned short h, nk_handle data) {
    struct nk_draw_list *list = buffer;
    struct nk_vec2 center = nk_vec2(x+w*.5f,y+h*.5f);
    float start = -.5f*BOARD_PI, end = start + 2.f*BOARD_PI*data.id/1000.f;
    struct nk_color ink = nk_rgb(174,65,123);
    nk_draw_list_path_arc_to(list,center,8,start,end,40);
    nk_draw_list_path_stroke(list,ink,NK_STROKE_OPEN,2.3f);
    nk_draw_list_fill_circle(list,nk_vec2(center.x,center.y-8),1.15f,ink,12);
    nk_draw_list_fill_circle(list,nk_vec2(center.x+8*cosf(end),center.y+8*sinf(end)),1.15f,ink,12);
}

static void hold_ring(BoardView *v, struct nk_rect r) {
    float amount = v->b->sort.progress;
    if (amount < .12f) return;
    float x = r.x+r.w*.5f, y = r.y+r.h*.5f;
    struct nk_rect disk = nk_rect(x-12,y-12,24,24);
    nk_fill_circle(v->canvas,disk,nk_rgba(255,255,255,228));
    nk_stroke_circle(v->canvas,nk_rect(x-8,y-8,16,16),2,nk_rgb(242,223,234));
    nk_push_custom(v->canvas,disk,ring_arc,nk_handle_id((int)roundf(1000*amount)));
}

static void vacancy(BoardView *v, struct nk_rect r) {
    yokipet_ui_paint_rounded_surface(v->ctx,r,9,v->p.hover_pink);
    yokipet_ui_paint_dashed_rounded(v->ctx,r,9,1.5f,4,3,v->p.accent);
}

/* At a line break a tile exits one edge and enters at the opposite edge
   instead of sweeping across all the intervening colors. */
static void shifting_grid(BoardView *v, const YokiPetSwatches *card, BoardGrid grid,
    int page, float dx, int checked) {
    YokiPetColorBoard *b = v->b;
    BoardSort *s = &b->sort;
    int start = page*BOARD_PAGE;
    if (s->to/BOARD_PAGE == page) {
        struct nk_rect r = yokipet_board_slot(grid,s->to-start);
        r.x += dx;
        vacancy(v,r);
    }
    for (int i=SDL_max(0,start-1); i<SDL_min(card->count,start+BOARD_PAGE+1); ++i) {
        if (i == s->from) continue;
        int target = s->phase == SORT_DROP ? yokipet_board_insert_index(s->from,s->to,i) : i;
        bool active = checked == target;
        float shift = s->shift[i];
        int next = i+(shift > 0)-(shift < 0);
        struct nk_rect a = yokipet_board_slot(grid,i%BOARD_PAGE);
        struct nk_rect z = yokipet_board_slot(grid,next%BOARD_PAGE);
        bool wrap = a.y != z.y || i/BOARD_PAGE != next/BOARD_PAGE;
        if (i/BOARD_PAGE == page) {
            a.x += dx + roundf(wrap ? shift*(a.w+8) : (z.x-a.x)*fabsf(shift));
            board_swatch(v,a,card->colors[target],active,false);
        }
        if (wrap && next/BOARD_PAGE == page) {
            z.x += dx + roundf((shift-(next-i))*(z.w+8));
            board_swatch(v,z,card->colors[target],active,false);
        }
    }
}

static void empty_card(BoardView *v, bool favorites, BoardGrid grid, float dx, bool current) {
    struct nk_rect empty = nk_rect(30,grid.top,392,grid.height);
    bool hover = current && board_hit(v,empty,BC_APPEND,1) && !v->b->turn.kind;
    empty.x += dx;
    yokipet_ui_paint_dashed_rounded(v->ctx,empty,12,1.5f,6,4,hover ? v->p.accent : v->p.border);
    bool compact = grid.height < 60;
    if (!compact) board_icon(v,favorites ? BI_HEART : BI_PLUS,226+dx,grid.top+35,23,v->p.accent);
    struct nk_rect label = compact ? board_inset(empty,4) : nk_rect(42+dx,grid.top+55,367,33);
    board_text(v,label,yokipet_board_word(v->b,favorites ? "emptyFavorites" : "emptyCard"),
        16,false,true,v->p.muted);
}

static void sheet(BoardView *v, const YokiPetSwatches *card, BoardAction action, int page,
    BoardTab tab, float dx, bool current) {
    BoardGrid grid = yokipet_board_grid_layout(tab,card->count);
    YokiPetColorBoard *b = v->b;
    BoardSort *s = &b->sort;
    if (!card->count && action == BC_COLOR) {
        empty_card(v,card == b->book.cards,grid,dx,current);
        return;
    }
    if (action == BC_SWATCH && (!card->count || b->job)) {
        int count = yokipet_board_limits[current ? b->variant : b->turn.old_card];
        for (int i = 0; i < count; ++i) {
            struct nk_rect r = yokipet_board_slot(yokipet_board_grid_layout(tab,count),i);
            r.x += dx;
            yokipet_ui_paint_rounded_surface(v->ctx,r,8,i%2 ? v->p.hover : v->p.lavender_wash);
        }
        return;
    }
    bool moving = s->action == action && (s->phase == SORT_DRAG || s->phase == SORT_DROP);
    int checked = checked_slot(b,card,action);
    int start = page*BOARD_PAGE;
    for (int j=0; j<BOARD_PAGE && start+j<card->count; ++j) {
        int i = start+j;
        struct nk_rect r = yokipet_board_slot(grid,j);
        bool hover = current && board_hit(v,r,action,i) && !b->turn.kind && !b->down.action;
        if (moving) continue;
        bool active = checked == i;
        r.x += dx;
        bool holding = s->phase == SORT_HOLD && s->action == action && s->from == i;
        if (holding && yokipet_ui_motion_enabled()) r = board_inset(r,roundf(s->progress*2));
        board_swatch(v,r,card->colors[i],active,hover);
        if (holding) hold_ring(v,r);
    }
    if (moving) shifting_grid(v,card,grid,page,dx,checked);
}

void board_grid(BoardView *v, const YokiPetSwatches *card, BoardTab tab) {
    BoardAction action = tab == BOARD_IMAGE ? BC_SWATCH : tab == BOARD_PAD ? BC_RECENT : BC_COLOR;
    BoardGrid grid = yokipet_board_grid_layout(tab,card->count);
    YokiPetColorBoard *b = v->b;
    BoardTurn *turn = &b->turn;
    int page = action == BC_COLOR ? b->page : 0;
    struct nk_rect saved = v->canvas->clip;
    if (!v->sliding) {
        /* Incoming and outgoing compact cards can have different row counts. */
        struct nk_rect clip = tab == BOARD_MIX ? nk_rect(26,558,400,58) :
            nk_rect(26,grid.top-4,400,grid.height+8);
        nk_push_scissor(v->canvas,clip);
    }
    if (action == BC_COLOR && turn->kind == BC_PAGE) {
        float pos = page+turn->offset;
        int a = (int)floorf(pos), z = (int)ceilf(pos);
        float dx = roundf((a-pos)*400.f);
        sheet(v,card,action,a,tab,dx,a == page);
        if (z != a) sheet(v,card,action,z,tab,dx+400,z == page);
    } else if (action == BC_COLOR && turn->kind == BC_CARD && turn->circular) {
        int count = b->book.count+1;
        float pos = b->book.active + turn->offset;
        int a = (int)floorf(pos), z = (int)ceilf(pos);
        for (int i=a; i<=z; ++i) {
            int index = ((i % count) + count) % count;
            bool current = i == b->book.active;
            int sheet_page = !current && index == turn->old_card ? turn->old_page : 0;
            sheet(v,&b->book.cards[index],action,sheet_page,tab,roundf((i-pos)*400),current);
        }
    } else if ((action == BC_COLOR && turn->kind == BC_CARD) ||
            (action == BC_SWATCH && turn->kind == BC_VARIANT)) {
        bool mix = action == BC_COLOR;
        const YokiPetSwatches *old = mix ? b->book.cards+turn->old_card : b->variants+turn->old_card;
        float dx = roundf(-turn->offset*400);
        sheet(v,old,action,mix ? turn->old_page : 0,tab,dx-turn->direction*400,false);
        sheet(v,card,action,page,tab,dx,true);
    } else sheet(v,card,action,page,tab,0,true);
    if (!v->sliding) nk_push_scissor(v->canvas,saved);
}

void board_floating_swatch(BoardView *v) {
    YokiPetColorBoard *b = v->b;
    BoardSort *s = &b->sort;
    if (s->phase != SORT_DRAG && s->phase != SORT_DROP) return;
    const YokiPetSwatches *card = s->action == BC_SWATCH ? &b->variants[b->variant] :
        &b->book.cards[b->book.active];
    int index = s->phase == SORT_DRAG ? s->from : s->to;
    if (index < 0 || index >= card->count) return;
    float lift = s->phase == SORT_DROP ? 1.f-s->progress : s->progress;
    struct nk_rect r = s->floating;
    r.x = roundf(r.x);
    r.y = roundf(r.y);
    r.w = roundf(r.w);
    r.h = roundf(r.h);
    if (s->edge) {
        float x = s->edge < 0 ? 18.f : 434.f;
        BoardGrid grid = yokipet_board_grid_layout(b->tab,card->count);
        yokipet_ui_paint_rounded_surface(v->ctx,nk_rect(x-2,grid.top,4,grid.height),2,v->p.lavender_wash);
        float h = s->last > s->edge_since ?
            grid.height*fminf(1.f,(float)(s->last-s->edge_since)/BOARD_EDGE_MS) : 0.f;
        if (h > 1) yokipet_ui_paint_rounded_surface(v->ctx,
            nk_rect(x-2,grid.top+grid.height-h,4,h),2,v->p.lavender);
    }
    if (v->p.effects && lift > .02f)
        yokipet_ui_paint_shadow(v->ctx,r,11,0,5,10,2,
            yokipet_ui_color_alpha(nk_rgba(67,34,64,92),lift));
    float border = roundf(3*lift);
    if (border > 0) yokipet_ui_paint_rounded_surface(v->ctx,board_inset(r,-border),
        8+2*lift+border,v->p.surface);
    struct nk_color rgb = board_rgb(card->colors[index]);
    if (!s->inside && s->phase == SORT_DRAG) rgb = yokipet_ui_color_alpha(rgb,.68f);
    yokipet_ui_paint_rounded_surface(v->ctx,r,8+2*lift,rgb);
    if (index == checked_slot(b,card,s->action)) checkmark(v,r,rgb);
}
