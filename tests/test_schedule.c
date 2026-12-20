#include "test.h"
#include "yokipet/path.h"
#include "yokipet/schedule.h"

#include <string.h>

static YokiPetScheduleDraft make_draft(const char *title, int start, int end,
    int color, int usage, bool free, double price, int source, int category) {
    YokiPetScheduleDraft draft = {0};
    draft.title = title;
    draft.start_day = start;
    draft.end_day = end;
    draft.color = color;
    draft.usage = usage;
    draft.free = free;
    draft.price = price;
    draft.source = source;
    draft.category = category;
    return draft;
}

void test_schedule(void) {
    CHECK(yokipet_schedule_days_from_civil(1970, 1, 1) == 0);
    CHECK(yokipet_schedule_days_from_civil(2000, 1, 1) == 10957);
    CHECK(yokipet_schedule_days_from_civil(2024, 2, 29) == 19782);
    int year = 0, month = 0, day = 0;
    yokipet_schedule_civil_from_days(19782, &year, &month, &day);
    CHECK(year == 2024 && month == 2 && day == 29);
    CHECK(yokipet_schedule_weekday(0) == 4);
    CHECK(yokipet_schedule_weekday(20683) == 2);
    CHECK(yokipet_schedule_days_in_month(2024, 2) == 29);
    CHECK(yokipet_schedule_days_in_month(2023, 2) == 28);
    CHECK(yokipet_schedule_days_in_month(2026, 8) == 31);
    CHECK(!yokipet_schedule_date_valid(2023, 2, 29));
    CHECK(!yokipet_schedule_date_valid(2026, 13, 1));

    int parsed = 0;
    CHECK(yokipet_schedule_parse_date("2026-08-18", &parsed));
    CHECK(parsed == 20683);
    CHECK(!yokipet_schedule_parse_date("2026-13-01", &parsed));
    CHECK(!yokipet_schedule_parse_date("2026-08-18x", &parsed));
    char formatted[16];
    yokipet_schedule_format_date(20683, formatted, sizeof(formatted));
    CHECK(strcmp(formatted, "2026-08-18") == 0);

    static YokiPetSchedule schedule;
    yokipet_schedule_init(&schedule);
    CHECK(schedule.count == 0);
    CHECK(yokipet_schedule_option_count(&schedule, false) ==
        YOKIPET_SCHEDULE_DEFAULT_OPTION_COUNT);
    CHECK(yokipet_schedule_option_count(&schedule, true) ==
        YOKIPET_SCHEDULE_DEFAULT_OPTION_COUNT);
    CHECK(yokipet_schedule_add_option(&schedule, false, "Pixiv") ==
        YOKIPET_SCHEDULE_DEFAULT_OPTION_COUNT);
    CHECK(yokipet_schedule_add_option(&schedule, true, "头像") ==
        YOKIPET_SCHEDULE_DEFAULT_OPTION_COUNT);
    CHECK(yokipet_schedule_add_option(&schedule, false, "Pixiv") ==
        YOKIPET_SCHEDULE_DEFAULT_OPTION_COUNT);
    CHECK(yokipet_schedule_option_count(&schedule, false) ==
        YOKIPET_SCHEDULE_DEFAULT_OPTION_COUNT + 1);
    CHECK(strcmp(yokipet_schedule_custom_option(&schedule, false, 0),
        "Pixiv") == 0);
    const char *first_images[] = {"schedule-test-data/ref-a.png"};
    YokiPetScheduleDraft first = make_draft("云歌-测试", 20666, 20670, 2,
        1, false, 120.0, 2, 1);
    first.details = "透明背景，按参考图";
    first.images = first_images;
    first.image_count = 1;
    first.progress = 2;
    CHECK(yokipet_schedule_add(&schedule, &first));
    YokiPetScheduleDraft second = make_draft("水镜", 20670, 20666, 1,
        0, true, 0.0, 0, 0);
    CHECK(yokipet_schedule_add(&schedule, &second));
    YokiPetScheduleDraft third = make_draft("风铃", 20670, 20670, 9,
        1, false, -5.0, 9, 9);
    CHECK(yokipet_schedule_add(&schedule, &third));
    CHECK(schedule.count == 3);
    CHECK(schedule.entries[1].start_day == 20666);
    CHECK(schedule.entries[1].end_day == 20670);
    CHECK(schedule.entries[2].color == YOKIPET_SCHEDULE_COLOR_COUNT - 1);
    CHECK(schedule.entries[2].source ==
        YOKIPET_SCHEDULE_DEFAULT_OPTION_COUNT);
    CHECK(schedule.entries[2].category ==
        YOKIPET_SCHEDULE_DEFAULT_OPTION_COUNT);
    CHECK(schedule.entries[2].price == 0.0);
    CHECK(schedule.entries[0].progress == 2);
    CHECK(strcmp(schedule.entries[0].details, "透明背景，按参考图") == 0);
    CHECK(schedule.entries[0].image_count == 1);
    YokiPetScheduleDraft empty = make_draft("", 1, 2, 0, 0, false, 0.0,
        0, 0);
    CHECK(!yokipet_schedule_add(&schedule, &empty));

    uint32_t second_id = schedule.entries[1].id;
    const char *update_images[] = {"schedule-test-data/ref-b.png",
        "schedule-test-data/ref-c.png"};
    YokiPetScheduleDraft update = make_draft("水镜-改", 20670, 20672, 3,
        1, false, 88.0, 3, 2);
    update.details = "需要两种差分";
    update.images = update_images;
    update.image_count = 2;
    update.progress = 1;
    CHECK(yokipet_schedule_update(&schedule, second_id, &update));
    CHECK(strcmp(schedule.entries[1].title, "水镜-改") == 0);
    CHECK(schedule.entries[1].image_count == 2);
    CHECK(schedule.entries[1].progress == 1);
    CHECK(yokipet_schedule_find(&schedule, second_id) ==
        &schedule.entries[1]);

    const char *directory = "schedule-test-data";
    const char *path = "schedule-test-data/schedule.json";
    CHECK(yokipet_path_create_directory(directory));
    YokiPetError error = {0};
    CHECK(yokipet_schedule_save(path, &schedule, &error) == YOKIPET_OK);
    static YokiPetSchedule loaded;
    CHECK(yokipet_schedule_load(path, &loaded, &error) == YOKIPET_OK);
    CHECK(loaded.count == 3);
    CHECK(strcmp(loaded.entries[0].title, "云歌-测试") == 0);
    CHECK(loaded.entries[0].start_day == 20666);
    CHECK(loaded.entries[0].end_day == 20670);
    CHECK(loaded.entries[0].color == 2);
    CHECK(loaded.entries[0].usage == 1);
    CHECK(!loaded.entries[0].free);
    CHECK(loaded.entries[0].price == 120.0);
    CHECK(loaded.entries[0].source == 2);
    CHECK(loaded.entries[0].category == 1);
    CHECK(loaded.entries[0].progress == 2);
    CHECK(!yokipet_schedule_can_track_time(&loaded.entries[0]));
    CHECK(!yokipet_schedule_can_track_time(NULL));
    CHECK(strcmp(loaded.entries[0].details, "透明背景，按参考图") == 0);
    CHECK(loaded.entries[0].image_count == 1);
    CHECK(strcmp(loaded.entries[0].images[0],
        "schedule-test-data/ref-a.png") == 0);
    CHECK(strcmp(loaded.entries[1].title, "水镜-改") == 0);
    CHECK(loaded.entries[1].progress == 1);
    CHECK(loaded.entries[1].image_count == 2);
    CHECK(strcmp(loaded.entries[1].details, "需要两种差分") == 0);
    CHECK(!loaded.entries[1].free);
    CHECK(loaded.entries[1].price == 88.0);
    CHECK(loaded.entries[2].color == YOKIPET_SCHEDULE_COLOR_COUNT - 1);
    CHECK(loaded.entries[2].source ==
        YOKIPET_SCHEDULE_DEFAULT_OPTION_COUNT);
    CHECK(loaded.entries[2].category ==
        YOKIPET_SCHEDULE_DEFAULT_OPTION_COUNT);
    CHECK(yokipet_schedule_option_count(&loaded, false) ==
        YOKIPET_SCHEDULE_DEFAULT_OPTION_COUNT + 1);
    CHECK(yokipet_schedule_option_count(&loaded, true) ==
        YOKIPET_SCHEDULE_DEFAULT_OPTION_COUNT + 1);
    CHECK(strcmp(yokipet_schedule_custom_option(&loaded, false, 0),
        "Pixiv") == 0);
    CHECK(strcmp(yokipet_schedule_custom_option(&loaded, true, 0),
        "头像") == 0);
    CHECK(loaded.next_id > schedule.entries[2].id);

    YokiPetScheduleEntry *moved = yokipet_schedule_find(&loaded, second_id);
    CHECK(moved != NULL);
    if (moved) {
        moved->worked_ms = 9876543;
        CHECK(yokipet_schedule_span(moved) == 3);
        CHECK(yokipet_schedule_remind(moved, 20671));
        CHECK(yokipet_schedule_can_track_time(moved));
        yokipet_schedule_unplan(moved);
        CHECK(moved->unscheduled && yokipet_schedule_span(moved) == 3);
        CHECK(!yokipet_schedule_remind(moved, 20671));
        CHECK(!yokipet_schedule_can_track_time(moved));
        CHECK(yokipet_schedule_save(path, &loaded, &error) == YOKIPET_OK);
        CHECK(yokipet_schedule_load(path, &loaded, &error) == YOKIPET_OK);
        CHECK(moved->id == second_id && moved->unscheduled && moved->worked_ms == 9876543);
        CHECK(yokipet_schedule_span(moved) == 3 && moved->image_count == 2);
        CHECK(!yokipet_schedule_can_track_time(moved));
        CHECK(!yokipet_schedule_set_range(moved, -1, 2));
        CHECK(!yokipet_schedule_set_range(moved, 2, 1));
        CHECK(!yokipet_schedule_set_range(moved, 1, 999999));
        CHECK(moved->unscheduled);
        CHECK(yokipet_schedule_set_range(moved, 0, 2));
        CHECK(!moved->unscheduled && yokipet_schedule_remind(moved, 0));
        CHECK(yokipet_schedule_can_track_time(moved));
        CHECK(yokipet_schedule_update(&loaded, second_id, &update));
        CHECK(moved->worked_ms == 9876543 && !moved->unscheduled);
    }
    first.unscheduled = true;
    CHECK(yokipet_schedule_add(&loaded, &first));
    CHECK(loaded.entries[3].unscheduled && !loaded.entries[3].worked_ms);
    CHECK(!yokipet_schedule_remind(&loaded.entries[0], 20668));
    CHECK(yokipet_path_remove(path));
    CHECK(yokipet_path_remove(directory));
}
