#include "alarms.h"
#include "../ui/preferences_state.h"
#include "../ui/preferences_notice.h"
#include "runtime.h"
#ifdef _WIN32
#include "../platform/windows_reference_hotkeys.h"
#endif
#include <stdio.h>
#include <string.h>
#include <time.h>

bool yokipet_alarms_commit(YokiPetApp *app, const YokiPetAlarms *changed) {
    if (app->alarms_load_failed) return false;
    YokiPetError error = {0};
    if (yokipet_alarms_store(app->alarms_path, changed, &error) != YOKIPET_OK) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Alarm save failed: %s", error.message);
        yokipet_preferences_notice_show_window(app->studio, yokipet_i18n_get(app->i18n,
            "native.alarm.saveError", "Changes not saved. Check write access and retry."), true);
        return false;
    }
    app->alarms = *changed;
    app->alarm_check_ms = 0;
    yokipet_preferences_invalidate(app->studio);
    return true;
}

static bool order_reminder(YokiPetApp *app, YokiPetReminder *notice) {
    int today = yokipet_schedule_today();
    if (app->schedule_load_failed || app->alarms.dismissed_day == today) return false;
    const YokiPetScheduleEntry *first = NULL;
    int count = 0;
    for (size_t i = 0; i < app->schedule.count; ++i) {
        const YokiPetScheduleEntry *e = &app->schedule.entries[i];
        if (!yokipet_schedule_remind(e, today)) continue;
        if (!first || e->end_day < first->end_day) first = e;
        ++count;
    }
    if (!first) return false;
    notice->kind = YOKIPET_REMINDER_ORDER;
    notice->stamp = today;
    notice->order_count = count;
    SDL_strlcpy(notice->title,yokipet_i18n_get(app->i18n,"native.alarm.orders","Unfinished orders"),
        sizeof(notice->title));
    SDL_strlcpy(notice->text,first->title,sizeof(notice->text));
    yokipet_schedule_format_date(first->end_day,notice->deadline,sizeof(notice->deadline));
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
    bool event_due = !app->alarms_load_failed && yokipet_alarms_mark_due(&app->alarms, wall);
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
    /* Refresh both the event timeline and the calendar's current-day marker. */
    if (app->studio && app->studio->window && app->studio->timeline_minute != wall / 60) {
        app->studio->timeline_minute = wall / 60;
        yokipet_preferences_invalidate(app->studio);
    }
    if (!app->alarms_load_failed && app->alarms.count && app->alarms.items[0].due <= wall) {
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
#ifdef _WIN32
    } else if (now < app->hotkey_hint_until_ms && app->config.window.visible &&
        !app->window_minimized && !app->color_picker) {
        bool enabled = yokipet_hotkeys_enabled();
        notice.kind = YOKIPET_REMINDER_HOTKEYS;
        notice.stamp = enabled;
        SDL_strlcpy(notice.text, yokipet_i18n_get(app->i18n,
            enabled ? "referenceKeys.modeOn" : "referenceKeys.modeOff",
            enabled ? "Global shortcuts on" : "Global shortcuts off"), sizeof(notice.text));
#endif
    } else if (!order_reminder(app, &notice)) {
        yokipet_reminder_close(app);
        return;
    }
    yokipet_reminder_show(app, &notice);
}

bool yokipet_reminder_dismiss(YokiPetApp *app, const YokiPetReminder *notice) {
    if (notice->kind == YOKIPET_REMINDER_HOTKEYS) return false;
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
        /* A damaged event file must not prevent dismissing an order for this session. */
        if (app->alarms_load_failed && notice->kind == YOKIPET_REMINDER_ORDER)
            app->alarms.dismissed_day = changed.dismissed_day;
        else if (!yokipet_alarms_commit(app, &changed)) return false;
    }
    app->alarm_check_ms = 0;
    return true;
}
