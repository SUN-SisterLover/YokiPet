#include "test.h"
#include "yokipet/alarm.h"
#include "yokipet/file.h"
#include <string.h>

void test_alarm(void) {
    int64_t due;
    CHECK(!yokipet_alarm_time("2027-02-29", "08:30", &due));
    CHECK(!yokipet_alarm_time("2028-02-29", "24:00", &due));
    CHECK(!yokipet_alarm_time("2028-02-29", "23:60", &due));
    CHECK(yokipet_alarm_time("2028-02-29", "08:30", &due));
    char formatted[32];
    yokipet_alarm_format(due, formatted, sizeof(formatted));
    CHECK(strcmp(formatted,"2028-02-29 08:30")==0);
    YokiPetAlarms list = {.dismissed_day=21000}, loaded = {0};
    CHECK(!yokipet_alarm_add(&list,due,"  "));
    CHECK(yokipet_alarm_add(&list,due+60,"检查线稿"));
    CHECK(yokipet_alarm_add(&list,due,"休息一下"));
    CHECK(yokipet_alarm_add(&list,due,"同时到点"));
    CHECK(!yokipet_alarms_mark_due(&list, due - 1));
    CHECK(yokipet_alarms_mark_due(&list, due));
    CHECK(!yokipet_alarms_mark_due(&list, due));
    YokiPetError error = {0};
    const char *path = "test-alarm-roundtrip.json";
    CHECK(yokipet_alarms_store(path,&list,&error)==YOKIPET_OK);
    CHECK(yokipet_alarms_load(path,&loaded,&error)==YOKIPET_OK);
    CHECK(loaded.count==3 && loaded.dismissed_day==list.dismissed_day);
    CHECK(!yokipet_alarms_mark_due(&loaded, due));
    CHECK(yokipet_alarms_mark_due(&loaded, due + 60));
    CHECK(loaded.items[0].due==due && strcmp(loaded.items[0].text,"休息一下")==0);
    yokipet_alarm_remove(&loaded,0);
    CHECK(loaded.count==2 && strcmp(loaded.items[0].text,"同时到点")==0);
    CHECK(yokipet_file_remove(path));
    YokiPetTimer t = {.running=true, .countdown=true, .duration_ms=2000, .started_ms=100};
    CHECK(!yokipet_timer_tick(&t,2099));
    CHECK(yokipet_timer_tick(&t,2100));
    CHECK(t.pending && t.finished && !t.running && !yokipet_timer_tick(&t,2101));
    t = (YokiPetTimer){.accumulated_ms=800};
    CHECK(yokipet_timer_elapsed(&t,10000)==800);
    t.started_ms=10000; t.running=true;
    CHECK(yokipet_timer_elapsed(&t,10200)==1000 && !yokipet_timer_tick(&t,10200));
}
