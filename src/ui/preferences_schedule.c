#include "preferences_schedule.h"
#include "../runtime/studio_store.h"
#include "preferences_state.h"
#include "preferences_internal.h"
#include "preferences_notice.h"
#include "studio_ui.h"
#include "timer_mode.h"
#include "preferences_overlay.h"
#include "schedule_text.h"
#include "quick_reference.h"
#include "ui_backend.h"
#include "ui_catime.h"
#include "ui_icons.h"
#include "ui_paint.h"
#include "ui_animation.h"
#include "yokipet/i18n.h"
#include "yokipet/image.h"
#include "yokipet/file.h"
#include "yokipet/path.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SCHEDULE_DIALOG_WIDTH 660.0f
#define SCHEDULE_DIALOG_HEIGHT 600.0f
#define SCHEDULE_CONTENT_TOP 58.0f
#define SCHEDULE_FOOTER_HEIGHT 64.0f
#define SCHEDULE_CONTENT_HEIGHT 760.0f
#define SCHEDULE_AMOUNT_Y 186.0f
#define SCHEDULE_DETAILS_Y 406.0f
#define SCHEDULE_DETAILS_HEIGHT 120.0f
#define SCHEDULE_FIELD_FONT 18.0f
#define SCHEDULE_DETAIL_LINE 22.0f
#define SCHEDULE_MINI_ROWS 6

static const char *tr(YokiPetApp *app, const char *key, const char *fallback) {
    return yokipet_i18n_get(app->i18n, key, fallback);
}

const char *yokipet_schedule_option_label(YokiPetApp *app, bool category, int index) {
    static const char *const keys[][3] = {
        {"pages.preference.schedule.sourceBilibili", "pages.preference.schedule.sourceHuajia", "pages.preference.schedule.sourceMili"},
        {"pages.preference.schedule.categoryChibi", "pages.preference.schedule.categoryHalf", "pages.preference.schedule.categoryFull"}
    };
    static const char *const names[][3] = {{"Bilibili", "Huajia", "Mili"}, {"Chibi", "Half", "Full"}};
    if (index < 0) return "";
    if (index < YOKIPET_SCHEDULE_DEFAULT_OPTION_COUNT)
        return tr(app, keys[category][index], names[category][index]);
    const char *custom = yokipet_schedule_custom_option(&app->schedule, category,
        index - YOKIPET_SCHEDULE_DEFAULT_OPTION_COUNT);
    return custom ? custom : "";
}

static struct nk_color alpha(struct nk_color color, float amount) {
    return yokipet_preferences_overlay_alpha(color, amount);
}

struct nk_color yokipet_schedule_color(int index) {
    static const nk_byte colors[YOKIPET_SCHEDULE_COLOR_COUNT][3] = {
        {186, 186, 190}, {143, 211, 239}, {159, 224, 159}, {217, 166, 245},
        {245, 184, 224}, {247, 201, 138}, {143, 224, 213}, {245, 166, 166}};
    if (index < 0) index = 0;
    if (index >= YOKIPET_SCHEDULE_COLOR_COUNT)
        index = YOKIPET_SCHEDULE_COLOR_COUNT - 1;
    return nk_rgb(colors[index][0], colors[index][1], colors[index][2]);
}

struct nk_color yokipet_schedule_soft_color(int index, struct nk_color surface) {
    return yokipet_ui_color_mix(yokipet_schedule_color(index), surface, .72f);
}

static bool hovering(struct nk_context *context, struct nk_rect bounds) {
    return nk_input_is_mouse_hovering_rect(&context->input, bounds);
}

static bool clicked(struct nk_context *context, struct nk_rect bounds) {
    return nk_input_is_mouse_hovering_rect(&context->input, bounds) &&
        nk_input_is_mouse_click_in_rect(&context->input, NK_BUTTON_LEFT, bounds);
}

static void draw_text(struct nk_command_buffer *canvas, struct nk_rect bounds,
    const char *value, const struct nk_user_font *font, struct nk_color color) {
    if (!canvas || !font || !value || !value[0]) return;
    nk_draw_text(canvas, bounds, value, nk_strlen(value), font,
        nk_rgba(0, 0, 0, 0), color);
}

static void draw_text_fit(struct nk_command_buffer *canvas,
    struct nk_rect bounds, const char *value, const struct nk_user_font *font,
    struct nk_color color) {
    if (!canvas || !font || !value || !value[0] || bounds.w <= 2.0f) return;
    int length = nk_strlen(value);
    if (length <= 0) return;
    if (font->width(font->userdata, font->height, value, length) <= bounds.w) {
        nk_draw_text(canvas, bounds, value, length, font,
            nk_rgba(0, 0, 0, 0), color);
        return;
    }
    char buffer[256];
    int bytes = 0;
    static const char ellipsis[] = "\xE2\x80\xA6";
    while (bytes < length && bytes + 4 < (int)sizeof(buffer)) {
        nk_rune rune = 0;
        int consumed = nk_utf_decode(value + bytes, &rune, length - bytes);
        if (consumed <= 0) break;
        int next = bytes + consumed;
        memcpy(buffer, value, (size_t)next);
        memcpy(buffer + next, ellipsis, 3);
        if (font->width(font->userdata, font->height, buffer, next + 3) >
            bounds.w) break;
        bytes = next;
    }
    if (bytes <= 0) return;
    memcpy(buffer, value, (size_t)bytes);
    memcpy(buffer + bytes, ellipsis, 3);
    nk_draw_text(canvas, bounds, buffer, bytes + 3, font,
        nk_rgba(0, 0, 0, 0), color);
}

static void draw_text_center(struct nk_command_buffer *canvas,
    struct nk_rect bounds, const char *value,
    const struct nk_user_font *font, struct nk_color color) {
    if (!canvas || !font || !value || !value[0]) return;
    float width = font->width(font->userdata, font->height, value,
        nk_strlen(value));
    draw_text(canvas, nk_rect(bounds.x + (bounds.w - width) * .5f,
        bounds.y + (bounds.h - font->height) * .5f, width + 1.0f, font->height),
        value, font, color);
}

static void draw_chevron(struct nk_command_buffer *canvas,
    struct nk_rect bounds, bool right, struct nk_color color) {
    float x = bounds.x + bounds.w * .5f, y = bounds.y + bounds.h * .5f;
    float direction = right ? 1.0f : -1.0f;
    nk_stroke_line(canvas, x - direction * 3.0f, y - 5.0f,
        x + direction * 3.0f, y, 1.8f, color);
    nk_stroke_line(canvas, x + direction * 3.0f, y,
        x - direction * 3.0f, y + 5.0f, 1.8f, color);
}

void yokipet_month_title(YokiPetApp *app, int year, int month, char *text,
    size_t capacity) {
    YokiPetLanguage language = app ? app->config.app.language :
        YOKIPET_LANG_EN_US;
    if (language == YOKIPET_LANG_ZH_CN || language == YOKIPET_LANG_ZH_TW ||
        language == YOKIPET_LANG_JA_JP || language == YOKIPET_LANG_KO_KR)
        snprintf(text, capacity, "%d年%d月", year, month);
    else
        snprintf(text, capacity, "%04d-%02d", year, month);
}

void yokipet_weekday_labels(YokiPetApp *app, const char *labels[7],
    char storage[7][16]) {
    const char *source = tr(app, "pages.preference.schedule.weekdays",
        "Sun Mon Tue Wed Thu Fri Sat");
    int index = 0;
    const char *cursor = source;
    while (*cursor && index < 7) {
        while (*cursor == ' ') cursor++;
        const char *start = cursor;
        while (*cursor && *cursor != ' ') cursor++;
        size_t length = (size_t)(cursor - start);
        if (length >= sizeof(storage[0])) {
            length = sizeof(storage[0]) - 1;
            while (length > 0 && ((unsigned char)start[length] & 0xc0) == 0x80)
                length--;
        }
        memcpy(storage[index], start, length);
        storage[index][length] = '\0';
        labels[index] = storage[index];
        index++;
    }
    static const char *fallback[7] = {"S", "M", "T", "W", "T", "F", "S"};
    while (index < 7) {
        labels[index] = fallback[index];
        ++index;
    }
}

static void schedule_month(YokiPetSchedulePage *page) {
    int today = yokipet_schedule_today();
    int year = 1970, month = 1, day = 1;
    yokipet_schedule_civil_from_days(today, &year, &month, &day);
    page->year = year;
    page->month = month;
}

void yokipet_schedule_page_init(YokiPetSchedulePage *page,
    YokiPetApp *app, YokiPetPreferences *host) {
    if (!page) return;
    memset(page, 0, sizeof(*page));
    page->app = app;
    page->host = host;
    page->color = 1;
    page->start_day = yokipet_schedule_today();
    page->end_day = page->start_day;
    page->focus_field = 1;
    schedule_month(page);
    page->initialized = true;
}

void yokipet_preferences_page_schedule(YokiPetPreferences *value,
    struct nk_context *context) {
    if (!value || yokipet_studio_recovery(value, context, true)) return;
    yokipet_schedule_page_draw(&value->schedule, value, context);
}

/* ---------------------------------------------------------------- dialog */

static void schedule_dirty(YokiPetSchedulePage *page) {
    if (page && page->host) page->host->render_dirty = true;
}

static struct nk_color fade(YokiPetSchedulePage *page,
    struct nk_color color) {
    float opacity = page ? page->opacity : 1.0f;
    if (opacity < 0.0f) opacity = 0.0f;
    if (opacity > 1.0f) opacity = 1.0f;
    return nk_rgba(color.r, color.g, color.b,
        (nk_byte)((float)color.a * opacity + .5f));
}

static void clear_image_textures(YokiPetSchedulePage *page) {
    for (int i = 0; i < YOKIPET_SCHEDULE_IMAGE_CAP; ++i) {
        if (page->image_textures[i]) {
            glDeleteTextures(1, &page->image_textures[i]);
            page->image_textures[i] = 0;
        }
        page->image_widths[i] = 0;
        page->image_heights[i] = 0;
    }
}

/* Only discard copies made by this draft. Never delete a picker source
 * or a file referenced by a previously saved order. */
static void discard_new_image(YokiPetSchedulePage *page, size_t index) {
    if (page->new_image[index]) {
        if (!yokipet_file_remove(page->draft_images[index]))
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Could not remove temporary order image");
        page->new_image[index] = false;
    }
}

static const char *image_extension(const char *path) {
    const char *dot = path ? strrchr(path, '.') : NULL;
    if (!dot || !dot[1]) return NULL;
    static const char *allowed[] = {".png", ".jpg", ".jpeg", ".webp", ".bmp"};
    for (size_t i = 0; i < sizeof(allowed) / sizeof(allowed[0]); ++i) {
        const char *left = dot, *right = allowed[i];
        bool match = true;
        while (*right) {
            char value = *left;
            if (value >= 'A' && value <= 'Z') value = (char)(value - 'A' + 'a');
            if (!*left || value != *right) { match = false; break; }
            left++; right++;
        }
        if (match && !*left) return allowed[i];
    }
    return NULL;
}

static void attach_image(YokiPetSchedulePage *page, const char *source) {
    YokiPetApp *app = page ? page->app : NULL;
    if (!app) return;
    if (page->draft_image_count >= YOKIPET_SCHEDULE_IMAGE_CAP) {
        yokipet_preferences_notice_show_window(page->host, tr(app,
            "pages.preference.schedule.imagesFull",
            "You can add up to 3 images"), true);
        return;
    }
    const char *extension = image_extension(source);
    if (!extension || !yokipet_path_is_file(source)) {
        yokipet_preferences_notice_show_window(page->host, tr(app,
            "pages.preference.schedule.imageInvalid",
            "Choose a PNG, JPG, WEBP or BMP image"), true);
        return;
    }
    char directory[YOKIPET_PATH_CAP], target[YOKIPET_PATH_CAP];
    char name[96];
    snprintf(name, sizeof(name), "order-%llu-%zu%s",
        (unsigned long long)SDL_GetTicksNS(), page->draft_image_count,
        extension);
    if (!yokipet_path_join(directory, sizeof(directory), app->data_root,
        "schedule-images") || !yokipet_path_create_directory(directory) ||
        !yokipet_path_join(target, sizeof(target), directory, name) ||
        strlen(target) >= YOKIPET_SCHEDULE_IMAGE_PATH_CAP || !yokipet_path_is_missing(target) ||
        !yokipet_path_copy_file(source, target)) {
        yokipet_preferences_notice_show_window(page->host, tr(app,
            "pages.preference.schedule.imageFailed",
            "Could not add the image"), true);
        return;
    }
    snprintf(page->draft_images[page->draft_image_count],
        sizeof(page->draft_images[page->draft_image_count]), "%s", target);
    page->new_image[page->draft_image_count++] = true;
    /* Rebuild textures when rendering with the studio's GL context. */
    page->images_dirty = true;
    page->scroll_to_images = true;
    schedule_dirty(page);
}

bool yokipet_schedule_drop_file(YokiPetSchedulePage *page,
    const char *path) {
    if (!page || !page->app || page->app->schedule_load_failed ||
        page->closing_ns || page->confirm_delete) return false;
    if (!path || !path[0]) return false;
    if (!image_extension(path) || !yokipet_path_is_file(path)) {
        if (page->app)
            yokipet_preferences_notice_show_window(page->host, tr(page->app,
                "pages.preference.schedule.imageInvalid",
                "Choose a PNG, JPG, WEBP or BMP image"), true);
        return true;
    }
    if (!page->dialog_open) yokipet_schedule_dialog_open(page);
    attach_image(page, path);
    return true;
}

static void open_image_dialog(YokiPetSchedulePage *page) {
    if (!page || !page->host || !page->host->window ||
        page->draft_image_count >= YOKIPET_SCHEDULE_IMAGE_CAP) return;
    yokipet_preferences_pick_file(page->host->import_dialog, page->host->window,
        YOKIPET_FILE_ORDER_IMAGE, page->opened_ns);
}

static void remove_image(YokiPetSchedulePage *page, size_t index) {
    if (!page || index >= page->draft_image_count) return;
    discard_new_image(page, index);
    for (size_t i = index; i + 1 < page->draft_image_count; ++i) {
        snprintf(page->draft_images[i], sizeof(page->draft_images[i]), "%s",
            page->draft_images[i + 1]);
        page->new_image[i] = page->new_image[i + 1];
    }
    page->new_image[--page->draft_image_count] = false;
    page->draft_images[page->draft_image_count][0] = '\0';
    page->images_dirty = true;
    schedule_dirty(page);
}

static void ensure_image_textures(YokiPetSchedulePage *page) {
    if (!page->images_dirty) return;
    clear_image_textures(page);
    for (size_t i = 0; i < page->draft_image_count; ++i) {
        YokiPetError error = {0};
        int width = 0, height = 0;
        page->image_textures[i] = yokipet_image_texture_thumbnail(
            page->draft_images[i], 96, 96, &width, &height, &error);
        page->image_widths[i] = width;
        page->image_heights[i] = height;
    }
    page->images_dirty = false;
}

static void dialog_reset(YokiPetSchedulePage *page) {
    for (size_t i = 0; i < page->draft_image_count; ++i) discard_new_image(page, i);
    page->scroll_to_images = false;
    page->drag = (YokiPetOrderDrag){0};
    page->cancel_release = false;
    page->unscheduled = false;
    clear_image_textures(page);
    page->dialog_open = false;
    page->opened_ns = 0;
    page->closing_ns = 0;
    page->title[0] = '\0';
    page->amount[0] = '\0';
    page->details[0] = '\0';
    page->focus_field = 0;
    page->name_error = false;
    page->picker_field = 0;
    page->dropdown_field = 0;
    page->option_field = 0;
    page->editing_id = 0;
    page->confirm_delete = false;
    page->progress = 0;
    page->draft_image_count = 0;
    for (size_t i = 0; i < YOKIPET_SCHEDULE_IMAGE_CAP; ++i)
        page->draft_images[i][0] = '\0';
    page->images_dirty = false;
    page->scroll = 0.0f;
    page->scroll_max = 0.0f;
    page->scroll_dragging = false;
    page->opacity = 1.0f;
    page->armed = false;
}

void yokipet_schedule_dialog_open(YokiPetSchedulePage *page) {
    if (!page || (page->app && page->app->schedule_load_failed)) return;
    dialog_reset(page);
    page->dialog_open = true;
    page->opened_ns = SDL_GetTicksNS();
    page->unscheduled = true;
    /* Only a seed for the date picker. Undated orders store no date. */
    page->start_day = yokipet_schedule_today();
    page->end_day = page->start_day;
    page->color = 1;
    page->usage = 0;
    page->free = false;
    page->source = 0;
    page->category = 0;
    page->focus_field = 1;
    int year = 1970, month = 1;
    yokipet_schedule_civil_from_days(page->start_day, &year, &month, NULL);
    page->picker_year = year;
    page->picker_month = month;
    schedule_dirty(page);
}

void yokipet_schedule_dialog_open_entry(YokiPetSchedulePage *page,
    uint32_t id) {
    if (!page || !page->app) return;
    YokiPetScheduleEntry *entry = yokipet_schedule_find(&page->app->schedule,
        id);
    if (!entry) return;
    dialog_reset(page);
    page->dialog_open = true;
    page->opened_ns = SDL_GetTicksNS();
    page->editing_id = id;
    snprintf(page->title, sizeof(page->title), "%s", entry->title);
    snprintf(page->details, sizeof(page->details), "%s", entry->details);
    page->unscheduled = entry->unscheduled;
    if (entry->unscheduled) {
        int offset = yokipet_schedule_span(entry)-1;
        int today = yokipet_schedule_today();
        page->start_day = NK_MIN(today,yokipet_schedule_days_from_civil(2999,12,31)-offset);
        page->end_day = page->start_day+offset;
    } else {
        page->start_day = entry->start_day;
        page->end_day = entry->end_day;
    }
    page->color = entry->color;
    page->usage = entry->usage;
    page->free = entry->free;
    page->source = entry->source;
    page->category = entry->category;
    page->progress = entry->progress;
    if (!entry->free && entry->price > 0.0)
        snprintf(page->amount, sizeof(page->amount), "%.2f", entry->price);
    page->draft_image_count = entry->image_count;
    for (size_t i = 0; i < entry->image_count; ++i)
        snprintf(page->draft_images[i], sizeof(page->draft_images[i]), "%s",
            entry->images[i]);
    page->images_dirty = entry->image_count > 0;
    page->focus_field = 1;
    int year = 1970, month = 1;
    yokipet_schedule_civil_from_days(page->start_day, &year, &month, NULL);
    page->picker_year = year;
    page->picker_month = month;
    schedule_dirty(page);
}

void yokipet_schedule_dialog_clear(YokiPetSchedulePage *page) {
    if (page) dialog_reset(page);
}

bool yokipet_schedule_dialog_active(const YokiPetSchedulePage *page) {
    return page && page->dialog_open;
}

void yokipet_schedule_dialog_close(YokiPetSchedulePage *page) {
    if (!page || !page->dialog_open || page->closing_ns) return;
    page->closing_ns = SDL_GetTicksNS();
    schedule_dirty(page);
}

static void append_utf8(char *buffer, size_t capacity, const char *text) {
    if (!buffer || !capacity || !text) return;
    size_t used = strlen(buffer);
    const char *cursor = text;
    while (*cursor && used + 1 < capacity) {
        nk_rune rune = 0;
        int consumed = nk_utf_decode(cursor, &rune, (int)strlen(cursor));
        if (consumed <= 0) break;
        if (used + (size_t)consumed >= capacity) break;
        memcpy(buffer + used, cursor, (size_t)consumed);
        used += (size_t)consumed;
        buffer[used] = '\0';
        cursor += consumed;
    }
}

static void backspace_utf8(char *buffer) {
    size_t length = buffer ? strlen(buffer) : 0;
    while (length > 0 && ((unsigned char)buffer[length - 1] & 0xc0) == 0x80)
        length--;
    if (length > 0) buffer[length - 1] = '\0';
}

static void append_amount(YokiPetSchedulePage *page, const char *text) {
    if (!text) return;
    size_t used = strlen(page->amount);
    for (const char *cursor = text; *cursor && used + 1 < sizeof(page->amount);
        ++cursor) {
        if (used >= 12) break;
        char value = *cursor;
        if (value >= '0' && value <= '9') {
            page->amount[used++] = value;
        } else if (value == '.' && !strchr(page->amount, '.')) {
            page->amount[used++] = value;
        } else {
            continue;
        }
        page->amount[used] = '\0';
    }
}

static char *active_text(YokiPetSchedulePage *page, size_t *capacity) {
    if (page->focus_field == 1) {
        if (capacity) *capacity = sizeof(page->title);
        return page->title;
    }
    if (page->focus_field == 2) {
        if (capacity) *capacity = sizeof(page->amount);
        return page->amount;
    }
    if (page->focus_field == 3) {
        if (capacity) *capacity = sizeof(page->option_name);
        return page->option_name;
    }
    if (page->focus_field == 4) {
        if (capacity) *capacity = sizeof(page->details);
        return page->details;
    }
    if (capacity) *capacity = 0;
    return NULL;
}

static void save_dialog(YokiPetSchedulePage *page, bool start_work) {
    YokiPetApp *app = page->app;
    if (!app) return;
    if (!page->title[strspn(page->title, " \t\r\n")]) {
        page->scroll = 0;
        page->scroll_to_images = false;
        page->focus_field = 1;
        page->name_error = true;
        schedule_dirty(page);
        return;
    }
    double price = !page->free && page->amount[0] ?
        strtod(page->amount, NULL) : 0.0;
    const char *images[YOKIPET_SCHEDULE_IMAGE_CAP];
    for (size_t i = 0; i < page->draft_image_count; ++i)
        images[i] = page->draft_images[i];
    YokiPetScheduleDraft draft = {
        .title = page->title,
        .details = page->details,
        .images = images,
        .image_count = page->draft_image_count,
        .start_day = page->start_day,
        .end_day = page->end_day,
        .unscheduled = page->unscheduled,
        .color = page->color,
        .usage = page->usage,
        .free = page->free,
        .price = price,
        .source = page->source,
        .category = page->category,
        .progress = page->progress};
    YokiPetSchedule *copy = yokipet_schedule_begin_change(app);
    if (!copy) return;
    bool valid = page->editing_id ?
        yokipet_schedule_update(copy, page->editing_id, &draft) :
        yokipet_schedule_add(copy, &draft);
    if (!valid) {
        free(copy);
        yokipet_preferences_notice_show_window(page->host, tr(app,
            "pages.preference.schedule.saveFailed",
            "Could not save the order"), true);
        return;
    }
    uint32_t id = page->editing_id ? page->editing_id : copy->entries[copy->count-1].id;
    if (!(start_work ? yokipet_schedule_commit_start(app, copy, id) :
            yokipet_schedule_commit(app, copy))) return;
    memset(page->new_image, 0, sizeof(page->new_image));
    page->reveal_id = id;
    if (!page->unscheduled) {
        yokipet_schedule_civil_from_days(page->start_day, &page->year, &page->month, NULL);
        memset(page->week_lane, 0, sizeof(page->week_lane));
    }
    yokipet_schedule_dialog_close(page);
    schedule_dirty(page);
}

static void commit_option(YokiPetSchedulePage *page) {
    YokiPetApp *app = page->app;
    if (!app || !page->option_field) return;
    bool category = page->option_field == 2;
    if (!page->option_name[0]) {
        yokipet_preferences_notice_show_window(page->host, tr(app,
            "pages.preference.schedule.optionRequired",
            "Enter an option name"), true);
        return;
    }
    const char *defaults[3];
    defaults[0] = tr(app, category ?
        "pages.preference.schedule.categoryChibi" :
        "pages.preference.schedule.sourceBilibili", "Bilibili");
    defaults[1] = tr(app, category ?
        "pages.preference.schedule.categoryHalf" :
        "pages.preference.schedule.sourceHuajia", "Huajia");
    defaults[2] = tr(app, category ?
        "pages.preference.schedule.categoryFull" :
        "pages.preference.schedule.sourceMili", "Mili");
    for (int i = 0; i < 3; ++i) {
        if (strcmp(defaults[i], page->option_name) != 0) continue;
        if (category) page->category = i;
        else page->source = i;
        page->option_field = 0;
        page->focus_field = 0;
        page->option_name[0] = '\0';
        schedule_dirty(page);
        return;
    }
    YokiPetSchedule *copy = yokipet_schedule_begin_change(app);
    if (!copy) return;
    int index = yokipet_schedule_add_option(copy, category, page->option_name);
    if (index < 0) {
        free(copy);
        yokipet_preferences_notice_show_window(page->host, tr(app,
            "pages.preference.schedule.optionFull",
            "No more options can be added"), true);
        return;
    }
    if (!yokipet_schedule_commit(app, copy)) return;
    if (category) page->category = index;
    else page->source = index;
    page->option_field = 0;
    page->focus_field = 0;
    page->option_name[0] = '\0';
    schedule_dirty(page);
}

bool yokipet_schedule_page_event(YokiPetSchedulePage *page,
    const SDL_Event *event) {
    if (!page || !event || page->closing_ns) return false;
    if (!page->dialog_open) {
        bool cancel = (event->type == SDL_EVENT_KEY_DOWN && event->key.key == SDLK_ESCAPE) ||
            (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN && event->button.button == SDL_BUTTON_RIGHT);
        if (page->drag.id && (cancel || event->type == SDL_EVENT_WINDOW_FOCUS_LOST ||
            event->type == SDL_EVENT_WINDOW_HIDDEN || event->type == SDL_EVENT_WINDOW_RESIZED)) {
            page->drag = (YokiPetOrderDrag){0};
            page->cancel_release = true;
            schedule_dirty(page);
            return cancel;
        }
        return false;
    }
    if (page->confirm_delete) {
        if (event->type == SDL_EVENT_KEY_DOWN && event->key.key == SDLK_ESCAPE) {
            page->confirm_delete = false;
            schedule_dirty(page);
        }
        return event->type == SDL_EVENT_KEY_DOWN || event->type == SDL_EVENT_TEXT_INPUT ||
            event->type == SDL_EVENT_MOUSE_WHEEL;
    }
    if (event->type == SDL_EVENT_MOUSE_WHEEL) {
        if (page->picker_field || page->dropdown_field || page->option_field)
            return false;
        if (page->scroll_max <= 0.0f) return false;
        float next = page->scroll - event->wheel.y * 48.0f;
        if (next < 0.0f) next = 0.0f;
        if (next > page->scroll_max) next = page->scroll_max;
        if (next == page->scroll) return true;
        page->scroll = next;
        schedule_dirty(page);
        return true;
    }
    if (event->type == SDL_EVENT_TEXT_INPUT) {
        if (page->focus_field == 1)
            append_utf8(page->title, sizeof(page->title), event->text.text);
        else if (page->focus_field == 2)
            append_amount(page, event->text.text);
        else if (page->focus_field == 3)
            append_utf8(page->option_name, sizeof(page->option_name),
                event->text.text);
        else if (page->focus_field == 4)
            append_utf8(page->details, sizeof(page->details),
                event->text.text);
        else return false;
        page->name_error = false;
        if (page->host) page->host->font_reload_pending = true;
        schedule_dirty(page);
        return true;
    }
    if (event->type != SDL_EVENT_KEY_DOWN) return false;
    switch (event->key.key) {
    case SDLK_ESCAPE:
        if (page->option_field) page->option_field = 0;
        else if (page->dropdown_field) page->dropdown_field = 0;
        else if (page->picker_field) page->picker_field = 0;
        else yokipet_schedule_dialog_close(page);
        break;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
        if (page->focus_field == 4 && !page->option_field)
            append_utf8(page->details, sizeof(page->details), "\n");
        else if (page->option_field) commit_option(page);
        else if (page->dropdown_field) page->dropdown_field = 0;
        else if (page->picker_field) page->picker_field = 0;
        else save_dialog(page, false);
        break;
    case SDLK_TAB: {
        /* Keep focus inside an open selection or custom option editor. */
        if (page->option_field || page->picker_field || page->dropdown_field) return true;
        bool reverse = (event->key.mod & SDL_KMOD_SHIFT) != 0;
        /* Editable fields in document order. Skip the amount on free orders. */
        int fields[] = {1, 2, 4};
        int index = reverse ? 0 : 2;
        for (int i = 0; i < 3; ++i)
            if (fields[i] == page->focus_field) index = i;
        do { index = (index + (reverse ? 2 : 1)) % 3; }
        while (page->free && fields[index] == 2);
        page->focus_field = fields[index];
        /* Include the field label and space for its focus ring. */
        float top = page->focus_field == 4 ? SCHEDULE_DETAILS_Y - 26 :
            page->focus_field == 2 ? SCHEDULE_AMOUNT_Y - 26 : 0;
        float bottom = top + 26 + (page->focus_field == 4 ? SCHEDULE_DETAILS_HEIGHT : 38) + 8;
        float height = SCHEDULE_CONTENT_HEIGHT - page->scroll_max;
        page->scroll_to_images = false;
        page->scroll = SDL_clamp(page->scroll, NK_MAX(0.f, bottom - height), top);
        break;
    }
    case SDLK_BACKSPACE: {
        char *text = active_text(page, NULL);
        if (!text) return false;
        backspace_utf8(text);
        page->name_error = false;
        break;
    }
    case SDLK_V:
        if (!(event->key.mod & SDL_KMOD_CTRL) || !page->focus_field)
            return false;
        {
            char *clipboard = SDL_GetClipboardText();
            if (clipboard) {
                if (page->focus_field == 1)
                    append_utf8(page->title, sizeof(page->title), clipboard);
                else if (page->focus_field == 2)
                    append_amount(page, clipboard);
                else if (page->focus_field == 4)
                    append_utf8(page->details, sizeof(page->details),
                        clipboard);
                SDL_free(clipboard);
            }
        }
        if (page->host) page->host->font_reload_pending = true;
        break;
    default:
        return false;
    }
    schedule_dirty(page);
    return true;
}

static void field_label(struct nk_command_buffer *canvas,
    struct nk_rect bounds, const char *text, struct nk_context *context,
    struct nk_color color) {
    draw_text(canvas, bounds, text, yokipet_ui_caption_font(context), color);
}

/* Scrolling fields must stay inside the form, even when they apply a
   narrower text clip. The rounded header and footer don't cover overflow. */
static void clip_field(struct nk_command_buffer *canvas, struct nk_rect inner) {
    struct nk_rect outer = canvas->clip;
    float x = NK_MAX(inner.x,outer.x), y = NK_MAX(inner.y,outer.y);
    float right = NK_MIN(inner.x+inner.w,outer.x+outer.w);
    float bottom = NK_MIN(inner.y+inner.h,outer.y+outer.h);
    nk_push_scissor(canvas,nk_rect(x,y,NK_MAX(0.f,right-x),NK_MAX(0.f,bottom-y)));
}

static void input_surface(YokiPetSchedulePage *page, struct nk_context *ctx,
    struct nk_rect bounds, YokiPetUIPalette p, bool focused, bool hover,
    bool invalid, bool disabled) {
    const float r = 12.f;
    struct nk_color border = invalid ? p.danger : (focused ? p.pink_hover :
        (hover && !disabled ? p.border : p.border_subtle));
    if (focused && p.effects)
        yokipet_ui_paint_rounded_surface(ctx,nk_rect(bounds.x-3,bounds.y-3,bounds.w+6,bounds.h+6),
            r+3,fade(page,yokipet_ui_color_alpha(p.pink,.20f)));
    yokipet_ui_paint_panel(ctx,bounds,r,fade(page,disabled ? p.hover :
        (hover && !focused ? p.hover_pink : p.field)),fade(page,border));
}

static bool text_field(YokiPetSchedulePage *page, struct nk_context *context,
    struct nk_command_buffer *canvas, struct nk_rect bounds, int field,
    const char *text, const char *placeholder, YokiPetUIPalette p,
    bool enabled, float raster_scale) {
    const struct nk_user_font *font = yokipet_ui_body_font(context);
    (void)raster_scale;
    bool disabled = field == 2 && page->free;
    bool focused = !disabled && !page->confirm_delete && page->focus_field == field;
    bool hover = enabled && hovering(context, bounds);
    input_surface(page,context,bounds,p,focused,hover,
        field == 1 && page->name_error,disabled);
    const char *shown = text[0] ? text : placeholder;
    struct nk_rect inner = nk_rect(bounds.x + 16.0f, bounds.y,
        bounds.w - 32.0f, bounds.h);
    struct nk_rect saved = canvas->clip;
    clip_field(canvas,inner);
    draw_text_fit(canvas, nk_rect(inner.x,
        inner.y + (inner.h - font->height) * .5f, inner.w, font->height),
        shown, font, fade(page, text[0] ? p.text : p.muted));
    nk_push_scissor(canvas, saved);
    if (focused) {
        uint64_t phase = SDL_GetTicksNS() % 1200000000ull;
        if (phase < 650000000ull) {
            float width = text[0] ? font->width(font->userdata, font->height,
                text, nk_strlen(text)) : 0.0f;
            float caret_x = inner.x + NK_MIN(width, inner.w - 2.f);
            nk_stroke_line(canvas, caret_x, bounds.y + 10.0f, caret_x,
                bounds.y + bounds.h - 10.0f, 1.5f, fade(page, p.accent));
        }
    }
    if (hover)
        yokipet_ui_cursor_hover_rect(context, bounds,
            YOKIPET_UI_CURSOR_TEXT);
    if (enabled && clicked(context, bounds)) {
        page->focus_field = field;
        page->name_error = false;
        page->picker_field = 0;
        schedule_dirty(page);
        return true;
    }
    return false;
}

static int segmented(YokiPetSchedulePage *page,
    struct nk_context *context, struct nk_command_buffer *canvas,
    struct nk_rect bounds, const char *const *labels, int count, int selected,
    YokiPetUIPalette p, bool enabled) {
    yokipet_ui_paint_rounded_surface(context,bounds,13,fade(page,p.hover));
    float width = bounds.w / (float)count;
    int result = selected;
    for (int i = 0; i < count; ++i) {
        struct nk_rect item = nk_rect(bounds.x + (float)i * width + 2.0f,
            bounds.y + 2.0f, width - 4.0f, bounds.h - 4.0f);
        bool active = i == selected;
        bool hover = enabled && hovering(context, item);
        if (active || hover) yokipet_ui_paint_rounded_surface(context,item,11,
            fade(page,active ? p.selection : p.hover_pink));
        struct nk_rect saved = canvas->clip;
        clip_field(canvas, item);
        draw_text_center(canvas, item, labels[i],
            yokipet_ui_caption_font(context),
            fade(page,active && !p.effects ? p.accent_text :
                (active || hover ? p.accent : p.text)));
        nk_push_scissor(canvas, saved);
        if (hover)
            yokipet_ui_cursor_hover_rect(context, item,
                YOKIPET_UI_CURSOR_POINTER);
        if (enabled && clicked(context, item)) {
            result = i;
        }
    }
    return result;
}

static void color_swatches(YokiPetSchedulePage *page,
    struct nk_context *context, struct nk_command_buffer *canvas,
    struct nk_rect bounds, YokiPetUIPalette p, bool enabled) {
    float pitch = (bounds.w - 4.0f) / YOKIPET_SCHEDULE_COLOR_COUNT;
    for (int i = 0; i < YOKIPET_SCHEDULE_COLOR_COUNT; ++i) {
        float x = roundf(i * pitch);
        struct nk_rect swatch = nk_rect(bounds.x + 6.0f + x, bounds.y,
            roundf((i + 1) * pitch) - x - 8.0f, 28.0f);
        struct nk_color color = yokipet_schedule_color(i);
        bool selected = page->color == i;
        if (selected) {
            yokipet_ui_paint_rounded_surface(context,
                nk_rect(swatch.x-3,swatch.y-3,swatch.w+6,swatch.h+6),11,fade(page,p.accent));
            yokipet_ui_paint_rounded_surface(context,
                nk_rect(swatch.x-1,swatch.y-1,swatch.w+2,swatch.h+2),9,fade(page,p.surface));
        }
        yokipet_ui_paint_rounded_surface(context,swatch,8,fade(page,color));
        if (selected) {
            float luminance = (0.299f * color.r + 0.587f * color.g +
                0.114f * color.b) / 255.0f;
            struct nk_color check = luminance > 0.60f ?
                nk_rgb(32, 36, 44) : nk_rgb(255, 255, 255);
            yokipet_preferences_icon_draw(page->host, canvas,
                YOKIPET_UI_ICON_CHECK,
                nk_rect(swatch.x + (swatch.w - 16) * .5f, swatch.y + 6.0f, 16.0f, 16.0f),
                fade(page, check));
        } else if (hovering(context, swatch)) {
            nk_stroke_rect(canvas,swatch,8,1.5f,fade(page,p.accent));
        }
        if (enabled && hovering(context, swatch))
            yokipet_ui_cursor_hover_rect(context, swatch,
                YOKIPET_UI_CURSOR_POINTER);
        if (enabled && clicked(context, swatch)) {
            page->color = i;
            schedule_dirty(page);
        }
    }
}

static bool date_field(YokiPetSchedulePage *page,
    struct nk_context *context, struct nk_command_buffer *canvas,
    struct nk_rect bounds, int day, int field, YokiPetUIPalette p,
    bool enabled, float raster_scale) {
    bool picker = page->picker_field == field;
    bool hover = enabled && hovering(context, bounds);
    input_surface(page,context,bounds,p,picker,hover,false,false);
    char buffer[16];
    yokipet_schedule_format_date(day, buffer, sizeof(buffer));
    const char *date = page->unscheduled ?
        tr(page->app,"pages.preference.schedule.pickDate","Pick a date") : buffer;
    struct nk_color ink = page->unscheduled ? p.muted : p.text;
    struct nk_rect date_bounds = nk_rect(bounds.x + 12.0f, bounds.y,
        bounds.w - 50.0f, bounds.h);
    if (!yokipet_schedule_text_draw(&page->font, canvas, date_bounds, date,
        16, raster_scale, fade(page, ink), false)) {
        const struct nk_user_font *font = yokipet_ui_body_font(context);
        draw_text_fit(canvas, nk_rect(date_bounds.x,
            date_bounds.y + (date_bounds.h - font->height) * .5f,
            date_bounds.w, font->height), date, font, fade(page, ink));
    }
    yokipet_preferences_icon_draw(page->host, canvas,
        YOKIPET_UI_ICON_CALENDAR,
        nk_rect(bounds.x + bounds.w - 34.0f,
            bounds.y + (bounds.h - 20.0f) * .5f, 20.0f, 20.0f),
        fade(page, picker ? p.pink : p.muted));
    if (hover)
        yokipet_ui_cursor_hover_rect(context, bounds,
            YOKIPET_UI_CURSOR_POINTER);
    if (enabled && clicked(context, bounds)) {
        page->picker_field = field;
        page->picker_anchor = bounds;
        page->dropdown_field = 0;
        page->option_field = 0;
        page->focus_field = 0;
        page->name_error = false;
        int year = 1970, month = 1;
        yokipet_schedule_civil_from_days(day, &year, &month, NULL);
        page->picker_year = year;
        page->picker_month = month;
        schedule_dirty(page);
        return true;
    }
    return false;
}

static void double_chevron(struct nk_command_buffer *canvas,
    struct nk_rect bounds, bool right, struct nk_color color) {
    draw_chevron(canvas, nk_rect(bounds.x - 3.0f, bounds.y, bounds.w,
        bounds.h), right, color);
    draw_chevron(canvas, nk_rect(bounds.x + 3.0f, bounds.y, bounds.w,
        bounds.h), right, color);
}

static bool draw_picker(YokiPetSchedulePage *page,
    struct nk_context *context, struct nk_command_buffer *canvas,
    float raster_scale, YokiPetUIPalette p, bool enabled,
    struct nk_rect *out_bounds) {
    if (!page->picker_field) return false;
    struct nk_rect region = nk_window_get_bounds(context);
    float width = 280.0f, height = 244.0f;
    float x = page->picker_anchor.x;
    float y = page->picker_anchor.y + page->picker_anchor.h + 6.0f;
    if (x + width > region.x + region.w - 8.0f)
        x = region.x + region.w - width - 8.0f;
    if (y + height > region.y + region.h - 8.0f)
        y = page->picker_anchor.y - height - 6.0f;
    if (x < region.x + 8.0f) x = region.x + 8.0f;
    if (y < region.y + 8.0f) y = region.y + 8.0f;
    struct nk_rect box = nk_rect(x, y, width, height);
    if (out_bounds) *out_bounds = box;
    if (p.effects) yokipet_ui_paint_shadow(context,box,20,0,4,12,0,fade(page,p.shadow));
    yokipet_ui_paint_panel(context,box,20,fade(page,p.surface),fade(page,p.border_subtle));
    const struct nk_user_font *caption = yokipet_ui_caption_font(context);
    struct nk_rect year_previous = nk_rect(box.x + 10.0f, box.y + 9.0f,
        22.0f, 22.0f);
    struct nk_rect month_previous = nk_rect(box.x + 34.0f, box.y + 9.0f,
        22.0f, 22.0f);
    struct nk_rect month_next = nk_rect(box.x + box.w - 56.0f, box.y + 9.0f,
        22.0f, 22.0f);
    struct nk_rect year_next = nk_rect(box.x + box.w - 32.0f, box.y + 9.0f,
        22.0f, 22.0f);
    double_chevron(canvas, year_previous, false,
        fade(page, hovering(context, year_previous) ? p.accent : p.muted));
    draw_chevron(canvas, month_previous, false,
        fade(page, hovering(context, month_previous) ? p.accent : p.muted));
    draw_chevron(canvas, month_next, true,
        fade(page, hovering(context, month_next) ? p.accent : p.muted));
    double_chevron(canvas, year_next, true,
        fade(page, hovering(context, year_next) ? p.accent : p.muted));
    char title[32];
    yokipet_month_title(page->app, page->picker_year, page->picker_month, title,
        sizeof(title));
    float title_width = yokipet_schedule_text_width(&page->font, title,
        14.0f, raster_scale);
    if (title_width > 0.0f) {
        yokipet_schedule_text_draw(&page->font, canvas,
            nk_rect(box.x + (box.w - title_width) * .5f, box.y + 9.0f,
                title_width, 22.0f), title, 14.0f, raster_scale,
            fade(page, p.text), false);
    } else {
        draw_text_center(canvas, nk_rect(box.x + 60.0f, box.y + 9.0f,
            box.w - 120.0f, 22.0f), title, caption, fade(page, p.text));
    }
    if (enabled) {
        if (clicked(context, year_previous) && page->picker_year > 1970)
            page->picker_year--;
        else if (clicked(context, year_next) && page->picker_year < 2999)
            page->picker_year++;
        else if (clicked(context, month_previous) &&
            (page->picker_year > 1970 || page->picker_month > 1)) {
            if (--page->picker_month < 1) {
                page->picker_month = 12;
                if (page->picker_year > 1970) page->picker_year--;
            }
        } else if (clicked(context, month_next) &&
            (page->picker_year < 2999 || page->picker_month < 12)) {
            if (++page->picker_month > 12) {
                page->picker_month = 1;
                if (page->picker_year < 2999) page->picker_year++;
            }
        }
        if (hovering(context, year_previous) || hovering(context, month_previous) ||
            hovering(context, month_next) || hovering(context, year_next))
            yokipet_ui_cursor_hover_rect(context, box,
                YOKIPET_UI_CURSOR_POINTER);
    }
    const char *labels[7];
    char storage[7][16];
    yokipet_weekday_labels(page->app, labels, storage);
    float weekday_y = box.y + 36.0f;
    float cell_width = box.w / 7.0f;
    for (int i = 0; i < 7; ++i)
        draw_text_center(canvas, nk_rect(box.x + (float)i * cell_width,
            weekday_y, cell_width, 18.0f), labels[i], caption,
            fade(page, p.muted));
    int first = yokipet_schedule_days_from_civil(page->picker_year,
        page->picker_month, 1);
    int lead = yokipet_schedule_weekday(first);
    float grid_y = box.y + 56.0f;
    float cell_height = (box.h - 64.0f) / SCHEDULE_MINI_ROWS;
    int today = yokipet_schedule_today();
    int result = -1;
    int last_day = yokipet_schedule_days_from_civil(2999, 12, 31);
    for (int row = 0; row < SCHEDULE_MINI_ROWS; ++row) {
        for (int column = 0; column < 7; ++column) {
            int day = first + row * 7 + column - lead;
            struct nk_rect cell = nk_rect(box.x + (float)column * cell_width,
                grid_y + (float)row * cell_height, cell_width, cell_height);
            int year = 1970, month = 1, number = 1;
            yokipet_schedule_civil_from_days(day, &year, &month, &number);
            bool current = year == page->picker_year &&
                month == page->picker_month;
            if (day < 0 || day > last_day) continue;
            bool selected = !page->unscheduled && (day == page->start_day || day == page->end_day);
            bool in_range = !page->unscheduled && day >= page->start_day && day <= page->end_day;
            if (in_range && !selected)
                nk_fill_rect(canvas, nk_rect(cell.x + 1.0f, cell.y + 1.0f,
                    cell.w - 2.0f, cell.h - 2.0f), 6,
                    fade(page, alpha(p.selection, 1.0f)));
            if (selected)
                nk_fill_circle(canvas, nk_rect(cell.x + cell.w * .5f - 10.0f,
                    cell.y + cell.h * .5f - 10.0f, 20.0f, 20.0f),
                    fade(page, p.selection));
            struct nk_color color = selected ? (p.effects ? p.accent : p.accent_text) :
                (current ? p.text : p.muted);
            if (!current && !selected) color.a = 120;
            if (day == today && !selected)
                nk_stroke_rect(canvas, nk_rect(cell.x + cell.w * .5f - 10.0f,
                    cell.y + cell.h * .5f - 10.0f, 20.0f, 20.0f), 10, 1,
                    fade(page, p.accent));
            char text[8];
            snprintf(text, sizeof(text), "%d", number);
            draw_text_center(canvas, cell, text, caption,
                fade(page, color));
            if (enabled && hovering(context, cell)) {
                yokipet_ui_cursor_hover_rect(context, cell,
                    YOKIPET_UI_CURSOR_POINTER);
                if (clicked(context, cell)) result = day;
            }
        }
    }
    if (result >= 0) {
        if (page->unscheduled) {
            int offset = page->end_day - page->start_day;
            int start = page->picker_field == 1 ? result : result - offset;
            page->start_day = NK_CLAMP(0, start, last_day-offset);
            page->end_day = page->start_day + offset;
            page->unscheduled = false;
        } else if (page->picker_field == 1) {
            page->start_day = result;
            if (page->end_day < page->start_day) page->end_day = result;
        } else {
            page->end_day = result;
            if (page->end_day < page->start_day) page->start_day = result;
        }
        page->picker_field = 0;
        schedule_dirty(page);
        return true;
    }
    return false;
}

static bool dialog_button(struct nk_context *context,
    struct nk_command_buffer *canvas, struct nk_rect bounds,
    const char *label, YokiPetButtonStyle style, YokiPetUIPalette p, bool enabled,
    float opacity) {
    bool hover = enabled && hovering(context, bounds);
    char id[96];
    snprintf(id,sizeof(id),"order-action-%s",label);
    struct nk_color ink = yokipet_ui_action(context,id,bounds,p,style,hover,opacity);
    const struct nk_user_font *font = style == BTN_ROSE ? yokipet_ui_label_font(context) :
        yokipet_ui_caption_font(context);
    if (font->width(font->userdata,font->height,label,nk_strlen(label)) > bounds.w-10)
        font = yokipet_ui_caption_font(context);
    draw_text_center(canvas,bounds,label,font,ink);
    if (hover)
        yokipet_ui_cursor_hover_rect(context, bounds,
            YOKIPET_UI_CURSOR_POINTER);
    return enabled && clicked(context, bounds);
}

static bool close_button(YokiPetPreferences *value,
    struct nk_context *context, struct nk_command_buffer *canvas,
    struct nk_rect panel, YokiPetUIPalette p, float opacity, bool enabled) {
    struct nk_rect bounds = nk_rect(panel.x + panel.w - 52.0f,
        panel.y + 17.0f, 32.0f, 32.0f);
    bool hover = enabled && hovering(context, bounds);
    struct nk_color ink = yokipet_ui_button_face(context,bounds,p,BTN_QUIET,hover,opacity);
    yokipet_preferences_icon_draw(value, canvas, YOKIPET_UI_ICON_CLOSE,
        nk_rect(bounds.x + 7.0f, bounds.y + 7.0f, 18.0f, 18.0f),
        ink);
    if (hover)
        yokipet_ui_cursor_hover_rect(context, bounds,
            YOKIPET_UI_CURSOR_POINTER);
    return enabled && clicked(context, bounds);
}

static void draw_chevron_down(struct nk_command_buffer *canvas,
    struct nk_rect bounds, struct nk_color color) {
    float x = bounds.x + bounds.w * .5f, y = bounds.y + bounds.h * .5f;
    nk_stroke_line(canvas, x - 5.0f, y - 2.0f, x, y + 4.0f, 1.8f, color);
    nk_stroke_line(canvas, x, y + 4.0f, x + 5.0f, y - 2.0f, 1.8f, color);
}

static bool dropdown_button(YokiPetSchedulePage *page,
    struct nk_context *context, struct nk_command_buffer *canvas,
    struct nk_rect bounds, const char *label, int field, YokiPetUIPalette p,
    bool enabled, float raster_scale) {
    bool open = page->dropdown_field == field;
    bool hover = enabled && hovering(context, bounds);
    input_surface(page,context,bounds,p,open,hover,false,false);
    (void)raster_scale;
    const struct nk_user_font *font = yokipet_ui_caption_font(context);
    float text_width = bounds.w - 42.0f;
    draw_text_fit(canvas, nk_rect(bounds.x + 12.0f,
        bounds.y + (bounds.h - font->height) * .5f, text_width,
        font->height), label, font, fade(page, p.text));
    draw_chevron_down(canvas, nk_rect(bounds.x + bounds.w - 28.0f,
        bounds.y + 10.0f, 20.0f, 18.0f),
        fade(page, open ? p.pink : p.muted));
    if (hover)
        yokipet_ui_cursor_hover_rect(context, bounds,
            YOKIPET_UI_CURSOR_POINTER);
    if (enabled && clicked(context, bounds)) {
        page->dropdown_field = open ? 0 : field;
        page->dropdown_anchor = bounds;
        page->picker_field = 0;
        page->option_field = 0;
        page->focus_field = 0;
        schedule_dirty(page);
        return true;
    }
    return false;
}

static bool plus_button(YokiPetSchedulePage *page,
    struct nk_context *context, struct nk_command_buffer *canvas,
    struct nk_rect bounds, int field, YokiPetUIPalette p, bool enabled) {
    bool open = page->option_field == field;
    bool hover = enabled && hovering(context, bounds);
    yokipet_ui_paint_rounded_surface(context,nk_rect(bounds.x,bounds.y+2,bounds.w,bounds.h-4),
        12,fade(page,open || hover ? p.selection : p.lavender_wash));
    float cx = bounds.x + bounds.w * .5f, cy = bounds.y + bounds.h * .5f;
    struct nk_color color = open ? p.accent : p.violet;
    color = fade(page, color);
    nk_stroke_line(canvas, cx - 6.0f, cy, cx + 6.0f, cy, 1.8f, color);
    nk_stroke_line(canvas, cx, cy - 6.0f, cx, cy + 6.0f, 1.8f, color);
    if (hover)
        yokipet_ui_cursor_hover_rect(context, bounds,
            YOKIPET_UI_CURSOR_POINTER);
    if (enabled && clicked(context, bounds)) {
        page->option_field = open ? 0 : field;
        page->option_anchor = bounds;
        page->dropdown_field = 0;
        page->picker_field = 0;
        page->focus_field = open ? 0 : 3;
        page->option_name[0] = '\0';
        schedule_dirty(page);
        return true;
    }
    return false;
}

static bool draw_dropdown(YokiPetSchedulePage *page,
    struct nk_context *context, struct nk_command_buffer *canvas,
    const char *const *labels, int count, int field, YokiPetUIPalette p,
    bool enabled, int *selected, struct nk_rect *out_bounds,
    float raster_scale) {
    if (page->dropdown_field != field || count <= 0) return false;
    struct nk_rect region = nk_window_get_bounds(context);
    float width = page->dropdown_anchor.w;
    float item_height = 32.0f;
    float height = (float)count * item_height + 8.0f;
    float x = page->dropdown_anchor.x;
    float y = page->dropdown_anchor.y + page->dropdown_anchor.h + 4.0f;
    if (x + width > region.x + region.w - 8.0f)
        x = region.x + region.w - width - 8.0f;
    if (y + height > region.y + region.h - 8.0f)
        y = page->dropdown_anchor.y - height - 4.0f;
    if (x < region.x + 8.0f) x = region.x + 8.0f;
    if (y < region.y + 8.0f) y = region.y + 8.0f;
    struct nk_rect box = nk_rect(x, y, width, height);
    if (out_bounds) *out_bounds = box;
    if (p.effects) yokipet_ui_paint_shadow(context,box,20,0,4,12,0,fade(page,p.shadow));
    yokipet_ui_paint_panel(context,box,20,fade(page,p.surface),fade(page,p.border_subtle));
    bool picked = false;
    for (int i = 0; i < count; ++i) {
        struct nk_rect item = nk_rect(box.x + 4.0f,
            box.y + 4.0f + (float)i * item_height, box.w - 8.0f,
            item_height - 2.0f);
        bool active = i == *selected;
        bool hover = enabled && hovering(context, item);
        if (active) yokipet_ui_paint_rounded_surface(context,item,11,fade(page,p.selection));
        else if (hover) yokipet_ui_paint_rounded_surface(context,item,11,fade(page,p.hover));
        char fitted[128];
        float text_width = item.w - 16.0f;
        yokipet_schedule_text_fit(&page->font, labels[i],
            SCHEDULE_FIELD_FONT, raster_scale, text_width, fitted,
            sizeof(fitted));
        if (!yokipet_schedule_text_draw(&page->font, canvas,
            nk_rect(item.x + 10.0f, item.y, text_width, item.h), fitted,
            SCHEDULE_FIELD_FONT, raster_scale,
            fade(page, active ? p.accent : p.text), false)) {
            const struct nk_user_font *font = yokipet_ui_caption_font(context);
            draw_text_fit(canvas, nk_rect(item.x + 10.0f,
                item.y + (item.h - font->height) * .5f, text_width,
                font->height), labels[i], font,
                fade(page, active ? p.accent : p.text));
        }
        if (hover)
            yokipet_ui_cursor_hover_rect(context, item,
                YOKIPET_UI_CURSOR_POINTER);
        if (enabled && clicked(context, item)) {
            *selected = i;
            picked = true;
        }
    }
    return picked;
}

static int draw_option_popup(YokiPetSchedulePage *page,
    struct nk_context *context, struct nk_command_buffer *canvas,
    const char *title, YokiPetUIPalette p, bool enabled, float raster_scale,
    struct nk_rect *out_bounds) {
    if (!page->option_field) return 0;
    struct nk_rect region = nk_window_get_bounds(context);
    float width = 260.0f, height = 116.0f;
    float x = page->option_anchor.x;
    float y = page->option_anchor.y + page->option_anchor.h + 4.0f;
    if (x + width > region.x + region.w - 8.0f)
        x = page->option_anchor.x + page->option_anchor.w - width;
    if (x < region.x + 8.0f) x = region.x + 8.0f;
    if (y + height > region.y + region.h - 8.0f)
        y = page->option_anchor.y - height - 4.0f;
    if (y < region.y + 8.0f) y = region.y + 8.0f;
    struct nk_rect box = nk_rect(x, y, width, height);
    if (out_bounds) *out_bounds = box;
    if (p.effects) yokipet_ui_paint_shadow(context,box,20,0,4,12,0,fade(page,p.shadow));
    yokipet_ui_paint_panel(context,box,20,fade(page,p.surface),fade(page,p.border_subtle));
    field_label(canvas, nk_rect(box.x + 12.0f, box.y + 8.0f,
        box.w - 24.0f, 18.0f), title, context, fade(page, p.muted));
    text_field(page, context, canvas,
        nk_rect(box.x + 12.0f, box.y + 30.0f, box.w - 24.0f, 36.0f), 3,
        page->option_name, tr(page->app,
            "pages.preference.schedule.optionName", "New option"), p,
        enabled, raster_scale);
    bool cancel = dialog_button(context, canvas,
        nk_rect(box.x + box.w - 190.0f, box.y + 74.0f, 82.0f, 32.0f),
        tr(page->app, "native.cancel", "Cancel"), BTN_OUTLINE, p, enabled,
        page->opacity);
    bool add = dialog_button(context, canvas,
        nk_rect(box.x + box.w - 100.0f, box.y + 74.0f, 88.0f, 32.0f),
        tr(page->app, "pages.preference.schedule.addOption", "Add"), BTN_ROSE, p,
        enabled, page->opacity);
    if (add) return 1;
    if (cancel) return 2;
    return 0;
}

static void draw_details_field(YokiPetSchedulePage *page,
    struct nk_context *context, struct nk_command_buffer *canvas,
    struct nk_rect bounds, YokiPetUIPalette p, bool enabled,
    float raster_scale) {
    bool focused = !page->confirm_delete && page->focus_field == 4;
    bool hover = enabled && hovering(context,bounds);
    input_surface(page,context,bounds,p,focused,hover,false,false);
    struct nk_rect inner = nk_rect(bounds.x+16,bounds.y+9,bounds.w-32,bounds.h-18);
    struct nk_rect saved = canvas->clip;
    clip_field(canvas,inner);
    const struct nk_user_font *caption = yokipet_ui_caption_font(context);
    char buffer[512];
    if (!page->details[0]) {
        draw_text_fit(canvas, nk_rect(inner.x, inner.y, inner.w, 18.0f),
            tr(page->app, "pages.preference.schedule.detailsHint",
                "Details and requirements"), caption, fade(page, p.muted));
    } else {
        int starts[64], lengths[64], count = 0;
        int length = (int)strlen(page->details);
        int line_start = 0, index = 0;
        char candidate[512];
        while (index < length) {
            if (page->details[index] == '\n') {
                if (count < 64) {
                    starts[count] = line_start;
                    lengths[count] = index - line_start;
                    count++;
                }
                index++;
                line_start = index;
                continue;
            }
            nk_rune rune = 0;
            int consumed = nk_utf_decode(page->details + index, &rune,
                length - index);
            if (consumed <= 0) break;
            int next = index + consumed;
            int span = next - line_start;
            if (span >= (int)sizeof(candidate)) span = (int)sizeof(candidate) - 1;
            memcpy(candidate, page->details + line_start, (size_t)span);
            candidate[span] = '\0';
            float width = yokipet_schedule_text_width(&page->font, candidate,
                SCHEDULE_FIELD_FONT, raster_scale);
            if (width > inner.w && index > line_start) {
                int break_at = index;
                for (int at = index - 1; at > line_start; --at) {
                    if (page->details[at] == ' ') { break_at = at + 1; break; }
                }
                if (count < 64) {
                    starts[count] = line_start;
                    lengths[count] = break_at - line_start;
                    count++;
                }
                line_start = break_at;
                continue;
            }
            index = next;
        }
        if (count < 64) {
            starts[count] = line_start;
            lengths[count] = length - line_start;
            count++;
        }
        float line_height = SCHEDULE_DETAIL_LINE;
        int max_lines = (int)((inner.h - 2.0f) / line_height);
        if (max_lines < 1) max_lines = 1;
        int first = page->focus_field == 4 && count > max_lines ?
            count - max_lines : 0;
        for (int line = first; line < count && line < first + max_lines;
            ++line) {
            size_t amount = (size_t)lengths[line];
            if (amount >= sizeof(buffer)) amount = sizeof(buffer) - 1;
            memcpy(buffer, page->details + starts[line], amount);
            buffer[amount] = '\0';
            float y = inner.y + (float)(line - first) * line_height;
            if (!yokipet_schedule_text_draw(&page->font, canvas,
                nk_rect(inner.x, y, inner.w, line_height), buffer,
                SCHEDULE_FIELD_FONT, raster_scale, fade(page, p.text), false)) {
                draw_text_fit(canvas, nk_rect(inner.x, y, inner.w,
                    line_height), buffer, caption, fade(page, p.text));
            }
        }
        if (focused && count > 0) {
            uint64_t phase = SDL_GetTicksNS() % 1200000000ull;
            if (phase < 650000000ull) {
                int last = count - 1;
                size_t amount = (size_t)lengths[last];
                if (amount >= sizeof(buffer)) amount = sizeof(buffer) - 1;
                memcpy(buffer, page->details + starts[last], amount);
                buffer[amount] = '\0';
                float width = yokipet_schedule_text_width(&page->font,
                    buffer, SCHEDULE_FIELD_FONT, raster_scale);
                float x = inner.x + NK_MIN(width, inner.w - 2.0f);
                float y = inner.y + (float)(last - first) * line_height + 1.0f;
                nk_stroke_line(canvas, x, y, x, y + 18.0f, 1.5f,
                    fade(page, p.accent));
            }
        }
    }
    nk_push_scissor(canvas, saved);
    if (hover)
        yokipet_ui_cursor_hover_rect(context, bounds,
            YOKIPET_UI_CURSOR_TEXT);
    if (enabled && clicked(context, bounds)) {
        page->focus_field = 4;
        page->name_error = false;
        page->picker_field = 0;
        page->dropdown_field = 0;
        page->option_field = 0;
        schedule_dirty(page);
    }
}

static void draw_image_zone(YokiPetSchedulePage *page,
    struct nk_context *context, struct nk_command_buffer *canvas,
    struct nk_rect bounds, YokiPetUIPalette p, bool enabled,
    float raster_scale) {
    ensure_image_textures(page);
    const struct nk_user_font *caption = yokipet_ui_caption_font(context);
    float tile_size = 180.0f, gap = 10.0f;
    float x = bounds.x, y = bounds.y;
    bool full = page->draft_image_count >= YOKIPET_SCHEDULE_IMAGE_CAP;
    if (page->draft_image_count == 0) {
        struct nk_rect drop = nk_rect(x, y, tile_size, tile_size);
        bool hover = enabled && hovering(context, drop);
        yokipet_ui_paint_rounded_surface(context,drop,24,fade(page,hover ? p.hover_pink : p.hover));
        yokipet_ui_paint_dashed_rounded(context, drop, 24, 1.5f, 6, 5,
            fade(page, hover ? p.pink : p.lavender));
        yokipet_preferences_icon_draw(page->host, canvas,
            YOKIPET_UI_ICON_UPLOAD,
            nk_rect(drop.x + 66.0f, drop.y + 36.0f, 48.0f, 48.0f),
            fade(page, hover ? p.pink : p.accent));
        char fitted[128];
        const char *hint = tr(page->app,
            "pages.preference.schedule.imagesDrop", "Click / drop");
        yokipet_schedule_text_fit(&page->font, hint, SCHEDULE_FIELD_FONT,
            raster_scale, tile_size - 16.0f, fitted, sizeof(fitted));
        float width = yokipet_schedule_text_width(&page->font, fitted,
            SCHEDULE_FIELD_FONT, raster_scale);
        if (!yokipet_schedule_text_draw(&page->font, canvas,
            nk_rect(drop.x + (tile_size - width) * .5f, drop.y + 112.0f,
                width, 20.0f), fitted, SCHEDULE_FIELD_FONT, raster_scale,
            fade(page, p.accent), false)) {
            draw_text_fit(canvas, nk_rect(drop.x + 8.0f, drop.y + 108.0f,
                tile_size - 16.0f, 20.0f), hint, caption,
                fade(page, p.accent));
        }
        if (hover)
            yokipet_ui_cursor_hover_rect(context, drop,
                YOKIPET_UI_CURSOR_POINTER);
        if (enabled && clicked(context, drop)) open_image_dialog(page);
        return;
    }
    for (size_t i = 0; i < page->draft_image_count; ++i) {
        struct nk_rect tile = nk_rect(x, y, tile_size, tile_size);
        nk_fill_rect(canvas, tile, 12, fade(page, p.surface));
        if (page->image_textures[i]) {
            int image_width = page->image_widths[i] > 0 ?
                page->image_widths[i] : 1;
            int image_height = page->image_heights[i] > 0 ?
                page->image_heights[i] : 1;
            float scale = NK_MIN((tile_size - 12.0f) / (float)image_width,
                (tile_size - 12.0f) / (float)image_height);
            float draw_width = (float)image_width * scale;
            float draw_height = (float)image_height * scale;
            struct nk_image image = nk_image_id(
                (int)page->image_textures[i]);
            nk_draw_image(canvas, nk_rect(
                tile.x + (tile_size - draw_width) * .5f,
                tile.y + (tile_size - draw_height) * .5f,
                draw_width, draw_height), &image,
                fade(page, nk_rgb(255, 255, 255)));
        } else {
            yokipet_preferences_icon_draw(page->host, canvas,
                YOKIPET_UI_ICON_UPLOAD,
                nk_rect(tile.x + 66.0f, tile.y + 66.0f, 48.0f, 48.0f),
                fade(page, p.muted));
        }
        nk_stroke_rect(canvas, tile, 12, 1, fade(page, p.border_subtle));
        struct nk_rect remove = nk_rect(tile.x + tile_size - 16.0f,
            tile.y - 4.0f, 18.0f, 18.0f);
        nk_fill_circle(canvas, remove, fade(page, p.danger_background));
        nk_stroke_line(canvas, remove.x + 5.0f, remove.y + 5.0f,
            remove.x + 13.0f, remove.y + 13.0f, 1.5f,
            fade(page, p.danger));
        nk_stroke_line(canvas, remove.x + 13.0f, remove.y + 5.0f,
            remove.x + 5.0f, remove.y + 13.0f, 1.5f,
            fade(page, p.danger));
        if (enabled && hovering(context, remove)) {
            yokipet_ui_cursor_hover_rect(context, remove,
                YOKIPET_UI_CURSOR_POINTER);
            if (clicked(context, remove)) {
                remove_image(page, i);
                return;
            }
        }
        else if (enabled && hovering(context, tile)) {
            yokipet_ui_cursor_hover_rect(context, tile, YOKIPET_UI_CURSOR_POINTER);
            if (clicked(context, tile)) yokipet_reference_open(page->app, page->draft_images[i]);
        }
        x += tile_size + gap;
    }
    if (!full) {
        struct nk_rect add = nk_rect(x, y, tile_size, tile_size);
        bool hover = enabled && hovering(context, add);
        nk_fill_rect(canvas, add, 12, fade(page, hover ? p.hover : p.field));
        yokipet_ui_paint_dashed_rounded(context, add, 12, 1.5f, 6, 5,
            fade(page, hover ? p.pink : p.border));
        float cx = add.x + tile_size * .5f;
        nk_stroke_line(canvas, cx - 14.0f, add.y + 72.0f, cx + 14.0f,
            add.y + 72.0f, 2.0f, fade(page, hover ? p.pink : p.accent));
        nk_stroke_line(canvas, cx, add.y + 58.0f, cx, add.y + 86.0f, 2.0f,
            fade(page, hover ? p.pink : p.accent));
        char label[64];
        snprintf(label, sizeof(label), "%s", tr(page->app,
            "pages.preference.schedule.addOption", "Add"));
        draw_text_center(canvas, nk_rect(add.x + 8.0f, add.y + 112.0f,
            tile_size - 16.0f, 20.0f), label, caption,
            fade(page, hover ? p.pink : p.accent));
        if (hover)
            yokipet_ui_cursor_hover_rect(context, add,
                YOKIPET_UI_CURSOR_POINTER);
        if (enabled && clicked(context, add)) open_image_dialog(page);
    }
}

static void draw_scrollbar(YokiPetSchedulePage *page,
    struct nk_context *context,
    struct nk_rect content, YokiPetUIPalette p, bool enabled) {
    if (page->scroll_max <= 0.0f) {
        page->scroll_dragging = false;
        return;
    }
    struct nk_rect track = nk_rect(content.x + content.w + 8.0f, content.y,
        6.0f, content.h);
    struct nk_rect hit = nk_rect(track.x - 5.0f, track.y, 16.0f, track.h);
    float content_height = content.h + page->scroll_max;
    float thumb_height = NK_MAX(32.0f,
        content.h * content.h / content_height);
    float travel = NK_MAX(1.0f, content.h - thumb_height);
    float thumb_y = content.y +
        (page->scroll / page->scroll_max) * travel;
    struct nk_rect thumb = nk_rect(track.x, thumb_y, track.w, thumb_height);
    yokipet_ui_paint_rounded_surface(context,track,3,fade(page,p.hover_pink));
    bool hover = hovering(context, hit);
    yokipet_ui_paint_rounded_surface(context,thumb,3,
        fade(page,page->scroll_dragging || hover ? p.pink_hover : p.border));
    if (hover)
        yokipet_ui_cursor_hover_rect(context, hit,
            YOKIPET_UI_CURSOR_POINTER);
    if (enabled && nk_input_is_mouse_pressed(&context->input,
        NK_BUTTON_LEFT) && hover) {
        page->scroll_dragging = true;
        if (hovering(context, thumb)) {
            page->scroll_drag_offset = context->input.mouse.pos.y - thumb.y;
        } else {
            page->scroll_drag_offset = thumb_height * .5f;
            float t = (context->input.mouse.pos.y - content.y -
                page->scroll_drag_offset) / travel;
            if (t < 0.0f) t = 0.0f;
            if (t > 1.0f) t = 1.0f;
            page->scroll = t * page->scroll_max;
        }
        schedule_dirty(page);
    }
    if (page->scroll_dragging) {
        if (enabled && nk_input_is_mouse_down(&context->input,
            NK_BUTTON_LEFT)) {
            float y = context->input.mouse.pos.y - page->scroll_drag_offset;
            float t = (y - content.y) / travel;
            if (t < 0.0f) t = 0.0f;
            if (t > 1.0f) t = 1.0f;
            page->scroll = t * page->scroll_max;
            schedule_dirty(page);
        } else {
            page->scroll_dragging = false;
        }
    }
}

/* One live session belongs to the pet. The editor shows the lifetime total,
   including the part of that session not yet written to the order file. */
static bool work_controls(YokiPetSchedulePage *page, struct nk_context *ctx,
    struct nk_command_buffer *canvas, struct nk_rect r, YokiPetUIPalette p, bool enabled) {
    YokiPetApp *app = page->app;
    const YokiPetScheduleEntry *entry = yokipet_schedule_find(&app->schedule,page->editing_id);
    bool active = entry && app->work.order_id == entry->id;
    uint64_t ms = entry ? yokipet_order_work_ms(app,entry,SDL_GetTicks()) : 0;
    char duration[32];
    yokipet_studio_duration(duration,sizeof(duration),ms);
    const struct nk_user_font *font = yokipet_ui_caption_font(ctx);
    const struct nk_user_font *digits = yokipet_ui_label_font(ctx);
    float opacity = page->opacity;
    bool failed = active && app->work.save_failed;
    const char *name = failed ? tr(app,"pages.preference.schedule.unsaved","Unsaved") :
        tr(app,"pages.preference.schedule.work","Total time");
    float title_w = NK_CLAMP(122.f,font->width(font->userdata,font->height,name,nk_strlen(name))+12,r.w-218);
    draw_text_fit(canvas,nk_rect(r.x,r.y+8,title_w,font->height),name,font,
        alpha(failed ? p.danger : p.muted,opacity));
    draw_text_fit(canvas,nk_rect(r.x,r.y+28,title_w,digits->height),duration,digits,
        alpha(active ? p.accent : p.text,opacity));
    float x = r.x + title_w;
    float y = r.y+(r.h-36)*.5f;
    float w = r.w-title_w;
    if (active) {
        float button = (w-8)*.5f;
        const char *pause = app->timer.running ?
            tr(app,"pages.preference.schedule.pause","Pause") :
            tr(app,"pages.preference.schedule.continue","Resume");
        if (dialog_button(ctx,canvas,nk_rect(x,y,button,36),pause,BTN_LILAC,p,enabled,opacity))
            yokipet_timer_play_pause(app);
        if (dialog_button(ctx,canvas,nk_rect(x+button+8,y,button,36),
            tr(app,"pages.preference.schedule.stop","Stop timer"),BTN_OUTLINE,p,enabled,opacity))
            yokipet_timer_mode_exit(app);
    } else if (page->progress != 2) {
        const char *start = app->work.order_id ?
            tr(app,"pages.preference.schedule.switchWork","Save & switch") :
            (ms ? tr(app,"pages.preference.schedule.resumeWork","Save & resume") :
                tr(app,"pages.preference.schedule.startWork","Save & start"));
        w = NK_MIN(w,font->width(font->userdata,font->height,start,nk_strlen(start))+54);
        struct nk_rect button = nk_rect(x,y,w,36);
        bool hover = enabled && hovering(ctx,button);
        struct nk_color ink = yokipet_ui_action(ctx,"order-start",button,p,BTN_LILAC,hover,opacity);
        nk_fill_triangle(canvas,x+15,y+12,x+24,y+18,x+15,y+24,ink);
        draw_text_fit(canvas,nk_rect(x+32,y+(36-font->height)*.5f,w-38,font->height),
            start,font,ink);
        if (hover) yokipet_ui_cursor_hover_rect(ctx,button,YOKIPET_UI_CURSOR_POINTER);
        return hover && clicked(ctx,button);
    }
    return false;
}

void yokipet_schedule_dialog_draw(YokiPetSchedulePage *page,
    YokiPetPreferences *value, struct nk_context *context) {
    if (!page || !value || !context) return;
    if (!page->dialog_open) return;
    struct nk_rect region = nk_window_get_bounds(context);
    float width = NK_MIN(SCHEDULE_DIALOG_WIDTH, region.w - 40.0f);
    float height = NK_MIN(SCHEDULE_DIALOG_HEIGHT, region.h - 40.0f);
    YokiPetOverlayFrame frame = yokipet_preferences_overlay_frame(region,
        width, height, page->opened_ns, page->closing_ns);
    if (frame.finished) {
        dialog_reset(page);
        return;
    }
    YokiPetUIPalette p = yokipet_ui_palette(yokipet_ui_dark(context));
    yokipet_preferences_overlay_draw(context, region, &frame, p);
    bool closing = page->closing_ns != 0;
    float opacity = frame.visibility;
    page->opacity = opacity;
    float raster_scale = value->ui.raster_scale;
    bool enabled = !closing && yokipet_preferences_overlay_input_ready(
        context, &page->armed);
    bool picker_open = page->picker_field != 0;
    bool dropdown_open = page->dropdown_field != 0;
    bool option_open = page->option_field != 0;
    bool popup_open = picker_open || dropdown_open || option_open;
    bool form_enabled = enabled && !popup_open && !page->confirm_delete;
    bool opened_dropdown = false;
    bool opened_option = false;
    const char *source_labels[YOKIPET_SCHEDULE_DEFAULT_OPTION_COUNT +
        YOKIPET_SCHEDULE_CUSTOM_CAP];
    const char *category_labels[YOKIPET_SCHEDULE_DEFAULT_OPTION_COUNT +
        YOKIPET_SCHEDULE_CUSTOM_CAP];
    int source_count = yokipet_schedule_option_count(&value->app->schedule,
        false);
    int category_count = yokipet_schedule_option_count(&value->app->schedule,
        true);
    struct nk_command_buffer *canvas = nk_window_get_canvas(context);
    struct nk_rect panel = frame.panel;

    struct nk_rect content = nk_rect(panel.x + 24.0f,
        panel.y + SCHEDULE_CONTENT_TOP, panel.w - 48.0f,
        panel.h - SCHEDULE_CONTENT_TOP - SCHEDULE_FOOTER_HEIGHT);
    page->scroll_max = NK_MAX(0.0f, SCHEDULE_CONTENT_HEIGHT - content.h);
    if (page->scroll_to_images || page->scroll > page->scroll_max) page->scroll = page->scroll_max;
    page->scroll_to_images = false;
    if (page->scroll < 0.0f) page->scroll = 0.0f;
    bool pointer_in_content = hovering(context, content);
    bool content_enabled = form_enabled && pointer_in_content &&
        !page->scroll_dragging;
    float base_y = content.y - page->scroll;
    float left = content.x;
    float column = (content.w - 20.0f) * .5f;
    float right = left + column + 20.0f;
    struct nk_rect saved_clip = canvas->clip;
    nk_push_scissor(canvas,nk_rect(content.x-4,content.y,content.w+8,content.h));

    field_label(canvas, nk_rect(left, base_y, column, 18.0f),
        tr(value->app, "pages.preference.schedule.name", "Name"), context,
        alpha(p.muted, opacity));
    const char *images = tr(value->app, "pages.preference.schedule.images", "Images");
    const struct nk_user_font *caption = yokipet_ui_caption_font(context);
    char image_count[128];
    snprintf(image_count, sizeof(image_count), "%s  %zu/%d", images, page->draft_image_count,
        YOKIPET_SCHEDULE_IMAGE_CAP);
    float link_w = NK_MIN(column, 41 + caption->width(caption->userdata, caption->height,
        image_count, nk_strlen(image_count)));
    struct nk_rect jump = nk_rect(left + content.w - link_w, base_y, link_w, 22);
    bool jump_hover = content_enabled && hovering(context, jump);
    struct nk_color link = alpha(jump_hover ? p.accent_hover : p.accent, opacity);
    yokipet_ui_paint_rounded_surface(context,jump,11,alpha(jump_hover ? p.selection : p.hover_pink,opacity));
    yokipet_preferences_icon_draw(value, canvas, YOKIPET_UI_ICON_REFERENCE,
        nk_rect(jump.x + 9, jump.y + 3, 16, 16), link);
    draw_text_fit(canvas, nk_rect(jump.x + 30, jump.y, link_w - 34, jump.h),
        image_count, caption, link);
    if (jump_hover) yokipet_ui_cursor_hover_rect(context, jump, YOKIPET_UI_CURSOR_POINTER);
    if (content_enabled && clicked(context, jump)) {
        page->focus_field = 0;
        page->scroll_to_images = true;
        schedule_dirty(page);
    }
    if (page->name_error)
        draw_text(canvas, nk_rect(left + 120.0f, base_y,
            column - 120.0f, 18.0f), tr(value->app,
            "pages.preference.schedule.nameRequired", "Enter a name"),
            yokipet_ui_caption_font(context), alpha(p.danger, opacity));
    text_field(page, context, canvas,
        nk_rect(left, base_y + 26.0f, content.w, 38.0f), 1, page->title,
        tr(value->app, "pages.preference.schedule.nameHint", "Order name"),
        p, content_enabled, raster_scale);

    float plan_w = content.w * .36f;
    float date_w = (content.w-plan_w-24)*.5f;
    float start_x = left+plan_w+12, end_x = start_x+date_w+12;
    field_label(canvas, nk_rect(left, base_y + 76.0f, plan_w, 18.0f),
        tr(value->app, "pages.preference.schedule.plan", "Schedule"), context,
        alpha(p.muted, opacity));
    const char *plans[2] = {
        tr(value->app,"pages.preference.schedule.pool","Unscheduled"),
        tr(value->app,"pages.preference.schedule.dates","Set dates")};
    int plan = segmented(page,context,canvas,nk_rect(left,base_y+102,plan_w,38),
        plans,2,page->unscheduled ? 0 : 1,p,content_enabled);
    if (page->unscheduled != (plan == 0)) {
        page->unscheduled = plan == 0;
        page->focus_field = 0;
        schedule_dirty(page);
    }
    field_label(canvas, nk_rect(start_x, base_y + 76.0f, date_w, 18.0f),
        tr(value->app, "pages.preference.schedule.start", "Start"), context,
        alpha(p.muted, opacity));
    field_label(canvas, nk_rect(end_x, base_y + 76.0f, date_w, 18.0f),
        tr(value->app, "pages.preference.schedule.end", "End"), context,
        alpha(p.muted, opacity));
    bool opened_start = date_field(page, context, canvas,
        nk_rect(start_x, base_y + 102.0f, date_w, 38.0f),
        page->start_day, 1, p, content_enabled, raster_scale);
    bool opened_end = date_field(page, context, canvas,
        nk_rect(end_x, base_y + 102.0f, date_w, 38.0f),
        page->end_day, 2, p, content_enabled, raster_scale);
    bool opened_picker = opened_start || opened_end;

    field_label(canvas, nk_rect(left, base_y + 160.0f, column, 18.0f),
        tr(value->app, "pages.preference.schedule.usage", "Usage"), context,
        alpha(p.muted, opacity));
    field_label(canvas, nk_rect(right, base_y + 160.0f, column, 18.0f),
        tr(value->app, "pages.preference.schedule.price", "Price"), context,
        alpha(p.muted, opacity));
    const char *usage_labels[2] = {
        tr(value->app, "pages.preference.schedule.usagePrivate", "Personal"),
        tr(value->app, "pages.preference.schedule.usageCommercial", "Commercial")};
    int usage = segmented(page, context, canvas,
        nk_rect(left, base_y + 186.0f, column, 38.0f), usage_labels, 2,
        page->usage, p, content_enabled);
    if (usage != page->usage) {
        page->usage = usage;
        schedule_dirty(page);
    }
    const char *price_labels[2] = {
        tr(value->app, "pages.preference.schedule.pricePaid", "Paid"),
        tr(value->app, "pages.preference.schedule.priceFree", "Free")};
    int free_mode = segmented(page, context, canvas,
        nk_rect(right, base_y + 186.0f, 120.0f, 38.0f), price_labels, 2,
        page->free ? 1 : 0, p, content_enabled);
    if ((free_mode == 1) != page->free) {
        page->free = free_mode == 1;
        if (page->free) page->focus_field = 0;
        schedule_dirty(page);
    }
    text_field(page, context, canvas,
        nk_rect(right + 128.0f, base_y + SCHEDULE_AMOUNT_Y, column - 128.0f, 38.0f), 2,
        page->free ? "" : page->amount,
        page->free ? "\xE2\x80\x94" : tr(value->app,
            "pages.preference.schedule.priceAmount", "Amount"),
        p, content_enabled && !page->free, raster_scale);

    field_label(canvas, nk_rect(left, base_y + 236.0f, column, 18.0f),
        tr(value->app, "pages.preference.schedule.source", "Source"), context,
        alpha(p.muted, opacity));
    field_label(canvas, nk_rect(right, base_y + 236.0f, column, 18.0f),
        tr(value->app, "pages.preference.schedule.category", "Type"), context,
        alpha(p.muted, opacity));
    for (int i = 0; i < source_count; ++i)
        source_labels[i] = yokipet_schedule_option_label(value->app, false, i);
    for (int i = 0; i < category_count; ++i)
        category_labels[i] = yokipet_schedule_option_label(value->app, true, i);
    int source_index = page->source < source_count ? page->source : 0;
    int category_index = page->category < category_count ? page->category : 0;
    if (dropdown_button(page, context, canvas,
        nk_rect(left, base_y + 262.0f, column - 42.0f, 38.0f),
        source_labels[source_index], 1, p, content_enabled, raster_scale))
        opened_dropdown = true;
    bool source_full = source_count >= YOKIPET_SCHEDULE_DEFAULT_OPTION_COUNT +
        YOKIPET_SCHEDULE_CUSTOM_CAP;
    if (plus_button(page, context, canvas,
        nk_rect(left + column - 34.0f, base_y + 262.0f, 34.0f, 38.0f), 1, p,
        content_enabled && !source_full)) opened_option = true;
    if (dropdown_button(page, context, canvas,
        nk_rect(right, base_y + 262.0f, column - 42.0f, 38.0f),
        category_labels[category_index], 2, p, content_enabled, raster_scale))
        opened_dropdown = true;
    bool category_full = category_count >=
        YOKIPET_SCHEDULE_DEFAULT_OPTION_COUNT + YOKIPET_SCHEDULE_CUSTOM_CAP;
    if (plus_button(page, context, canvas,
        nk_rect(right + column - 34.0f, base_y + 262.0f, 34.0f, 38.0f), 2, p,
        content_enabled && !category_full)) opened_option = true;

    float colors_w = page->unscheduled ? content.w : column;
    field_label(canvas, nk_rect(left, base_y + 312.0f, colors_w, 18.0f),
        tr(value->app, "pages.preference.schedule.color", "Color"), context,
        alpha(p.muted, opacity));
    color_swatches(page, context, canvas,
        nk_rect(left, base_y + 338.0f, colors_w, 30.0f), p, content_enabled);
    if (!page->unscheduled) {
        field_label(canvas, nk_rect(right, base_y + 312.0f, column, 18.0f),
            tr(value->app, "pages.preference.schedule.progress", "Progress"),
            context, alpha(p.muted, opacity));
        const char *progress_labels[3] = {
            tr(value->app, "pages.preference.schedule.progressNotStarted",
                "Not started"),
            tr(value->app, "pages.preference.schedule.progressWorking", "Working"),
            tr(value->app, "pages.preference.schedule.progressDone", "Done")};
        int progress = segmented(page, context, canvas,
            nk_rect(right, base_y + 338.0f, column, 30.0f), progress_labels, 3,
            page->progress, p, content_enabled);
        if (progress != page->progress) {
            page->progress = progress;
            schedule_dirty(page);
        }
    }
    field_label(canvas, nk_rect(left, base_y + 380.0f, column, 18.0f),
        tr(value->app, "pages.preference.schedule.details", "Details"),
        context, alpha(p.muted, opacity));
    draw_details_field(page, context, canvas,
        nk_rect(left, base_y + SCHEDULE_DETAILS_Y, content.w, SCHEDULE_DETAILS_HEIGHT), p,
        content_enabled, raster_scale);
    field_label(canvas, nk_rect(left, base_y + 538.0f, column, 18.0f),
        tr(value->app, "pages.preference.schedule.images", "Images"),
        context, alpha(p.muted, opacity));
    draw_image_zone(page, context, canvas,
        nk_rect(left, base_y + 564.0f, content.w, 180.0f), p,
        content_enabled, raster_scale);

    nk_push_scissor(canvas, saved_clip);
    draw_scrollbar(page, context, content, p, form_enabled);

    draw_text(canvas, nk_rect(panel.x + 24.0f, panel.y + 15.0f,
        panel.w - 90.0f, 26.0f), page->editing_id ? tr(value->app,
        "pages.preference.schedule.edit", "Edit order") : tr(value->app,
        "pages.preference.schedule.add", "New order"),
        yokipet_ui_heading_font(context), alpha(p.text, opacity));
    const YokiPetScheduleEntry *stored = yokipet_schedule_find(&value->app->schedule,page->editing_id);
    if (stored && stored->unscheduled) {
        struct nk_rect trash = nk_rect(panel.x+panel.w-92,panel.y+17,32,32);
        bool hot = form_enabled && hovering(context,trash);
        if (hot) {
            yokipet_ui_cursor_hover_rect(context,trash,YOKIPET_UI_CURSOR_POINTER);
            yokipet_ui_paint_rounded_surface(context,trash,16,alpha(p.danger_background,opacity));
        }
        yokipet_preferences_icon_draw(value,canvas,YOKIPET_UI_ICON_TRASH,
            nk_rect(trash.x+7,trash.y+7,18,18),alpha(hot ? p.danger : p.muted,opacity));
        if (hot && clicked(context,trash)) {
            page->confirm_delete = true;
            page->focus_field = 0;
            schedule_dirty(page);
        }
    }
    bool close = close_button(value, context, canvas, panel, p, opacity,
        enabled);

    float footer_y = panel.y + panel.h - SCHEDULE_FOOTER_HEIGHT;
    nk_stroke_line(canvas, panel.x + 24.0f, footer_y,
        panel.x + panel.w - 24.0f, footer_y, 1.0f,
        alpha(p.border_subtle, opacity));
    if (page->confirm_delete) {
        draw_text_fit(canvas,nk_rect(left,footer_y+21,content.w-230,22),
            tr(value->app,"native.alarm.confirmOrder","Delete from schedule?"),caption,
            alpha(p.danger,opacity));
        if (dialog_button(context,canvas,nk_rect(panel.x+panel.w-236,footer_y+14,100,36),
                tr(value->app,"native.delete","Delete"),BTN_DANGER,p,enabled,opacity)) {
            page->confirm_delete = false;
            if (stored && stored->unscheduled && yokipet_schedule_remove_order(value->app,page->editing_id))
                yokipet_schedule_dialog_close(page);
            schedule_dirty(page);
        } else if (close || dialog_button(context,canvas,
            nk_rect(panel.x+panel.w-124,footer_y+14,100,36),
            tr(value->app,"native.cancel","Cancel"),BTN_OUTLINE,p,enabled,opacity)) {
            page->confirm_delete = false;
            schedule_dirty(page);
        }
        return;
    }
    bool start_work = !page->unscheduled && work_controls(page,context,canvas,
        nk_rect(left,footer_y,content.w-234,SCHEDULE_FOOTER_HEIGHT),p,form_enabled);
    bool cancel = dialog_button(context, canvas,
        nk_rect(panel.x + panel.w - 236.0f, footer_y + 14.0f, 100.0f, 36.0f),
        tr(value->app, "native.cancel", "Cancel"), BTN_OUTLINE, p, form_enabled,
        opacity);
    bool save = dialog_button(context, canvas,
        nk_rect(panel.x + panel.w - 124.0f, footer_y + 14.0f, 100.0f, 36.0f),
        tr(value->app, "pages.preference.schedule.save", "Save"), BTN_ROSE, p,
        form_enabled, opacity);

    struct nk_rect picker_bounds = nk_rect(0, 0, 0, 0);
    struct nk_rect dropdown_bounds = nk_rect(0, 0, 0, 0);
    struct nk_rect option_bounds = nk_rect(0, 0, 0, 0);
    bool picked = draw_picker(page, context, canvas, raster_scale, p, enabled,
        &picker_bounds);
    bool dropdown_picked = false;
    int dropdown_selected = 0;
    if (page->dropdown_field == 1) {
        dropdown_selected = page->source;
        dropdown_picked = draw_dropdown(page, context, canvas, source_labels,
            source_count, 1, p, enabled, &dropdown_selected, &dropdown_bounds,
            raster_scale);
        if (dropdown_picked) {
            page->source = dropdown_selected;
            page->dropdown_field = 0;
            schedule_dirty(page);
        }
    } else if (page->dropdown_field == 2) {
        dropdown_selected = page->category;
        dropdown_picked = draw_dropdown(page, context, canvas, category_labels,
            category_count, 2, p, enabled, &dropdown_selected, &dropdown_bounds,
            raster_scale);
        if (dropdown_picked) {
            page->category = dropdown_selected;
            page->dropdown_field = 0;
            schedule_dirty(page);
        }
    }
    int option_action = 0;
    if (page->option_field) {
        bool category = page->option_field == 2;
        option_action = draw_option_popup(page, context, canvas,
            tr(value->app, category ? "pages.preference.schedule.category" :
                "pages.preference.schedule.source",
                category ? "Type" : "Source"), p, enabled, raster_scale,
            &option_bounds);
        if (option_action == 1) commit_option(page);
        else if (option_action == 2) {
            page->option_field = 0;
            page->focus_field = 0;
            page->option_name[0] = '\0';
            schedule_dirty(page);
        }
    }
    bool click_in_region = nk_input_is_mouse_click_in_rect(&context->input,
        NK_BUTTON_LEFT, region);
    bool click_in_picker = picker_open &&
        nk_input_is_mouse_click_in_rect(&context->input, NK_BUTTON_LEFT,
            picker_bounds);
    bool click_in_dropdown = dropdown_open &&
        nk_input_is_mouse_click_in_rect(&context->input, NK_BUTTON_LEFT,
            dropdown_bounds);
    bool click_in_option = option_open &&
        nk_input_is_mouse_click_in_rect(&context->input, NK_BUTTON_LEFT,
            option_bounds);
    bool inside_popup = click_in_picker || click_in_dropdown || click_in_option;
    bool popup_consumed = picked || dropdown_picked || option_action != 0;
    bool opened_popup = opened_picker || opened_dropdown || opened_option;
    bool click_in_panel = hovering(context, panel);
    if (close) {
        yokipet_schedule_dialog_close(page);
    } else if (!popup_consumed) {
        if (popup_open) {
            if (!inside_popup && click_in_region && !opened_popup) {
                page->picker_field = 0;
                page->dropdown_field = 0;
                page->option_field = 0;
                page->focus_field = 0;
            }
        } else {
            if (cancel) yokipet_schedule_dialog_close(page);
            else if (save || start_work) save_dialog(page, start_work);
            else if (enabled && click_in_region && !click_in_panel)
                yokipet_schedule_dialog_close(page);
        }
    }
    if (frame.visibility < 1.0f || closing || page->focus_field)
        value->render_dirty = true;
}

