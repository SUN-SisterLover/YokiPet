#include "color_board_view.h"
#include "color_magnifier.h"
#include <math.h>

/* The center always represents the actual selection. Neighbors are sampled
   from the same controls, never from a rendered marker or the desktop. */
static struct nk_color color_at(const void *state, int dx, int dy) {
    const BoardView *v = state;
    const YokiPetColorBoard *b = v->b;
    if (!dx && !dy) return board_rgb(v->preview_rgb);
    if (b->down.action == BC_PAPER) {
        struct nk_rect r = b->down.rect;
        int x = (int)((b->mx-r.x)*BOARD_PAD_WIDTH/r.w);
        int y = (int)((b->my-r.y)*BOARD_PAD_HEIGHT/r.h);
        return board_rgb(yokipet_board_pad_pixel(&b->pad,x+dx,y+dy));
    }
    if (b->down.action == BC_PICTURE) {
        uint32_t rgb;
        return yokipet_board_image_sample(b,b->down.rect,dx,dy,&rgb) ? board_rgb(rgb) : v->p.hover;
    }
    float x = b->mx+dx, y = b->my+dy;
    if (yokipet_board_wheel_down(b->down.action))
        return board_rgb(yokipet_board_wheel_at(b,x,y).rgb);
    YokiPetLab point;
    if (!yokipet_board_tone_point(b,x,y,&point)) return v->p.hover;
    return board_rgb(yokipet_lab_rgb(point));
}

enum { LENS_WIDTH = 174, LENS_HEIGHT = 134, LENS_GAP = 18 };

void yokipet_board_place_lens(YokiPetColorBoard *b, bool start) {
    /* Hysteresis keeps the lens from hopping across the pen in the middle. */
    float edge = 12+LENS_WIDTH+LENS_GAP;
    if (start) b->lens_left = b->mx >= BOARD_WIDTH/2;
    if (b->mx > BOARD_WIDTH-edge) b->lens_left = true;
    if (b->mx < edge) b->lens_left = false;
}

struct nk_rect yokipet_board_lens_bounds(const YokiPetColorBoard *b) {
    float x = b->lens_left ? 12.f : BOARD_WIDTH-LENS_WIDTH-12.f;
    float y = roundf(SDL_clamp(b->my-LENS_HEIGHT*.5f,258.f,353.f));
    /* Leave the original/current comparison visible when working in tones. */
    if (b->down.action == BC_TONE_FIELD || b->down.action == BC_LIGHT) y = 325;
    if (b->down.action == BC_PAPER) y = fminf(y,346.f);
    if (b->down.action == BC_PICTURE) y = fminf(y,244.f);
    return nk_rect(x,y,LENS_WIDTH,LENS_HEIGHT);
}

void board_lens(BoardView *v) {
    YokiPetUIPalette p = v->p;
    struct nk_rect r = yokipet_board_lens_bounds(v->b);
    float x = r.x, y = r.y;
    yokipet_ui_paint_shadow(v->ctx,r,17,0,3,10,0,nk_rgba(38,24,55,v->b->dark ? 95 : 50));
    yokipet_ui_paint_panel(v->ctx,r,17,p.surface,p.border);
    yokipet_color_grid(v->canvas,x+12,y+12,10,v,color_at);
    uint32_t rgb = v->preview_rgb;
    yokipet_ui_paint_pill(v->ctx,nk_rect(x+12,y+90,34,34),board_rgb(rgb),p.border_subtle);
    char text[32];
    SDL_snprintf(text,sizeof(text),"#%06X",(unsigned)rgb);
    board_text(v,nk_rect(x+55,y+85,112,24),text,20,true,false,p.text);
    SDL_snprintf(text,sizeof(text),"RGB  %u, %u, %u",(unsigned)(rgb>>16),
        (unsigned)(rgb>>8 & 255),(unsigned)(rgb&255));
    board_text(v,nk_rect(x+55,y+107,112,18),text,14,false,false,p.muted);
}
