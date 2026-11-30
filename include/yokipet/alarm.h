#ifndef YOKIPET_ALARM_H
#define YOKIPET_ALARM_H
#include "yokipet/common.h"

#define YOKIPET_ALARM_CAP 64
#define YOKIPET_ALARM_TEXT 192

typedef struct YokiPetAlarm {
    int64_t due;
    char text[YOKIPET_ALARM_TEXT];
    bool announced;
} YokiPetAlarm;

typedef struct YokiPetAlarms {
    YokiPetAlarm items[YOKIPET_ALARM_CAP];
    int count;
    int dismissed_day;
} YokiPetAlarms;

typedef struct YokiPetTimer {
    uint64_t accumulated_ms, started_ms, duration_ms;
    bool running, countdown, finished, pending;
} YokiPetTimer;

bool yokipet_alarm_time(const char *date, const char *clock, int64_t *out);
void yokipet_alarm_format(int64_t stamp, char *out, size_t cap);
bool yokipet_alarm_add(YokiPetAlarms *list, int64_t due, const char *text);
bool yokipet_alarms_mark_due(YokiPetAlarms *list, int64_t now);
void yokipet_alarm_remove(YokiPetAlarms *list, int index);
YokiPetResult yokipet_alarms_store(const char *path, const YokiPetAlarms *list, YokiPetError *error);
YokiPetResult yokipet_alarms_load(const char *path, YokiPetAlarms *list, YokiPetError *error);
uint64_t yokipet_timer_elapsed(const YokiPetTimer *timer, uint64_t now);
bool yokipet_timer_tick(YokiPetTimer *timer, uint64_t now);
#endif
