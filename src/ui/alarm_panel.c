#include "preferences_state.h"
#include "studio_ui.h"
#include "preferences_notice.h"
#include "ui_catime.h"
#include "ui_paint.h"
#include "ui_animation.h"
#include "../runtime/alarms.h"
#include "../runtime/studio_store.h"
#include "yokipet/platform.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static const char *label(YokiPetPreferences *v, const char *key, const char *fallback) {
    char path[80];
    snprintf(path, sizeof(path), "native.alarm.%s", key);
    return yokipet_i18n_get(v->app->i18n, path, fallback);
}

static bool button(struct nk_context *ctx, const char *text, YokiPetButtonStyle style, YokiPetUIPalette p) {
    struct nk_rect hit;
    if (nk_widget(&hit,ctx)==NK_WIDGET_INVALID) return false;
    struct nk_command_buffer *cv = nk_window_get_canvas(ctx);
    bool hot = nk_input_is_mouse_hovering_rect(&ctx->input,hit) &&
        nk_input_is_mouse_hovering_rect(&ctx->input,cv->clip);
    if (hot) yokipet_ui_cursor_hover_rect(ctx,hit,YOKIPET_UI_CURSOR_POINTER);
    char id[96];
    snprintf(id,sizeof(id),"event-%d-%s",(int)hit.y,text);
    struct nk_rect face = hit.w < 240 ? yokipet_ui_bounce(ctx,id,hit,hot) : hit;
    struct nk_color ink = yokipet_ui_button_face(ctx,face,p,style,hot,1.f);
    const struct nk_user_font *font = style == BTN_ROSE ? yokipet_ui_label_font(ctx) : ctx->style.font;
    int len = nk_strlen(text);
    float w = font->width(font->userdata,font->height,text,len);
    if (w > hit.w-8) {
        font = yokipet_ui_caption_font(ctx);
        w = font->width(font->userdata,font->height,text,len);
    }
    nk_draw_text(cv,nk_rect(hit.x+NK_MAX(0.f,(hit.w-w)*.5f),hit.y+(hit.h-font->height)*.5f,
        NK_MIN(hit.w,w+2),font->height),text,len,font,nk_rgba(0,0,0,0),ink);
    return hot && nk_input_is_mouse_click_in_rect(&ctx->input,NK_BUTTON_LEFT,hit);
}

static int compare_deadlines(const void *left, const void *right) {
    const YokiPetScheduleEntry *a = *(YokiPetScheduleEntry *const *)left;
    const YokiPetScheduleEntry *b = *(YokiPetScheduleEntry *const *)right;
    if (a->end_day != b->end_day) return a->end_day < b->end_day ? -1 : 1;
    if (a->start_day != b->start_day) return a->start_day < b->start_day ? -1 : 1;
    return (a->id > b->id) - (a->id < b->id);
}

static void order_date_range(YokiPetPreferences *v, const YokiPetScheduleEntry *order,
    char *text, size_t cap) {
    YokiPetLanguage lang = v->app->config.app.language;
    if (lang == YOKIPET_LANG_ZH_CN || lang == YOKIPET_LANG_ZH_TW) {
        int y, m, d, ey, em, ed;
        yokipet_schedule_civil_from_days(order->start_day, &y, &m, &d);
        yokipet_schedule_civil_from_days(order->end_day, &ey, &em, &ed);
        snprintf(text, cap, "%d年%d月%d日 ~ %d年%d月%d日", y, m, d, ey, em, ed);
    } else {
        char first[16], last[16];
        yokipet_schedule_format_date(order->start_day, first, sizeof(first));
        yokipet_schedule_format_date(order->end_day, last, sizeof(last));
        snprintf(text, cap, "%s ~ %s", first, last);
    }
}

enum { ORDER_TAG_HEIGHT = 22, ORDER_DETAILS_ROW = 22, ORDER_HEADER_ROW = 25 };

static void order_body(YokiPetPreferences *v, struct nk_context *ctx,
    const YokiPetScheduleEntry *order, struct nk_rect body, YokiPetUIPalette p) {
    const struct nk_user_font *font = yokipet_ui_caption_font(ctx);
    struct nk_command_buffer *canvas = nk_window_get_canvas(ctx);
    struct nk_color clear = nk_rgba(0,0,0,0);
    if (order->details[0]) {
        char preview[YOKIPET_SCHEDULE_DETAILS_CAP + 4];
        snprintf(preview, sizeof(preview), "%s", order->details);
        for (char *c = preview; *c; ++c)
            if (*c == '\r' || *c == '\n') *c = ' ';
        char fitted[sizeof(preview)];
        yokipet_schedule_text_fit(&v->schedule.font, preview, 18, v->ui.raster_scale,
            body.w, fitted, sizeof(fitted));
        if (!yokipet_schedule_text_draw(&v->schedule.font, canvas, body, fitted,
            18, v->ui.raster_scale, p.text, false))
            nk_draw_text(canvas, body, fitted, nk_strlen(fitted), font, clear, p.text);
        body.y += ORDER_DETAILS_ROW;
    }
    const char *tags[] = {
        yokipet_i18n_get(v->app->i18n, order->usage ? "pages.preference.schedule.usageCommercial" :
            "pages.preference.schedule.usagePrivate", order->usage ? "Commercial" : "Private"),
        yokipet_i18n_get(v->app->i18n, order->free ? "pages.preference.schedule.priceFree" :
            "pages.preference.schedule.pricePaid", order->free ? "Free" : "Paid"),
        yokipet_schedule_option_label(v->app, false, order->source),
        yokipet_schedule_option_label(v->app, true, order->category)
    };
    for (int i = 0; i < 4; ++i) {
        float reserve = (3 - i) * 38.0f;
        float width = NK_MIN(body.w - reserve,
            font->width(font->userdata, font->height, tags[i], nk_strlen(tags[i])) + 18);
        if (width < 18) break;
        struct nk_rect chip = nk_rect(body.x, body.y, width, ORDER_TAG_HEIGHT);
        struct nk_color wash = (i%2) ? p.hover_pink : p.lavender_wash;
        yokipet_ui_paint_pill(ctx,chip,wash,p.surface);
        nk_draw_text(canvas, nk_rect(chip.x+9, chip.y+1, width-18, 20), tags[i],
            nk_strlen(tags[i]), font, clear, p.text);
        body.x += width + 6;
        body.w -= width + 6;
    }
}

bool yokipet_studio_recovery(YokiPetPreferences *v, struct nk_context *ctx, bool orders) {
    YokiPetApp *app = v->app;
    if (!(orders ? app->schedule_load_failed : app->alarms_load_failed)) return false;
    YokiPetUIPalette p = yokipet_ui_palette(yokipet_ui_dark(ctx));
    nk_layout_row_dynamic(ctx, 36, 1);
    nk_label_colored(ctx, orders ? label(v, "scheduleError", "Cannot read schedule.json") :
        label(v, "alarmsError", "Cannot read alarms.json"), NK_TEXT_CENTERED, p.danger);
    nk_layout_row_dynamic(ctx, 32, 1);
    nk_label_colored(ctx, label(v, "protected", "Original file protected. Repair it and retry."),
        NK_TEXT_CENTERED, p.muted);
    nk_layout_row_dynamic(ctx, 38, 2);
    if (button(ctx, label(v, "openData", "Open data folder"), BTN_OUTLINE, p) &&
        !yokipet_platform_open_directory(app->data_root))
        yokipet_preferences_notice_show_window(v, app->data_root, true);
    if (button(ctx, label(v, "retry", "Retry"), BTN_ROSE, p)) {
        if (!yokipet_studio_load(app, orders ? YOKIPET_STORE_SCHEDULE : YOKIPET_STORE_ALARMS))
            yokipet_preferences_notice_show_window(v, label(v, "retryError", "File still unreadable."), true);
        v->font_reload_pending = true;
        v->render_dirty = true;
    }
    return true;
}

/* The rightmost button becomes Cancel so a double tap cannot confirm deletion. */
static bool confirm_delete(YokiPetPreferences *v, struct nk_context *ctx,
    const YokiPetScheduleEntry *order, YokiPetUIPalette p) {
    const struct nk_user_font *font = yokipet_ui_caption_font(ctx);
    const char *remove = yokipet_i18n_get(v->app->i18n, "native.delete", "Delete");
    const char *cancel = yokipet_i18n_get(v->app->i18n, "native.cancel", "Cancel");
    const char *question = label(v, "confirmOrder", "Delete from schedule?");
    float height = order->details[0] ? 90.f : 68.f;
    struct nk_rect card;
    nk_layout_space_begin(ctx, NK_DYNAMIC, height + 16, 3);
    nk_layout_space_push(ctx, nk_rect(0, 0, 1, 1));
    if (nk_widget(&card, ctx) == NK_WIDGET_INVALID || card.w <= 0) {
        nk_layout_space_end(ctx);
        return false;
    }
    float row = card.h;
    card.h -= 16;
    struct nk_command_buffer *canvas = nk_window_get_canvas(ctx);
    yokipet_ui_paint_rounded_surface(ctx,card,18,p.danger_background);
    float width = NK_MIN(card.w * .26f, NK_MAX(92.f, 24 + NK_MAX(
        font->width(font->userdata, font->height, remove, nk_strlen(remove)),
        font->width(font->userdata, font->height, cancel, nk_strlen(cancel)))));
    struct nk_rect text = nk_rect(card.x + 14, card.y + card.h * .5f - 23, card.w - 2*width - 46, 22);
    char title[YOKIPET_SCHEDULE_TITLE_CAP + 4];
    yokipet_schedule_text_fit(&v->schedule.font, order->title, 20, v->ui.raster_scale,
        text.w, title, sizeof(title));
    if (!yokipet_schedule_text_draw(&v->schedule.font, canvas, text, title, 20,
        v->ui.raster_scale, p.text, false))
        nk_draw_text(canvas, text, title, nk_strlen(title), font, nk_rgba(0,0,0,0), p.text);
    text.y += 24;
    nk_draw_text(canvas, text, question, nk_strlen(question), font, nk_rgba(0,0,0,0), p.danger);
    nk_style_push_font(ctx, font);
    struct nk_rect slot = nk_rect(1 - (2*width + 20) / card.w,
        (card.h - 36) / (2*row), width / card.w, 36 / row);
    nk_layout_space_push(ctx, slot);
    bool confirmed = button(ctx,remove,BTN_DANGER,p);
    slot.x = 1 - (width + 12) / card.w;
    nk_layout_space_push(ctx, slot);
    yokipet_ui_cursor_hover_widget(ctx, YOKIPET_UI_CURSOR_POINTER);
    if (button(ctx, cancel, BTN_OUTLINE, p) || confirmed) {
        v->pending_delete_id = 0;
        v->render_dirty = true;
    }
    nk_style_pop_font(ctx);
    nk_layout_space_end(ctx);
    return confirmed;
}

static bool timeline_card(YokiPetPreferences *v, struct nk_context *ctx,
    const YokiPetScheduleEntry *order, const char *name_text, const char *date, const char *status, int amount, const char *unit,
    struct nk_color fill, const char *action, YokiPetUIPalette p) {
    const struct nk_user_font *font = yokipet_ui_caption_font(ctx);
    const float card_gap = 16.0f;
    struct nk_rect card;
    float height = order ? (order->details[0] ? 90.f : 68.f) : 72.f;
    nk_layout_space_begin(ctx, NK_DYNAMIC, height + card_gap, 2);
    nk_layout_space_push(ctx, nk_rect(0, 0, 1, 1));
    if (nk_widget(&card, ctx) == NK_WIDGET_INVALID || card.w <= 0) {
        nk_layout_space_end(ctx);
        return false;
    }
    struct nk_command_buffer *canvas = nk_window_get_canvas(ctx);
    float row_height = card.h;
    card.h -= card_gap;
    if (order) yokipet_ui_paint_rounded_surface(ctx,card,18,fill);
    else yokipet_ui_card(ctx,card,p);
    float button_width = NK_MIN(card.w * .46f,
        font->width(font->userdata, font->height, action, nk_strlen(action)) + 38);
    char number[24];
    snprintf(number, sizeof(number), "%d", amount);
    const struct nk_user_font *big = yokipet_ui_hero_font(ctx);
    float number_w = big->width(big->userdata, big->height, number, nk_strlen(number));
    float unit_w = font->width(font->userdata, font->height, unit, nk_strlen(unit));
    float status_w = font->width(font->userdata, font->height, status, nk_strlen(status));
    float right = card.x + card.w - button_width - 28;
    float number_line_w = number_w + 6 + unit_w;
    float meta_w = NK_MAX(number_line_w, status_w);
    float meta_x = right - meta_w;
    float text_width = NK_MAX(0, meta_x - card.x - 40);
    float date_w = font->width(font->userdata, font->height, date, nk_strlen(date));
    float name_w = order ? NK_MAX(0, text_width - 12 - date_w) : text_width;
    char title[YOKIPET_ALARM_TEXT + 4];
    yokipet_schedule_text_fit(&v->schedule.font, name_text, 20, v->ui.raster_scale,
        name_w, title, sizeof(title));
    struct nk_rect name = nk_rect(card.x + 20,card.y + (card.h-50)*.5f,name_w,28);
    struct nk_color clear = nk_rgba(0,0,0,0);
    if (order) {
        int block_height = ORDER_HEADER_ROW + ORDER_TAG_HEIGHT + (order->details[0] ? ORDER_DETAILS_ROW : 0);
        name.y = card.y + (card.h - block_height) * .5f;
        name.h = 22;
        float title_w = NK_MIN(name_w, yokipet_schedule_text_width(&v->schedule.font, title, 20, v->ui.raster_scale));
        order_body(v, ctx, order, nk_rect(name.x, name.y + ORDER_HEADER_ROW, text_width, 20), p);
        nk_draw_text(canvas, nk_rect(name.x + title_w + 12, name.y, date_w + 2, name.h),
            date, nk_strlen(date), font, clear, p.muted);
    } else {
        nk_draw_text(canvas,nk_rect(name.x,name.y+26,text_width,22),date,
            nk_strlen(date),font,clear,p.muted);
    }
    if (!yokipet_schedule_text_draw(&v->schedule.font, canvas, name, title,
        20, v->ui.raster_scale, p.text, false))
        nk_draw_text(canvas, name, title, nk_strlen(title), font, clear, p.text);
    float meta_y = card.y + (card.h - 64.f) * .5f;
    nk_draw_text(canvas, nk_rect(right - status_w, meta_y + 5, status_w + 1, 22), status,
        nk_strlen(status), font, clear, p.text);
    nk_draw_text(canvas, nk_rect(right - number_line_w, meta_y + 24, number_w + 2, 40), number,
        nk_strlen(number), big, clear, p.text);
    nk_draw_text(canvas, nk_rect(right - unit_w, meta_y + 36, unit_w + 1, 22),
        unit, nk_strlen(unit), font, clear, p.text);

    const float button_height = 36.0f;
    nk_layout_space_push(ctx, nk_rect(1 - (button_width + 12) / card.w,
        (card.h - button_height) / (2 * row_height), button_width / card.w, button_height / row_height));
    bool remove = !order || order->end_day < yokipet_schedule_today();
    nk_style_push_font(ctx,font);
    bool clicked = button(ctx,action,remove ? BTN_DANGER : BTN_LILAC,p);
    nk_style_pop_font(ctx);
    nk_layout_space_end(ctx);
    return clicked;
}

static void orders(YokiPetPreferences *v, struct nk_context *ctx, YokiPetUIPalette p) {
    YokiPetSchedule *book = &v->app->schedule;
    YokiPetScheduleEntry *remaining[YOKIPET_SCHEDULE_CAP];
    size_t count = 0, pending = 0;
    for (size_t i = 0; i < book->count; ++i) {
        if (book->entries[i].progress==2) continue;
        if (book->entries[i].unscheduled) ++pending;
        else remaining[count++] = &book->entries[i];
    }
    char heading[128];
    const char *section = pending ? yokipet_i18n_get(v->app->i18n,
        "pages.preference.schedule.planned","Scheduled") : label(v,"orders","Unfinished orders");
    snprintf(heading, sizeof(heading), "%s (%zu)", section, count);
    nk_layout_row_dynamic(ctx, 32, pending ? 2 : 1);
    nk_style_push_font(ctx, yokipet_ui_label_font(ctx));
    nk_label_colored(ctx, heading, NK_TEXT_LEFT, p.text);
    nk_style_pop_font(ctx);
    if (pending) {
        char text[128];
        snprintf(text,sizeof(text),"%s (%zu)",yokipet_i18n_get(v->app->i18n,
            "pages.preference.schedule.pool","Unscheduled"),pending);
        const struct nk_user_font *font = yokipet_ui_caption_font(ctx);
        struct nk_rect r;
        if (nk_widget(&r,ctx)!=NK_WIDGET_INVALID) {
            float width = font->width(font->userdata,font->height,text,nk_strlen(text))+17;
            r.x += r.w-width;
            r.w = width;
            bool hot = nk_input_is_mouse_hovering_rect(&ctx->input,r) &&
                nk_input_is_mouse_hovering_rect(&ctx->input,nk_window_get_content_region(ctx));
            nk_draw_text(nk_window_get_canvas(ctx),nk_rect(r.x,r.y+(r.h-font->height)*.5f,
                r.w,font->height),text,nk_strlen(text),font,nk_rgba(0,0,0,0),hot ? p.accent_hover : p.accent);
            float x = r.x+r.w-9, y = r.y+r.h*.5f;
            nk_stroke_line(nk_window_get_canvas(ctx),x,y-4,x+4,y,1.5f,p.accent);
            nk_stroke_line(nk_window_get_canvas(ctx),x+4,y,x,y+4,1.5f,p.accent);
            if (hot) yokipet_ui_cursor_hover_rect(ctx,r,YOKIPET_UI_CURSOR_POINTER);
            if (hot && nk_input_is_mouse_click_in_rect(&ctx->input,NK_BUTTON_LEFT,r)) {
                v->page = 0;
                v->schedule.pool_collapsed = false;
                v->render_dirty = true;
            }
        }
    }
    if (!count) {
        if (pending) return;
        nk_layout_row_dynamic(ctx, 48, 1);
        nk_label_colored(ctx, label(v,"clear","All caught up!"), NK_TEXT_CENTERED, p.muted);
        return;
    }
    qsort(remaining, count, sizeof(remaining[0]), compare_deadlines);
    int today = yokipet_schedule_today();
    for (size_t i = 0; i < count; ++i) {
        YokiPetScheduleEntry *entry = remaining[i];
        bool upcoming = today < entry->start_day;
        int day = upcoming ? entry->start_day : entry->end_day;
        int days = day - today;
        const char *status = upcoming ? label(v,"untilStart","Starts in") :
            (days < 0 ? label(v,"overdue","Overdue by") : label(v,"untilEnd","Ends in"));
        char date[96];
        order_date_range(v, entry, date, sizeof(date));
        bool overdue = entry->end_day < today;
        const char *action = overdue ? label(v,"deleteOrder","Delete order") : label(v,"done","Mark done");
        if (overdue && v->pending_delete_id == entry->id) {
            if (!confirm_delete(v, ctx, entry, p)) continue;
        } else {
            if (!timeline_card(v, ctx, entry, entry->title, date, status, abs(days), label(v,"days","days"),
                yokipet_schedule_soft_color(entry->color, p.surface), action, p)) continue;
            v->pending_delete_id = overdue ? entry->id : 0;
            v->render_dirty = true;
            if (overdue) continue;
        }
        if (overdue) yokipet_schedule_remove_order(v->app,entry->id);
        else {
            YokiPetSchedule *copy = yokipet_schedule_begin_change(v->app);
            if (!copy) break;
            copy->entries[entry-book->entries].progress = 2;
            yokipet_schedule_commit(v->app,copy);
        }
        break; /* Removing an entry invalidates the sorted pointers. */
    }
}

static void event_input(struct nk_context *ctx, char *buffer, int size,
    nk_plugin_filter filter, YokiPetUIPalette p, bool focus) {
    if (focus) {
        nk_edit_focus(ctx,NK_EDIT_FIELD);
        ctx->current->edit.sel_start = 0;
        ctx->current->edit.cursor = ctx->current->edit.sel_end = nk_utf_len(buffer,nk_strlen(buffer));
        ctx->current->edit.scrollbar.x = ctx->current->edit.scrollbar.y = 0;
    }
    struct nk_rect r = nk_widget_bounds(ctx);
    bool active = ctx->current->edit.active && ctx->current->edit.name == ctx->current->edit.seq;
    if (active && p.effects)
        yokipet_ui_paint_rounded_surface(ctx,nk_rect(r.x-3,r.y-3,r.w+6,r.h+6),
            15,yokipet_ui_color_alpha(p.pink,.20f));
    yokipet_ui_paint_panel(ctx,r,12,p.field,active ? p.pink_hover : p.border_subtle);
    struct nk_style_edit saved = ctx->style.edit;
    ctx->style.edit.normal = ctx->style.edit.hover = ctx->style.edit.active =
        nk_style_item_color(nk_rgba(0,0,0,0));
    ctx->style.edit.border = 0;
    ctx->style.edit.padding = nk_vec2(18,(r.h-ctx->style.font->height)*.5f);
    ctx->style.edit.cursor_normal = ctx->style.edit.cursor_hover = p.accent;
    ctx->style.edit.selected_normal = ctx->style.edit.selected_hover = p.selection;
    ctx->style.edit.selected_text_normal = ctx->style.edit.selected_text_hover = p.text;
    nk_edit_string_zero_terminated(ctx,NK_EDIT_FIELD,buffer,size,filter);
    ctx->style.edit = saved;
}

static void event_form(YokiPetPreferences *v, struct nk_context *ctx, YokiPetUIPalette p) {
    /* Keep all three fields in the same edit context so Tab and Shift+Tab
       continue to visit them in order. */
    float available = nk_window_get_content_region(ctx).w;
    float width = NK_MIN(available,660.f);
    float x = (available-width)*.5f;
    float left = x+20, column = (width-56)*.5f, right = left+column+16;
    nk_layout_space_begin(ctx,NK_STATIC,264,9);
    nk_layout_space_push(ctx,nk_rect(x,10,width,246));
    struct nk_rect card;
    if (nk_widget(&card,ctx) == NK_WIDGET_INVALID) {
        nk_layout_space_end(ctx);
        return;
    }
    yokipet_ui_card(ctx,card,p);
    nk_layout_space_push(ctx,nk_rect(left,26,width-40,24));
    nk_label(ctx,label(v,"message","Event name"),NK_TEXT_LEFT);
    nk_layout_space_push(ctx,nk_rect(left,56,width-40,38));
    int focus = -1;
    if (nk_input_is_key_pressed(&ctx->input,NK_KEY_TAB)) {
        bool reverse = nk_input_is_key_down(&ctx->input,NK_KEY_SHIFT);
        focus = ctx->current->edit.active ?
            (int)((ctx->current->edit.name + (reverse ? 2 : 1)) % 3) :
            (reverse ? 2 : 0);
        nk_edit_unfocus(ctx);
    }
    event_input(ctx,v->alarm_text,sizeof(v->alarm_text),nk_filter_default,p,focus == 0);
    for (const char *s = v->alarm_text; *s;) {
        nk_rune rune;
        int length = nk_utf_decode(s, &rune, (int)strlen(s));
        if (length <= 0) break;
        s += length;
        if (rune < 128) continue;
        bool known = false;
        for (const nk_rune *range = v->glyph_ranges; *range; range += 2)
            if (rune >= range[0] && rune <= range[1]) { known = true; break; }
        if (!known) { v->font_reload_pending = true; v->render_dirty = true; break; }
    }
    nk_layout_space_push(ctx,nk_rect(left,108,column,24));
    nk_label(ctx,label(v,"date","Date (YYYY-MM-DD)"),NK_TEXT_LEFT);
    nk_layout_space_push(ctx,nk_rect(right,108,column,24));
    nk_label(ctx,label(v,"time","Time (HH:MM)"),NK_TEXT_LEFT);
    nk_layout_space_push(ctx,nk_rect(left,138,column,38));
    event_input(ctx,v->alarm_date,sizeof(v->alarm_date),nk_filter_ascii,p,focus == 1);
    nk_layout_space_push(ctx,nk_rect(right,138,column,38));
    event_input(ctx,v->alarm_clock,sizeof(v->alarm_clock),nk_filter_ascii,p,focus == 2);
    const char *save = label(v,"add","Save event");
    const struct nk_user_font *font = yokipet_ui_label_font(ctx);
    float save_w = NK_CLAMP(116.f,font->width(font->userdata,font->height,save,nk_strlen(save))+34,column);
    float cancel_w = NK_MIN(112.f,column);
    nk_layout_space_push(ctx,nk_rect(x+width-30-save_w-cancel_w,200,cancel_w,36));
    if (button(ctx, yokipet_i18n_get(v->app->i18n, "native.cancel", "Cancel"), BTN_OUTLINE, p)) {
        nk_edit_unfocus(ctx);
        v->event_form_open = false;
        v->render_dirty = true;
    }
    nk_layout_space_push(ctx,nk_rect(x+width-20-save_w,200,save_w,36));
    if (button(ctx,save,BTN_ROSE,p)) {
        int64_t due;
        YokiPetAlarms changed = v->app->alarms;
        if (!yokipet_alarm_time(v->alarm_date, v->alarm_clock, &due) || due <= time(NULL)) {
            yokipet_preferences_notice_show_window(v, label(v,"invalid","Choose a valid future date and time."), true);
        } else if (!yokipet_alarm_add(&changed, due, v->alarm_text)) {
            yokipet_preferences_notice_show_window(v, label(v,"invalidText","Enter an event name. Up to 64 events are supported."), true);
        } else if (yokipet_alarms_commit(v->app, &changed)) {
            nk_edit_unfocus(ctx);
            v->event_form_open = false;
        }
    }
    nk_layout_space_end(ctx);
}

static void events(YokiPetPreferences *v, struct nk_context *ctx, YokiPetUIPalette p) {
    if (v->event_form_open) {
        event_form(v, ctx, p);
        return;
    }
    const struct nk_user_font *font = yokipet_ui_label_font(ctx);
    char create[96];
    snprintf(create,sizeof(create),"+  %s",label(v,"new","New event"));
    float w = NK_MAX(112.f,font->width(font->userdata,font->height,create,nk_strlen(create))+32);
    nk_layout_row_begin(ctx,NK_STATIC,36,2);
    nk_layout_row_push(ctx,NK_MAX(80,nk_window_get_content_region(ctx).w-w-10));
    nk_style_push_font(ctx,font);
    nk_label(ctx,label(v,"pending","Scheduled events"),NK_TEXT_LEFT);
    nk_layout_row_push(ctx,w);
    bool add = button(ctx,create,BTN_LILAC,p);
    nk_style_pop_font(ctx);
    if (add) {
        char date[32];
        yokipet_alarm_format(time(NULL) + 300, date, sizeof(date));
        snprintf(v->alarm_date, sizeof(v->alarm_date), "%.10s", date);
        snprintf(v->alarm_clock, sizeof(v->alarm_clock), "%.5s", strlen(date) >= 16 ? date + 11 : "");
        v->alarm_text[0] = 0;
        v->event_form_open = true;
        v->render_dirty = true;
    }
    nk_layout_row_end(ctx);
    if (!v->app->alarms.count) {
        nk_layout_row_dynamic(ctx, 40, 1);
        nk_label_colored(ctx, label(v,"empty","No upcoming events"), NK_TEXT_CENTERED, p.muted);
    }
    for (int i = 0; i < v->app->alarms.count; ++i) {
        const YokiPetAlarm *a = &v->app->alarms.items[i];
        char date[32];
        yokipet_alarm_format(a->due, date, sizeof(date));
        char day_text[11];
        snprintf(day_text, sizeof(day_text), "%.10s", date);
        int day = 0;
        yokipet_schedule_parse_date(day_text, &day);
        int delta = day - yokipet_schedule_today();
        int64_t seconds = a->due - (int64_t)time(NULL);
        int amount = delta;
        const char *unit = label(v,"days","days");
        if (delta <= 0) {
            seconds = NK_MAX(0, seconds);
            if (seconds >= 3600) { amount = (int)(seconds / 3600); unit = label(v,"hours","hours"); }
            else { amount = (int)((seconds + 59)/60); unit = label(v,"minutes","minutes"); }
        }
        if (timeline_card(v,ctx,NULL,a->text,date,label(v,"untilStart","Starts in"),amount,unit,
            p.field,yokipet_i18n_get(v->app->i18n,"native.delete","Delete"),p)) {
            YokiPetAlarms changed = v->app->alarms;
            yokipet_alarm_remove(&changed, i);
            yokipet_alarms_commit(v->app, &changed);
            break;
        }
    }
}


void yokipet_alarm_panel(YokiPetPreferences *v, struct nk_context *ctx) {
    YokiPetUIPalette p = yokipet_ui_palette(yokipet_ui_dark(ctx));
    const char *tabs[] = {label(v,"orders","Unfinished orders"), label(v,"title","Events")};
    nk_layout_row_dynamic(ctx,42,1);
    struct nk_rect track;
    if (nk_widget(&track,ctx) != NK_WIDGET_INVALID) {
        struct nk_command_buffer *cv = nk_window_get_canvas(ctx);
        int hovered = -1;
        for (int i=0; i<2; ++i) {
            struct nk_rect hit = yokipet_ui_segment(track,2,(float)i);
            if (!nk_input_is_mouse_hovering_rect(&ctx->input,hit) ||
                !nk_input_is_mouse_hovering_rect(&ctx->input,cv->clip)) continue;
            hovered = i;
            yokipet_ui_cursor_hover_rect(ctx,hit,YOKIPET_UI_CURSOR_POINTER);
            if (v->alarm_tab != i && nk_input_is_mouse_click_in_rect(&ctx->input,NK_BUTTON_LEFT,hit)) {
                v->pending_delete_id = 0;
                v->alarm_tab = i;
                nk_edit_unfocus(ctx);
                v->render_dirty = true;
            }
        }
        float position = yokipet_ui_animate_eased(ctx,"events-tab",(float)v->alarm_tab,210,YOKIPET_UI_EASE_STANDARD);
        yokipet_ui_segments(ctx,track,p,2,position,hovered);
        for (int i=0; i<2; ++i) {
            struct nk_rect r = yokipet_ui_segment(track,2,(float)i);
            const struct nk_user_font *font = i==v->alarm_tab ? yokipet_ui_label_font(ctx) : ctx->style.font;
            struct nk_color ink = i==v->alarm_tab ? (p.effects ? p.accent : p.accent_text)
                : (i==hovered ? p.violet : p.text);
            int n = nk_strlen(tabs[i]);
            float w = font->width(font->userdata,font->height,tabs[i],n);
            nk_draw_text(cv,nk_rect(r.x+NK_MAX(0.f,(r.w-w)*.5f),r.y+(r.h-font->height)*.5f,
                NK_MIN(w+2,r.w),font->height),tabs[i],n,font,nk_rgba(0,0,0,0),ink);
        }
    }
    if (yokipet_studio_recovery(v, ctx, v->alarm_tab == 0)) return;
    if (v->alarm_tab == 0) orders(v,ctx,p);
    else events(v,ctx,p);
}
