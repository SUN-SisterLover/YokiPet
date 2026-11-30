#include "alarms.h"
#include "../ui/preferences_state.h"
#include "../ui/preferences_notice.h"
#include "runtime.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

bool yokipet_alarms_commit(YokiPetApp *app, const YokiPetAlarms *changed) {
    YokiPetError error = {0};
    if (yokipet_alarms_store(app->alarms_path, changed, &error) != YOKIPET_OK) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Alarm save failed: %s", error.message);
        yokipet_preferences_notice_show_window(app->studio, error.message, true);
        return false;
    }
    app->alarms = *changed;
    app->alarm_check_ms = 0;
    yokipet_preferences_invalidate(app->studio);
    return true;
}

static bool order_reminder(YokiPetApp *app, YokiPetReminder *notice) {
    int today = yokipet_schedule_today();
    if (app->alarms.dismissed_day == today) return false;
    const YokiPetScheduleEntry *first = NULL;
    int count = 0;
    for (size_t i = 0; i < app->schedule.count; ++i) {
        const YokiPetScheduleEntry *e = &app->schedule.entries[i];
        if (e->progress == 2 || e->start_day > today) continue;
        if (!first || e->end_day < first->end_day) first = e;
        ++count;
    }
    if (!first) return false;
    notice->kind = YOKIPET_REMINDER_ORDER;
    notice->stamp = today;
    snprintf(notice->title, sizeof(notice->title), "%s · %d",
        yokipet_i18n_get(app->i18n, "native.alarm.orders", "Unfinished orders"), count);
    char date[16];
    yokipet_schedule_format_date(first->end_day, date, sizeof(date));
    snprintf(notice->text, sizeof(notice->text), "%s  ·  %s", first->title, date);
    return true;
}

void yokipet_alarms_tick(YokiPetApp *app) {
    uint64_t now = SDL_GetTicks();
    if (now < app->alarm_check_ms) return;
    app->alarm_check_ms = now + 250;
    yokipet_reminder_follow(app);
    int64_t wall = (int64_t)time(NULL);
    bool countdown_finished = yokipet_timer_tick(&app->timer, now);
    if (countdown_finished) app->dirty = true;
    bool event_due = yokipet_alarms_mark_due(&app->alarms, wall);
    YokiPetReminder notice = {0};
    if (event_due) {
        YokiPetError error = {0};
        if (yokipet_alarms_store(app->alarms_path, &app->alarms, &error) != YOKIPET_OK)
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Cannot save event reminder state: %s", error.message);
    }
    if ((event_due && app->config.sound.event_enabled) ||
        (countdown_finished && app->config.sound.countdown_enabled)) {
        YokiPetError error = {0};
        if (yokipet_app_play_reminder_sound(app, &error) != YOKIPET_OK)
            SDL_LogWarn(SDL_LOG_CATEGORY_AUDIO, "Reminder sound failed: %s", error.message);
        else if (app->smoke && app->config.sound.reminder_volume_percent > 0.0f)
            SDL_Log("Reminder sound started (event=%d, countdown=%d)", event_due, countdown_finished);
    }
    if (app->studio && app->studio->window && app->studio->page == 1 &&
        app->studio->timeline_minute != wall / 60) {
        app->studio->timeline_minute = wall / 60;
        yokipet_preferences_invalidate(app->studio);
    }
    if (app->alarms.count && app->alarms.items[0].due <= wall) {
        const YokiPetAlarm *first = &app->alarms.items[0];
        notice.kind = YOKIPET_REMINDER_ALARM;
        notice.stamp = first->due;
        yokipet_alarm_format(first->due, notice.title, sizeof(notice.title));
        snprintf(notice.text, sizeof(notice.text), "%s", first->text);
    } else if (app->timer.pending) {
        notice.kind = YOKIPET_REMINDER_TIMER;
        snprintf(notice.title, sizeof(notice.title), "%s",
            yokipet_i18n_get(app->i18n, "native.alarm.down", "Countdown"));
        snprintf(notice.text, sizeof(notice.text), "%s",
            yokipet_i18n_get(app->i18n, "native.alarm.finished", "Time is up!"));
    } else if (!order_reminder(app, &notice)) {
        yokipet_reminder_close(app);
        return;
    }
    yokipet_reminder_show(app, &notice);
}

bool yokipet_reminder_dismiss(YokiPetApp *app, const YokiPetReminder *notice) {
    YokiPetAlarms changed = app->alarms;
    if (notice->kind == YOKIPET_REMINDER_TIMER) app->timer.pending = false;
    else {
        if (notice->kind == YOKIPET_REMINDER_ORDER) changed.dismissed_day = (int)notice->stamp;
        else {
            for (int i = 0; i < changed.count; ++i) {
                if (changed.items[i].due == notice->stamp &&
                    strcmp(changed.items[i].text, notice->text) == 0) {
                    yokipet_alarm_remove(&changed, i);
                    break;
                }
            }
        }
        if (!yokipet_alarms_commit(app, &changed)) return false;
    }
    app->alarm_check_ms = 0;
    return true;
}
