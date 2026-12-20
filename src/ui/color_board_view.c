#include "color_board_view.h"
#include <SDL3/SDL_opengl.h>
#include <math.h>
#include <string.h>

void board_field_text(const YokiPetColorBoard *b, char *text, size_t size) {
    if (b->select_all) SDL_strlcpy(text, b->composition[0] ? b->composition : b->input, size);
    else SDL_snprintf(text, size, "%.*s%s|%s", (int)b->cursor, b->input,
        b->composition, b->input+b->cursor);
}

static void masthead(BoardView *v) {
    YokiPetColorBoard *b = v->b;
    YokiPetUIPalette p = v->p;
    if (b->modal || !(b->toast_until || b->save_failed || b->locked || b->pad.locked)) {
        board_icon(v, BI_PALETTE, 33, 27, 28, p.accent);
        board_text(v, nk_rect(56,8,BOARD_DRAG_WIDTH-60,38), yokipet_board_word(b,"title"), 23, true, false, p.text);
    }
#ifdef _WIN32
    board_sync_button(v);
#endif
    board_button(v, nk_rect(224,10,130,34), BC_SAMPLE, 0, BTN_LILAC, BI_SAMPLE, "screen");
    board_button(v, nk_rect(364,10,34,34), BC_PIN, 0, b->pinned ? BTN_ROSE : BTN_QUIET, BI_PIN, NULL);
    board_button(v, nk_rect(402,10,34,34), BC_CLOSE, 0, BTN_QUIET, BI_CLOSE, NULL);

    board_panel(v, nk_rect(16,55,420,82));
    uint32_t rgb = v->holding ? v->preview_rgb : b->book.foreground;
    struct nk_rect front = nk_rect(30,68,44,44), back = nk_rect(53,82,42,42);
    bool back_hover = board_hit(v, back, BC_SWAP, 0);
    bool front_hover = board_hit(v, front, BC_COPY, 1);
    yokipet_ui_paint_panel(v->ctx, back, 12, board_rgb(b->book.background),
        back_hover && !front_hover ? p.violet : p.border_subtle);
    yokipet_ui_paint_rounded_surface(v->ctx, board_inset(front,-2), 14, p.surface);
    yokipet_ui_paint_panel(v->ctx, front, 12, board_rgb(rgb),
        front_hover ? p.violet : p.border_subtle);
    board_icon(v, BI_SWAP, 85, 73, 14, p.muted);
    board_hit(v, nk_rect(76,62,22,20), BC_SWAP, 1);
    char text[80];
    bool field = b->field == BC_HEX;
    struct nk_rect hex = nk_rect(105,65,116,36);
    bool hover = board_hit(v, hex, BC_HEX, 0);
    if (field || hover) yokipet_ui_paint_panel(v->ctx, hex, 9,
        field && b->select_all ? p.selection : p.hover, field ? p.border : p.border_subtle);
    if (field) {
        text[0] = '#';
        board_field_text(b, text + 1, sizeof(text) - 1);
    } else SDL_snprintf(text, sizeof(text), "#%06X", (unsigned)rgb);
    board_text(v, nk_rect(112,65,108,36), text, 27, true, false, p.text);
    board_button(v,nk_rect(226,65,34,34),BC_COLOR_UNDO,0,
        b->color_depth ? BTN_LILAC : BTN_DISABLED,BI_UNDO,NULL);
    if (v->has_preview && !v->holding) {
        yokipet_ui_paint_panel(v->ctx, nk_rect(113,105,17,17), 5, board_rgb(v->preview_rgb), p.border_subtle);
        SDL_snprintf(text,sizeof(text),"#%06X",(unsigned)v->preview_rgb);
        board_text(v,nk_rect(138,100,132,25),text,16,false,false,p.muted);
    } else {
        SDL_snprintf(text, sizeof(text), "RGB   %u   %u   %u", (unsigned)(rgb >> 16),
            (unsigned)(rgb >> 8 & 255), (unsigned)(rgb & 255));
        board_text(v, nk_rect(113,100,160,25), text, 16, false, false, p.muted);
    }
    bool copied = b->copied_until && !v->holding;
    board_button(v, nk_rect(276,77,96,39), BC_COPY, 0, BTN_ROSE, copied ? BI_CHECK : BI_COPY,
        copied ? "copied" : "copy");
    bool favorite = yokipet_palette_find(b->book.cards, rgb) >= 0;
    board_button(v, nk_rect(381,77,41,39), BC_FAVORITE, 0, favorite ? BTN_ROSE : BTN_OUTLINE,
        favorite ? BI_LIKED : BI_HEART, NULL);

    const char *tabs[] = {"mix","cards","pad","image"};
    struct nk_rect track = nk_rect(16,148,420,42);
    float tab = (float)b->tab + (b->turn.kind == BC_TAB ? b->turn.offset : 0.f);
    yokipet_ui_segments(v->ctx,track,p,4,tab,-1);
    for (int i = 0; i < 4; ++i) {
        struct nk_rect r = yokipet_ui_segment(track,4,(float)i);
        bool active = (int)b->tab == i;
        bool over = board_hit(v, r, BC_TAB, i);
        if (over && !active && b->turn.kind != BC_TAB)
            yokipet_ui_paint_rounded_surface(v->ctx,r,14,p.hover);
        board_text(v, board_inset(r,3), yokipet_board_word(b,tabs[i]),18,active,true,
            active ? (p.effects ? p.accent : p.accent_text) : over ? p.violet : p.text);
    }
}

static void dialog(BoardView *v) {
    YokiPetColorBoard *b = v->b;
    YokiPetUIPalette p = v->p;
    v->b->region_count = 0;
    nk_fill_rect(v->canvas,nk_rect(0,0,BOARD_WIDTH+1,BOARD_HEIGHT+1),0,nk_rgba(37,25,47,89));
#ifdef _WIN32
    if (b->modal == BC_SYNC) { board_sync_dialog(v); return; }
#endif
    board_panel(v,nk_rect(38,224,376,186));
    bool deleting = b->modal == BC_DELETE;
    const char *key = deleting ? "confirmDelete" : b->modal == BC_RENAME ? "rename" :
        (b->modal == BC_SAVE || b->modal == BC_STORE) ? "saveCard" : "new";
    board_text(v,nk_rect(60,239,333,37),yokipet_board_word(b,key),21,true,false,p.text);
    struct nk_rect box = nk_rect(60,283,332,45);
    if (deleting) {
        yokipet_ui_paint_rounded_surface(v->ctx,box,11,p.danger_background);
        board_name(v,board_inset(box,10),b->book.cards[b->book.active].name,p.danger);
    } else {
        board_hit(v,box,BC_NAME,0);
        yokipet_ui_paint_panel(v->ctx,box,11,b->select_all ? p.selection : p.field,p.border);
        char text[2 * YOKIPET_PALETTE_NAME + 4];
        board_field_text(b,text,sizeof(text));
        board_name(v,board_inset(box,10),text,p.text);
    }
    board_button(v,nk_rect(60,348,160,40),BC_CANCEL,0,BTN_OUTLINE,BI_NONE,"cancel");
    board_button(v,nk_rect(232,348,160,40),BC_OK,0,deleting ? BTN_DANGER : BTN_ROSE,
        deleting ? BI_TRASH : BI_CHECK,deleting ? "delete" : "save");
}

static void status(BoardView *v) {
    YokiPetColorBoard *b = v->b;
    bool warning = b->save_failed || b->locked || b->pad.locked;
    if (!b->toast_until && !warning) return;
    const char *message = b->toast_until ? b->toast :
        yokipet_board_word(b, b->save_failed ? "saveError" : "readOnly");
    const struct nk_user_font *font = &v->fonts[1][16];
    float w = fminf(BOARD_DRAG_WIDTH-20, font->width(font->userdata,font->height,message,(int)strlen(message)) + 24);
    /* Only replace the title while displaying a notice, leaving controls usable. */
    struct nk_rect r = nk_rect(14,8,ceilf(w),38);
    if (b->modal) r = nk_rect(28,b->modal == BC_SYNC ? 530.f : 424.f,396,38);
    struct nk_color fill = warning && !b->toast_until ? v->p.danger : v->p.text;
    yokipet_ui_paint_pill(v->ctx,r,fill,fill);
    const struct nk_user_font *small = &v->fonts[1][13];
    int len = (int)strlen(message);
    if (small->width(small->userdata,small->height,message,len) > r.w-10 && !b->modal) {
        int middle = len/2;
        while (middle < len && ((unsigned char)message[middle]&0xc0) == 0x80) ++middle;
        int word_start = middle;
        while (word_start && message[word_start-1] != ' ') --word_start;
        if (word_start > middle-6) middle = word_start;
        char top[256];
        SDL_strlcpy(top, message, (size_t)middle+1);
        board_text(v,nk_rect(r.x+5,r.y+3,r.w-10,16),top,13,true,true,v->p.surface);
        board_text(v,nk_rect(r.x+5,r.y+19,r.w-10,16),message+middle,13,true,true,v->p.surface);
    } else board_text(v,board_inset(r,4),message,16,true,true,v->p.surface);
}

static void pane(BoardView *v, BoardTab tab) {
    switch (tab) {
    case BOARD_MIX: board_mixer(v); break;
    case BOARD_CARDS: board_cards_view(v,false); break;
    case BOARD_PAD: board_pad_view(v); break;
    case BOARD_IMAGE: board_image_view(v); break;
    }
}

static void body(BoardView *v) {
    YokiPetColorBoard *b = v->b;
    if (b->turn.kind != BC_TAB) {
        pane(v,b->tab);
        return;
    }
    /* Always slide directly between the two chosen tabs. Drawing the
       outgoing pane is read-only, and the header stays interactive. */
    int old = b->turn.old_card;
    float remaining = SDL_clamp(b->turn.offset / (old-(int)b->tab),0.f,1.f);
    float travel = (float)b->turn.direction * BOARD_WIDTH;
    float incoming = roundf(travel * remaining);
    v->sliding = true;
    yokipet_ui_slide_begin(v->canvas,&v->layers[0],incoming-travel);
    pane(v,(BoardTab)old);
    yokipet_ui_slide_end(v->canvas,&v->layers[0]);
    yokipet_ui_slide_begin(v->canvas,&v->layers[1],incoming);
    pane(v,b->tab);
    yokipet_ui_slide_end(v->canvas,&v->layers[1]);
    v->sliding = false;
}

void yokipet_board_draw(YokiPetColorBoard *b) {
    yokipet_ui_input_begin(&b->ui);
    yokipet_ui_input_end(&b->ui);
    yokipet_ui_paint_begin_frame(&b->ui);
    yokipet_board_upload_art(b);
    struct nk_context *ctx = &b->ui.context;
    yokipet_ui_apply_theme(ctx,b->dark);
    YokiPetUIPalette p = yokipet_ui_palette(b->dark);
    BoardView v = {.b=b,.ctx=ctx,.p=p};
    for (int size = 12; size < 30; ++size) {
        v.fonts[0][size] = *yokipet_ui_caption_font(ctx);
        v.fonts[1][size] = size < 22 ? *yokipet_ui_label_font(ctx) : *yokipet_ui_heading_font(ctx);
        v.fonts[0][size].height = v.fonts[1][size].height = (float)size;
    }
    float w,h;
    yokipet_ui_logical_size(&b->ui,&w,&h);
    ctx->style.window.padding = ctx->style.window.spacing = nk_vec2(0,0);
    ctx->style.window.border = ctx->style.window.rounding = 0;
    ctx->style.window.fixed_background = nk_style_item_color(p.background);
    v.has_preview = yokipet_board_hover(b,&v.preview_rgb);
    v.holding = v.has_preview && b->down.action != BC_NONE;
    b->region_count = 0;
    if (nk_begin(ctx,"palette",nk_rect(0,0,w,h),NK_WINDOW_NO_SCROLLBAR)) {
        v.canvas = nk_window_get_canvas(ctx);
        masthead(&v);
        body(&v);
        board_floating_swatch(&v);
        if (v.holding && !b->modal && yokipet_board_sampling_color(b)) board_lens(&v);
        if (b->modal) dialog(&v);
        status(&v);
    }
    nk_end(ctx);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(p.background.r/255.f,p.background.g/255.f,p.background.b/255.f,1);
    glClear(GL_COLOR_BUFFER_BIT);
    yokipet_ui_render(&b->ui);
}
