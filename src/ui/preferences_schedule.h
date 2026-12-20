#ifndef YOKIPET_PREFERENCES_SCHEDULE_H
#define YOKIPET_PREFERENCES_SCHEDULE_H

#include "nuklear_config.h"
#include "yokipet/schedule.h"
#include "schedule_text.h"

#include <stdbool.h>
#include <stdint.h>

typedef struct YokiPetApp YokiPetApp;
typedef struct YokiPetPreferences YokiPetPreferences;
typedef union SDL_Event SDL_Event;

typedef struct YokiPetOrderDrag {
    uint32_t id;
    struct nk_vec2 origin;
    int day_offset;
    bool moved;
    bool timer;
} YokiPetOrderDrag;

typedef struct YokiPetSchedulePage {
    YokiPetApp *app;
    YokiPetPreferences *host;
    bool initialized;
    int year;
    int month;
    bool pool_collapsed;
    int pool_first;
    int week_lane[6];
    YokiPetOrderDrag drag;
    bool cancel_release;
    struct nk_rect header_tabs, header_clock;
    bool dialog_open;
    uint64_t opened_ns;
    uint64_t closing_ns;
    char title[YOKIPET_SCHEDULE_TITLE_CAP];
    char amount[24];
    int focus_field; /* 0 none, 1 title, 2 amount */
    bool name_error;
    bool confirm_delete;
    int start_day;
    int end_day;
    bool unscheduled;
    int color;
    int usage;
    bool free;
    int source;
    int category;
    int picker_field; /* 0 none, 1 start, 2 end */
    int picker_year;
    int picker_month;
    struct nk_rect picker_anchor;
    int dropdown_field; /* 0 none, 1 source, 2 category */
    struct nk_rect dropdown_anchor;
    int option_field; /* 0 none, 1 source, 2 category */
    struct nk_rect option_anchor;
    char option_name[YOKIPET_SCHEDULE_OPTION_NAME_CAP];
    uint32_t editing_id;
    uint32_t reveal_id; /* Show a newly scheduled order even in a paged week. */
    char details[YOKIPET_SCHEDULE_DETAILS_CAP];
    int progress;
    char draft_images[YOKIPET_SCHEDULE_IMAGE_CAP][YOKIPET_PATH_CAP];
    size_t draft_image_count;
    bool new_image[YOKIPET_SCHEDULE_IMAGE_CAP];
    bool scroll_to_images;
    unsigned int image_textures[YOKIPET_SCHEDULE_IMAGE_CAP];
    int image_widths[YOKIPET_SCHEDULE_IMAGE_CAP];
    int image_heights[YOKIPET_SCHEDULE_IMAGE_CAP];
    bool images_dirty;
    float scroll;
    float scroll_max;
    bool scroll_dragging;
    float scroll_drag_offset;
    float opacity;
    bool armed;
    YokiPetScheduleFont font;
} YokiPetSchedulePage;

const char *yokipet_schedule_option_label(YokiPetApp *app, bool category, int index);
struct nk_color yokipet_schedule_soft_color(int index, struct nk_color surface);
void yokipet_schedule_page_init(YokiPetSchedulePage *page,
    YokiPetApp *app, YokiPetPreferences *host);
void yokipet_schedule_page_draw(YokiPetSchedulePage *page,
    YokiPetPreferences *value, struct nk_context *context);
bool yokipet_schedule_page_event(YokiPetSchedulePage *page,
    const SDL_Event *event);
bool yokipet_schedule_dialog_active(const YokiPetSchedulePage *page);
void yokipet_schedule_dialog_open(YokiPetSchedulePage *page);
void yokipet_schedule_dialog_open_entry(YokiPetSchedulePage *page,
    uint32_t id);
bool yokipet_schedule_drop_file(YokiPetSchedulePage *page,
    const char *path);
void yokipet_schedule_dialog_draw(YokiPetSchedulePage *page,
    YokiPetPreferences *value, struct nk_context *context);
void yokipet_schedule_dialog_clear(YokiPetSchedulePage *page);

#endif
