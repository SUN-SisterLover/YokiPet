#include "yokipet/schedule.h"
#include "yokipet/path.h"
#include "config_internal.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define SCHEDULE_FORMAT "yokipet/schedule"

static bool leap_year(int year) {
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

bool yokipet_schedule_date_valid(int year, int month, int day) {
    if (year < 1970 || year > 2999 || month < 1 || month > 12 || day < 1)
        return false;
    return day <= yokipet_schedule_days_in_month(year, month);
}

int yokipet_schedule_days_in_month(int year, int month) {
    static const int lengths[] = {31, 28, 31, 30, 31, 30,
        31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12) return 0;
    return month == 2 && leap_year(year) ? 29 : lengths[month - 1];
}

/* Howard Hinnant's civil calendar conversions; day 0 is 1970-01-01. */
int yokipet_schedule_days_from_civil(int year, int month, int day) {
    int adjusted = year - (month <= 2);
    int era = (adjusted >= 0 ? adjusted : adjusted - 399) / 400;
    unsigned year_of_era = (unsigned)(adjusted - era * 400);
    unsigned day_of_year = (unsigned)((153 * (month + (month > 2 ? -3 : 9)) + 2)
        / 5 + day - 1);
    unsigned day_of_era = year_of_era * 365 + year_of_era / 4 -
        year_of_era / 100 + day_of_year;
    return era * 146097 + (int)day_of_era - 719468;
}

void yokipet_schedule_civil_from_days(int days, int *year, int *month,
    int *day) {
    int shifted = days + 719468;
    int era = (shifted >= 0 ? shifted : shifted - 146096) / 146097;
    unsigned day_of_era = (unsigned)(shifted - era * 146097);
    unsigned year_of_era = (day_of_era - day_of_era / 1460 +
        day_of_era / 36524 - day_of_era / 146096) / 365;
    unsigned day_of_year = day_of_era - (365 * year_of_era + year_of_era / 4 -
        year_of_era / 100);
    unsigned month_index = (5 * day_of_year + 2) / 153;
    unsigned result_day = day_of_year - (153 * month_index + 2) / 5 + 1;
    unsigned result_month = month_index + (month_index < 10 ? 3 : -9);
    int result_year = (int)year_of_era + era * 400 + (result_month <= 2);
    if (year) *year = result_year;
    if (month) *month = (int)result_month;
    if (day) *day = (int)result_day;
}

int yokipet_schedule_today(void) {
    time_t now = time(NULL);
    struct tm local;
    if (now == (time_t)-1) return 0;
#ifdef _WIN32
    if (localtime_s(&local, &now) != 0) return 0;
#else
    if (!localtime_r(&now, &local)) return 0;
#endif
    return yokipet_schedule_days_from_civil(local.tm_year + 1900,
        local.tm_mon + 1, local.tm_mday);
}

int yokipet_schedule_weekday(int days) {
    int value = (days + 4) % 7;
    return value < 0 ? value + 7 : value;
}

void yokipet_schedule_format_date(int days, char *text, size_t capacity) {
    int year = 1970, month = 1, day = 1;
    if (!text || !capacity) return;
    yokipet_schedule_civil_from_days(days, &year, &month, &day);
    snprintf(text, capacity, "%04d-%02d-%02d", year, month, day);
}

bool yokipet_schedule_parse_date(const char *text, int *days) {
    if (!text) return false;
    char *end = NULL;
    long year = strtol(text, &end, 10);
    if (end == text || *end != '-') return false;
    long month = strtol(end + 1, &end, 10);
    if (*end != '-') return false;
    long day = strtol(end + 1, &end, 10);
    if (*end != '\0') return false;
    if (!yokipet_schedule_date_valid((int)year, (int)month, (int)day))
        return false;
    if (days) *days = yokipet_schedule_days_from_civil((int)year,
        (int)month, (int)day);
    return true;
}

static void copy_title(char *target, size_t capacity, const char *source) {
    size_t used = 0;
    if (!target || !capacity) return;
    target[0] = '\0';
    if (!source) return;
    const char *cursor = source;
    while (*cursor && used + 1 < capacity) {
        unsigned char lead = (unsigned char)*cursor;
        size_t length = lead < 0x80 ? 1 : (lead >> 5) == 6 ? 2 :
            (lead >> 4) == 14 ? 3 : (lead >> 3) == 30 ? 4 : 1;
        if (used + length >= capacity || strlen(cursor) < length) break;
        memcpy(target + used, cursor, length);
        used += length;
        cursor += length;
    }
    target[used] = '\0';
}

void yokipet_schedule_init(YokiPetSchedule *schedule) {
    if (!schedule) return;
    memset(schedule, 0, sizeof(*schedule));
    schedule->next_id = 1;
}

int yokipet_schedule_option_count(const YokiPetSchedule *schedule,
    bool category) {
    if (!schedule) return YOKIPET_SCHEDULE_DEFAULT_OPTION_COUNT;
    size_t custom = category ? schedule->custom_category_count :
        schedule->custom_source_count;
    return YOKIPET_SCHEDULE_DEFAULT_OPTION_COUNT + (int)custom;
}

const char *yokipet_schedule_custom_option(const YokiPetSchedule *schedule,
    bool category, int index) {
    if (!schedule || index < 0) return NULL;
    size_t custom = category ? schedule->custom_category_count :
        schedule->custom_source_count;
    if ((size_t)index >= custom) return NULL;
    return category ? schedule->custom_categories[index] :
        schedule->custom_sources[index];
}

int yokipet_schedule_add_option(YokiPetSchedule *schedule, bool category,
    const char *name) {
    if (!schedule || !name || !name[0]) return -1;
    char (*target)[YOKIPET_SCHEDULE_OPTION_NAME_CAP] = category ?
        schedule->custom_categories : schedule->custom_sources;
    size_t *count = category ? &schedule->custom_category_count :
        &schedule->custom_source_count;
    for (size_t i = 0; i < *count; ++i)
        if (strcmp(target[i], name) == 0)
            return YOKIPET_SCHEDULE_DEFAULT_OPTION_COUNT + (int)i;
    if (*count >= YOKIPET_SCHEDULE_CUSTOM_CAP) return -1;
    copy_title(target[*count], YOKIPET_SCHEDULE_OPTION_NAME_CAP, name);
    if (!target[*count][0]) return -1;
    (*count)++;
    return YOKIPET_SCHEDULE_DEFAULT_OPTION_COUNT + (int)(*count - 1);
}

int yokipet_schedule_span(const YokiPetScheduleEntry *entry) {
    return entry->unscheduled ? entry->span_days : entry->end_day - entry->start_day + 1;
}

bool yokipet_schedule_set_range(YokiPetScheduleEntry *entry, int first, int last) {
    if (!entry || first < 0 || last < first ||
        last > yokipet_schedule_days_from_civil(2999, 12, 31)) return false;
    entry->unscheduled = false;
    entry->span_days = 0;
    entry->start_day = first;
    entry->end_day = last;
    return true;
}

void yokipet_schedule_unplan(YokiPetScheduleEntry *entry) {
    if (!entry || entry->unscheduled) return;
    entry->span_days = yokipet_schedule_span(entry);
    entry->start_day = entry->end_day = 0;
    entry->unscheduled = true;
}

bool yokipet_schedule_can_track_time(const YokiPetScheduleEntry *entry) {
    return entry && !entry->unscheduled && entry->progress != 2;
}

bool yokipet_schedule_remind(const YokiPetScheduleEntry *entry, int today) {
    return !entry->unscheduled && entry->progress != 2 && entry->start_day <= today;
}

static bool apply_draft(YokiPetSchedule *schedule, YokiPetScheduleEntry *entry,
    const YokiPetScheduleDraft *draft) {
    int first = draft->start_day, last = draft->end_day;
    if (last < first) {
        int swap = first;
        first = last;
        last = swap;
    }
    if (first < 0 || last > yokipet_schedule_days_from_civil(2999, 12, 31))
        return false;
    memset(entry, 0, sizeof(*entry));
    yokipet_schedule_set_range(entry, first, last);
    if (draft->unscheduled) yokipet_schedule_unplan(entry);
    copy_title(entry->title, sizeof(entry->title), draft->title);
    copy_title(entry->details, sizeof(entry->details), draft->details);
    for (size_t i = 0; i < draft->image_count &&
        entry->image_count < YOKIPET_SCHEDULE_IMAGE_CAP; ++i) {
        if (!draft->images || !draft->images[i] || !draft->images[i][0])
            continue;
        copy_title(entry->images[entry->image_count],
            sizeof(entry->images[entry->image_count]), draft->images[i]);
        if (entry->images[entry->image_count][0]) entry->image_count++;
    }
    entry->color = draft->color < 0 ? 0 :
        draft->color >= YOKIPET_SCHEDULE_COLOR_COUNT ?
        YOKIPET_SCHEDULE_COLOR_COUNT - 1 : draft->color;
    entry->usage = draft->usage < 0 ? 0 :
        draft->usage >= YOKIPET_SCHEDULE_USAGE_COUNT ?
        YOKIPET_SCHEDULE_USAGE_COUNT - 1 : draft->usage;
    entry->free = draft->free;
    entry->price = !draft->free && isfinite(draft->price) && draft->price > 0.0 ?
        draft->price : 0.0;
    if (entry->price > 1.0e9) entry->price = 1.0e9;
    int sources = yokipet_schedule_option_count(schedule, false);
    int categories = yokipet_schedule_option_count(schedule, true);
    if (sources < 1) sources = 1;
    if (categories < 1) categories = 1;
    entry->source = draft->source < 0 ? 0 :
        draft->source >= sources ? sources - 1 : draft->source;
    entry->category = draft->category < 0 ? 0 :
        draft->category >= categories ? categories - 1 : draft->category;
    entry->progress = draft->progress < 0 ? 0 :
        draft->progress >= YOKIPET_SCHEDULE_PROGRESS_COUNT ?
        YOKIPET_SCHEDULE_PROGRESS_COUNT - 1 : draft->progress;
    return true;
}

YokiPetScheduleEntry *yokipet_schedule_find(YokiPetSchedule *schedule,
    uint32_t id) {
    if (!schedule || !id) return NULL;
    for (size_t i = 0; i < schedule->count; ++i)
        if (schedule->entries[i].id == id) return &schedule->entries[i];
    return NULL;
}

bool yokipet_schedule_add(YokiPetSchedule *schedule,
    const YokiPetScheduleDraft *draft) {
    if (!schedule || !draft || !draft->title || !draft->title[0] ||
        schedule->count >= YOKIPET_SCHEDULE_CAP) return false;
    YokiPetScheduleEntry *entry = &schedule->entries[schedule->count];
    if (!apply_draft(schedule, entry, draft)) return false;
    ++schedule->count;
    entry->id = schedule->next_id++;
    return true;
}

bool yokipet_schedule_update(YokiPetSchedule *schedule, uint32_t id,
    const YokiPetScheduleDraft *draft) {
    YokiPetScheduleEntry *entry = yokipet_schedule_find(schedule, id);
    if (!entry || !draft || !draft->title || !draft->title[0]) return false;
    /* The editor never owns the running clock or the previously recorded time. */
    uint64_t worked_ms = entry->worked_ms;
    if (!apply_draft(schedule, entry, draft)) return false;
    entry->worked_ms = worked_ms;
    entry->id = id;
    return true;
}

static const char *get_string(yyjson_val *object, const char *key) {
    yyjson_val *value = yyjson_obj_get(object, key);
    return yyjson_is_str(value) ? yyjson_get_str(value) : NULL;
}
static bool get_bool(yyjson_val *object, const char *key, bool fallback) {
    yyjson_val *value = yyjson_obj_get(object, key);
    return yyjson_is_bool(value) ? yyjson_get_bool(value) : fallback;
}
static int get_int(yyjson_val *object, const char *key, int fallback) {
    yyjson_val *value = yyjson_obj_get(object, key);
    return yyjson_is_num(value) ? (int)yyjson_get_sint(value) : fallback;
}
static double get_real(yyjson_val *object, const char *key, double fallback) {
    yyjson_val *value = yyjson_obj_get(object, key);
    return yyjson_is_num(value) ? yyjson_get_num(value) : fallback;
}

static bool read_options(yyjson_val *root, const char *key,
    YokiPetSchedule *schedule, bool category) {
    yyjson_val *array = yyjson_obj_get(root, key);
    if (!array) return true;
    if (!yyjson_is_arr(array)) return false;
    size_t index = 0, count = 0;
    yyjson_val *item;
    yyjson_arr_foreach(array, index, count, item) {
        if (!yyjson_is_str(item) || yyjson_get_len(item) >= YOKIPET_SCHEDULE_OPTION_NAME_CAP ||
            yokipet_schedule_add_option(schedule, category, yyjson_get_str(item)) < 0)
            return false;
    }
    return true;
}

YokiPetResult yokipet_schedule_load(const char *path,
    YokiPetSchedule *schedule, YokiPetError *error) {
    if (!path || !schedule) return YOKIPET_ERROR_ARGUMENT;
    yokipet_schedule_init(schedule);
    if (yokipet_path_is_missing(path)) return YOKIPET_OK;
    yyjson_doc *document = yokipet_config_read_document(path,
        SCHEDULE_FORMAT, error);
    if (!document) return YOKIPET_ERROR_FORMAT;
    yyjson_val *root = yyjson_doc_get_root(document);
    if (!read_options(root, "customSources", schedule, false) ||
        !read_options(root, "customCategories", schedule, true)) goto invalid;
    yyjson_val *entries = yyjson_obj_get(yyjson_doc_get_root(document),
        "entries");
    if (!yyjson_is_arr(entries)) goto invalid;
    {
        size_t index = 0, count = 0;
        yyjson_val *item;
        yyjson_arr_foreach(entries, index, count, item) {
            const char *title = get_string(item, "title");
            const char *start = get_string(item, "start");
            const char *end = get_string(item, "end");
            yyjson_val *pending = yyjson_obj_get(item, "unscheduled");
            yyjson_val *worked = yyjson_obj_get(item, "workedMs");
            if ((pending && !yyjson_is_bool(pending)) ||
                (worked && !yyjson_is_uint(worked))) goto invalid;
            bool unscheduled = yyjson_is_true(pending);
            int start_day = 0, end_day = 0;
            if (unscheduled) {
                yyjson_val *span = yyjson_obj_get(item, "spanDays");
                if (span) {
                    if (!yyjson_is_uint(span) || !yyjson_get_uint(span) ||
                        yyjson_get_uint(span) > (uint64_t)yokipet_schedule_days_from_civil(2999, 12, 31) + 1)
                        goto invalid;
                    end_day = (int)yyjson_get_uint(span) - 1;
                }
            } else if (!yokipet_schedule_parse_date(start, &start_day) ||
                !yokipet_schedule_parse_date(end, &end_day)) goto invalid;
            if (!title || !title[0] || strlen(title) >= YOKIPET_SCHEDULE_TITLE_CAP ||
                yyjson_get_len(yyjson_obj_get(item, "details")) >= YOKIPET_SCHEDULE_DETAILS_CAP)
                goto invalid;
            int palette = get_int(item, "color", 0);
            int usage = get_int(item, "usage", 0);
            bool free = get_bool(item, "free", false);
            double price = get_real(item, "price", 0.0);
            int source = get_int(item, "source", 0);
            int category = get_int(item, "category", 0);
            int progress = get_int(item, "progress", 0);
            char image_storage[YOKIPET_SCHEDULE_IMAGE_CAP][YOKIPET_PATH_CAP];
            const char *images[YOKIPET_SCHEDULE_IMAGE_CAP];
            size_t image_count = 0;
            yyjson_val *image_array = yyjson_obj_get(item, "images");
            if (image_array && !yyjson_is_arr(image_array)) goto invalid;
            if (image_array) {
                size_t image_index = 0, image_total = 0;
                yyjson_val *image;
                yyjson_arr_foreach(image_array, image_index, image_total, image) {
                    if (!yyjson_is_str(image) || image_count >=
                        YOKIPET_SCHEDULE_IMAGE_CAP ||
                        yyjson_get_len(image) >= YOKIPET_SCHEDULE_IMAGE_PATH_CAP) goto invalid;
                    copy_title(image_storage[image_count], YOKIPET_PATH_CAP,
                        yyjson_get_str(image));
                    if (!image_storage[image_count][0]) continue;
                    images[image_count] = image_storage[image_count];
                    image_count++;
                }
            }
            YokiPetScheduleDraft draft = {
                .title = title,
                .details = get_string(item, "details"),
                .images = images,
                .image_count = image_count,
                .unscheduled = unscheduled,
                .start_day = start_day,
                .end_day = end_day,
                .color = palette,
                .usage = usage,
                .free = free,
                .price = price,
                .source = source,
                .category = category,
                .progress = progress};
            if (!yokipet_schedule_add(schedule, &draft)) goto invalid;
            schedule->entries[schedule->count - 1].worked_ms = yyjson_get_uint(worked);
            yyjson_val *id = yyjson_obj_get(item, "id");
            if (id) {
                if (!yyjson_is_uint(id) || !yyjson_get_uint(id) ||
                    yyjson_get_uint(id) >= UINT32_MAX) goto invalid;
                uint32_t value = (uint32_t)yyjson_get_uint(id);
                for (size_t j = 0; j + 1 < schedule->count; ++j)
                    if (schedule->entries[j].id == value) goto invalid;
                schedule->entries[schedule->count - 1].id = value;
                if (value >= schedule->next_id) schedule->next_id = value + 1;
            }
        }
    }
    yyjson_doc_free(document);
    return YOKIPET_OK;
invalid:
    yyjson_doc_free(document);
    yokipet_schedule_init(schedule);
    yokipet_error_set(error, YOKIPET_ERROR_FORMAT, "Invalid schedule or order");
    return YOKIPET_ERROR_FORMAT;
}

YokiPetResult yokipet_schedule_save(const char *path,
    const YokiPetSchedule *schedule, YokiPetError *error) {
    if (!path || !schedule) return YOKIPET_ERROR_ARGUMENT;
    yyjson_mut_doc *document = yyjson_mut_doc_new(NULL);
    if (!document) return YOKIPET_ERROR_MEMORY;
    yyjson_mut_val *root = yyjson_mut_obj(document);
    yyjson_mut_doc_set_root(document, root);
    yyjson_mut_obj_add_strcpy(document, root, "format", SCHEDULE_FORMAT);
    yyjson_mut_obj_add_int(document, root, "version", YOKIPET_CONFIG_VERSION);
    yyjson_mut_val *sources = yyjson_mut_obj_add_arr(document, root,
        "customSources");
    for (size_t i = 0; i < schedule->custom_source_count; ++i)
        yyjson_mut_arr_add_strcpy(document, sources,
            schedule->custom_sources[i]);
    yyjson_mut_val *categories = yyjson_mut_obj_add_arr(document, root,
        "customCategories");
    for (size_t i = 0; i < schedule->custom_category_count; ++i)
        yyjson_mut_arr_add_strcpy(document, categories,
            schedule->custom_categories[i]);
    yyjson_mut_val *entries = yyjson_mut_obj_add_arr(document, root, "entries");
    char start[16], end[16];
    for (size_t i = 0; i < schedule->count; ++i) {
        const YokiPetScheduleEntry *entry = &schedule->entries[i];
        yyjson_mut_val *item = yyjson_mut_arr_add_obj(document, entries);
        yyjson_mut_obj_add_uint(document, item, "id", entry->id);
        yyjson_mut_obj_add_strcpy(document, item, "title", entry->title);
        if (entry->unscheduled) {
            yyjson_mut_obj_add_bool(document, item, "unscheduled", true);
            yyjson_mut_obj_add_int(document, item, "spanDays", entry->span_days);
        } else {
            yokipet_schedule_format_date(entry->start_day, start, sizeof(start));
            yokipet_schedule_format_date(entry->end_day, end, sizeof(end));
            yyjson_mut_obj_add_strcpy(document, item, "start", start);
            yyjson_mut_obj_add_strcpy(document, item, "end", end);
        }
        if (entry->worked_ms)
            yyjson_mut_obj_add_uint(document, item, "workedMs", entry->worked_ms);
        yyjson_mut_obj_add_int(document, item, "color", entry->color);
        yyjson_mut_obj_add_int(document, item, "usage", entry->usage);
        yyjson_mut_obj_add_bool(document, item, "free", entry->free);
        yyjson_mut_obj_add_real(document, item, "price", entry->price);
        yyjson_mut_obj_add_int(document, item, "source", entry->source);
        yyjson_mut_obj_add_int(document, item, "category", entry->category);
        yyjson_mut_obj_add_int(document, item, "progress", entry->progress);
        if (entry->details[0])
            yyjson_mut_obj_add_strcpy(document, item, "details", entry->details);
        if (entry->image_count) {
            yyjson_mut_val *images = yyjson_mut_obj_add_arr(document, item,
                "images");
            for (size_t image = 0; image < entry->image_count; ++image)
                yyjson_mut_arr_add_strcpy(document, images,
                    entry->images[image]);
        }
    }
    YokiPetResult result = yokipet_config_write_document(path, document,
        "schedule file", error);
    yyjson_mut_doc_free(document);
    return result;
}
