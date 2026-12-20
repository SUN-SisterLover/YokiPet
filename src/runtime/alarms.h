#ifndef YOKIPET_RUNTIME_ALARMS_H
#define YOKIPET_RUNTIME_ALARMS_H
#include "yokipet/app.h"
#include <SDL3/SDL.h>

typedef enum YokiPetReminderKind {
    YOKIPET_REMINDER_ORDER, YOKIPET_REMINDER_ALARM, YOKIPET_REMINDER_TIMER,
    YOKIPET_REMINDER_HOTKEYS
} YokiPetReminderKind;
typedef struct YokiPetReminder {
    YokiPetReminderKind kind;
    int64_t stamp;
    char title[128], text[YOKIPET_ALARM_TEXT + 64];
    int order_count;
    char deadline[16];
} YokiPetReminder;

bool yokipet_alarms_commit(YokiPetApp *app, const YokiPetAlarms *changed);
void yokipet_alarms_tick(YokiPetApp *app);
bool yokipet_reminder_dismiss(YokiPetApp *app, const YokiPetReminder *notice);
bool yokipet_reminder_event(YokiPetApp *app, const SDL_Event *event);
void yokipet_reminder_show(YokiPetApp *app, const YokiPetReminder *notice);
void yokipet_reminder_follow(YokiPetApp *app);
void yokipet_reminder_close(YokiPetApp *app);
#endif
