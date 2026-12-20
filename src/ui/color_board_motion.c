#include "color_board_internal.h"
#include "ui_animation.h"
#include <math.h>

/* Slots are logical coordinates. Scaled rendering and pointer input use the
   same grid, including the wider swatches produced by image extraction. */
BoardGrid yokipet_board_grid_layout(BoardTab tab, int count) {
    if (tab == BOARD_MIX) {
        if (count <= 10) return (BoardGrid){SDL_max(5,count),1,566,42,7};
        return (BoardGrid){(SDL_min(count,BOARD_PAGE)+1)/2,2,562,50,6};
    }
    if (tab == BOARD_PAD) return (BoardGrid){10,1,580,32,7};
    if (tab == BOARD_IMAGE && count > 0 && count <= 20) {
        int rows = count <= 4 ? 1 : 2;
        return (BoardGrid){(count+rows-1)/rows,rows,499,110,7};
    }
    return (BoardGrid){10,3,tab == BOARD_CARDS ? 254.f : 499.f,110,7};
}

static float column_gap(BoardGrid grid) {
    return grid.columns > 10 ? 6.f : 8.f;
}

struct nk_rect yokipet_board_slot(BoardGrid grid, int index) {
    float gap = column_gap(grid);
    float pitch = (392.f + gap) / grid.columns;
    float line = (grid.height + grid.gap) / grid.rows;
    int col = index % grid.columns, row = index / grid.columns;
    float x = roundf(col*pitch), y = roundf(row*line);
    return nk_rect(30+x,grid.top+y,roundf((col+1)*pitch)-x-gap,
        roundf((row+1)*line)-y-grid.gap);
}

static YokiPetSwatches *sorted_card(YokiPetColorBoard *b) {
    return b->sort.action == BC_SWATCH ? &b->variants[b->variant] : &b->book.cards[b->book.active];
}

static float progress(uint64_t now, uint64_t start, int duration) {
    return now <= start ? 0.f : fminf(1.f, (float)(now-start) / duration);
}

/* Keep the logical destination up to date, including under fast wheel input.
   Reversing a turn starts from the current position rather than the endpoint. */
void yokipet_board_turn(YokiPetColorBoard *b, BoardAction kind, int destination, int direction) {
    int old, page = b->page;
    switch (kind) {
    case BC_PAGE:
        old = b->page;
        b->page = destination = SDL_clamp(destination,0,
            (b->book.cards[b->book.active].count-1) / BOARD_PAGE);
        break;
    case BC_LIST_PAGE:
        old = b->list_page;
        b->list_page = destination = SDL_clamp(destination,0,b->book.count / BOARD_LIST_ROWS);
        break;
    case BC_CARD:
        old = b->book.active;
        b->book.active = destination;
        break;
    case BC_MIX_MODE:
        old = b->mixer.mode;
        b->mixer.mode = (BoardMixMode)destination;
        break;
    case BC_VARIANT:
        old = b->variant;
        b->variant = destination;
        break;
    case BC_TAB:
        old = b->tab;
        b->tab = (BoardTab)destination;
        break;
    default: return;
    }
    if (old == destination) return;
    float start = (float)(old - destination);
    bool circular = kind == BC_CARD && direction != 0;
    if (!direction) direction = destination > old ? 1 : -1;
    if (circular) {
        /* The arrows loop through the book. Repeated turns start at the
           visible fraction of a card, including across the last/first seam. */
        start = (float)-direction;
        if (b->turn.kind == kind && b->turn.circular) {
            start += b->turn.offset;
            old = b->turn.old_card;
            page = b->turn.old_page;
        }
    } else if (kind == BC_CARD || kind == BC_VARIANT) {
        start = (float)-direction;
        if (b->turn.kind == kind && destination == b->turn.old_card) {
            direction = -b->turn.direction;
            start = b->turn.offset - direction;
        }
    } else if (b->turn.kind == kind) start += b->turn.offset;
    b->turn = (BoardTurn){0};
    if (yokipet_ui_motion_enabled() && fabsf(start) > .001f) {
        b->turn.kind = kind;
        b->turn.since = SDL_GetTicks();
        b->turn.start = b->turn.offset = start;
        b->turn.old_page = page;
        b->turn.old_card = old;
        b->turn.direction = direction;
        b->turn.circular = circular;
    }
    b->dirty = true;
}

void yokipet_board_motion_stop(YokiPetColorBoard *b) {
    if (b->sort.phase == SORT_DRAG && b->sort.action == BC_COLOR)
        b->page = b->sort.page;
    if (b->sort.phase == SORT_HOLD || b->sort.phase == SORT_DRAG) b->down.action = BC_NONE;
    b->sort = (BoardSort){0};
    b->turn.kind = BC_NONE;
    b->dirty = true;
}

void yokipet_board_sort_press(YokiPetColorBoard *b) {
    BoardAction action = b->down.action;
    if (action != BC_COLOR && action != BC_SWATCH) return;
    b->sort = (BoardSort){.action=action,.from=b->down.index,.to=b->down.index,
        .page=action == BC_COLOR ? b->page : 0,.hold_x=b->mx,.hold_y=b->my,.since=SDL_GetTicks()};
    YokiPetSwatches *card = sorted_card(b);
    if (card->count > 1 && b->sort.from >= 0 && b->sort.from < card->count)
        b->sort.phase = SORT_HOLD;
}

static int grid_page(const YokiPetColorBoard *b) {
    return b->sort.action == BC_SWATCH ? 0 : b->page;
}

static void locate(YokiPetColorBoard *b, uint64_t now) {
    BoardSort *s = &b->sort;
    int count = sorted_card(b)->count;
    BoardGrid grid = yokipet_board_grid_layout(b->tab,count);
    s->inside = b->mx >= 23 && b->mx < BOARD_WIDTH-23 &&
        b->my >= grid.top-7 && b->my <= grid.top+grid.height+7;
    int edge = 0;
    /* A stationary hold at the very edge must never turn a page. */
    if (!s->moved && (grid_page(b) != s->page || hypotf(b->mx-s->hold_x,b->my-s->hold_y) > 4.f))
        s->moved = true;
    if (s->inside && s->moved) {
        int start = grid_page(b)*BOARD_PAGE;
        /* Gaps between cells belong to the nearest slot. Blank cells on the
           last page all mean "append", without padding the actual card. */
        float gap = column_gap(grid);
        int col = SDL_clamp((int)((b->mx-30+gap*.5f)*grid.columns/(392+gap)),0,grid.columns-1);
        int row = SDL_clamp((int)((b->my-grid.top+grid.gap*.5f)*grid.rows/(grid.height+grid.gap)),
            0,grid.rows-1);
        s->to = SDL_min(start+row*grid.columns+col,count-1);
        if (b->mx < 34 && start > 0) edge = -1;
        if (b->mx > BOARD_WIDTH-34 && start+BOARD_PAGE < count) edge = 1;
    }
    if (edge != s->edge) {
        s->edge = edge;
        s->edge_since = now;
    }
    float lift = yokipet_ui_ease(YOKIPET_UI_EASE_SPRING,s->progress);
    float w = b->down.rect.w + (40.f-b->down.rect.w)*lift;
    float h = b->down.rect.h + (40.f-b->down.rect.h)*lift;
    float x = b->mx + (b->down.rect.x+b->down.rect.w*.5f-s->hold_x)*(1-lift);
    float y = b->my + (b->down.rect.y+b->down.rect.h*.5f-s->hold_y)*(1-lift) - 23*lift;
    s->floating = nk_rect(x-w*.5f,y-h*.5f,w,h);
}

void yokipet_board_sort_scroll(YokiPetColorBoard *b, int step) {
    if (b->sort.phase != SORT_DRAG || b->sort.action != BC_COLOR) return;
    yokipet_board_turn(b,BC_PAGE,b->page+step,step);
    locate(b,SDL_GetTicks());
    b->sort.edge_since = SDL_GetTicks();
}

/* Return the inserted position of an original slot. Moving is a single
   stable insertion, never a series of swaps keyed by a possibly repeated RGB. */
int yokipet_board_insert_index(int from, int to, int i) {
    if (i == from) return to;
    if (i > from && i <= to) return i-1;
    if (i < from && i >= to) return i+1;
    return i;
}

bool yokipet_board_move_slot(YokiPetColorBoard *b, YokiPetSwatches *card, int from, int to) {
    int slot = yokipet_board_foreground_slot(b,card);
    if (!yokipet_palette_move(card,from,to)) return false;
    if (slot >= 0)
        b->choice = (BoardChoice){card,yokipet_board_insert_index(from,to,slot)};
    return true;
}

static void finish(YokiPetColorBoard *b, uint64_t now) {
    BoardSort *s = &b->sort;
    if (!s->inside) {
        s->to = s->from;
        if (s->action == BC_COLOR) yokipet_board_turn(b,BC_PAGE,s->page,0);
    } else {
        if (s->to != s->from) {
            if (!yokipet_board_move_slot(b,sorted_card(b),s->from,s->to)) s->to = s->from;
            else if (s->action == BC_COLOR) yokipet_board_dirty(b,false);
        }
        if (s->action == BC_COLOR && b->editing) b->selected = s->to;
    }
    s->edge = 0;
    s->phase = yokipet_ui_motion_enabled() ? SORT_DROP : SORT_IDLE;
    s->release = s->floating;
    s->progress = 0;
    s->since = s->last = now;
    /* Let the destination enter the viewport before the tile lands. */
    if (b->turn.kind == BC_PAGE) {
        uint64_t landing = b->turn.since + BOARD_TURN_MS;
        if (landing > now+BOARD_DROP_MS) s->since = landing-BOARD_DROP_MS;
    }
    b->dirty = true;
}

bool yokipet_board_sort_pointer(YokiPetColorBoard *b, bool release) {
    BoardSort *s = &b->sort;
    if (s->phase != SORT_HOLD && s->phase != SORT_DRAG) return false;
    uint64_t now = SDL_GetTicks();
    if (s->phase == SORT_HOLD) {
        /* A click remains a click. Don't arm after a stray drag has already
           moved far away, even if the pointer stays there for a long time. */
        if (now - s->since < BOARD_HOLD_MS) {
            if (release || hypotf(b->mx-s->hold_x,b->my-s->hold_y) > 10.f)
                s->phase = SORT_IDLE;
            return false;
        }
        yokipet_board_motion_tick(b,now);
    }
    locate(b,now);
    if (release) finish(b,now);
    return true;
}

void yokipet_board_motion_tick(YokiPetColorBoard *b, uint64_t now) {
    BoardTurn *turn = &b->turn;
    BoardSort *s = &b->sort;
    if (!turn->kind && s->phase == SORT_IDLE) return;
    bool motion = yokipet_ui_motion_enabled();
    if (turn->kind) {
        float t = motion ? progress(now,turn->since,BOARD_TURN_MS) : 1.f;
        turn->offset = turn->start * (1.f-yokipet_ui_ease(YOKIPET_UI_EASE_STANDARD,t));
        if (t >= 1) turn->kind = BC_NONE;
        b->dirty = true;
    }
    if (s->phase == SORT_IDLE) return;
    if (s->phase == SORT_HOLD) {
        s->progress = progress(now,s->since,BOARD_HOLD_MS);
        b->dirty = true;
        if (s->progress < 1.f) return;
        s->phase = SORT_DRAG;
        s->since += BOARD_HOLD_MS;
        s->last = now;
        b->turn.kind = BC_NONE;
    }
    float dt = now >= s->last ? (float)(now-s->last) : 0.f;
    s->last = now;
    if (s->phase == SORT_DRAG) {
        float lift = motion ? progress(now,s->since,185) : 1.f;
        if (s->progress != lift || s->edge) b->dirty = true;
        s->progress = lift;
        locate(b,now);
        if (s->edge && now >= s->edge_since + BOARD_EDGE_MS) {
            yokipet_board_sort_scroll(b,s->edge);
            s->edge_since = now;
        }
    } else {
        s->progress = motion ? progress(now,s->since,BOARD_DROP_MS) : 1.f;
        b->dirty = true;
        if (s->progress >= 1.f) {
            s->phase = SORT_IDLE;
            return;
        }
        int index = s->to % BOARD_PAGE;
        BoardGrid grid = yokipet_board_grid_layout(b->tab,sorted_card(b)->count);
        struct nk_rect target = yokipet_board_slot(grid,index);
        float t = yokipet_ui_ease(YOKIPET_UI_EASE_OUT_CUBIC,s->progress);
        struct nk_rect a = s->release;
        s->floating = nk_rect(a.x+(target.x-a.x)*t,a.y+(target.y-a.y)*t,
            a.w+(target.w-a.w)*t,a.h+(target.h-a.h)*t);
    }
    /* Approach each new slot continuously, even when direction changes.
       The book itself remains untouched until a drop inside the grid. */
    float step = motion ? 1.f-expf(-dt/34.f) : 1.f;
    int count = sorted_card(b)->count;
    for (int i=0; i<count; ++i) {
        if (i == s->from) continue;
        float end = (float)(yokipet_board_insert_index(s->from,s->to,i)-i);
        if (s->shift[i] == end) continue;
        s->shift[i] += (end-s->shift[i])*step;
        if (fabsf(end-s->shift[i]) < .004f) s->shift[i] = end;
        b->dirty = true;
    }
}
