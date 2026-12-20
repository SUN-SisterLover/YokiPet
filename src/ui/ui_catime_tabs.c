#include "ui_catime.h"
#include "ui_animation.h"
#include "ui_backend.h"
#include "ui_paint.h"

#include <stdio.h>

static void centered(struct nk_command_buffer *canvas,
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

static void nav_label(struct nk_command_buffer *canvas, struct nk_rect bounds,
    const char *text, const struct nk_user_font *font, struct nk_color color) {
    int length = nk_strlen(text);
    if (font->width(font->userdata, font->height, text, length) <= bounds.w) {
        centered(canvas, bounds, text, length, font, color);
        return;
    }
    int split = -1;
    float best = 1.0e30f;
    for (int i = 1; i + 1 < length; ++i) {
        if (text[i] != ' ') continue;
        float left = font->width(font->userdata, font->height, text, i);
        float right = font->width(font->userdata, font->height,
            text + i + 1, length - i - 1);
        float widest = NK_MAX(left, right);
        if (widest < best) { best = widest; split = i; }
    }
    if (split < 0) {
        centered(canvas, bounds, text, length, font, color);
        return;
    }
    struct nk_rect line = nk_rect(bounds.x, bounds.y,
        bounds.w, font->height);
    centered(canvas, line, text, split, font, color);
    line.y += font->height;
    centered(canvas, line, text + split + 1,
        length - split - 1, font, color);
}

static void tab_content(struct nk_command_buffer *canvas,
    struct nk_context *context, struct nk_rect tile, const char *label,
    int icon, struct nk_color color, struct nk_color icon_color,
    YokiPetUIIconDraw draw_icon, void *icon_userdata) {
    const struct nk_user_font *font = yokipet_ui_label_font(context);
    float space = tile.w - 56;
    int length = nk_strlen(label);
    if (font->width(font->userdata,font->height,label,length) > space)
        font = yokipet_ui_caption_font(context);
    float w = font->width(font->userdata,font->height,label,length);
    bool stacked = w > space;
    float mid = tile.y + tile.h * .5f;
    if (!stacked) {
        float start = tile.x + (tile.w > 140 ? 24 : 16);
        struct nk_rect image = nk_rect(start,mid-11,22,22);
        if (draw_icon) draw_icon(icon_userdata,canvas,icon,image,icon_color);
        else yokipet_ui_fallback_icon(canvas,icon,image,icon_color);
        nk_draw_text(canvas,nk_rect(start+32,mid-font->height*.5f,
            tile.x+tile.w-start-36,font->height),label,length,font,
            nk_rgba(0,0,0,0),color);
    } else {
        bool two = w > tile.w-12;
        if (!two && tile.h >= 46) {
            struct nk_rect image = nk_rect(tile.x+tile.w*.5f-9,mid-19,18,18);
            if (draw_icon) draw_icon(icon_userdata,canvas,icon,image,icon_color);
            else yokipet_ui_fallback_icon(canvas,icon,image,icon_color);
            mid += 9;
        }
        float h = two ? 2*font->height : font->height;
        nav_label(canvas,nk_rect(tile.x+6,mid-h*.5f,tile.w-12,h),label,font,color);
    }
}

void yokipet_ui_tabs(struct nk_context *context, const char *const *labels,
    const int *icons, int count, int *active, bool interactive, bool dark,
    bool compact_spacing, float available_height,
    YokiPetUIIconDraw draw_icon, void *icon_userdata) {
    YokiPetUIPalette p = yokipet_ui_palette(dark);
    struct nk_command_buffer *canvas = nk_window_get_canvas(context);
    float room = NK_MAX(1.f, available_height - 144.f);
    float row_height = NK_CLAMP(40.f,room / count - 4.f,46.f);
    float gap = count > 1 ? NK_CLAMP(0.f,(room - row_height*count) / count,
        compact_spacing ? 4.f : 6.f) : 0.f;
    for (int i = 0; i < count; ++i) {
        struct nk_rect bounds;
        nk_layout_row_dynamic(context, row_height + gap, 1);
        if (nk_widget(&bounds, context) == NK_WIDGET_INVALID) continue;
        struct nk_rect hit = nk_rect(bounds.x+13,bounds.y+gap*.5f,bounds.w-34,row_height);
        bool hover = interactive && nk_input_is_mouse_hovering_rect(&context->input,hit);
        bool selected = *active == i;
        char id[32];
        snprintf(id,sizeof(id),"sidebar-hover-%d",i);
        struct nk_rect tile = yokipet_ui_bounce(context,id,hit,hover);
        snprintf(id,sizeof(id),"sidebar-active-%d",i);
        float amount = yokipet_ui_animate_eased(context,id,selected ? 1.f : 0.f,
            175.f,YOKIPET_UI_EASE_STANDARD);
        if (amount > .001f || hover)
            yokipet_ui_paint_rounded_surface(context,tile,13,
                yokipet_ui_color_mix(hover ? p.hover : p.surface,p.selection,amount));
        struct nk_color active_ink = p.effects ? p.accent : p.accent_text;
        struct nk_color color = selected ? active_ink : (hover ? p.violet : p.text);
        tab_content(canvas,context,tile,labels[i],icons ? icons[i] : i,
            color,selected ? active_ink : (hover ? p.violet : p.lavender),
            draw_icon,icon_userdata);
        if (hover) yokipet_ui_cursor_hover_rect(context, hit,
            YOKIPET_UI_CURSOR_POINTER);
        if (hover && nk_input_is_mouse_click_in_rect(&context->input,
            NK_BUTTON_LEFT, hit)) *active = i;
    }
}
