#include "test.h"
#include "yokipet/file.h"
#include "alarms.h"
#include "studio_store.h"
#include "studio_ui.h"
#include "timer_mode.h"
#include "ui_animation.h"
#include "ui_catime.h"
#include "preferences_state.h"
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

static void write_fixture(const char *path, const char *data) {
    FILE *file = yokipet_file_open(path, "wb");
    CHECK(file != NULL);
    if (!file) return;
    CHECK(fputs(data, file) >= 0);
    CHECK(fclose(file) == 0);
}

static void check_recovery(YokiPetApp *app) {
    snprintf(app->alarms_path, sizeof(app->alarms_path), "schedule-ui-test/alarms.json");
    CHECK(yokipet_studio_load(app, YOKIPET_STORE_ALARMS));
    CHECK(yokipet_studio_load(app, YOKIPET_STORE_SCHEDULE));
    CHECK(!app->schedule.count && !app->alarms.count);
    write_fixture(app->schedule_path, "{\"format\":");
    CHECK(!yokipet_studio_load(app, YOKIPET_STORE_SCHEDULE));
    CHECK(!yokipet_schedule_begin_change(app));
    CHECK(!app->alarms_load_failed);
    write_fixture(app->schedule_path, "{\"version\":2,\"format\":\"yokipet/schedule\","
        "\"entries\":[{\"title\":\"one\",\"start\":\"2024-01-01\",\"end\":\"2024-01-02\"},{}]}");
    CHECK(!yokipet_studio_load(app, YOKIPET_STORE_SCHEDULE));
    CHECK(!app->schedule.count);
    write_fixture(app->schedule_path, "{\"version\":2,\"format\":\"yokipet/schedule\",\"entries\":[]}");
    CHECK(yokipet_studio_load(app, YOKIPET_STORE_SCHEDULE));
    const char *bad = "{\"version\":2,\"format\":\"yokipet/alarms\",\"alarms\":[{}]}";
    write_fixture(app->alarms_path, bad);
    CHECK(!yokipet_studio_load(app, YOKIPET_STORE_ALARMS));
    CHECK(!app->schedule_load_failed);
    YokiPetAlarms changed = {.dismissed_day=1};
    CHECK(!yokipet_alarms_commit(app, &changed));
    YokiPetReminder notice = {.kind=YOKIPET_REMINDER_ORDER, .stamp=123};
    CHECK(yokipet_reminder_dismiss(app, &notice));
    CHECK(app->alarms.dismissed_day == 123);
    char bytes[128] = "";
    FILE *check = yokipet_file_open(app->alarms_path, "rb");
    CHECK(check != NULL);
    if (check) {
        CHECK(fread(bytes, 1, sizeof(bytes), check) == strlen(bad));
        CHECK(strcmp(bytes, bad) == 0);
        fclose(check);
    }
    write_fixture(app->alarms_path, "{\"version\":2,\"format\":\"yokipet/alarms\",\"alarms\":[]}");
    CHECK(yokipet_studio_load(app, YOKIPET_STORE_ALARMS));
    CHECK(yokipet_alarms_commit(app, &changed));
    CHECK(yokipet_path_remove(app->alarms_path));
}

/* Locate the actual rendered button, so layout changes don't invalidate clicks. */
static void panel_frame(YokiPetPreferences *v, const char *find, int *x, int *y, bool down) {
    struct nk_context *ctx = &v->ui.context;
    nk_input_begin(ctx);
    nk_input_motion(ctx, *x, *y);
    nk_input_button(ctx, NK_BUTTON_LEFT, *x, *y, down);
    nk_input_end(ctx);
    if (nk_begin(ctx, "orders", nk_rect(0,0,720,520), NK_WINDOW_NO_SCROLLBAR))
        yokipet_alarm_panel(v, ctx);
    nk_end(ctx);
    if (find) {
        const struct nk_command *cmd;
        bool found = false;
        nk_foreach(cmd, ctx) {
            if (cmd->type != NK_COMMAND_TEXT) continue;
            const struct nk_command_text *t = (const struct nk_command_text *)cmd;
            if ((size_t)t->length != strlen(find) || memcmp(t->string, find, strlen(find))) continue;
            *x = t->x + t->w / 2;
            *y = t->y + t->h / 2;
            found = true;
            break;
        }
        CHECK(found);
    }
    nk_clear(ctx);
}

static void click_panel(YokiPetPreferences *v, const char *label) {
    int x = 0, y = 0;
    panel_frame(v, label, &x, &y, false);
    panel_frame(v, NULL, &x, &y, true);
    panel_frame(v, NULL, &x, &y, false);
}

static float text_width(nk_handle handle, float height, const char *str, int len) {
    (void)handle; (void)height; (void)str;
    return 7.f * len;
}

static void check_delete(YokiPetApp *app) {
    YokiPetPreferences *v = calloc(1, sizeof(*v));
    CHECK(v != NULL);
    if (!v) return;
    v->app = app;
    v->studio = true;
    v->schedule.font.failed = true; /* No GPU in this test. */
    v->ui.raster_scale = 1;
    struct nk_user_font font = {.height=16, .width=text_width};
    CHECK(nk_init_default(&v->ui.context, &font));
    YokiPetScheduleEntry *entry = &app->schedule.entries[0];
    entry->start_day = entry->end_day = yokipet_schedule_today() - 1;
    uint32_t id = entry->id;
    click_panel(v, "Delete order");
    CHECK(v->pending_delete_id == id && app->schedule.count == 1);
    click_panel(v, "Cancel");
    CHECK(!v->pending_delete_id && app->schedule.count == 1);
    click_panel(v, "Delete order");
    CHECK(yokipet_path_create_directory("schedule-ui-test/schedule.json.tmp"));
    click_panel(v, "Delete");
    CHECK(!v->pending_delete_id && app->schedule.count == 1);
    CHECK(yokipet_path_remove("schedule-ui-test/schedule.json.tmp"));
    click_panel(v, "Delete order");
    click_panel(v, "Delete");
    CHECK(!app->schedule.count);
    CHECK(yokipet_studio_load(app, YOKIPET_STORE_SCHEDULE));
    CHECK(!app->schedule.count);
    click_panel(v, "Events");
    CHECK(v->alarm_tab == 1);
    click_panel(v, "+  New event");
    CHECK(v->event_form_open);
    click_panel(v, "Cancel");
    CHECK(!v->event_form_open && !app->alarms.count);
    click_panel(v, "+  New event");
    snprintf(v->alarm_text,sizeof(v->alarm_text),"Test event");
    click_panel(v, "Save event");
    CHECK(!v->event_form_open && app->alarms.count == 1);
    CHECK(!strcmp(app->alarms.items[0].text,"Test event"));
    click_panel(v,"Delete");
    CHECK(!app->alarms.count);
    CHECK(yokipet_path_remove(app->alarms_path));
    nk_free(&v->ui.context);
    free(v);
}

static void check_work_clock(YokiPetApp *app) {
    YokiPetScheduleDraft draft = {.title="First", .unscheduled=true};
    YokiPetSchedule *copy = yokipet_schedule_begin_change(app);
    CHECK(yokipet_schedule_add(copy, &draft));
    const uint32_t a = copy->entries[0].id;
    draft.title = "Second";
    draft.unscheduled = false;
    draft.start_day = 20670;
    draft.end_day = 20674;
    CHECK(yokipet_schedule_add(copy, &draft));
    const uint32_t b = copy->entries[1].id;
    CHECK(yokipet_schedule_commit(app, copy));
    CHECK(!yokipet_schedule_commit_start(app, yokipet_schedule_begin_change(app), a));
    CHECK(!app->work.order_id && !app->timer_bar.visible && !app->schedule.entries[0].progress);
    yokipet_timer_mode_toggle(app);
    app->timer_bar.parts[1] = 12;
    yokipet_timer_play_pause(app);
    CHECK(!yokipet_schedule_commit_start(app, yokipet_schedule_begin_change(app), b));
    yokipet_timer_bind_order(app, a);
    CHECK(!app->work.order_id && app->timer.running && app->timer.countdown && app->timer.duration_ms == 720000);
    yokipet_timer_mode_toggle(app);
    copy = yokipet_schedule_begin_change(app);
    CHECK(yokipet_schedule_set_range(&copy->entries[0], 20665, 20668));
    CHECK(yokipet_schedule_commit_start(app, copy, a));
    CHECK(app->work.order_id == a && app->timer_bar.visible && app->timer_bar.linked);
    CHECK(app->timer.running && !app->timer.countdown && app->schedule.entries[0].progress == 1);
    CHECK(!app->schedule.entries[0].unscheduled);
    /* A different order can be unplanned without stopping or stealing the clock. */
    copy = yokipet_schedule_begin_change(app);
    yokipet_schedule_unplan(&copy->entries[1]);
    CHECK(yokipet_schedule_commit(app, copy));
    CHECK(!yokipet_schedule_commit_start(app, yokipet_schedule_begin_change(app), b));
    yokipet_timer_bind_order(app, b);
    CHECK(app->timer.running && app->work.order_id == a && app->schedule.entries[1].unscheduled);
    copy = yokipet_schedule_begin_change(app);
    CHECK(yokipet_schedule_set_range(&copy->entries[1], 20670, 20674));
    CHECK(yokipet_schedule_commit(app, copy));
    /* Inject elapsed time; no desktop input or wall-clock wait. */
    app->timer.accumulated_ms += 60555;
    yokipet_timer_play_pause(app);
    uint64_t t = app->timer.accumulated_ms;
    CHECK(!app->timer.running && t >= 60555 && app->schedule.entries[0].worked_ms == t);
    CHECK(yokipet_order_work_ms(app, &app->schedule.entries[0], SDL_GetTicks()+5000) == t);
    CHECK(yokipet_schedule_commit(app, yokipet_schedule_begin_change(app)));
    CHECK(app->schedule.entries[0].worked_ms == t);
    yokipet_timer_play_pause(app);
    CHECK(app->timer.running && !app->timer.countdown);
    app->timer.accumulated_ms += 13000;
    app->work.checkpoint_ms = 0;
    yokipet_timer_mode_update(app);
    uint64_t checkpoint = app->schedule.entries[0].worked_ms;
    CHECK(checkpoint >= t+13000 && app->work.saved_ms == checkpoint);
    CHECK(yokipet_path_create_directory("schedule-ui-test/schedule.json.tmp"));
    copy = yokipet_schedule_begin_change(app);
    yokipet_schedule_unplan(&copy->entries[0]);
    CHECK(!yokipet_schedule_commit(app, copy));
    CHECK(!app->schedule.entries[0].unscheduled && app->timer.running && app->work.order_id == a);
    CHECK(!yokipet_schedule_commit_start(app, yokipet_schedule_begin_change(app), b));
    CHECK(app->work.order_id == a && app->timer.running && !app->schedule.entries[1].progress);
    app->timer.accumulated_ms += 9000;
    yokipet_timer_mode_toggle(app);
    uint64_t paused = app->timer.accumulated_ms;
    CHECK(app->work.save_failed && app->work.order_id == a && !app->timer.running);
    CHECK(app->schedule.entries[0].worked_ms == checkpoint);
    CHECK(yokipet_path_remove("schedule-ui-test/schedule.json.tmp"));
    CHECK(yokipet_schedule_commit_start(app, yokipet_schedule_begin_change(app), b));
    CHECK(app->schedule.entries[0].worked_ms == paused && !app->work.save_failed);
    CHECK(app->work.order_id == b && !app->work.saved_ms && !app->timer.accumulated_ms);
    app->timer.accumulated_ms = 4444;
    yokipet_timer_mode_toggle(app);
    CHECK(!app->work.order_id && !app->timer.running && !app->timer_bar.visible);
    uint64_t second = app->schedule.entries[1].worked_ms;
    CHECK(second >= 4444);
    CHECK(yokipet_schedule_commit_start(app, yokipet_schedule_begin_change(app), a));
    app->timer.accumulated_ms = 10000;
    CHECK(yokipet_schedule_commit_start(app, yokipet_schedule_begin_change(app), b));
    uint64_t first = app->schedule.entries[0].worked_ms;
    CHECK(first >= paused+10000 && app->work.order_id == b);
    app->timer.accumulated_ms = 8000;
    copy = yokipet_schedule_begin_change(app);
    copy->entries[1].progress = 2;
    CHECK(yokipet_schedule_commit(app, copy));
    CHECK(!app->work.order_id && !app->timer_bar.visible);
    CHECK(yokipet_studio_load(app, YOKIPET_STORE_SCHEDULE));
    CHECK(app->schedule.entries[0].worked_ms == first && !app->schedule.entries[0].unscheduled);
    CHECK(app->schedule.entries[1].worked_ms >= second+8000);
    CHECK(!yokipet_schedule_commit_start(app, yokipet_schedule_begin_change(app), b));
    CHECK(yokipet_schedule_commit_start(app, yokipet_schedule_begin_change(app), a));
    /* Returning a paused order to the pool must not count the saved part twice. */
    app->timer.accumulated_ms = 6000;
    yokipet_timer_play_pause(app);
    uint64_t frozen = app->schedule.entries[0].worked_ms;
    CHECK(frozen >= first+6000 && !app->timer.running);
    copy = yokipet_schedule_begin_change(app);
    yokipet_schedule_unplan(&copy->entries[0]);
    CHECK(yokipet_schedule_commit(app, copy));
    CHECK(!app->work.order_id && !app->timer_bar.visible && app->schedule.entries[0].worked_ms == frozen);
    CHECK(!yokipet_schedule_commit_start(app, yokipet_schedule_begin_change(app), a));
    copy = yokipet_schedule_begin_change(app);
    CHECK(yokipet_schedule_set_range(&copy->entries[0], 20665, 20668));
    CHECK(yokipet_schedule_commit_start(app, copy, a));
    copy = yokipet_schedule_begin_change(app);
    copy->entries[0] = copy->entries[1];
    --copy->count;
    CHECK(yokipet_schedule_commit(app, copy));
    CHECK(!app->work.order_id && !app->timer.running && !app->timer_bar.visible);
}

/* These events are local to Nuklear, with no SDL window or system input.
   Resolve controls from the real frame so the route through the header, card,
   dialog and month grid is exercised at the same time. */
typedef struct Point { int x, y; } Point;

static Point board_frame(YokiPetPreferences *v, Point pos, bool down, const char *find) {
    struct nk_context *ctx = &v->ui.context;
    nk_input_begin(ctx);
    nk_input_motion(ctx,pos.x,pos.y);
    nk_input_button(ctx,NK_BUTTON_LEFT,pos.x,pos.y,down);
    nk_input_end(ctx);
    v->schedule.opened_ns = 0;
    CHECK(!yokipet_preferences_draw_frame(v,900,680,false));
    Point result = {-1,-1};
    if (find) {
        const struct nk_command *cmd;
        nk_foreach(cmd,ctx) {
            if (!strcmp(find,"<play>") && cmd->type==NK_COMMAND_TRIANGLE_FILLED) {
                const struct nk_command_triangle_filled *t = (const struct nk_command_triangle_filled *)cmd;
                result = (Point){(t->a.x+t->b.x+t->c.x)/3,(t->a.y+t->b.y+t->c.y)/3};
            }
            if (cmd->type != NK_COMMAND_TEXT) continue;
            const struct nk_command_text *t = (const struct nk_command_text *)cmd;
            if ((size_t)t->length!=strlen(find) || memcmp(t->string,find,strlen(find))) continue;
            /* The dialog is rendered last, above the calendar. */
            result = (Point){t->x+t->w/2,t->y+t->h/2};
        }
    }
    nk_clear(ctx);
    return result;
}

static Point locate(YokiPetPreferences *v, const char *label) {
    Point result = board_frame(v,(Point){0,0},false,label);
    if (result.x<0) fprintf(stderr,"Missing control: %s\n",label);
    CHECK(result.x>=0);
    return result;
}

static void absent(YokiPetPreferences *v, const char *label) {
    Point result = board_frame(v,(Point){0,0},false,label);
    if (result.x>=0) fprintf(stderr,"Unexpected control: %s\n",label);
    CHECK(result.x<0);
}

static void press_at(YokiPetPreferences *v, Point target) {
    board_frame(v,target,true,NULL);
    board_frame(v,target,false,NULL);
}

static void press(YokiPetPreferences *v, const char *label) {
    press_at(v,locate(v,label));
}

static void drag(YokiPetPreferences *v, Point start, Point end) {
    board_frame(v,start,true,NULL);
    CHECK(v->schedule.drag.id);
    board_frame(v,end,true,NULL);
    CHECK(v->schedule.drag.moved);
    board_frame(v,end,false,NULL);
    CHECK(!v->schedule.drag.id && !v->schedule.dialog_open);
}

static void check_board(YokiPetApp *app) {
    YokiPetPreferences *v = calloc(1,sizeof(*v));
    CHECK(v!=NULL);
    if (!v) return;
    yokipet_schedule_init(&app->schedule);
    v->app = app;
    app->studio = v;
    v->studio = true;
    v->ui.raster_scale = 1;
    struct nk_user_font font = {.height=16, .width=text_width};
    CHECK(nk_init_default(&v->ui.context,&font));
    YokiPetSchedulePage *p = &v->schedule;
    yokipet_schedule_page_init(p,app,v);
    p->font.failed = true;
    p->year = 2026;
    p->month = 12;
    SDL_Event event;
    press(v,"New order");
    CHECK(p->dialog_open && p->unscheduled);
    text_event(&event,"Sky");
    CHECK(yokipet_schedule_page_event(p,&event));
    absent(v,"Total time");
    absent(v,"Save & start");
    absent(v,"Progress");
    press(v,"Set dates");
    CHECK(!p->unscheduled);
    Point start_button = locate(v,"Save & start");
    press(v,"Unscheduled");
    CHECK(p->unscheduled);
    press_at(v,start_button);
    CHECK(p->dialog_open && !p->closing_ns && !app->schedule.count && !app->timer.running);
    press(v,"Save");
    CHECK(p->closing_ns && app->schedule.count==1 && !app->timer.running);
    CHECK(p->year==2026 && p->month==12);
    yokipet_schedule_dialog_clear(p);
    YokiPetScheduleEntry *entry = &app->schedule.entries[0];
    uint32_t id = entry->id;
    CHECK(id && !app->work.order_id && entry->unscheduled && !entry->progress);
    absent(v,"<play>");
    CHECK(!p->header_clock.w);

    Point card = locate(v,"Sky"), date = locate(v,"14");
    /* The old play target now opens the order just like the rest of the card. */
    Point old_play = {284,card.y};
    press_at(v,old_play);
    CHECK(p->dialog_open && p->editing_id==id && p->unscheduled && !app->work.order_id);
    press(v,"Cancel");
    yokipet_schedule_dialog_clear(p);
    board_frame(v,card,true,NULL);
    board_frame(v,date,true,NULL);
    key_event(&event,SDLK_ESCAPE);
    CHECK(yokipet_schedule_page_event(p,&event));
    board_frame(v,date,false,NULL);
    CHECK(entry->unscheduled && !p->dialog_open && !p->drag.id);
    CHECK(yokipet_path_create_directory("schedule-ui-test/schedule.json.tmp"));
    drag(v,card,date);
    CHECK(entry->unscheduled && !entry->worked_ms);
    CHECK(yokipet_path_remove("schedule-ui-test/schedule.json.tmp"));
    drag(v,card,date);
    int day14 = yokipet_schedule_days_from_civil(2026,12,14);
    CHECK(!entry->unscheduled && entry->start_day==day14 && entry->end_day==day14);
    press(v,"Sky");
    CHECK(p->dialog_open && p->editing_id==id);
    p->end_day = day14+4;
    press(v,"Save & start");
    CHECK(p->closing_ns && app->work.order_id==id && app->timer.running);
    yokipet_schedule_dialog_clear(p);
    app->timer.accumulated_ms = 65000;
    locate(v,"Sky");
    struct nk_rect clock = p->header_clock;
    CHECK(clock.w>0);
    /* Open the running order by its name in the header. */
    press_at(v,(Point){(int)clock.x+35,(int)clock.y+16});
    CHECK(p->dialog_open && p->editing_id==id && !p->unscheduled);
    press(v,"Pause");
    CHECK(!app->timer.running && entry->worked_ms>=65000);
    press(v,"Resume");
    CHECK(app->timer.running);
    press(v,"Stop timer");
    CHECK(!app->work.order_id && !app->timer.running);
    uint64_t saved = entry->worked_ms;
    press(v,"Cancel");
    CHECK(p->closing_ns && entry->worked_ms==saved);
    yokipet_schedule_dialog_clear(p);

    press(v,"Sky");
    press(v,"Save & resume");
    CHECK(p->closing_ns && app->work.order_id==id && app->timer.running);
    yokipet_schedule_dialog_clear(p);
    app->timer.accumulated_ms = 8000;
    Point pool = locate(v,"Unscheduled");
    drag(v,locate(v,"Sky"),pool);
    CHECK(entry->unscheduled && entry->span_days==5 && entry->worked_ms>=saved+8000);
    CHECK(!app->work.order_id && !app->timer.running && !app->timer_bar.visible);
    uint64_t history = entry->worked_ms;
    CHECK(yokipet_studio_load(app,YOKIPET_STORE_SCHEDULE));
    CHECK(entry->worked_ms==history && entry->unscheduled && entry->span_days==5);
    char duration[32];
    yokipet_studio_duration(duration,sizeof(duration),history);
    absent(v,duration);
    absent(v,"<play>");
    CHECK(!p->header_clock.w);
    locate(v,"Bilibili  ·  Chibi");
    press(v,"Sky");
    absent(v,"Total time");
    absent(v,"Save & resume");
    absent(v,"Working");
    press(v,"Save");
    CHECK(p->closing_ns && entry->worked_ms==history && entry->unscheduled);
    yokipet_schedule_dialog_clear(p);
    drag(v,locate(v,"Sky"),locate(v,"30"));
    int day30 = yokipet_schedule_days_from_civil(2026,12,30);
    CHECK(!entry->unscheduled && entry->start_day==day30 && entry->end_day==day30+4);
    CHECK(!app->work.order_id && !app->timer.running && entry->worked_ms==history);
    press(v,"Sky");
    locate(v,duration);
    press(v,"Save & resume");
    CHECK(p->closing_ns && app->work.order_id==id && app->timer.running);
    yokipet_schedule_dialog_clear(p);
    press(v,"Sky");
    press(v,"Done");
    CHECK(p->progress==2);
    press(v,"Save");
    CHECK(p->closing_ns && !app->work.order_id && !app->timer.running);
    yokipet_schedule_dialog_clear(p);
    CHECK(yokipet_studio_load(app,YOKIPET_STORE_SCHEDULE));
    CHECK(entry->worked_ms>=saved+8000 && entry->progress==2);
    press(v,"14");
    CHECK(p->dialog_open && !p->unscheduled && !p->editing_id);
    CHECK(p->start_day==day14 && p->end_day==day14);
    yokipet_schedule_dialog_clear(p);

    press(v,"New order");
    text_event(&event,"Cloud");
    CHECK(yokipet_schedule_page_event(p,&event));
    press(v,"Pick a date");
    CHECK(p->picker_field==2);
    p->picker_year = 2026;
    p->picker_month = 12;
    press(v,"14");
    CHECK(!p->picker_field && !p->unscheduled && p->start_day==day14 && p->end_day==day14);
    p->end_day = day14+1;
    press(v,"Unscheduled");
    press(v,"Save");
    CHECK(p->closing_ns && app->schedule.count==2);
    yokipet_schedule_dialog_clear(p);
    YokiPetScheduleEntry *cloud = &app->schedule.entries[1];
    Point target = locate(v,"14");
    drag(v,(Point){old_play.x,locate(v,"Cloud").y},target);
    CHECK(!app->work.order_id && !cloud->unscheduled);
    /* Dragging from a scheduled play button must not also start a session. */
    drag(v,locate(v,"<play>"),locate(v,"Unscheduled"));
    CHECK(cloud->unscheduled && !app->work.order_id);
    drag(v,locate(v,"Cloud"),locate(v,"14"));
    press(v,"<play>");
    CHECK(app->work.order_id==cloud->id && app->timer.running);
    app->timer.accumulated_ms = 2000;
    press(v,"Cloud");
    press(v,"Unscheduled");
    absent(v,"Total time");
    absent(v,"Pause");
    press(v,"Cancel");
    CHECK(!cloud->unscheduled && app->work.order_id==cloud->id && app->timer.running);
    yokipet_schedule_dialog_clear(p);
    press(v,"Cloud");
    press(v,"Unscheduled");
    press(v,"Save");
    CHECK(p->closing_ns && cloud->unscheduled && cloud->worked_ms>=2000);
    CHECK(!app->work.order_id && !app->timer.running && !app->timer_bar.visible);
    yokipet_schedule_dialog_clear(p);
    press(v,"Cloud");
    CHECK(p->editing_id && p->unscheduled);
    locate(v,"Edit order");
    /* Trash is a glyph in the editor header, not a text command. */
    Point trash = {704,73};
    press_at(v,trash);
    CHECK(p->confirm_delete);
    key_event(&event,SDLK_ESCAPE);
    CHECK(yokipet_schedule_page_event(p,&event));
    CHECK(!p->confirm_delete && app->schedule.count==2);
    press_at(v,trash);
    press(v,"Cancel");
    CHECK(p->dialog_open && !p->confirm_delete && !app->timer.running);
    press_at(v,trash);
    press(v,"Delete");
    CHECK(p->closing_ns && !app->work.order_id && !app->timer.running);
    CHECK(app->schedule.count==1 && entry->id==id);
    yokipet_schedule_dialog_clear(p);

    /* A new order must remain visible when every lane in the week is full. */
    for (int i=0; i<26; ++i) {
        YokiPetScheduleDraft draft = {.title="Other",.start_day=day14,.end_day=day14+2};
        CHECK(yokipet_schedule_add(&app->schedule,&draft));
    }
    for (int i=0; i<6; ++i) {
        YokiPetScheduleDraft draft = {.title=i==5 ? "Move" : "Later",.unscheduled=true};
        CHECK(yokipet_schedule_add(&app->schedule,&draft));
    }
    uint32_t moved = app->schedule.entries[app->schedule.count-1].id;
    drag(v,locate(v,"Move"),locate(v,"14"));
    CHECK(yokipet_schedule_find(&app->schedule,moved)->start_day==day14);
    CHECK(locate(v,"Move").y<550);
    CHECK(p->week_lane[2]>0);
    press(v,"Unscheduled");
    CHECK(p->pool_collapsed);
    drag(v,locate(v,"Move"),locate(v,"Unscheduled"));
    CHECK(locate(v,"Move").y>550);
    CHECK(!p->pool_collapsed && yokipet_schedule_find(&app->schedule,moved)->unscheduled);
    p->pool_collapsed = true;
    press(v,"Events");
    CHECK(v->page==1);
    press(v,"Unscheduled (6)");
    CHECK(v->page==0 && !p->pool_collapsed);

    /* Invalid extra fields must not silently overwrite a user's book. */
    write_fixture(app->schedule_path,"{\"entries\":[{\"title\":\"bad\",\"unscheduled\":true,\"spanDays\":-1}]}");
    CHECK(!yokipet_studio_load(app,YOKIPET_STORE_SCHEDULE));
    CHECK(!yokipet_schedule_begin_change(app));
    write_fixture(app->schedule_path,"{\"entries\":[{\"title\":\"bad\",\"unscheduled\":true,\"workedMs\":-5}]}");
    CHECK(!yokipet_studio_load(app,YOKIPET_STORE_SCHEDULE));
    CHECK(!yokipet_schedule_begin_change(app));
    nk_free(&v->ui.context);
    app->studio = NULL;
    free(v);
}

#ifdef _WIN32
int test_studio_visual(void);
#endif

int main(int argc, char **argv) {
#ifdef _WIN32
    if (argc == 2 && !strcmp(argv[1],"--preview")) return test_studio_visual();
#else
    (void)argc; (void)argv;
#endif
    SDL_Init(0);
    CHECK(yokipet_ui_page_inset(540,24) == 24);
    CHECK(yokipet_ui_page_inset(1440,32) == 240);
    CHECK(yokipet_ui_ease(YOKIPET_UI_EASE_SPRING,0) == 0);
    CHECK(yokipet_ui_ease(YOKIPET_UI_EASE_SPRING,.6f) > 1.f);
    CHECK(yokipet_ui_ease(YOKIPET_UI_EASE_SPRING,1) == 1);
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
    page->scroll_max = 412;
    CHECK(yokipet_schedule_page_event(page, &event));
    CHECK(page->focus_field == 4 && page->scroll > 0);
    event.key.mod = SDL_KMOD_SHIFT;
    CHECK(yokipet_schedule_page_event(page, &event));
    CHECK(page->focus_field == 2);
    CHECK(yokipet_schedule_page_event(page, &event));
    CHECK(page->focus_field == 1 && page->scroll == 0);
    page->free = true;
    CHECK(yokipet_schedule_page_event(page, &event));
    CHECK(page->focus_field == 4);
    CHECK(yokipet_schedule_page_event(page, &event));
    CHECK(page->focus_field == 1);
    event.key.mod = SDL_KMOD_NONE;
    CHECK(yokipet_schedule_page_event(page, &event));
    CHECK(page->focus_field == 4);
    page->option_field = 1;
    page->focus_field = 3;
    CHECK(yokipet_schedule_page_event(page, &event));
    CHECK(page->focus_field == 3);
    page->option_field = 0;

    key_event(&event, SDLK_ESCAPE);
    CHECK(yokipet_schedule_page_event(page, &event));
    CHECK(page->closing_ns != 0);

    text_event(&event, "ignored");
    CHECK(!yokipet_schedule_page_event(page, &event));
    CHECK(strcmp(page->title, "云歌-测") == 0);

    memset(page, 0, sizeof(*page));
    yokipet_schedule_page_init(page, app, NULL);
    CHECK(yokipet_path_create_directory("schedule-ui-test"));
    SDL_strlcpy(app->data_root,"schedule-ui-test",sizeof(app->data_root));
    const char *source = "schedule-ui-test/source.bmp";
    SDL_Surface *fixture = SDL_CreateSurface(4, 4, SDL_PIXELFORMAT_RGBA32);
    CHECK(fixture && SDL_SaveBMP(fixture,source));
    SDL_DestroySurface(fixture);
    CHECK(yokipet_schedule_drop_file(page,source));
    CHECK(page->dialog_open && page->draft_image_count == 1 && !app->schedule.count);
    char attachment[YOKIPET_PATH_CAP];
    SDL_strlcpy(attachment,page->draft_images[0],sizeof(attachment));
    CHECK(strcmp(source,attachment) && yokipet_path_is_file(attachment));
    yokipet_schedule_dialog_clear(page);
    CHECK(yokipet_path_is_missing(attachment) && yokipet_path_is_file(source));
    CHECK(yokipet_schedule_drop_file(page,source));
    SDL_strlcpy(attachment,page->draft_images[0],sizeof(attachment));
    CHECK(page->scroll_to_images);
    key_event(&event, SDLK_RETURN);
    SDL_strlcpy(page->title,"   ",sizeof(page->title));
    CHECK(yokipet_schedule_page_event(page, &event));
    CHECK(page->name_error && page->scroll == 0 && !page->scroll_to_images);
    snprintf(page->title, sizeof(page->title), "%s", "测试单");
    snprintf(page->amount, sizeof(page->amount), "%s", "120.5");
    page->unscheduled = false;
    page->start_day = 20666;
    page->end_day = 20670;
    page->color = 3;
    page->usage = 1;
    page->free = false;
    page->source = 2;
    page->category = 1;
    snprintf(app->schedule_path, sizeof(app->schedule_path), "%s",
        "schedule-ui-test/schedule.json");
    check_recovery(app);
    key_event(&event, SDLK_RETURN);
    /* Block temporary file creation without changing permissions on the host. */
    CHECK(yokipet_path_create_directory("schedule-ui-test/schedule.json.tmp"));
    CHECK(yokipet_schedule_page_event(page, &event));
    CHECK(page->dialog_open && !page->closing_ns && !app->schedule.count);
    CHECK(!strcmp(page->title, "测试单") && page->draft_image_count == 1);
    CHECK(!strcmp(page->draft_images[0],attachment) && yokipet_path_is_file(attachment));
    page->option_field = 1;
    snprintf(page->option_name, sizeof(page->option_name), "%s", "custom");
    CHECK(yokipet_schedule_page_event(page, &event));
    CHECK(!app->schedule.custom_source_count && page->option_field == 1);
    CHECK(!strcmp(page->option_name, "custom"));
    CHECK(yokipet_path_remove("schedule-ui-test/schedule.json.tmp"));
    CHECK(yokipet_schedule_page_event(page, &event));
    CHECK(app->schedule.custom_source_count == 1 && !page->option_field);
    page->source = 2;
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
    CHECK(loaded.entries[0].image_count == 1);
    CHECK(!strcmp(loaded.entries[0].images[0],attachment));
    yokipet_schedule_dialog_open_entry(page, loaded.entries[0].id);
    CHECK(!page->new_image[0] && yokipet_path_is_file(attachment));
    snprintf(page->title, sizeof(page->title), "%s", "edited");
    CHECK(yokipet_path_create_directory("schedule-ui-test/schedule.json.tmp"));
    CHECK(yokipet_schedule_page_event(page, &event));
    CHECK(!page->closing_ns && !strcmp(page->title, "edited"));
    CHECK(!strcmp(app->schedule.entries[0].title, "测试单"));
    CHECK(yokipet_path_remove("schedule-ui-test/schedule.json.tmp"));
    CHECK(yokipet_schedule_page_event(page, &event));
    CHECK(app->schedule.count == 1 && page->closing_ns);
    CHECK(yokipet_studio_load(app, YOKIPET_STORE_SCHEDULE));
    CHECK(!strcmp(app->schedule.entries[0].title, "edited"));
    check_delete(app);
    check_work_clock(app);
    check_board(app);
    CHECK(yokipet_path_remove(app->schedule_path));
    CHECK(yokipet_file_remove(attachment));
    CHECK(yokipet_file_remove(source));
    CHECK(yokipet_path_remove("schedule-ui-test/schedule-images"));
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
