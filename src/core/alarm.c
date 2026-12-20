#include "yokipet/alarm.h"
#include "yokipet/schedule.h"
#include "yokipet/path.h"
#include "config_internal.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

bool yokipet_alarm_time(const char *date, const char *clock, int64_t *out) {
    int day, y, m, d;
    if (!out || !yokipet_schedule_parse_date(date, &day) || !clock ||
        strlen(clock) != 5 || clock[2] != ':') return false;
    for (int i = 0; i < 5; ++i)
        if (i != 2 && !isdigit((unsigned char)clock[i])) return false;
    int hour = (clock[0]-'0') * 10 + clock[1]-'0';
    int minute = (clock[3]-'0') * 10 + clock[4]-'0';
    if (hour > 23 || minute > 59) return false;
    yokipet_schedule_civil_from_days(day, &y, &m, &d);
    struct tm local = {.tm_year=y-1900, .tm_mon=m-1, .tm_mday=d,
        .tm_hour=hour, .tm_min=minute, .tm_isdst=-1};
    time_t stamp = mktime(&local);
    if (stamp == (time_t)-1 || local.tm_hour != hour || local.tm_mday != d ||
        local.tm_min != minute) return false;
    *out = (int64_t)stamp;
    return true;
}

void yokipet_alarm_format(int64_t stamp, char *out, size_t cap) {
    time_t when = (time_t)stamp;
    struct tm *local = localtime(&when);
    if (!local || !strftime(out, cap, "%Y-%m-%d %H:%M", local)) out[0] = 0;
}

static bool insert_alarm(YokiPetAlarms *list, int64_t due, const char *text, bool announced) {
    if (due <= 0 || !text || !text[strspn(text, " \t\r\n")] ||
        strlen(text) >= YOKIPET_ALARM_TEXT || list->count >= YOKIPET_ALARM_CAP) return false;
    int i = list->count;
    while (i && list->items[i-1].due > due) {
        list->items[i] = list->items[i-1];
        --i;
    }
    list->items[i] = (YokiPetAlarm){.due=due, .announced=announced};
    snprintf(list->items[i].text, sizeof(list->items[i].text), "%s", text);
    ++list->count;
    return true;
}

bool yokipet_alarm_add(YokiPetAlarms *list, int64_t due, const char *text) {
    return insert_alarm(list, due, text, false);
}

void yokipet_alarm_remove(YokiPetAlarms *list, int index) {
    if (index < 0 || index >= list->count) return;
    memmove(list->items + index, list->items + index + 1,
        (size_t)(--list->count - index) * sizeof(list->items[0]));
}

bool yokipet_alarms_mark_due(YokiPetAlarms *list, int64_t now) {
    bool changed = false;
    for (int i = 0; i < list->count && list->items[i].due <= now; ++i) {
        if (!list->items[i].announced) {
            list->items[i].announced = true;
            changed = true;
        }
    }
    return changed;
}

YokiPetResult yokipet_alarms_store(const char *path, const YokiPetAlarms *list,
    YokiPetError *error) {
    yyjson_mut_doc *doc = yyjson_mut_doc_new(NULL);
    if (!doc) return YOKIPET_ERROR_MEMORY;
    yyjson_mut_val *root = yyjson_mut_obj(doc);
    yyjson_mut_doc_set_root(doc, root);
    yyjson_mut_obj_add_str(doc, root, "format", "yokipet/alarms");
    yyjson_mut_obj_add_int(doc, root, "version", YOKIPET_CONFIG_VERSION);
    yyjson_mut_obj_add_int(doc, root, "dismissedDay", list->dismissed_day);
    yyjson_mut_val *array = yyjson_mut_obj_add_arr(doc, root, "alarms");
    for (int i = 0; i < list->count; ++i) {
        yyjson_mut_val *item = yyjson_mut_arr_add_obj(doc, array);
        yyjson_mut_obj_add_int(doc, item, "due", list->items[i].due);
        yyjson_mut_obj_add_str(doc, item, "text", list->items[i].text);
        yyjson_mut_obj_add_bool(doc, item, "announced", list->items[i].announced);
    }
    YokiPetResult result = yokipet_config_write_document(path, doc, "alarms", error);
    yyjson_mut_doc_free(doc);
    return result;
}

YokiPetResult yokipet_alarms_load(const char *path, YokiPetAlarms *list,
    YokiPetError *error) {
    if (!path || !list) return YOKIPET_ERROR_ARGUMENT;
    if (yokipet_path_is_missing(path)) {
        *list = (YokiPetAlarms){0};
        return YOKIPET_OK;
    }
    yyjson_doc *doc = yokipet_config_read_document(path, "yokipet/alarms", error);
    if (!doc) return YOKIPET_ERROR_FORMAT;
    yyjson_val *root = yyjson_doc_get_root(doc);
    yyjson_val *array = yyjson_obj_get(root, "alarms");
    YokiPetAlarms loaded = {.dismissed_day=(int)yyjson_get_int(yyjson_obj_get(root,"dismissedDay"))};
    size_t i, n;
    yyjson_val *item;
    if (!yyjson_is_arr(array)) goto invalid;
    yyjson_arr_foreach(array, i, n, item) {
        if (!yyjson_is_int(yyjson_obj_get(item, "due")) ||
            !insert_alarm(&loaded, yyjson_get_sint(yyjson_obj_get(item, "due")),
            yyjson_get_str(yyjson_obj_get(item, "text")),
            yyjson_is_true(yyjson_obj_get(item, "announced")))) goto invalid;
    }
    *list = loaded;
    yyjson_doc_free(doc);
    return YOKIPET_OK;
invalid:
    yyjson_doc_free(doc);
    yokipet_error_set(error, YOKIPET_ERROR_FORMAT, "Invalid alarm list or event");
    return YOKIPET_ERROR_FORMAT;
}

uint64_t yokipet_timer_elapsed(const YokiPetTimer *timer, uint64_t now) {
    return timer->accumulated_ms + (timer->running ? now - timer->started_ms : 0);
}

bool yokipet_timer_tick(YokiPetTimer *timer, uint64_t now) {
    if (!timer->running || !timer->countdown ||
        yokipet_timer_elapsed(timer, now) < timer->duration_ms) return false;
    timer->accumulated_ms = timer->duration_ms;
    timer->running = false;
    timer->finished = timer->pending = true;
    return true;
}
