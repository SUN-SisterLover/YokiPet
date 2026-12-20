#ifndef YOKIPET_SCHEDULE_H
#define YOKIPET_SCHEDULE_H

#include "yokipet/common.h"

#define YOKIPET_SCHEDULE_CAP 128
#define YOKIPET_SCHEDULE_TITLE_CAP 64
#define YOKIPET_SCHEDULE_DETAILS_CAP 512
#define YOKIPET_SCHEDULE_IMAGE_CAP 3
#define YOKIPET_SCHEDULE_IMAGE_PATH_CAP 512
#define YOKIPET_SCHEDULE_COLOR_COUNT 8
#define YOKIPET_SCHEDULE_USAGE_COUNT 2
#define YOKIPET_SCHEDULE_PROGRESS_COUNT 3
#define YOKIPET_SCHEDULE_DEFAULT_OPTION_COUNT 3
#define YOKIPET_SCHEDULE_CUSTOM_CAP 5
#define YOKIPET_SCHEDULE_OPTION_NAME_CAP 32

typedef struct YokiPetScheduleEntry {
    uint32_t id;
    char title[YOKIPET_SCHEDULE_TITLE_CAP];
    char details[YOKIPET_SCHEDULE_DETAILS_CAP];
    char images[YOKIPET_SCHEDULE_IMAGE_CAP]
        [YOKIPET_SCHEDULE_IMAGE_PATH_CAP];
    size_t image_count;
    int start_day;
    int end_day;
    bool unscheduled;
    int span_days; /* Unscheduled: retain the duration, never a fictitious date. */
    uint64_t worked_ms;
    int color;
    int usage;
    bool free;
    double price;
    int source;
    int category;
    int progress;
} YokiPetScheduleEntry;

typedef struct YokiPetScheduleDraft {
    const char *title;
    const char *details;
    const char *const *images;
    size_t image_count;
    int start_day;
    int end_day;
    bool unscheduled;
    int color;
    int usage;
    bool free;
    double price;
    int source;
    int category;
    int progress;
} YokiPetScheduleDraft;

typedef struct YokiPetSchedule {
    YokiPetScheduleEntry entries[YOKIPET_SCHEDULE_CAP];
    size_t count;
    uint32_t next_id;
    char custom_sources[YOKIPET_SCHEDULE_CUSTOM_CAP]
        [YOKIPET_SCHEDULE_OPTION_NAME_CAP];
    size_t custom_source_count;
    char custom_categories[YOKIPET_SCHEDULE_CUSTOM_CAP]
        [YOKIPET_SCHEDULE_OPTION_NAME_CAP];
    size_t custom_category_count;
} YokiPetSchedule;

#ifdef __cplusplus
extern "C" {
#endif

void yokipet_schedule_init(YokiPetSchedule *schedule);
bool yokipet_schedule_add(YokiPetSchedule *schedule,
    const YokiPetScheduleDraft *draft);
bool yokipet_schedule_update(YokiPetSchedule *schedule, uint32_t id,
    const YokiPetScheduleDraft *draft);
YokiPetScheduleEntry *yokipet_schedule_find(YokiPetSchedule *schedule,
    uint32_t id);
/* Scheduled ranges include both endpoints. Day zero is a real day. */
int yokipet_schedule_span(const YokiPetScheduleEntry *entry);
bool yokipet_schedule_set_range(YokiPetScheduleEntry *entry, int first, int last);
void yokipet_schedule_unplan(YokiPetScheduleEntry *entry);
bool yokipet_schedule_can_track_time(const YokiPetScheduleEntry *entry);
bool yokipet_schedule_remind(const YokiPetScheduleEntry *entry, int today);
int yokipet_schedule_option_count(const YokiPetSchedule *schedule,
    bool category);
const char *yokipet_schedule_custom_option(const YokiPetSchedule *schedule,
    bool category, int index);
int yokipet_schedule_add_option(YokiPetSchedule *schedule, bool category,
    const char *name);
YokiPetResult yokipet_schedule_load(const char *path,
    YokiPetSchedule *schedule, YokiPetError *error);
YokiPetResult yokipet_schedule_save(const char *path,
    const YokiPetSchedule *schedule, YokiPetError *error);

int yokipet_schedule_days_from_civil(int year, int month, int day);
void yokipet_schedule_civil_from_days(int days,
    int *year, int *month, int *day);
int yokipet_schedule_today(void);
int yokipet_schedule_weekday(int days);
int yokipet_schedule_days_in_month(int year, int month);
bool yokipet_schedule_date_valid(int year, int month, int day);
void yokipet_schedule_format_date(int days, char *text, size_t capacity);
bool yokipet_schedule_parse_date(const char *text, int *days);

#ifdef __cplusplus
}
#endif

#endif
