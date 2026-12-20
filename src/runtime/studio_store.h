#ifndef YOKIPET_STUDIO_STORE_H
#define YOKIPET_STUDIO_STORE_H

#include "yokipet/app.h"

typedef enum YokiPetStudioStore {
    YOKIPET_STORE_SCHEDULE, YOKIPET_STORE_ALARMS
} YokiPetStudioStore;

bool yokipet_studio_load(YokiPetApp *app, YokiPetStudioStore store);
YokiPetSchedule *yokipet_schedule_begin_change(YokiPetApp *app);
/* Consumes the copy on both success and failure. */
bool yokipet_schedule_commit(YokiPetApp *app, YokiPetSchedule *copy);
/* Called only after confirmation. Ends a linked session on successful removal. */
bool yokipet_schedule_remove_order(YokiPetApp *app, uint32_t id);
/* Only scheduled, unfinished orders can start. Save the previous session first. */
bool yokipet_schedule_commit_start(YokiPetApp *app, YokiPetSchedule *copy, uint32_t id);
uint64_t yokipet_order_work_ms(const YokiPetApp *app,
    const YokiPetScheduleEntry *entry, uint64_t now);

#endif
