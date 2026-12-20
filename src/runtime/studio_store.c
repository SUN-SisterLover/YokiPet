#include "studio_store.h"
#include "../ui/preferences_notice.h"
#include "../ui/timer_mode.h"
#include "yokipet/i18n.h"
#include "yokipet/preferences.h"
#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

bool yokipet_studio_load(YokiPetApp *app, YokiPetStudioStore store) {
    YokiPetError error = {0};
    bool orders = store == YOKIPET_STORE_SCHEDULE;
    bool *failed = orders ? &app->schedule_load_failed : &app->alarms_load_failed;
    YokiPetResult result = orders ?
        yokipet_schedule_load(app->schedule_path, &app->schedule, &error) :
        yokipet_alarms_load(app->alarms_path, &app->alarms, &error);
    *failed = result != YOKIPET_OK;
    if (*failed)
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "%s read failed: %s",
            orders ? "Schedule" : "Alarms", error.message);
    app->alarm_check_ms = 0;
    return !*failed;
}

static void save_failed(YokiPetApp *app) {
    yokipet_preferences_notice_show_window(app->studio, yokipet_i18n_get(app->i18n,
        "native.alarm.saveError", "Changes not saved. Check write access and retry."), true);
}

YokiPetSchedule *yokipet_schedule_begin_change(YokiPetApp *app) {
    if (app->schedule_load_failed) return NULL;
    /* The full schedule is too large to keep on the UI thread's stack. */
    YokiPetSchedule *copy = malloc(sizeof(*copy));
    if (copy) *copy = app->schedule;
    else save_failed(app);
    return copy;
}

uint64_t yokipet_order_work_ms(const YokiPetApp *app,
    const YokiPetScheduleEntry *entry, uint64_t now) {
    if (!entry) return 0;
    if (!app->work.order_id || entry->id != app->work.order_id) return entry->worked_ms;
    uint64_t elapsed = yokipet_timer_elapsed(&app->timer, now);
    if (elapsed <= app->work.saved_ms) return entry->worked_ms;
    uint64_t delta = elapsed - app->work.saved_ms;
    return delta > UINT64_MAX - entry->worked_ms ? UINT64_MAX : entry->worked_ms + delta;
}

bool yokipet_schedule_commit(YokiPetApp *app, YokiPetSchedule *copy) {
    YokiPetError error = {0};
    if (!copy || app->schedule_load_failed) {
        free(copy);
        return false;
    }
    /* Edits, moves and timer checkpoints share one write. Never advance saved_ms
       before that write succeeds, even when returning an order to the pool. */
    uint64_t now = SDL_GetTicks();
    YokiPetScheduleEntry *active = yokipet_schedule_find(copy, app->work.order_id);
    if (active) active->worked_ms = yokipet_order_work_ms(app, active, now);
    bool saved = yokipet_schedule_save(app->schedule_path, copy, &error) == YOKIPET_OK;
    if (saved) {
        app->schedule = *copy;
        if (app->work.order_id) {
            if (!active || active->unscheduled || active->progress != 1) {
                yokipet_timer_bind_order(app, 0);
            } else {
                app->work.saved_ms = yokipet_timer_elapsed(&app->timer, now);
                app->work.checkpoint_ms = now + 30000;
                app->work.save_failed = false;
            }
        }
        app->alarm_check_ms = 0;
        yokipet_preferences_invalidate(app->studio);
    } else {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Schedule save failed: %s", error.message);
        save_failed(app);
    }
    free(copy);
    return saved;
}

bool yokipet_schedule_remove_order(YokiPetApp *app, uint32_t id) {
    YokiPetScheduleEntry *entry = yokipet_schedule_find(&app->schedule, id);
    if (!entry) return false;
    YokiPetSchedule *copy = yokipet_schedule_begin_change(app);
    if (!copy) return false;
    size_t index = (size_t)(entry-app->schedule.entries);
    memmove(copy->entries+index, copy->entries+index+1,
        (copy->count-index-1)*sizeof(*entry));
    --copy->count;
    return yokipet_schedule_commit(app, copy);
}

bool yokipet_schedule_commit_start(YokiPetApp *app, YokiPetSchedule *copy, uint32_t id) {
    YokiPetScheduleEntry *entry = yokipet_schedule_find(copy, id);
    if (!yokipet_schedule_can_track_time(entry)) {
        free(copy);
        return false;
    }
    const int *parts = app->timer_bar.parts;
    if (!app->work.order_id && app->timer_bar.visible &&
        (app->timer.running || app->timer.pending || app->timer.accumulated_ms ||
         parts[0] || parts[1] || parts[2])) {
        yokipet_preferences_notice_show_window(app->studio, yokipet_i18n_get(app->i18n,
            "pages.preference.schedule.timerBusy", "End the standalone timer first."), true);
        free(copy);
        return false;
    }
    entry->progress = 1;
    if (!yokipet_schedule_commit(app, copy)) return false;
    if (app->work.order_id != id) yokipet_timer_bind_order(app, id);
    else if (!app->timer.running) yokipet_timer_play_pause(app);
    return true;
}
