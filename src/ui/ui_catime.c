#include "ui_catime.h"
#include "ui_backend.h"
#include "ui_animation.h"
#include "ui_icons.h"
#include "ui_paint.h"

#include <math.h>
static YokiPetUIIconDraw external_icon_draw;
static void *external_icon_userdata;

void yokipet_ui_set_icons(YokiPetUIIconDraw draw_icon,
    void *icon_userdata) {
    external_icon_draw = draw_icon;
    external_icon_userdata = icon_userdata;
}

bool yokipet_ui_draw_icon(struct nk_command_buffer *canvas, int icon,
    struct nk_rect bounds, struct nk_color color) {
    if (!external_icon_draw) return false;
    external_icon_draw(external_icon_userdata, canvas, icon, bounds, color);
    return true;
}

static void centered_span(struct nk_command_buffer *canvas,
    struct nk_rect bounds, const char *text, int length,
    const struct nk_user_font *font, struct nk_color color) {
    float width = font->width(font->userdata, font->height, text, length);
    float target_width = NK_MIN(bounds.w, width + 1.0f);
    struct nk_rect target = nk_rect(bounds.x + (bounds.w - target_width) * .5f,
        bounds.y + (bounds.h - font->height) * .5f,
        target_width, font->height);
    nk_draw_text(canvas, target, text, length, font,
        nk_rgba(0, 0, 0, 0), color);
}

static void centered(struct nk_command_buffer *canvas, struct nk_rect bounds,
    const char *text, const struct nk_user_font *font, struct nk_color color) {
    centered_span(canvas, bounds, text, nk_strlen(text), font, color);
}

float yokipet_ui_sidebar_width(float window_width) {
    return window_width <= 780.0f ? YOKIPET_UI_SIDEBAR_NARROW :
        YOKIPET_UI_SIDEBAR_WIDTH;
}

float yokipet_ui_page_inset(float width, float minimum) {
    return NK_MAX(minimum, floorf((width - 960.f) * .5f));
}

void yokipet_ui_shell_draw(struct nk_context *context, float width,
    float height, bool dark, bool native_frame) {
    YokiPetUIPalette p = yokipet_ui_palette(dark);
    struct nk_command_buffer *canvas = nk_window_get_canvas(context);
    float side = yokipet_ui_sidebar_width(width);
    struct nk_rect surface = nk_rect(0, 0, width, height);
    struct nk_rect panel = nk_rect(YOKIPET_UI_MARGIN + side, 12,
        width - side - YOKIPET_UI_MARGIN - 12, height - 24);
    struct nk_rect saved_clip = canvas->clip;
    nk_push_scissor(canvas, surface);
    if (native_frame) nk_fill_rect(canvas, surface, 0, p.background);
    else yokipet_ui_paint_rounded_surface(context, surface, 32, p.background);
    yokipet_ui_card(context,nk_rect(12,12,side-16,height-24),p);
    yokipet_ui_card(context,panel,p);
    nk_push_scissor(canvas, saved_clip);
}

/* Shared with the color board. The label and icon always use the ink of
   the same face, including keyboard focus and system high contrast. */
void yokipet_ui_card(struct nk_context *context, struct nk_rect bounds, YokiPetUIPalette p) {
    YokiPetUIBackend *ui = yokipet_ui_backend_for_context(context);
    if (p.effects && (!ui || !ui->live_resize_fast))
        yokipet_ui_paint_shadow(context,bounds,20,0,3,7,0,yokipet_ui_color_alpha(p.shadow,.65f));
    yokipet_ui_paint_panel(context,bounds,20,p.surface,p.border_subtle);
}

struct nk_color yokipet_ui_button_face(struct nk_context *context, struct nk_rect bounds,
    YokiPetUIPalette p, YokiPetButtonStyle style, bool hover, float opacity) {
    struct nk_color ink = p.muted, fill = nk_rgba(0,0,0,0), edge = fill;
    if (style == BTN_ROSE) {
        fill = hover ? p.border : p.selection;
        ink = hover ? p.accent_hover : p.accent;
    } else if (style == BTN_LILAC) {
        fill = hover ? yokipet_ui_color_mix(p.lavender_wash,p.lavender,.18f) : p.lavender_wash;
        ink = p.violet;
    } else if (style == BTN_OUTLINE) {
        fill = hover ? p.hover_pink : p.field;
        edge = hover ? p.border : p.border_subtle;
        ink = hover ? p.accent : p.text;
    } else if (style == BTN_DANGER) {
        ink = p.danger;
        fill = hover ? yokipet_ui_color_mix(p.danger_background,p.danger,.10f) : p.danger_background;
    } else if (style == BTN_DISABLED) ink = yokipet_ui_color_alpha(ink,.48f);
    else if (hover) { fill = p.hover; ink = p.violet; }
    if (!p.effects && style != BTN_DISABLED) {
        bool active = hover || style == BTN_ROSE || style == BTN_DANGER;
        fill = active ? p.selection : p.surface;
        ink = active ? p.accent_text : p.text;
        edge = style == BTN_QUIET ? fill : p.border;
    }
    if (fill.a) yokipet_ui_paint_panel(context,bounds,fminf(13,bounds.h*.5f),
        yokipet_ui_color_alpha(fill,opacity),yokipet_ui_color_alpha(edge,opacity));
    return yokipet_ui_color_alpha(ink,opacity);
}

struct nk_color yokipet_ui_action(struct nk_context *context, const char *id,
    struct nk_rect bounds, YokiPetUIPalette p, YokiPetButtonStyle style, bool hover, float opacity) {
    struct nk_rect face = yokipet_ui_bounce(context,id,bounds,hover);
    return yokipet_ui_button_face(context,face,p,style,hover,opacity);
}

struct nk_rect yokipet_ui_segment(struct nk_rect track, int count, float index) {
    float w = (track.w - 8.f) / count;
    return nk_rect(track.x+4+roundf(index*w),track.y+4,w,track.h-8);
}

void yokipet_ui_segments(struct nk_context *context, struct nk_rect track,
    YokiPetUIPalette p, int count, float position, int hovered) {
    yokipet_ui_paint_panel(context,track,17,p.surface,p.border_subtle);
    if (hovered >= 0 && hovered < count && p.effects)
        yokipet_ui_paint_rounded_surface(context,yokipet_ui_segment(track,count,(float)hovered),
            13,p.hover);
    yokipet_ui_paint_rounded_surface(context,yokipet_ui_segment(track,count,position),13,p.selection);
}

static void draw_avatar(void *list, short x, short y, unsigned short w,
    unsigned short h, nk_handle data) {
    YokiPetUIBackend *ui = data.ptr;
    yokipet_ui_image_quad(list,(int)ui->avatar_texture,x+w*.5f,y+h*.5f,
        (float)w,(float)h,ui->avatar_angle,0,1,nk_rgb(255,255,255));
}

bool yokipet_ui_header(struct nk_context *context, const char *title,
    const struct nk_user_font *font, unsigned int logo_texture,
    bool *title_clicked, bool interactive, bool dark) {
    struct nk_rect bounds;
    nk_layout_row_dynamic(context, 144, 1);
    if (nk_widget(&bounds, context) == NK_WIDGET_INVALID) return false;
    YokiPetUIPalette p = yokipet_ui_palette(dark);
    struct nk_command_buffer *canvas = nk_window_get_canvas(context);
    float cx = bounds.x + bounds.w * .5f - 4;
    struct nk_rect avatar = nk_rect(cx - 32,bounds.y + 24,64,64);
    bool hover = interactive && nk_input_is_mouse_hovering_rect(&context->input,avatar);
    float amount = yokipet_ui_motion_enabled() ? yokipet_ui_animate_eased(context,
        "brand-logo-hover", hover ? 1.f : 0.f, 200.f, YOKIPET_UI_EASE_SPRING) : 0.f;
    float pad = roundf(2.56f * amount);
    struct nk_rect inner = nk_rect(avatar.x - pad,avatar.y - pad,64+2*pad,64+2*pad);
    struct nk_rect frame = nk_rect(inner.x-3,inner.y-3,inner.w+6,inner.h+6);
    if (p.effects) yokipet_ui_paint_shadow(context, avatar, 32,
        0, 4, 12, 2, p.shadow);
    yokipet_ui_paint_rounded_surface(context,frame,frame.h*.5f,p.surface);
    YokiPetUIBackend *ui = yokipet_ui_backend_for_context(context);
    if (logo_texture && ui && fabsf(amount) > .001f) {
        ui->avatar_texture = logo_texture;
        ui->avatar_angle = amount * .10471976f; /* six degrees */
        nk_push_custom(canvas,inner,draw_avatar,nk_handle_ptr(ui));
    } else if (logo_texture) {
        struct nk_image image = nk_image_id((int)logo_texture);
        nk_draw_image(canvas,inner,&image,nk_rgb(255,255,255));
    } else yokipet_ui_draw_icon(canvas,YOKIPET_UI_ICON_CAT,
        nk_rect(cx-16,avatar.y+16,32,32),p.pink_hover);
    if (!font) font = yokipet_ui_label_font(context);
    centered(canvas,nk_rect(bounds.x-4,bounds.y+96,bounds.w,28),title,font,p.text);
    if (hover && title_clicked) yokipet_ui_cursor_hover_rect(context,avatar,
        YOKIPET_UI_CURSOR_POINTER);
    if (title_clicked) *title_clicked = hover &&
        nk_input_is_mouse_click_in_rect(&context->input, NK_BUTTON_LEFT, bounds);
    return false;
}

bool yokipet_ui_content_header(struct nk_context *context,
    const char *title, int icon, bool interactive, bool dark) {
    struct nk_rect bounds;
    nk_layout_row_dynamic(context, YOKIPET_UI_SETTINGS_HEADER, 1);
    if (nk_widget(&bounds, context) == NK_WIDGET_INVALID) return false;
    YokiPetUIPalette p = yokipet_ui_palette(dark);
    struct nk_command_buffer *canvas = nk_window_get_canvas(context);
    float left = bounds.x + yokipet_ui_page_inset(bounds.w,bounds.w > 600 ? 32.f : 24.f);
    float cy = bounds.y + 44;
    yokipet_ui_paint_rounded_surface(context,nk_rect(left,cy-18,36,36),13,p.hover_pink);
    struct nk_rect icon_bounds = nk_rect(left+7,cy-11,22,22);
    if (!yokipet_ui_draw_icon(canvas, icon, icon_bounds, p.accent))
        yokipet_ui_fallback_icon(canvas, icon, icon_bounds, p.accent);
    const struct nk_user_font *font = yokipet_ui_heading_font(context);
    struct nk_rect text = nk_rect(left+48,cy-font->height*.5f,bounds.x+bounds.w-left-132,font->height);
    nk_draw_text(canvas,text,title,nk_strlen(title),font,nk_rgba(0,0,0,0),p.text);
    struct nk_rect close = nk_rect(bounds.x + bounds.w - 48, cy-18, 36, 36);
    bool hover = interactive && nk_input_is_mouse_hovering_rect(&context->input, close);
    struct nk_rect button = yokipet_ui_bounce(context,"settings-close",close,hover);
    struct nk_color color = yokipet_ui_button_face(context,button,p,BTN_QUIET,hover,1.f);
    if (!yokipet_ui_draw_icon(canvas, YOKIPET_UI_ICON_CLOSE,
        nk_rect(close.x + 9, close.y + 9, 18, 18), color)) {
        nk_stroke_line(canvas,close.x+12,cy-6,close.x+24,cy+6,2,color);
        nk_stroke_line(canvas,close.x+24,cy-6,close.x+12,cy+6,2,color);
    }
    if (hover) yokipet_ui_cursor_hover_rect(context, close,
        YOKIPET_UI_CURSOR_POINTER);
    return hover && nk_input_is_mouse_click_in_rect(&context->input,
        NK_BUTTON_LEFT, close);
}

bool yokipet_ui_close_hit(float x, float y, float width) {
    return x >= width - 76.f && x <= width - 32.f && y >= 30.f && y <= 74.f;
}

bool yokipet_ui_title_link_hit(float x, float y, float width) {
    return x >= 8.0f && x <= 8.0f + yokipet_ui_sidebar_width(width) &&
        y >= 8.0f && y <= 156.0f;
}

bool yokipet_ui_title_drag_hit(float x, float y, float width) {
    float side = yokipet_ui_sidebar_width(width);
    return x >= 8.0f + side && x <= width - 8.0f &&
        y >= 8.0f && y <= 8.0f + YOKIPET_UI_SETTINGS_HEADER &&
        !yokipet_ui_close_hit(x, y, width);
}
