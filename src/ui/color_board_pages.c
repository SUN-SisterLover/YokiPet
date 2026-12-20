#include "color_board_view.h"
#include <math.h>

static const char *card_title(YokiPetColorBoard *b, int index) {
    return index ? b->book.cards[index].name : yokipet_board_word(b,"favorites");
}

static void page_button(BoardView *v, float x, float y, BoardAction action, int page, int pages) {
    char count[20];
    SDL_snprintf(count,sizeof(count),"%d / %d",page+1,pages);
    board_button(v,nk_rect(x,y,27,30),action,-1,page ? BTN_QUIET : BTN_DISABLED,BI_LEFT,NULL);
    board_text(v,nk_rect(x+27,y,42,30),count,15,false,true,v->p.muted);
    board_button(v,nk_rect(x+69,y,27,30),action,1,page+1 < pages ? BTN_QUIET : BTN_DISABLED,BI_RIGHT,NULL);
}

static void library_page(BoardView *v, int page, float dx) {
    YokiPetColorBoard *b = v->b;
    YokiPetUIPalette p = v->p;
    for (int i = 0; i < BOARD_LIST_ROWS; ++i) {
        int id = page * BOARD_LIST_ROWS + i;
        if (id > b->book.count) break;
        const YokiPetSwatches *card = &b->book.cards[id];
        struct nk_rect row = nk_rect(28,444 + i * 42.f,396,39);
        bool hover = page == b->list_page && board_hit(v,row,BC_CARD,id) && !b->turn.kind;
        row.x += dx;
        bool active = b->book.active == id;
        if (active || hover)
            yokipet_ui_paint_rounded_surface(v->ctx,row,12,active ? p.hover_pink : p.hover);
        if (!id) board_icon(v,BI_LIKED,49+dx,row.y+20,17,p.accent);
        else if (active) board_icon(v,BI_CHECK,49+dx,row.y+20,17,p.accent);
        else yokipet_ui_paint_rounded_surface(v->ctx,nk_rect(45+dx,row.y+16,8,8),4,p.lavender);
        board_name(v,nk_rect(67+dx,row.y,169,39),card_title(b,id),active ? p.accent : p.text);
        for (int j = 0; j < 6 && j < card->count; ++j) {
            int index = card->count > 6 ? j * (card->count-1) / 5 : j;
            yokipet_ui_paint_rounded_surface(v->ctx,nk_rect(247.f+dx+j*21,row.y+10,18,19),5,
                board_rgb(card->colors[index]));
        }
        char count[12];
        SDL_snprintf(count,sizeof(count),"%d",card->count);
        board_text(v,nk_rect(378+dx,row.y,37,39),count,16,false,true,active ? p.accent : p.muted);
    }
}

static void library(BoardView *v) {
    YokiPetColorBoard *b = v->b;
    YokiPetUIPalette p = v->p;
    board_panel(v,nk_rect(16,393,420,231));
    board_text(v,nk_rect(32,404,148,32),yokipet_board_word(b,"library"),18,true,false,p.text);
    if (b->book.count >= BOARD_LIST_ROWS)
        page_button(v,191,405,BC_LIST_PAGE,b->list_page,b->book.count/BOARD_LIST_ROWS+1);
    board_button(v,nk_rect(297,404,125,32),BC_NEW,0,BTN_LILAC,BI_PLUS,"new");
    float pos = b->list_page + (b->turn.kind == BC_LIST_PAGE ? b->turn.offset : 0.f);
    int a = (int)floorf(pos), z = (int)ceilf(pos);
    float dx = roundf((a-pos)*402);
    struct nk_rect saved = v->canvas->clip;
    if (!v->sliding) nk_push_scissor(v->canvas,nk_rect(27,443,398,167));
    library_page(v,a,dx);
    if (a != z) library_page(v,z,dx+402);
    if (!v->sliding) nk_push_scissor(v->canvas,saved);
}

static void editor(BoardView *v) {
    YokiPetColorBoard *b = v->b;
    YokiPetUIPalette p = v->p;
    YokiPetSwatches *card = &b->book.cards[b->book.active];
    board_panel(v,nk_rect(16,393,420,231));
    bool chosen = b->selected >= 0 && b->selected < card->count;
    float y = b->book.active ? 417.f : 458.f;
    if (chosen) {
        uint32_t color = card->colors[b->selected];
        char text[20];
        SDL_snprintf(text,sizeof(text),"#%06X",(unsigned)color);
        yokipet_ui_paint_panel(v->ctx,nk_rect(32,y,37,37),10,board_rgb(color),p.border_subtle);
        board_text(v,nk_rect(79,y,116,37),text,19,true,false,p.text);
        board_button(v,nk_rect(197,y,40,37),BC_MOVE,-1,b->selected ? BTN_OUTLINE : BTN_DISABLED,BI_LEFT,NULL);
        board_button(v,nk_rect(243,y,40,37),BC_MOVE,1,
            b->selected+1 < card->count ? BTN_OUTLINE : BTN_DISABLED,BI_RIGHT,NULL);
        board_button(v,nk_rect(294,y,127,37),BC_REMOVE,0,BTN_DANGER,BI_TRASH,"remove");
    }
    board_button(v,nk_rect(32,y+(chosen ? 60 : 30),389,42),BC_REPLACE,0,chosen ? BTN_ROSE : BTN_DISABLED,BI_SWAP,"replace");
    if (b->book.active) {
        nk_stroke_line(v->canvas,32,539,420,539,1,p.border_subtle);
        board_button(v,nk_rect(32,560,187,39),BC_RENAME,0,BTN_OUTLINE,BI_EDIT,"rename");
        board_button(v,nk_rect(231,560,190,39),BC_DELETE,0,BTN_DANGER,BI_TRASH,"deleteCard");
    }
}

void board_cards_view(BoardView *v, bool compact) {
    YokiPetColorBoard *b = v->b;
    YokiPetSwatches *card = &b->book.cards[b->book.active];
    YokiPetUIPalette p = v->p;
    float y = compact ? 517.f : 201.f;
    board_panel(v,nk_rect(16,y,420,compact ? 107.f : 181.f));
    if (compact) y -= 3;
    int pages = SDL_max(1,(card->count+BOARD_PAGE-1)/BOARD_PAGE);
    if (compact) {
        board_button(v,nk_rect(26,y+10,28,32),BC_PREVIOUS,0,BTN_QUIET,BI_LEFT,NULL);
        board_button(v,nk_rect(54,y+10,28,32),BC_NEXT,0,BTN_QUIET,BI_RIGHT,NULL);
        struct nk_rect r = nk_rect(88,y+10,pages > 1 ? 109.f : 208.f,32);
        bool hover = board_hit(v,r,BC_TAB,BOARD_CARDS);
        board_name(v,r,card_title(b,b->book.active),hover ? p.accent : p.text);
    } else {
        board_name(v,nk_rect(31,y+10,pages > 1 ? 93.f : 176.f,32),card_title(b,b->book.active),p.text);
        board_button(v,nk_rect(224,y+10,83,32),BC_EDIT,0,b->editing ? BTN_LILAC : BTN_OUTLINE,
            b->editing ? BI_CHECK : BI_EDIT,b->editing ? "done" : "edit");
    }
    if (pages > 1) page_button(v,compact ? 207.f : 122.f,y+11,BC_PAGE,b->page,pages);
    board_button(v,nk_rect(316,y+10,106,32),BC_APPEND,0,BTN_ROSE,BI_PLUS,"add");
    board_grid(v,card,compact ? BOARD_MIX : BOARD_CARDS);
    if (!compact) {
        if (b->editing) editor(v);
        else library(v);
    }
}

static void paper(BoardView *v) {
    YokiPetColorBoard *b = v->b;
    struct nk_rect r = nk_rect(30,257,392,224);
    nk_fill_rect(v->canvas,board_inset(r,-1),0,v->p.border_subtle);
    nk_fill_rect(v->canvas,r,0,nk_rgb(255,255,255));
    board_texture(v,r,b->pad_texture);
    if (board_hit(v,r,BC_PAPER,0)) {
        float d = b->pad.tool == BC_PICK ? 9 : b->pad.diameter;
        struct nk_rect cursor = nk_rect(b->mx-d*.5f,b->my-d*.5f,d,d);
        nk_push_scissor(v->canvas,r);
        nk_stroke_circle(v->canvas,cursor,2.5f,nk_rgba(255,255,255,215));
        nk_stroke_circle(v->canvas,cursor,1,nk_rgba(50,43,55,205));
        nk_push_scissor(v->canvas,nk_rect(0,0,BOARD_WIDTH,BOARD_HEIGHT));
    }
}

void board_pad_view(BoardView *v) {
    YokiPetColorBoard *b = v->b;
    BoardPad *pad = &b->pad;
    YokiPetUIPalette p = v->p;
    board_panel(v,nk_rect(16,201,420,334));
    const BoardAction actions[] = {BC_BRUSH,BC_ERASER,BC_PICK};
    const BoardIcon icons[] = {BI_BRUSH,BI_ERASE,BI_SAMPLE};
    const char *keys[] = {"brush","eraser","pick"};
    for (int i = 0; i < 3; ++i)
        board_button(v,nk_rect(29.f+98*i,213,94,33),actions[i],0,pad->tool == actions[i] ?
            BTN_LILAC : BTN_QUIET,icons[i],keys[i]);
    board_button(v,nk_rect(335,213,39,33),BC_UNDO,0,pad->depth ? BTN_OUTLINE : BTN_DISABLED,BI_UNDO,NULL);
    board_button(v,nk_rect(382,213,39,33),BC_CLEAR,0,BTN_OUTLINE,BI_TRASH,NULL);
    paper(v);
    board_text(v,nk_rect(31,490,71,34),yokipet_board_word(b,"size"),16,true,false,p.text);
    board_hit(v,nk_rect(109,492,242,30),BC_SIZE,0);
    float w = (pad->diameter-2) * (242.f/62);
    yokipet_ui_paint_rounded_surface(v->ctx,nk_rect(105,503,250,8),4,p.lavender_wash);
    yokipet_ui_paint_rounded_surface(v->ctx,nk_rect(105,503,w+6,8),4,p.lavender);
    yokipet_ui_paint_panel(v->ctx,nk_rect(100+w,498,18,18),9,p.surface,p.violet);
    char px[20];
    SDL_snprintf(px,sizeof(px),"%d px",(int)pad->diameter);
    board_text(v,nk_rect(366,490,56,34),px,16,false,true,p.muted);
    board_panel(v,nk_rect(16,545,420,79));
    board_text(v,nk_rect(31,550,391,24),yokipet_board_word(b,"recent"),16,true,false,p.text);
    board_grid(v,&b->book.recent,BOARD_PAD);
    for (int i = b->book.recent.count; i < YOKIPET_PALETTE_RECENT; ++i)
        yokipet_ui_paint_rounded_surface(v->ctx,nk_rect(30+40.f*i,580,32,32),8,p.hover);
}

static void show_picture(BoardView *v, struct nk_rect box) {
    YokiPetColorBoard *b = v->b;
    if (!b->image.pixels || b->job) {
        bool over = !b->job && board_hit(v,box,BC_OPEN,0);
        yokipet_ui_paint_rounded_surface(v->ctx,box,14,over ? v->p.hover_pink : v->p.hover);
        yokipet_ui_paint_dashed_rounded(v->ctx,box,14,1.5f,7,5,over ? v->p.accent : v->p.lavender);
        float mid = box.y + box.h*.5f;
        board_icon(v,BI_IMAGE,box.x+box.w*.5f,mid-20,36,v->p.violet);
        board_text(v,nk_rect(box.x+10,mid+7,box.w-20,32),
            yokipet_board_word(b,b->job ? "analyzing" : "drop"),19,true,true,v->p.text);
        return;
    }
    float factor = fminf(box.w / b->image.width,box.h / b->image.height);
    float w = fmaxf(1,roundf(b->image.width*factor)), h = fmaxf(1,roundf(b->image.height*factor));
    struct nk_rect r = nk_rect(roundf(box.x+(box.w-w)*.5f),roundf(box.y+(box.h-h)*.5f),w,h);
    yokipet_ui_paint_rounded_surface(v->ctx,box,14,v->p.hover);
    nk_fill_rect(v->canvas,r,0,nk_rgb(250,250,250));
    board_texture(v,r,b->image_texture);
    if (board_hit(v,r,BC_PICTURE,0)) {
        nk_stroke_circle(v->canvas,nk_rect(b->mx-6,b->my-6,12,12),3,nk_rgb(255,255,255));
        nk_stroke_circle(v->canvas,nk_rect(b->mx-6,b->my-6,12,12),1,nk_rgb(45,40,41));
    }
}

void board_image_view(BoardView *v) {
    YokiPetColorBoard *b = v->b;
    YokiPetUIPalette p = v->p;
    board_panel(v,nk_rect(16,201,420,234));
    show_picture(v,nk_rect(30,214,392,164));
    YokiPetButtonStyle source = b->job || b->browsing ? BTN_DISABLED : BTN_LILAC;
    board_button(v,nk_rect(30,389,80,33),BC_OPEN,0,source,BI_IMAGE,b->image.pixels ? "change" : "open");
    board_button(v,nk_rect(116,389,80,33),BC_SNIP,0,source,BI_SNIP,"snip");
    board_text(v,nk_rect(202,389,43,33),yokipet_board_word(b,"max"),16,false,true,p.muted);
    for (int i = 0; i < BOARD_VARIANTS; ++i) {
        struct nk_rect r = nk_rect(247.f+i*45,389,40,33);
        bool active = b->variant == i;
        bool over = board_hit(v,r,BC_VARIANT,i);
        if (active || over) yokipet_ui_paint_rounded_surface(v->ctx,r,12,active ? p.selection : p.hover);
        char n[6];
        SDL_snprintf(n,sizeof(n),"%d",yokipet_board_limits[i]);
        board_text(v,r,n,17,true,true,active ? p.accent : p.muted);
    }
    board_panel(v,nk_rect(16,446,420,178));
    YokiPetSwatches *card = &b->variants[b->variant];
    bool ready = card->count && !b->job;
    char title[128];
    if (ready) SDL_snprintf(title,sizeof(title),"%s  ·  %d",yokipet_board_word(b,"temp"),card->count);
    else SDL_strlcpy(title,yokipet_board_word(b,"temp"),sizeof(title));
    board_text(v,nk_rect(31,457,222,32),title,18,true,false,p.text);
    board_button(v,nk_rect(257,456,165,33),BC_SAVE,0,ready ? BTN_ROSE : BTN_DISABLED,BI_PLUS,"saveCard");
    board_grid(v,card,BOARD_IMAGE);
}
