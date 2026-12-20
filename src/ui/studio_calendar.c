#include "studio_ui.h"
#include "preferences_state.h"
#include "ui_paint.h"
#include "ui_animation.h"
#include "timer_mode.h"
#include "../runtime/studio_store.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct ScheduleSegment {
    const YokiPetScheduleEntry *entry;
    int start_col;
    int end_col;
    int lane;
} ScheduleSegment;

static void step_month(YokiPetSchedulePage *page, int step) {
    int month = page->month + step;
    int year = page->year;
    while (month < 1) { month += 12; year--; }
    while (month > 12) { month -= 12; year++; }
    if (year < 1970) { year = 1970; month = 1; }
    if (year > 2999) { year = 2999; month = 12; }
    page->year = year;
    page->month = month;
}

static bool segment_before(const ScheduleSegment *left,
    const ScheduleSegment *right) {
    if (left->start_col != right->start_col)
        return left->start_col < right->start_col;
    if (left->end_col != right->end_col)
        return left->end_col > right->end_col;
    return left->entry->start_day < right->entry->start_day;
}

static int layout_week(const YokiPetSchedule *schedule, int week_start,
    ScheduleSegment *segments, int capacity, int *lanes_out) {
    int count = 0;
    for (size_t i = 0; i < schedule->count && count < capacity; ++i) {
        const YokiPetScheduleEntry *entry = &schedule->entries[i];
        if (entry->unscheduled) continue;
        int first = entry->start_day > week_start ? entry->start_day : week_start;
        int last = entry->end_day < week_start + 6 ? entry->end_day : week_start + 6;
        if (first > last) continue;
        segments[count].entry = entry;
        segments[count].start_col = first - week_start;
        segments[count].end_col = last - week_start;
        segments[count].lane = 0;
        count++;
    }
    for (int i = 1; i < count; ++i) {
        ScheduleSegment key = segments[i];
        int j = i - 1;
        while (j >= 0 && segment_before(&key, &segments[j])) {
            segments[j + 1] = segments[j];
            j--;
        }
        segments[j + 1] = key;
    }
    int lane_end[YOKIPET_SCHEDULE_CAP];
    for (int i = 0; i < YOKIPET_SCHEDULE_CAP; ++i) lane_end[i] = -1;
    int lanes = 0;
    for (int i = 0; i < count; ++i) {
        int lane = 0;
        while (lane < lanes && lane_end[lane] >= segments[i].start_col) lane++;
        if (lane == lanes) ++lanes;
        segments[i].lane = lane;
        lane_end[lane] = segments[i].end_col;
    }
    if (lanes_out) *lanes_out = lanes;
    return count;
}

enum { DAY_HEAD = 25, LANE = 24, BAR = 21 };

typedef struct Calendar {
    YokiPetSchedulePage *page;
    struct nk_context *ctx;
    struct nk_command_buffer *cv;
    const struct nk_user_font *font;
    YokiPetUIPalette p;
    struct nk_rect grid, pool;
    float row_y[7], cell;
    int first, weeks, today, hover_day;
    int pending[YOKIPET_SCHEDULE_CAP], count;
    uint32_t toggle_id, open_id;
    bool interactive;
    bool blocked; /* An order or a paging control is above the hovered cell. */
} Calendar;

static const char *phrase(Calendar *c, const char *name, const char *fallback) {
    char path[96];
    snprintf(path,sizeof(path),"pages.preference.schedule.%s",name);
    return yokipet_i18n_get(c->page->app->i18n,path,fallback);
}

static float measure(const struct nk_user_font *font, const char *text) {
    return font->width(font->userdata,font->height,text,nk_strlen(text));
}

static void label(Calendar *c, struct nk_rect rect, const char *text,
    const struct nk_user_font *font, struct nk_color color, bool center) {
    if (rect.w <= 1 || !text[0]) return;
    float width = measure(font,text);
    if (center && width < rect.w) rect.x += (rect.w-width)*.5f;
    rect.w = NK_MIN(rect.w,width+1);
    rect.y += (rect.h-font->height)*.5f;
    rect.h = font->height;
    nk_draw_text(c->cv,rect,text,nk_strlen(text),font,nk_rgba(0,0,0,0),color);
}

static void title(Calendar *c, struct nk_rect rect, const char *str,
    struct nk_color color, float height) {
    YokiPetSchedulePage *page = c->page;
    float scale = page->host->ui.raster_scale;
    char fit[128];
    yokipet_schedule_text_fit(&page->font,str,height,scale,rect.w,fit,sizeof(fit));
    if (!yokipet_schedule_text_draw(&page->font,c->cv,rect,fit,height,scale,color,false))
        label(c,rect,fit,c->font,color,false);
}

static bool over(Calendar *c, struct nk_rect rect) {
    return nk_input_is_mouse_hovering_rect(&c->ctx->input,c->cv->clip) &&
        nk_input_is_mouse_hovering_rect(&c->ctx->input,rect);
}

static bool link_hover(Calendar *c, struct nk_rect rect) {
    if (!c->interactive || c->page->drag.id || !over(c,rect)) return false;
    yokipet_ui_cursor_hover_rect(c->ctx,rect,YOKIPET_UI_CURSOR_POINTER);
    c->blocked = true;
    return true;
}

static bool released(Calendar *c, struct nk_rect rect) {
    return nk_input_is_mouse_click_in_rect(&c->ctx->input,NK_BUTTON_LEFT,rect);
}

static bool arrow(Calendar *c, struct nk_rect rect, bool next, bool enabled) {
    bool hover = enabled && link_hover(c,rect);
    if (hover) yokipet_ui_paint_rounded_surface(c->ctx,rect,rect.h*.5f,c->p.surface);
    struct nk_color ink = hover ? c->p.accent : c->p.muted;
    if (!enabled) ink.a = 85;
    float x = rect.x+rect.w*.5f, y = rect.y+rect.h*.5f, d = next ? 2.5f : -2.5f;
    nk_stroke_line(c->cv,x-d,y-5,x+d,y,1.65f,ink);
    nk_stroke_line(c->cv,x+d,y,x-d,y+5,1.65f,ink);
    return hover && released(c,rect);
}

static void toolbar(Calendar *c, struct nk_rect r) {
    YokiPetSchedulePage *page = c->page;
    YokiPetApp *app = page->app;
    YokiPetUIPalette p = c->p;
    const struct nk_user_font *heading = yokipet_ui_heading_font(c->ctx);
    char month[40];
    yokipet_month_title(app,page->year,page->month,month,sizeof(month));
    float width = measure(heading,month)+2;
    label(c,nk_rect(r.x,r.y,width,r.h),month,heading,p.text,false);
    float x = r.x+width+16;
    float y = r.y+(r.h-32)*.5f;
    bool previous = arrow(c,nk_rect(x,y,30,32),false,true);
    bool next = arrow(c,nk_rect(x+32,y,30,32),true,true);
    const char *today = phrase(c,"today","Today");
    struct nk_rect now = nk_rect(x+72,y,NK_MAX(56,measure(c->font,today)+22),32);
    bool hover = link_hover(c,now);
    struct nk_rect today_face = yokipet_ui_bounce(c->ctx,"today",now,hover);
    struct nk_color today_ink = yokipet_ui_button_face(c->ctx,today_face,p,BTN_LILAC,hover,1.f);
    label(c,now,today,c->font,today_ink,true);
    if (previous || next || (hover && released(c,now))) {
        if (previous || next) step_month(page,next?1:-1);
        else yokipet_schedule_civil_from_days(c->today,&page->year,&page->month,NULL);
        memset(page->week_lane,0,sizeof(page->week_lane));
        page->host->render_dirty = true;
    }
    const char *add_text = phrase(c,"add","New order");
    const struct nk_user_font *action = yokipet_ui_label_font(c->ctx);
    float button_w = NK_MIN(r.w*.31f,measure(action,add_text)+62);
    float h = r.h < 44 ? 36.f : 40.f;
    struct nk_rect add = nk_rect(r.x+r.w-button_w,r.y+(r.h-h)*.5f,button_w,h);
    bool add_hover = link_hover(c,add);
    struct nk_color add_ink = yokipet_ui_action(c->ctx,"new-order",add,p,BTN_ROSE,add_hover,1.f);
    float cx = add.x+23, cy = add.y+add.h*.5f;
    nk_stroke_line(c->cv,cx-5,cy,cx+5,cy,2,add_ink);
    nk_stroke_line(c->cv,cx,cy-5,cx,cy+5,2,add_ink);
    label(c,nk_rect(add.x+38,add.y,add.w-44,add.h),add_text,action,add_ink,false);
    if (add_hover && released(c,add)) yokipet_schedule_dialog_open(page);

    int first = yokipet_schedule_days_from_civil(page->year,page->month,1);
    int last = first + yokipet_schedule_days_in_month(page->year,page->month)-1;
    int total = 0, working = 0;
    for (size_t i=0; i<app->schedule.count; ++i) {
        YokiPetScheduleEntry *entry = &app->schedule.entries[i];
        if (entry->unscheduled || entry->start_day>last || entry->end_day<first) continue;
        ++total;
        if (entry->progress==1) ++working;
    }
    char note[160];
    snprintf(note,sizeof(note),phrase(c,"monthSummary","%d orders   /   %d in progress"),total,working);
    float w = measure(c->font,note)+2;
    if (now.x+now.w+16 <= add.x-w-22)
        label(c,nk_rect(add.x-w-22,r.y,w,r.h),note,c->font,p.muted,false);
}

/* Every week always has a visible lane. Spare height goes to overlapping
   orders first. Very busy weeks page in place so the pool stays reachable. */
static void layout(Calendar *c, struct nk_rect area) {
    YokiPetSchedulePage *page = c->page;
    YokiPetSchedule *book = &page->app->schedule;
    int start = yokipet_schedule_days_from_civil(page->year,page->month,1);
    int lead = yokipet_schedule_weekday(start);
    c->first = start-lead;
    c->weeks = NK_MAX(5,(lead+yokipet_schedule_days_in_month(page->year,page->month)+6)/7);
    for (int i=(int)book->count-1; i>=0; --i) {
        if (!book->entries[i].unscheduled) continue;
        if (book->entries[i].id == page->reveal_id) {
            page->pool_first = c->count;
            page->pool_collapsed = false;
        }
        c->pending[c->count++] = i;
    }
    bool compact = area.h < 510 && c->weeks == 6;
    bool roomy = area.h >= 548;
    float tray = !page->pool_collapsed && c->count ?
        (compact ? 94.f : (roomy ? 112.f : 98.f)) : 40.f;
    c->pool = nk_rect(area.x,area.y+area.h-tray,area.w,tray);
    float top = area.y + (compact ? 74.f : (roomy ? 98.f : 84.f));
    c->grid = nk_rect(area.x,top,area.w,c->pool.y-top-(compact ? 10.f : (roomy ? 16.f : 12.f)));
    c->cell = c->grid.w/7;
    int lanes[6], shown[6] = {1,1,1,1,1,1};
    ScheduleSegment segments[YOKIPET_SCHEDULE_CAP];
    float spare = c->grid.h-(DAY_HEAD+LANE)*c->weeks;
    for (int w=0;w<c->weeks;++w)
        layout_week(book,c->first+7*w,segments,YOKIPET_SCHEDULE_CAP,&lanes[w]);
    for (int lane=2; spare>=LANE; ++lane) {
        bool needed = false;
        for (int w=0; w<c->weeks && spare>=LANE; ++w) {
            if (lanes[w]<lane) continue;
            ++shown[w];
            spare -= LANE;
            needed = true;
        }
        if (!needed) break;
    }
    c->row_y[0] = c->grid.y;
    for (int w=0;w<c->weeks;++w)
        c->row_y[w+1] = c->row_y[w]+DAY_HEAD+LANE*shown[w]+spare/c->weeks;
}

static int day_at(Calendar *c, struct nk_vec2 pos) {
    if (pos.x < c->grid.x || pos.x >= c->grid.x+c->grid.w || pos.y<c->grid.y) return -1;
    int col = NK_MIN(6,(int)((pos.x-c->grid.x)/c->cell));
    for (int w=0; w<c->weeks; ++w) {
        if (pos.y>=c->row_y[w+1]) continue;
        int day = c->first+w*7+col;
        return day>=0 && day<=yokipet_schedule_days_from_civil(2999,12,31) ? day : -1;
    }
    return -1;
}

/* Use the same press/drag threshold on the small play button as on the
   rest of the card. A drag must never also start or switch a work session. */
static bool order_hit(Calendar *c, const YokiPetScheduleEntry *entry,
    struct nk_rect r, const struct nk_rect *play) {
    YokiPetSchedulePage *page = c->page;
    if (!c->interactive || page->drag.id) return false;
    bool hot = link_hover(c,r);
    const struct nk_input *input = &c->ctx->input;
    const struct nk_mouse_button *button = &input->mouse.buttons[NK_BUTTON_LEFT];
    /* The pointer may already be several cells away at render time. */
    if (button->clicked && nk_input_has_mouse_click_down_in_rect(input,NK_BUTTON_LEFT,r,nk_true) &&
        nk_input_has_mouse_click_down_in_rect(input,NK_BUTTON_LEFT,c->cv->clip,nk_true)) {
        page->drag = (YokiPetOrderDrag){
            .id = entry->id,
            .origin = button->clicked_pos,
            .timer = play && nk_input_has_mouse_click_down_in_rect(input,NK_BUTTON_LEFT,*play,nk_true),
            .day_offset = entry->unscheduled ? 0 : day_at(c,button->clicked_pos)-entry->start_day};
    } else if (hot && released(c,r) && button->clicked>=2) {
        /* Both edges can arrive before a single frame on a fast tap. */
        if (play && over(c,*play)) c->toggle_id = entry->id;
        else c->open_id = entry->id;
    }
    return hot;
}

static void play_button(Calendar *c, const YokiPetScheduleEntry *entry,
    struct nk_rect button, bool hot) {
    bool linked = entry->id==c->page->app->work.order_id;
    bool hover = hot && over(c,button);
    struct nk_color ink = linked || hover ? c->p.accent : c->p.muted;
    float x = button.x+button.w*.5f;
    float y = button.y+button.h*.5f;
    if (hover) yokipet_ui_paint_rounded_surface(c->ctx,nk_rect(x-9,y-9,18,18),9,c->p.surface);
    if (linked && c->page->app->timer.running) {
        nk_fill_rect(c->cv,nk_rect(x-4,y-5,3,10),1,ink);
        nk_fill_rect(c->cv,nk_rect(x+1,y-5,3,10),1,ink);
    } else nk_fill_triangle(c->cv,x-3,y-5,x+5,y,x-3,y+5,ink);
}

static void draw_bar(Calendar *c, struct nk_rect r,
    const YokiPetScheduleEntry *entry) {
    YokiPetUIPalette p = c->p;
    struct nk_rect play = nk_rect(r.x+r.w-24,r.y,24,r.h);
    bool can_time = yokipet_schedule_can_track_time(entry);
    bool hot = order_hit(c,entry,r,can_time ? &play : NULL);
    bool linked = entry->id == c->page->app->work.order_id;
    struct nk_color color = yokipet_schedule_color(entry->color);
    bool done = entry->progress == 2;
    if (done) color = yokipet_ui_color_mix(color,p.surface,.60f);
    struct nk_color base = yokipet_ui_color_mix(color,p.surface,
        yokipet_ui_dark(c->ctx) ? .79f : .62f);
    if (hot) base = yokipet_ui_color_mix(base,color,.15f);
    yokipet_ui_paint_panel(c->ctx,r,9,base,linked ? p.pink_hover :
        (hot ? p.muted : nk_rgba(0,0,0,0)));
    float x = r.x+9;
    float y = r.y+r.h*.5f;
    if (done) {
        nk_stroke_line(c->cv,x,y,x+3,y+3,1.6f,p.muted);
        nk_stroke_line(c->cv,x+3,y+3,x+9,y-4,1.6f,p.muted);
        x += 14;
    } else if (entry->progress == 1) {
        struct nk_rect dot = nk_rect(x,y-3,6,6);
        if (linked) nk_fill_circle(c->cv,dot,c->page->app->timer.running ?
            p.pink_hover : p.lavender);
        else nk_stroke_circle(c->cv,dot,1.4f,p.muted);
        x += 11;
    }
    float right = r.x+r.w-5;
    if (can_time && (r.w>=130 || hot || linked)) {
        play_button(c,entry,play,hot);
        right = play.x;
    }
    uint64_t total = yokipet_order_work_ms(c->page->app,entry,SDL_GetTicks());
    if ((total || linked) && right-x>192) {
        char clock[32];
        yokipet_studio_duration(clock,sizeof(clock),total);
        float width = measure(c->font,clock)+2;
        if (width<right-x-100) {
            right -= width+5;
            label(c,nk_rect(right,r.y,width,r.h),clock,c->font,linked ? p.accent : p.muted,false);
            right -= 10;
        }
    }
    title(c,nk_rect(x,r.y,right-x,r.h),entry->title,done ? p.muted : p.text,18);
}

static int week_page(Calendar *c, int w, int lanes, int visible) {
    int pages = (lanes+visible-1)/visible;
    int index = NK_CLAMP(0,c->page->week_lane[w]/visible,NK_MAX(0,pages-1));
    if (pages > 1) {
        char text[40];
        snprintf(text,sizeof(text),"%d/%d",index+1,pages);
        if (measure(c->font,text)+78>c->cell) snprintf(text,sizeof(text),"%d",index+1);
        float width = measure(c->font,text)+4;
        float right = c->grid.x+c->grid.w-1;
        float top = c->row_y[w]+1;
        struct nk_rect center = nk_rect(right-20-width,top,width,DAY_HEAD-2);
        bool before = arrow(c,nk_rect(center.x-20,top,20,center.h),false,index>0);
        bool after = arrow(c,nk_rect(right-20,top,20,center.h),true,index<pages-1);
        label(c,center,text,c->font,c->p.muted,true);
        if (over(c,nk_rect(center.x-20,top,width+40,center.h))) c->blocked = true;
        if (before || after) {
            index += after ? 1 : -1;
            c->page->host->render_dirty = true;
        }
    }
    c->page->week_lane[w] = index*visible;
    return index*visible;
}

static void month_grid(Calendar *c, int preview, int span) {
    YokiPetSchedulePage *page = c->page;
    YokiPetUIPalette p = c->p;
    const char *labels[7];
    char storage[7][16];
    yokipet_weekday_labels(page->app,labels,storage);
    float heading = c->pool.h>100 ? 38.f : 31.f;
    struct nk_rect box = nk_rect(c->grid.x,c->grid.y-heading,c->grid.w,c->grid.h+heading);
    yokipet_ui_card(c->ctx,box,p);
    for (int i=0; i<7; ++i) {
        label(c,nk_rect(box.x+i*c->cell+13,box.y+1,c->cell-13,heading-1),labels[i],
            c->font,(i==0 || i==6) ? p.violet : p.muted,false);
    }
    for (int w=0; w<c->weeks; ++w) {
        float top = c->row_y[w];
        float height = c->row_y[w+1]-top;
        for (int i=0; i<7; ++i) {
            int date = c->first+w*7+i;
            int month, day;
            yokipet_schedule_civil_from_days(date,NULL,&month,&day);
            struct nk_rect cell = nk_rect(c->grid.x+c->cell*i,top,c->cell,height);
            bool selected = preview>=0 && date>=preview && date<preview+span;
            bool hover = c->interactive && date==c->hover_day && date>=0 && !page->drag.id;
            if (selected || hover) yokipet_ui_paint_rounded_surface(c->ctx,
                nk_rect(cell.x+2,cell.y+2,cell.w-4,cell.h-4),16,selected ? p.selection : p.hover);
            if (i) nk_stroke_line(c->cv,cell.x,top,cell.x,top+height,1,p.border_subtle);
            struct nk_color ink = month!=page->month ? yokipet_ui_color_mix(p.muted,p.surface,.30f) :
                (i==0 || i==6 ? p.violet : p.text);
            struct nk_rect tag = nk_rect(cell.x+6,top+2,28,21);
            if (date==c->today || date==preview) {
                yokipet_ui_paint_rounded_surface(c->ctx,tag,10,p.selection);
                ink = p.effects ? p.accent : p.accent_text;
            }
            char number[12];
            snprintf(number,sizeof(number),"%d",day);
            label(c,tag,number,c->font,ink,true);
        }
        nk_stroke_line(c->cv,box.x,top,box.x+box.w,top,1,p.border_subtle);
        ScheduleSegment segments[YOKIPET_SCHEDULE_CAP];
        int lanes;
        int count = layout_week(&page->app->schedule,c->first+7*w,segments,
            YOKIPET_SCHEDULE_CAP,&lanes);
        int visible = NK_MAX(1,(int)((height-DAY_HEAD+.1f)/LANE));
        if (page->reveal_id) {
            for (int i=0; i<count; ++i)
                if (segments[i].entry->id==page->reveal_id) page->week_lane[w] = segments[i].lane;
        }
        int from = week_page(c,w,lanes,visible);
        for (int i=0; i<count; ++i) {
            const ScheduleSegment *s = &segments[i];
            if (s->lane < from || s->lane >= from+visible) continue;
            struct nk_rect r = nk_rect(box.x+c->cell*s->start_col+3,
                top+DAY_HEAD+(s->lane-from)*LANE,
                c->cell*(s->end_col-s->start_col+1)-6,BAR);
            draw_bar(c,r,s->entry);
        }
    }
}

static void pool_card(Calendar *c, struct nk_rect r, const YokiPetScheduleEntry *entry) {
    YokiPetApp *app = c->page->app;
    float pad = (r.h-46)*.5f;
    bool hot = order_hit(c,entry,r,NULL);
    YokiPetUIPalette p = c->p;
    char id[48];
    snprintf(id,sizeof(id),"pool-card-%u",entry->id);
    float lift = yokipet_ui_motion_enabled() ? 4.f*yokipet_ui_animate_eased(c->ctx,id,
        hot && !c->page->drag.moved ? 1.f : 0.f,200,YOKIPET_UI_EASE_STANDARD) : 0.f;
    r.y -= roundf(lift);
    if (p.effects && hot) yokipet_ui_paint_shadow(c->ctx,r,18,0,4,12,0,p.shadow);
    yokipet_ui_paint_panel(c->ctx,r,18,p.surface,hot ? p.pink : p.border_subtle);
    yokipet_ui_paint_rounded_surface(c->ctx,nk_rect(r.x+10,r.y+12,4,r.h-24),2,
        yokipet_schedule_color(entry->color));
    float width = r.w-34;
    title(c,nk_rect(r.x+22,r.y+pad,width,22),entry->title,p.text,19);
    const char *source = yokipet_schedule_option_label(app,false,entry->source);
    const char *type = yokipet_schedule_option_label(app,true,entry->category);
    char line[176];
    snprintf(line,sizeof(line),"%s  ·  %s",source,type);
    title(c,nk_rect(r.x+22,r.y+pad+23,width,22),line,p.muted,16);
}

static void order_pool(Calendar *c) {
    YokiPetSchedulePage *page = c->page;
    YokiPetUIPalette p = c->p;
    struct nk_rect r = c->pool;
    bool drop = page->drag.moved && over(c,r);
    yokipet_ui_paint_panel(c->ctx,r,20,drop ? p.selection : p.lavender_wash,
        drop ? p.pink_hover : (p.effects ? nk_rgba(0,0,0,0) : p.border));
    const char *name = phrase(c,"pool","Unscheduled");
    char count[16];
    snprintf(count,sizeof(count),"%d",c->count);
    const struct nk_user_font *font = yokipet_ui_label_font(c->ctx);
    float name_w = measure(font,name)+2;
    float count_w = measure(c->font,count)+16;
    struct nk_rect toggle = nk_rect(r.x+5,r.y+2,name_w+count_w+40,34);
    bool hot = c->count>0 && link_hover(c,toggle);
    float x = r.x+19, y = r.y+19;
    float d = page->pool_collapsed || !c->count ? 2.5f : -2.5f;
    struct nk_color key = hot ? p.accent : p.muted;
    nk_stroke_line(c->cv,x-5,y-d,x,y+d,1.6f,key);
    nk_stroke_line(c->cv,x,y+d,x+5,y-d,1.6f,key);
    label(c,nk_rect(x+14,r.y,name_w,38),name,font,hot ? p.accent : p.text,false);
    struct nk_rect badge = nk_rect(x+name_w+22,y-10,count_w,20);
    yokipet_ui_paint_rounded_surface(c->ctx,badge,10,p.surface);
    label(c,badge,count,c->font,p.violet,true);
    if (hot && released(c,toggle)) {
        page->pool_collapsed = !page->pool_collapsed;
        page->host->render_dirty = true;
    }
    int slots = NK_CLAMP(2,(int)(r.w/225),5);
    int pages = (c->count+slots-1)/slots;
    int index = NK_CLAMP(0,page->pool_first/slots,NK_MAX(0,pages-1));
    bool expanded = r.h>40;

    if (expanded && pages>1) {
        float right = r.x+r.w-10;
        char text[40];
        snprintf(text,sizeof(text),"%d / %d",index+1,pages);
        float width = measure(c->font,text)+12;
        struct nk_rect pos = nk_rect(right-27-width,r.y+5,width,28);
        label(c,pos,text,c->font,p.muted,true);
        float wheel = c->interactive && !page->drag.id && over(c,r) ?
            c->ctx->input.mouse.scroll_delta.y : 0;
        if (wheel) c->ctx->input.mouse.scroll_delta.y = 0;
        bool before = arrow(c,nk_rect(pos.x-27,pos.y,27,28),false,index>0) || wheel>0;
        bool after = arrow(c,nk_rect(right-27,pos.y,27,28),true,index<pages-1) || wheel<0;
        if (before || after) {
            index = NK_CLAMP(0,index+(after ? 1 : -1),pages-1);
            page->host->render_dirty = true;
        }
    }
    page->pool_first = index*slots;
    if (!expanded) return;
    float width = (r.w-12)/slots;
    for (int i=0; i<slots && i+page->pool_first<c->count; ++i) {
        int k = c->pending[page->pool_first+i];
        pool_card(c,nk_rect(r.x+12+i*width,r.y+38,width-12,r.h-48),
            &page->app->schedule.entries[k]);
    }
}

static void reschedule(Calendar *c, YokiPetScheduleEntry *entry, int first, int span) {
    YokiPetSchedulePage *page = c->page;
    if (!entry || (first<0 && (entry->unscheduled || !over(c,c->pool))) ||
        (!entry->unscheduled && first == entry->start_day)) return;
    YokiPetSchedule *copy = yokipet_schedule_begin_change(page->app);
    if (!copy) return;
    YokiPetScheduleEntry *draft = yokipet_schedule_find(copy,entry->id);
    if (!draft || (first>=0 && !yokipet_schedule_set_range(draft,first,first+span-1))) {
        free(copy);
        return;
    }
    if (first<0) yokipet_schedule_unplan(draft);
    if (!yokipet_schedule_commit(page->app,copy)) return;
    page->reveal_id = entry->id;
    if (first>=0) {
        yokipet_schedule_civil_from_days(c->hover_day,&page->year,&page->month,NULL);
        memset(page->week_lane,0,sizeof(page->week_lane));
    }
}

static void drag_preview(Calendar *c, const YokiPetScheduleEntry *entry, int first, int span) {
    struct nk_vec2 pos = c->ctx->input.mouse.pos;
    char text[YOKIPET_SCHEDULE_TITLE_CAP+48];
    if (first>=0) {
        char a[24], b[24];
        yokipet_schedule_format_date(first,a,sizeof(a));
        yokipet_schedule_format_date(first+span-1,b,sizeof(b));
        if (span>1) snprintf(text,sizeof(text),"%s  –  %s",a,b);
        else snprintf(text,sizeof(text),"%s",a);
    } else if (over(c,c->pool)) {
        snprintf(text,sizeof(text),"%s",phrase(c,"pool","Unscheduled"));
    } else return;
    float width = measure(c->font,text)+26;
    float x = NK_CLAMP(c->grid.x,pos.x+12,c->grid.x+c->grid.w-width);
    float y = pos.y+44 < c->pool.y+c->pool.h ? pos.y+13 : pos.y-41;
    struct nk_rect hint = nk_rect(x,y,width,30);
    yokipet_ui_paint_pill(c->ctx,hint,c->p.surface,c->p.pink);
    nk_fill_circle(c->cv,nk_rect(x+7,y+12,6,6),yokipet_schedule_color(entry->color));
    label(c,nk_rect(x+17,y,width-17,30),text,c->font,c->p.accent,false);
}

void yokipet_schedule_page_draw(YokiPetSchedulePage *page,
    YokiPetPreferences *value, struct nk_context *context) {
    if (!page || !value || !context || !page->app) return;
    page->host = value;
    struct nk_rect area = nk_window_get_content_region(context);
    /* The group clip includes vertical padding. Keep the pool inside it. */
    float height = area.h-2*context->style.window.group_padding.y;
    nk_layout_row_dynamic(context,NK_MAX(472.f,height),1);
    if (nk_widget(&area,context)==NK_WIDGET_INVALID) return;
    Calendar c = {
        .page = page, .ctx = context, .cv = nk_window_get_canvas(context),
        .p = yokipet_ui_palette(yokipet_ui_dark(context)),
        .font = yokipet_ui_caption_font(context), .today = yokipet_schedule_today(),
        .interactive = !page->dialog_open && !page->cancel_release};
    const struct nk_input *input = &context->input;
    bool down = nk_input_is_mouse_down(input,NK_BUTTON_LEFT);
    if (!down) page->cancel_release = false;
    toolbar(&c,nk_rect(area.x,area.y,area.w,area.h < 510 ? 39.f : 48.f));
    layout(&c,area);
    c.hover_day = over(&c,c.grid) ? day_at(&c,input->mouse.pos) : -1;
    YokiPetOrderDrag *drag = &page->drag;
    YokiPetScheduleEntry *entry = yokipet_schedule_find(&page->app->schedule,drag->id);
    if (drag->id && !entry) *drag = (YokiPetOrderDrag){0};
    int first = -1, span = 0;
    if (entry) {
        float dx = input->mouse.pos.x-drag->origin.x;
        float dy = input->mouse.pos.y-drag->origin.y;
        if (dx*dx+dy*dy >= 25) drag->moved = true;
        if (drag->moved && c.hover_day>=0) {
            span = yokipet_schedule_span(entry);
            first = c.hover_day - drag->day_offset;
            if (first<0 || first+span-1>yokipet_schedule_days_from_civil(2999,12,31)) first = -1;
        }
    }
    month_grid(&c,first,span);
    order_pool(&c);
    page->reveal_id = 0;
    if (!c.interactive) return;
    if (entry && drag->moved && down) drag_preview(&c,entry,first,span);
    if (entry && !down) {
        if (nk_input_is_mouse_released(input,NK_BUTTON_LEFT)) {
            if (drag->moved) reschedule(&c,entry,first,span);
            else if (drag->timer) c.toggle_id = entry->id;
            else c.open_id = entry->id;
        }
        *drag = (YokiPetOrderDrag){0};
        value->render_dirty = true;
    } else if (!drag->id && !c.blocked && c.hover_day>=0 && released(&c,c.grid)) {
        yokipet_schedule_dialog_open(page);
        page->unscheduled = false;
        page->start_day = page->end_day = c.hover_day;
        yokipet_schedule_civil_from_days(c.hover_day,&page->picker_year,&page->picker_month,NULL);
    }
    if (c.toggle_id) {
        if (page->app->work.order_id == c.toggle_id) yokipet_timer_play_pause(page->app);
        else yokipet_schedule_commit_start(page->app,
            yokipet_schedule_begin_change(page->app),c.toggle_id);
    }
    if (c.open_id) yokipet_schedule_dialog_open_entry(page,c.open_id);
}
