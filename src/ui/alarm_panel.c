#include "preferences_state.h"
#include "preferences_widgets.h"
#include "preferences_notice.h"
#include "ui_catime.h"
#include "../runtime/alarms.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static const char *label(YokiPetPreferences *v, const char *key, const char *fallback) {
    char path[80];
    snprintf(path, sizeof(path), "native.alarm.%s", key);
    return yokipet_i18n_get(v->app->i18n, path, fallback);
}

static bool button(struct nk_context *ctx, const char *text, bool selected, YokiPetUIPalette p) {
    struct nk_style_button style = ctx->style.button;
    style.rounding = 12;
    style.border = 1;
    style.border_color = selected ? p.pink : p.border_subtle;
    style.normal = nk_style_item_color(selected ? p.pink : p.field);
    style.hover = nk_style_item_color(selected ? p.pink_hover : p.hover);
    style.active = nk_style_item_color(p.accent);
    style.text_normal = selected ? nk_rgb(255,255,255) : p.text;
    style.text_hover = style.text_normal;
    return nk_button_label_styled(ctx, &style, text) != 0;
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
    const int colors[] = {3, 2, 1, 5};
    for (int i = 0; i < 4; ++i) {
        float reserve = (3 - i) * 38.0f;
        float width = NK_MIN(body.w - reserve,
            font->width(font->userdata, font->height, tags[i], nk_strlen(tags[i])) + 18);
        if (width < 18) break;
        struct nk_rect chip = nk_rect(body.x, body.y, width, ORDER_TAG_HEIGHT);
        nk_fill_rect(canvas, chip, 9, yokipet_schedule_soft_color(colors[i], p.surface));
        nk_stroke_rect(canvas, chip, 9, 1.25f, nk_rgb(255, 255, 255));
        nk_draw_text(canvas, nk_rect(chip.x+9, chip.y+1, width-18, 20), tags[i],
            nk_strlen(tags[i]), font, clear, p.text);
        body.x += width + 6;
        body.w -= width + 6;
    }
}

static bool timeline_card(YokiPetPreferences *v, struct nk_context *ctx,
    const YokiPetScheduleEntry *order, const char *name_text, const char *date, const char *status, int amount, const char *unit,
    struct nk_color fill, const char *action, YokiPetUIPalette p) {
    const struct nk_user_font *font = yokipet_ui_caption_font(ctx);
    const float card_gap = 12.0f;
    struct nk_rect card;
    float height = order ? (order->details[0] ? 82.0f : 60.0f) : 64.0f;
    nk_layout_space_begin(ctx, NK_DYNAMIC, height + card_gap, 2);
    nk_layout_space_push(ctx, nk_rect(0, 0, 1, 1));
    if (nk_widget(&card, ctx) == NK_WIDGET_INVALID || card.w <= 0) {
        nk_layout_space_end(ctx);
        return false;
    }
    struct nk_command_buffer *canvas = nk_window_get_canvas(ctx);
    float row_height = card.h;
    card.h -= card_gap;
    nk_fill_rect(canvas, card, 10, fill);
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
    float text_width = NK_MAX(0, meta_x - card.x - 28);
    float date_w = font->width(font->userdata, font->height, date, nk_strlen(date));
    float name_w = order ? NK_MAX(0, text_width - 12 - date_w) : text_width;
    char title[YOKIPET_ALARM_TEXT + 4];
    yokipet_schedule_text_fit(&v->schedule.font, name_text, 20, v->ui.raster_scale,
        name_w, title, sizeof(title));
    struct nk_rect name = nk_rect(card.x + 14, card.y + 6, name_w, 28);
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
        nk_draw_text(canvas, nk_rect(name.x, card.y + 34, text_width, 22), date,
            nk_strlen(date), font, clear, p.text);
    }
    if (!yokipet_schedule_text_draw(&v->schedule.font, canvas, name, title,
        20, v->ui.raster_scale, p.text, false))
        nk_draw_text(canvas, name, title, nk_strlen(title), font, clear, p.text);
    float meta_y = card.y + (order ? (card.h - 64.0f) * .5f : 0);
    nk_draw_text(canvas, nk_rect(right - status_w, meta_y + 5, status_w + 1, 22), status,
        nk_strlen(status), font, clear, p.text);
    nk_draw_text(canvas, nk_rect(right - number_line_w, meta_y + 24, number_w + 2, 40), number,
        nk_strlen(number), big, clear, p.text);
    nk_draw_text(canvas, nk_rect(right - unit_w, meta_y + 36, unit_w + 1, 22),
        unit, nk_strlen(unit), font, clear, p.text);

    const float button_height = 36.0f;
    nk_layout_space_push(ctx, nk_rect(1 - (button_width + 12) / card.w,
        (card.h - button_height) / (2 * row_height), button_width / card.w, button_height / row_height));
    struct nk_style_button style = ctx->style.button;
    style.rounding = 8;
    style.border = 0;
    style.normal = nk_style_item_color(p.surface);
    style.hover = nk_style_item_color(p.hover);
    style.active = nk_style_item_color(p.selection);
    style.text_normal = style.text_hover = style.text_active = p.text;
    nk_style_push_font(ctx, font);
    yokipet_ui_cursor_hover_widget(ctx, YOKIPET_UI_CURSOR_POINTER);
    bool clicked = nk_button_label_styled(ctx, &style, action) != 0;
    nk_style_pop_font(ctx);
    nk_layout_space_end(ctx);
    return clicked;
}

static void orders(YokiPetPreferences *v, struct nk_context *ctx, YokiPetUIPalette p) {
    YokiPetSchedule *book = &v->app->schedule;
    YokiPetScheduleEntry *remaining[YOKIPET_SCHEDULE_CAP];
    size_t count = 0;
    for (size_t i = 0; i < book->count; ++i)
        if (book->entries[i].progress != 2) remaining[count++] = &book->entries[i];
    char heading[128];
    snprintf(heading, sizeof(heading), "%s (%zu)", label(v,"orders","Unfinished orders"), count);
    yokipet_pref_section(ctx, heading);
    if (!count) {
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
        if (!timeline_card(v, ctx, entry, entry->title, date, status, abs(days), label(v,"days","days"),
            yokipet_schedule_soft_color(entry->color, p.surface), action, p)) continue;
        YokiPetScheduleEntry original = *entry;
        size_t following = (size_t)(book->entries + book->count - entry - 1);
        if (overdue) {
            memmove(entry, entry + 1, following * sizeof(*entry));
            --book->count;
        } else {
            entry->progress = 2;
        }
        YokiPetError error = {0};
        if (yokipet_schedule_save(v->app->schedule_path, book, &error) != YOKIPET_OK) {
            if (overdue) {
                memmove(entry + 1, entry, following * sizeof(*entry));
                ++book->count;
            }
            *entry = original;
            yokipet_preferences_notice_show_window(v, error.message, true);
        }
        v->render_dirty = true;
        v->app->alarm_check_ms = 0;
        break; /* Removing an entry invalidates the sorted pointers. */
    }
}

static void event_form(YokiPetPreferences *v, struct nk_context *ctx, YokiPetUIPalette p) {
    nk_layout_row_dynamic(ctx, 24, 1);
    nk_label(ctx, label(v,"message","Event name"), NK_TEXT_LEFT);
    nk_layout_row_dynamic(ctx, 42, 1);
    nk_edit_string_zero_terminated(ctx, NK_EDIT_FIELD, v->alarm_text, sizeof(v->alarm_text), nk_filter_default);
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
    nk_layout_row_dynamic(ctx, 24, 2);
    nk_label(ctx, label(v,"date","Date (YYYY-MM-DD)"), NK_TEXT_LEFT);
    nk_label(ctx, label(v,"time","Time (HH:MM)"), NK_TEXT_LEFT);
    nk_layout_row_dynamic(ctx, 38, 2);
    nk_edit_string_zero_terminated(ctx, NK_EDIT_FIELD, v->alarm_date, sizeof(v->alarm_date), nk_filter_ascii);
    nk_edit_string_zero_terminated(ctx, NK_EDIT_FIELD, v->alarm_clock, sizeof(v->alarm_clock), nk_filter_ascii);
    nk_layout_row_dynamic(ctx, 40, 2);
    if (button(ctx, yokipet_i18n_get(v->app->i18n, "native.cancel", "Cancel"), false, p)) {
        nk_edit_unfocus(ctx);
        v->event_form_open = false;
        v->render_dirty = true;
    }
    if (button(ctx, label(v,"add","Save event"), true, p)) {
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
}

static void events(YokiPetPreferences *v, struct nk_context *ctx, YokiPetUIPalette p) {
    if (v->event_form_open) {
        event_form(v, ctx, p);
        return;
    }
    nk_layout_row_begin(ctx, NK_STATIC, 36, 2);
    nk_layout_row_push(ctx, NK_MAX(80, nk_window_get_content_region(ctx).w - 52));
    nk_label(ctx, label(v,"pending","Scheduled events"), NK_TEXT_LEFT);
    nk_layout_row_push(ctx, 36);
    nk_style_push_vec2(ctx, &ctx->style.button.padding, nk_vec2(0, 0));
    yokipet_ui_cursor_hover_widget(ctx, YOKIPET_UI_CURSOR_POINTER);
    bool add = button(ctx, "+", true, p);
    nk_style_pop_vec2(ctx);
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
    nk_layout_row_dynamic(ctx, 38, 2);
    for (int i = 0; i < 2; ++i) {
        if (button(ctx, tabs[i], v->alarm_tab == i, p) && v->alarm_tab != i) {
            v->alarm_tab = i;
            nk_edit_unfocus(ctx);
            v->render_dirty = true;
        }
    }
    if (v->alarm_tab == 0) orders(v,ctx,p);
    else events(v,ctx,p);
}
