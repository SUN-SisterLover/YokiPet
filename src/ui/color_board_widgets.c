#include "color_board_view.h"

#include <math.h>
#include <string.h>

struct nk_color board_rgb(uint32_t rgb) {
    return nk_rgb((int)(rgb >> 16), (int)((rgb >> 8) & 255), (int)(rgb & 255));
}

struct nk_rect board_inset(struct nk_rect r, float d) {
    return nk_rect(r.x + d, r.y + d, r.w - 2 * d, r.h - 2 * d);
}

bool board_hit(BoardView *v, struct nk_rect r, BoardAction action, int index) {
    YokiPetColorBoard *b = v->b;
    if (v->sliding || !action || !yokipet_board_allowed(b->modal,action)) return false;
    if (b->region_count < (int)SDL_arraysize(b->regions))
        b->regions[b->region_count++] = (BoardRegion){action, index, r};
    return b->sort.phase != SORT_DRAG && b->mx >= r.x && b->my >= r.y &&
        b->mx < r.x + r.w && b->my < r.y + r.h;
}

void board_texture(BoardView *v, struct nk_rect r, unsigned int texture) {
    if (!texture) return;
    struct nk_image img = nk_image_id((int)texture);
    nk_draw_image(v->canvas, r, &img, nk_rgb(255,255,255));
}

void board_panel(BoardView *v, struct nk_rect r) {
    yokipet_ui_card(v->ctx,r,v->p);
}

void board_text(BoardView *v, struct nk_rect r, const char *text, int size,
    bool bold, bool center, struct nk_color ink) {
    if (!text || !text[0] || r.w < 1) return;
    int len = (int)strlen(text);
    const struct nk_user_font *font;
    float width;
    do {
        font = &v->fonts[bold ? 1 : 0][size];
        width = font->width(font->userdata, font->height, text, len);
    } while (width > r.w && --size >= 12);
    float x = r.x + (center ? fmaxf(0, (r.w - width) * .5f) : 0);
    float y = r.y + (r.h - font->height) * .5f;
    nk_draw_text(v->canvas, nk_rect(roundf(x), roundf(y), r.w + 2, font->height),
        text, len, font, nk_rgba(0,0,0,0), ink);
}

/* Names may contain glyphs outside the localized UI font atlas. */
void board_name(BoardView *v, struct nk_rect r, const char *text, struct nk_color ink) {
    /* Built-in names usually fit the existing atlas. Only load the dynamic
       glyph renderer when the user actually needs it. */
    const struct nk_user_font *font_ui = &v->fonts[1][17];
    int length = (int)strlen(text), offset = 0;
    bool korean = false, fits = true;
    while (offset < length) {
        nk_rune cp;
        int bytes = nk_utf_decode(text+offset, &cp, length-offset);
        if (bytes <= 0) break;
        bool hangul = cp >= 0xac00 && cp <= 0xd7a3;
        korean |= hangul;
        if (hangul && v->b->language != YOKIPET_LANG_KO_KR) fits = false;
        int i = 0;
        while (v->b->ranges[i] && v->b->ranges[i+1] < cp) i += 2;
        if (!v->b->ranges[i] || v->b->ranges[i] > cp) fits = false;
        offset += bytes;
    }
    if (fits && length == offset && font_ui->width(font_ui->userdata, font_ui->height, text, length) < r.w) {
        board_text(v,r,text,17,true,false,ink);
        return;
    }
    char fitted[YOKIPET_PALETTE_NAME * 2 + 8] = {0};
    YokiPetScheduleFont *font = korean ? &v->b->korean_names : &v->b->names;
    font->prefer_korean = korean;
    float raster = v->b->ui.raster_scale;
    yokipet_schedule_text_fit(font, text, 17, raster, r.w - 1, fitted, sizeof(fitted));
    if (!yokipet_schedule_text_draw(font, v->canvas, r, fitted, 17, raster, ink, false))
        board_text(v, r, text, 17, false, false, ink);
}

/* All toolbar marks share a 20-unit box and the same stroke width. */
void board_icon(BoardView *v, BoardIcon icon, float cx, float cy, float size, struct nk_color c) {
    struct nk_command_buffer *canvas = v->canvas;
    float s = size * .05f, t = 1.85f * s;
    #define X(a) (cx + (a) * s)
    #define Y(a) (cy + (a) * s)
    #define LINE(a,b,d,e) nk_stroke_line(canvas,X(a),Y(b),X(d),Y(e),t,c)
    #define RECT(a,b,w,h) nk_rect(X(a),Y(b),(w)*s,(h)*s)
    switch (icon) {
    case BI_PALETTE:
        nk_fill_circle(canvas, RECT(-10,-10,14,14), board_rgb(0xF591B1));
        nk_fill_circle(canvas, RECT(-4,-3,14,14), board_rgb(0xAF99E8));
        nk_fill_circle(canvas, RECT(0,-8,10,10), board_rgb(0xF5C581));
        nk_fill_circle(canvas, RECT(-5,-4,10,10), v->p.surface);
        nk_fill_circle(canvas, RECT(-3,-2,6,6), v->p.accent);
        break;
    case BI_PIN:
        nk_stroke_polyline(canvas, (float[]){X(-5),Y(-8),X(5),Y(-8),X(4),Y(-6),
            X(4),Y(-2),X(7),Y(2),X(-7),Y(2),X(-4),Y(-2),X(-4),Y(-6),X(-5),Y(-8)},9,t,c);
        LINE(0,2,0,9);
        break;
    case BI_CLOSE: LINE(-6,-6,6,6); LINE(-6,6,6,-6); break;
    case BI_SAMPLE:
        nk_stroke_polyline(canvas,(float[]){X(0),Y(-4),X(-7),Y(3),X(-8),Y(8),
            X(-3),Y(7),X(4),Y(0)},4,t,c);
        LINE(-2,-6,6,2);
        nk_stroke_line(canvas,X(2),Y(-2),X(7),Y(-7),s*4.5f,c);
        nk_fill_circle(canvas,RECT(4.5f,-9.5f,5,5),c);
        break;
    case BI_COPY:
        nk_stroke_rect(canvas,RECT(-3,-8,11,12),2*s,t,c);
        nk_stroke_polyline(canvas,(float[]){X(-6),Y(-4),X(-8),Y(-4),X(-8),Y(8),
            X(3),Y(8),X(3),Y(7)},5,t,c);
        break;
    case BI_HEART:
        for (int sign = -1; sign <= 1; sign += 2)
            nk_stroke_curve(canvas,X(0),Y(-5),X(sign*6),Y(-12),X(sign*15),Y(-3),
                X(0),Y(8),t,c);
        break;
    case BI_LIKED: {
        /* Trace the same bezier for solid and outline states. Fill each
           convex half separately so the notch stays sharp at small sizes. */
        for (int side = -1; side <= 1; side += 2) {
            float points[34];
            for (int i = 0; i <= 16; ++i) {
                float k = i / 16.f, a = 1-k;
                float x = 3*a*k*(6*a+15*k);
                float y = -5*a*a*a - 36*a*a*k - 9*a*k*k + 8*k*k*k;
                points[2*i] = X(side * x);
                points[2*i+1] = Y(y);
            }
            points[0] -= side * .65f * s;
            points[32] -= side * .65f * s;
            nk_fill_polygon(canvas, points, 17, c);
            nk_stroke_curve(canvas,X(0),Y(-5),X(side*6),Y(-12),X(side*15),Y(-3),
                X(0),Y(8),t,c);
        }
        break;
    }
    case BI_LEFT:
    case BI_RIGHT: {
        int d = icon == BI_RIGHT ? 1 : -1;
        LINE(-3*d,-6,3*d,0); LINE(3*d,0,-3*d,6);
        break;
    }
    case BI_PLUS: LINE(-7,0,7,0); LINE(0,-7,0,7); break;
    case BI_CHECK: LINE(-7,0,-2,5); LINE(-2,5,8,-6); break;
    case BI_IMAGE:
        nk_stroke_rect(canvas,RECT(-9,-8,18,16),3*s,t,c);
        nk_fill_circle(canvas,RECT(-6,-5,4,4),c);
        nk_stroke_polyline(canvas,(float[]){X(-7),Y(7),X(1),Y(-1),X(4),Y(2),X(6),Y(0),X(9),Y(3)},5,t,c);
        break;
    case BI_SNIP:
        nk_stroke_circle(canvas,RECT(-9,-8,6,6),t,c);
        nk_stroke_circle(canvas,RECT(-9,2,6,6),t,c);
        LINE(-4,-3,8,7); LINE(-4,3,8,-7);
        break;
    case BI_UNDO:
        LINE(-8,-3,2,-3); LINE(-8,-3,-3,-8); LINE(-8,-3,-3,2);
        nk_stroke_curve(canvas,X(2),Y(-3),X(10),Y(-3),X(10),Y(7),X(2),Y(7),t,c);
        LINE(2,7,-4,7);
        break;
    case BI_BRUSH:
        nk_stroke_line(canvas,X(-1),Y(1),X(7),Y(-7),s*3.6f,c);
        nk_fill_circle(canvas,RECT(-7,0,7,7),c);
        nk_fill_triangle(canvas,X(-9),Y(8),X(-6),Y(3),X(-2),Y(6),c);
        break;
    case BI_ERASE:
        nk_stroke_polyline(canvas,(float[]){X(-8),Y(2),X(2),Y(-8),X(9),Y(-1),
            X(1),Y(7),X(-3),Y(7),X(-8),Y(2)},6,t,c);
        LINE(-3,-3,4,4); LINE(1,7,9,7);
        break;
    case BI_TRASH:
        LINE(-8,-5,8,-5); LINE(-3,-8,3,-8); LINE(-2,-2,-2,5); LINE(2,-2,2,5);
        LINE(-6,-5,-5,8); LINE(6,-5,5,8); LINE(-5,8,5,8);
        break;
    case BI_EDIT:
        nk_stroke_polyline(canvas,(float[]){X(-7),Y(3),X(4),Y(-8),X(8),Y(-4),X(-3),Y(7),
            X(-8),Y(8),X(-7),Y(3)},6,t,c);
        LINE(1,-5,5,-1);
        break;
    case BI_SYNC:
        nk_stroke_curve(canvas,X(-8),Y(-1),X(-5),Y(-10),X(4),Y(-10),X(8),Y(-3),t,c);
        LINE(8,-3,8,-9); LINE(8,-3,2,-3);
        nk_stroke_curve(canvas,X(8),Y(1),X(5),Y(10),X(-4),Y(10),X(-8),Y(3),t,c);
        LINE(-8,3,-8,9); LINE(-8,3,-2,3);
        break;
    case BI_QR:
        nk_stroke_rect(canvas,RECT(-9,-9,7,7),s,t,c);
        nk_stroke_rect(canvas,RECT(2,-9,7,7),s,t,c);
        nk_stroke_rect(canvas,RECT(-9,2,7,7),s,t,c);
        LINE(2,2,5,2); LINE(5,2,5,6); LINE(9,5,9,9); LINE(2,8,5,8);
        break;
    case BI_SWAP:
        LINE(-7,-3,7,-3); LINE(7,-3,3,-7); LINE(7,3,-7,3); LINE(-7,3,-3,7);
        break;
    default: break;
    }
    #undef X
    #undef Y
    #undef LINE
    #undef RECT
}

void board_button(BoardView *v, struct nk_rect r, BoardAction action, int index,
    YokiPetButtonStyle style, BoardIcon icon, const char *key) {
    bool hover = style != BTN_DISABLED && board_hit(v, r, action, index);
    bool pressed = hover && action == v->b->down.action && index == v->b->down.index;
    if (pressed) r = board_inset(r,1);
    struct nk_color ink = yokipet_ui_button_face(v->ctx,r,v->p,style,hover,1);
    const char *text = key ? yokipet_board_word(v->b, key) : NULL;
    float mid = r.y + r.h * .5f;
    if (icon && text) {
        const struct nk_user_font *font = &v->fonts[1][17];
        float tw = font->width(font->userdata, font->height, text, (int)strlen(text));
        if (tw + 28 <= r.w) {
            float x = r.x + (r.w - tw - 22) * .5f;
            board_icon(v, icon, x + 9, mid, 17, ink);
            r.x = x + 22;
            r.w = tw + 1;
        }
    } else if (icon) board_icon(v, icon, r.x + r.w * .5f, mid, fminf(21, r.h * .61f), ink);
    if (text) board_text(v, key && !icon ? board_inset(r, 3) : r, text, 17, true, true, ink);
}
