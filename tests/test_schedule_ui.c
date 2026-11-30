#include "test.h"
#include "preferences_schedule.h"
#include "yokipet/app.h"
#include "yokipet/path.h"

#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

int yokipet_test_failures;

static void text_event(SDL_Event *event, const char *text) {
    SDL_zero(*event);
    event->type = SDL_EVENT_TEXT_INPUT;
    event->text.text = text;
}

static void key_event(SDL_Event *event, SDL_Keycode key) {
    SDL_zero(*event);
    event->type = SDL_EVENT_KEY_DOWN;
    event->key.key = key;
}

int main(void) {
    SDL_Init(0);
    YokiPetApp *app = calloc(1, sizeof(*app));
    YokiPetSchedulePage *page = calloc(1, sizeof(*page));
    CHECK(app != NULL && page != NULL);
    if (!app || !page) return 1;
    page->app = app;
    page->dialog_open = true;
    page->focus_field = 1;
    SDL_Event event;

    text_event(&event, "云歌");
    CHECK(yokipet_schedule_page_event(page, &event));
    CHECK(strcmp(page->title, "云歌") == 0);

    text_event(&event, "-测试");
    CHECK(yokipet_schedule_page_event(page, &event));
    CHECK(strcmp(page->title, "云歌-测试") == 0);

    key_event(&event, SDLK_BACKSPACE);
    CHECK(yokipet_schedule_page_event(page, &event));
    CHECK(strcmp(page->title, "云歌-测") == 0);

    key_event(&event, SDLK_TAB);
    CHECK(yokipet_schedule_page_event(page, &event));
    CHECK(page->focus_field == 2);

    key_event(&event, SDLK_ESCAPE);
    CHECK(yokipet_schedule_page_event(page, &event));
    CHECK(page->closing_ns != 0);

    text_event(&event, "ignored");
    CHECK(!yokipet_schedule_page_event(page, &event));
    CHECK(strcmp(page->title, "云歌-测") == 0);

    memset(page, 0, sizeof(*page));
    page->app = app;
    page->dialog_open = true;
    page->focus_field = 1;
    snprintf(page->title, sizeof(page->title), "%s", "测试单");
    snprintf(page->amount, sizeof(page->amount), "%s", "120.5");
    page->start_day = 20666;
    page->end_day = 20670;
    page->color = 3;
    page->usage = 1;
    page->free = false;
    page->source = 2;
    page->category = 1;
    CHECK(yokipet_path_create_directory("schedule-ui-test"));
    snprintf(app->schedule_path, sizeof(app->schedule_path), "%s",
        "schedule-ui-test/schedule.json");
    key_event(&event, SDLK_RETURN);
    CHECK(yokipet_schedule_page_event(page, &event));
    CHECK(app->schedule.count == 1);
    CHECK(page->closing_ns != 0);
    CHECK(yokipet_path_is_file(app->schedule_path));
    static YokiPetSchedule loaded;
    YokiPetError error = {0};
    CHECK(yokipet_schedule_load(app->schedule_path, &loaded, &error) ==
        YOKIPET_OK);
    CHECK(loaded.count == 1);
    CHECK(strcmp(loaded.entries[0].title, "测试单") == 0);
    CHECK(loaded.entries[0].usage == 1);
    CHECK(!loaded.entries[0].free);
    CHECK(loaded.entries[0].price == 120.5);
    CHECK(loaded.entries[0].source == 2);
    CHECK(loaded.entries[0].category == 1);
    CHECK(loaded.entries[0].color == 3);
    CHECK(yokipet_path_remove(app->schedule_path));
    CHECK(yokipet_path_remove("schedule-ui-test"));

    free(page);
    free(app);
    SDL_Quit();
    if (yokipet_test_failures) {
        fprintf(stderr, "%d schedule UI checks failed\n", yokipet_test_failures);
        return 1;
    }
    puts("all schedule UI checks passed");
    return 0;
}
