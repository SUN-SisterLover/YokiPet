#include "preferences_widgets.h"
#include "preferences_controls.h"
#include "preferences_shortcut_clear.h"
#include "ui_animation.h"
#include "ui_backend.h"
#include "ui_catime.h"
#include "ui_icons.h"
#include "ui_paint.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
typedef struct FormStyle {
    struct nk_style_item background;
    struct nk_color window_color;
    struct nk_color border_color;
    struct nk_vec2 padding;
    struct nk_vec2 spacing;
    float border;
} FormStyle;
static struct nk_context *section_context;
static bool section_first;
/* Use the same UTF-8 line breaks to reserve space and to draw, including
 * CJK text that has no spaces between words. */
static int detail_line(const struct nk_user_font *font, const char *text,
    int length, float width) {
    int last_space = 0, pos = 0;
    float used = 0;
    while (pos < length) {
        nk_rune rune;
        int bytes = nk_utf_decode(text + pos, &rune, length - pos);
        if (bytes < 1) bytes = 1;
        if (text[pos] == '\n') return pos + 1;
        used += font->width(font->userdata, font->height, text + pos, bytes);
        if (pos && used > width) return last_space ? last_space : pos;
        if (text[pos] == ' ') last_space = pos + bytes;
        /* After a CJK character a line can break even with an earlier space. */
        if (rune >= 0x2e80) last_space = pos + bytes;
        pos += bytes;
    }
    return pos;
}
static int detail_lines(const struct nk_context *context, const char *text) {
    if (!text || !*text) return 0;
    const struct nk_user_font *font = yokipet_ui_caption_font(context);
    const float width = nk_window_get_content_region(context).w - 26.0f - 12.0f;
    int lines = 0, length = nk_strlen(text);
    for (int pos = 0; pos < length; ++lines)
        pos += detail_line(font, text + pos, length - pos, width);
    return lines;
}
static void restore_style(struct nk_context *context, const FormStyle *saved) {
    context->style.window.fixed_background = saved->background;
    context->style.window.background = saved->window_color;
    context->style.window.group_border_color = saved->border_color;
    context->style.window.group_padding = saved->padding;
    context->style.window.spacing = saved->spacing;
    context->style.window.group_border = saved->border;
}
static bool form_begin(struct nk_context *context, const char *id,
    int lines, FormStyle *saved) {
    saved->background = context->style.window.fixed_background;
    saved->window_color = context->style.window.background;
    saved->border_color = context->style.window.group_border_color;
    saved->padding = context->style.window.group_padding;
    saved->spacing = context->style.window.spacing;
    saved->border = context->style.window.group_border;
    struct nk_color clear = nk_rgba(0, 0, 0, 0);
    context->style.window.fixed_background = nk_style_item_color(clear);
    context->style.window.background = clear;
    context->style.window.group_border_color = clear;
    context->style.window.group_padding = nk_vec2(13, 8);
    context->style.window.spacing = nk_vec2(8, 3);
    context->style.window.group_border = 0;
    float height = lines ? 75.0f + 22.0f * (lines - 1) : 54.0f;
    if (section_context == context && section_first && !lines) height = 52.0f;
    if (section_context == context) section_first = false;
    nk_layout_row_dynamic(context, height, 1);
    struct nk_rect row = nk_widget_bounds(context);
    if (nk_input_is_mouse_hovering_rect(&context->input,row)) {
        YokiPetUIPalette p = yokipet_ui_palette(yokipet_ui_dark(context));
        if (p.effects) yokipet_ui_paint_rounded_surface(context,row,13,p.hover);
    }
    if (!nk_group_begin(context, id, NK_WINDOW_NO_SCROLLBAR)) {
        restore_style(context, saved);
        return false;
    }
    return true;
}
static void form_end(struct nk_context *context, const FormStyle *saved) {
    nk_group_end(context);
    restore_style(context, saved);
}
static void form_title_sized(struct nk_context *context, const char *title,
    float control_width) {
    float available = nk_window_get_content_region(context).w;
    float left = NK_MAX(96.0f, available - control_width - 8.0f);
    nk_layout_row_begin(context, NK_STATIC, 36, 2);
    nk_layout_row_push(context, left);
    nk_style_push_font(context, yokipet_ui_body_font(context));
    struct nk_vec2 text_padding = context->style.text.padding;
    context->style.text.padding.x += 5.0f;
    nk_label(context, title, NK_TEXT_LEFT);
    context->style.text.padding = text_padding;
    nk_style_pop_font(context);
    nk_layout_row_push(context, NK_MAX(control_width, available - left - 8.0f));
}
static void form_title(struct nk_context *context, const char *title) {
    form_title_sized(context, title, 220.0f);
}
static void description(struct nk_context *context, const char *text,
    int lines) {
    if (!lines) return;
    YokiPetUIPalette p = yokipet_ui_palette(yokipet_ui_dark(context));
    nk_layout_row_dynamic(context, 22.0f * lines, 1);
    struct nk_rect row;
    if (nk_widget(&row, context) == NK_WIDGET_INVALID) return;
    const struct nk_user_font *font = yokipet_ui_caption_font(context);
    struct nk_rect line = nk_rect(row.x + 5, row.y, row.w - 10, 22);
    int length = nk_strlen(text);
    for (int pos = 0; pos < length; line.y += 22) {
        int bytes = detail_line(font, text + pos, length - pos, line.w - 2);
        int visible = bytes;
        while (visible && (text[pos + visible - 1] == ' ' ||
            text[pos + visible - 1] == '\n')) --visible;
        if (visible) nk_draw_text(nk_window_get_canvas(context), line, text + pos,
            visible, font, nk_rgba(0,0,0,0), p.muted);
        pos += bytes;
    }
}
static bool secondary_button(struct nk_context *context, const char *label) {
    YokiPetUIPalette p = yokipet_ui_palette(yokipet_ui_dark(context));
    struct nk_rect bounds;
    if (nk_widget(&bounds,context) == NK_WIDGET_INVALID) return false;
    bool hover = nk_input_is_mouse_hovering_rect(&context->input,bounds);
    if (hover) yokipet_ui_cursor_hover_rect(context,bounds,YOKIPET_UI_CURSOR_POINTER);
    char id[96];
    snprintf(id,sizeof(id),"secondary-%u-%s",(unsigned)context->current->name,label);
    struct nk_rect face = yokipet_ui_bounce(context,id,bounds,hover);
    struct nk_color ink = yokipet_ui_button_face(context,face,p,BTN_LILAC,hover,1.f);
    struct nk_command_buffer *canvas = nk_window_get_canvas(context);
    const struct nk_user_font *font = yokipet_ui_label_font(context);
    int length = nk_strlen(label);
    float w = font->width(font->userdata,font->height,label,length);
    if (w > bounds.w-12) {
        font = yokipet_ui_caption_font(context);
        w = font->width(font->userdata,font->height,label,length);
    }
    nk_draw_text(canvas,nk_rect(bounds.x+NK_MAX(0.f,(bounds.w-w)*.5f),
        bounds.y+(bounds.h-font->height)*.5f,NK_MIN(bounds.w,w+1),font->height),
        label,length,font,nk_rgba(0,0,0,0),ink);
    return hover && nk_input_is_mouse_click_in_rect(&context->input,NK_BUTTON_LEFT,bounds);
}
void yokipet_pref_section(struct nk_context *context, const char *title) {
    section_context = context; section_first = true;
    struct nk_rect bounds;
    nk_layout_row_dynamic(context, 28, 1);
    if (nk_widget(&bounds, context) == NK_WIDGET_INVALID) return;
    YokiPetUIPalette p = yokipet_ui_palette(yokipet_ui_dark(context));
    struct nk_command_buffer *canvas = nk_window_get_canvas(context);
    yokipet_ui_paint_rounded_surface(context,nk_rect(bounds.x,bounds.y+10,8,8),4,p.lavender);
    const struct nk_user_font *font = yokipet_ui_label_font(context);
    struct nk_rect text = nk_rect(bounds.x + 18,
        bounds.y + (bounds.h - font->height) * .5f, bounds.w - 18, font->height);
    nk_draw_text(canvas, text, title, nk_strlen(title), font,
        nk_rgba(0, 0, 0, 0), p.text);
}

bool yokipet_pref_toggle(struct nk_context *context, const char *id,
    const char *title, const char *detail, bool *value) {
    int lines = detail_lines(context, detail); FormStyle saved;
    if (!form_begin(context, id, lines, &saved)) return false;
    form_title_sized(context, title, 80.0f);
    bool changed = yokipet_pref_control_toggle(context, id, value);
    nk_layout_row_end(context); description(context, detail, lines);
    form_end(context, &saved); return changed;
}
bool yokipet_pref_float(struct nk_context *context, const char *id,
    const char *title, const char *detail, float minimum, float *value,
    float maximum, float step, float default_value) {
    int lines = detail_lines(context, detail); FormStyle saved;
    if (!form_begin(context, id, lines, &saved)) return false;
    form_title(context, title);
    bool changed = yokipet_pref_control_float(context, id,
        minimum, value, maximum, step, default_value);
    nk_layout_row_end(context); description(context, detail, lines);
    form_end(context, &saved); return changed;
}
bool yokipet_pref_int(struct nk_context *context, const char *id,
    const char *title, const char *detail, int minimum, int *value,
    int maximum, int step, int default_value) {
    int lines = detail_lines(context, detail); FormStyle saved;
    if (!form_begin(context, id, lines, &saved)) return false;
    form_title(context, title);
    bool changed = yokipet_pref_control_int(context, id,
        minimum, value, maximum, step, default_value);
    nk_layout_row_end(context); description(context, detail, lines);
    form_end(context, &saved); return changed;
}
bool yokipet_pref_slider(struct nk_context *context, const char *id,
    const char *title, const char *detail, float minimum, float *value,
    float maximum, float step, float default_value) {
    int lines = detail_lines(context, detail); FormStyle saved;
    if (!form_begin(context, id, lines, &saved)) return false;
    form_title(context, title);
    bool changed = yokipet_pref_control_slider(context, id,
        minimum, value, maximum, step, default_value);
    nk_layout_row_end(context); description(context, detail, lines);
    form_end(context, &saved); return changed;
}

int yokipet_pref_combo(struct nk_context *context, const char *id,
    const char *title, const char *detail, const char *const *items,
    int count, int selected) {
    int lines = detail_lines(context, detail); FormStyle saved;
    if (!form_begin(context, id, lines, &saved)) return selected;
    form_title_sized(context, title, 176.0f);
    selected = yokipet_pref_control_combo(context, id,
        items, count, selected);
    nk_layout_row_end(context); description(context, detail, lines);
    form_end(context, &saved); return selected;
}

int yokipet_pref_edit(struct nk_context *context, const char *id,
    const char *title, const char *detail, const char *value,
    bool recording, const char *idle_hint, const char *record_hint) {
    int lines = detail_lines(context, detail); FormStyle saved;
    if (!form_begin(context, id, lines, &saved)) return false;
    const char *shown = recording ? record_hint : (value && value[0] ? value : idle_hint);
    const struct nk_user_font *font = yokipet_ui_body_font(context);
    float width = font->width(font->userdata, font->height, shown, nk_strlen(shown));
    float control_width = NK_CLAMP(180.0f, width + 64.0f, 260.0f);
    float available = nk_window_get_content_region(context).w;
    control_width = NK_MIN(control_width, NK_MAX(115.0f, available - 152.0f));
    form_title_sized(context, title, control_width);
    struct nk_rect bounds;
    if (nk_widget(&bounds, context) == NK_WIDGET_INVALID) {
        nk_layout_row_end(context); form_end(context, &saved); return false;
    }
    const float effect_margin = 6.0f;
    bounds = nk_rect(bounds.x + bounds.w - control_width, bounds.y,
        control_width - effect_margin, bounds.h);
    YokiPetUIPalette p = yokipet_ui_palette(yokipet_ui_dark(context));
    bool hover = nk_input_is_mouse_hovering_rect(&context->input, bounds);
    char hover_id[80]; snprintf(hover_id, sizeof(hover_id), "shortcut-hover-%s", id);
    float hover_amount = yokipet_ui_animate_eased(context, hover_id,
        hover ? 1.0f : 0.0f, 200, YOKIPET_UI_EASE_STANDARD);
    struct nk_command_buffer *canvas = nk_window_get_canvas(context);
    if (recording && p.effects)
        yokipet_ui_paint_rounded_surface(context,nk_rect(bounds.x-3,bounds.y-3,
            bounds.w+6,bounds.h+6),15,yokipet_ui_color_alpha(p.pink,.20f));
    yokipet_ui_paint_panel(context,bounds,12,recording ? p.hover_pink :
        yokipet_ui_color_mix(p.field,p.hover,hover_amount),
        recording ? p.pink_hover : yokipet_ui_color_mix(p.border_subtle,p.border,hover_amount));
    bool has_shortcut = value && value[0];
    bool can_clear = !recording && has_shortcut;
    bool show_keyboard = recording || !has_shortcut;
    float icon_width = show_keyboard ? 26.0f : 0.0f;
    float text_width = NK_MIN(width, bounds.w - icon_width -
        (can_clear ? 34.0f : 16.0f));
    float group_width = icon_width + text_width + (can_clear ? 20.0f : 0.0f);
    float group_x = bounds.x + NK_MAX(14.0f, (bounds.w - group_width) * .5f);
    float text_x = group_x + icon_width;
    struct nk_color icon_color = recording ? p.accent :
        yokipet_ui_color_mix(p.muted, p.accent, hover_amount);
    if (show_keyboard) {
        struct nk_rect keyboard = nk_rect(group_x, bounds.y + 10, 18, 18);
        if (!yokipet_ui_draw_icon(canvas, YOKIPET_UI_ICON_KEYBOARD,
            keyboard, icon_color)) {
            nk_stroke_rect(canvas, keyboard, 3, 1.5f, icon_color);
            for (int i = 0; i < 3; ++i)
                nk_stroke_line(canvas, keyboard.x + 3 + i * 3, keyboard.y + 4,
                    keyboard.x + 4 + i * 3, keyboard.y + 4, 1, icon_color);
            nk_stroke_line(canvas, keyboard.x + 3, keyboard.y + 8,
                keyboard.x + 10, keyboard.y + 8, 1, icon_color);
        }
    }
    struct nk_rect text = nk_rect(text_x, bounds.y + (bounds.h - font->height) * .5f,
        NK_MIN(width + 1, bounds.x + bounds.w - text_x -
        (can_clear ? 24.0f : 8.0f)), font->height);
    nk_draw_text(canvas, text, shown, nk_strlen(shown), font, nk_rgba(0, 0, 0, 0),
        recording ? p.accent : (has_shortcut ? p.text :
        yokipet_ui_color_mix(p.muted, p.accent, hover_amount)));
    struct nk_rect clear_bounds = nk_rect(bounds.x + bounds.w - 25,
        bounds.y + 8, 17, 20);
    bool clear = yokipet_pref_shortcut_clear(context, canvas, id,
        clear_bounds, p, 1.0f, can_clear);
    if (hover) yokipet_ui_cursor_hover_rect(context, bounds,
        YOKIPET_UI_CURSOR_POINTER);
    bool clicked = !clear && nk_input_is_mouse_click_in_rect(&context->input,
        NK_BUTTON_LEFT, bounds) != 0;
    nk_layout_row_end(context); description(context, detail, lines);
    form_end(context, &saved);
    return clear ? -1 : clicked;
}

bool yokipet_pref_button(struct nk_context *context, const char *id,
    const char *title, const char *detail, const char *button) {
    int lines = detail_lines(context, detail); FormStyle saved;
    if (!form_begin(context, id, lines, &saved)) return false;
    form_title(context, title); bool result = secondary_button(context, button);
    nk_layout_row_end(context); description(context, detail, lines);
    form_end(context, &saved); return result;
}

int yokipet_pref_audio_actions(struct nk_context *context, const char *title,
    const char *file, const char *select, const char *play, const char *restore) {
    const char *labels[] = {select, play, restore};
    const int count = restore ? 3 : 2;
    const struct nk_user_font *font = context->style.font;
    float widths[3], total = 8.0f * (count - 1);
    for (int i = 0; i < count; ++i) {
        float w = font->width(font->userdata, font->height, labels[i], nk_strlen(labels[i]));
        widths[i] = NK_MAX(100.0f, w + 32.0f);
        total += widths[i];
    }
    const struct nk_user_font *label = yokipet_ui_body_font(context);
    float title_width = label->width(label->userdata, label->height, title, nk_strlen(title)) + 24;
    float available = nk_window_get_content_region(context).w - 26;
    bool wrap = available < title_width + 8 + total;
    int lines = detail_lines(context, file);
    FormStyle saved;
    if (!form_begin(context, "press-sound-file", lines + (wrap ? 2 : 0), &saved)) return -1;
    available = nk_window_get_content_region(context).w;
    nk_layout_row_begin(context, NK_STATIC, 36, wrap ? 1 : 1 + count);
    nk_layout_row_push(context, wrap ? available : available - 8 - total);
    nk_style_push_font(context, label);
    context->style.text.padding.x += 5;
    nk_label(context, title, NK_TEXT_LEFT);
    context->style.text.padding.x -= 5;
    nk_style_pop_font(context);
    if (wrap) {
        nk_layout_row_end(context);
        description(context, file, lines);
        nk_layout_row_begin(context, NK_STATIC, 36, count);
    }
    int clicked = -1;
    for (int i = 0; i < count; ++i) {
        float w = widths[i];
        if (total > available) w *= (available - 8*(count-1)) / (total - 8*(count-1));
        nk_layout_row_push(context, w);
        if (secondary_button(context, labels[i])) clicked = i;
    }
    nk_layout_row_end(context);
    if (!wrap) description(context, file, lines);
    form_end(context, &saved);
    return clicked;
}

bool yokipet_pref_check_button(struct nk_context *context, const char *id,
    const char *title, const char *summary, const char *button) {
    FormStyle saved;
    if (!form_begin(context, id, 0, &saved)) return false;
    const struct nk_user_font *font = yokipet_ui_body_font(context);
    const float title_width = font->width(font->userdata, font->height, title, nk_strlen(title))
        + 2 * (context->style.text.padding.x + 5) + 2;
    const struct nk_user_font *body = context->style.font;
    const float button_width = NK_MAX(100.0f, 28 + body->width(body->userdata,
        body->height, button, nk_strlen(button)));
    const float remaining = nk_window_get_content_region(context).w - button_width -
        title_width - 2 * context->style.window.spacing.x;
    nk_layout_row_begin(context, NK_STATIC, 36, 3);
    nk_layout_row_push(context, title_width);
    nk_style_push_font(context, font);
    const struct nk_vec2 padding = context->style.text.padding;
    context->style.text.padding.x += 5;
    nk_label(context, title, NK_TEXT_LEFT);
    context->style.text.padding = padding;
    nk_style_pop_font(context);
    nk_layout_row_push(context, NK_MAX(1.0f, remaining));
    const struct nk_user_font *caption = yokipet_ui_caption_font(context);
    struct nk_rect bounds = nk_widget_bounds(context);
    nk_style_push_font(context, caption);
    nk_label_colored(context, summary, NK_TEXT_LEFT,
        yokipet_ui_palette(yokipet_ui_dark(context)).muted);
    nk_style_pop_font(context);
    if (*summary && nk_input_is_mouse_hovering_rect(&context->input, bounds) &&
        caption->width(caption->userdata, caption->height, summary, nk_strlen(summary))
            > bounds.w - 2 * padding.x) nk_tooltip(context, summary);
    nk_layout_row_push(context, button_width);
    bool clicked = secondary_button(context, button);
    nk_layout_row_end(context);
    form_end(context, &saved);
    return clicked;
}
