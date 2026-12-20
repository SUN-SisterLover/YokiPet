#include "studio_ui.h"
#include "preferences_state.h"
#include "timer_mode.h"
#include "ui_icons.h"
#include "ui_animation.h"
#include "ui_paint.h"
#include "yokipet/i18n.h"

#include <stdio.h>

void yokipet_studio_duration(char *text, size_t capacity, uint64_t ms) {
    uint64_t seconds = ms / 1000;
    snprintf(text, capacity, "%02llu:%02u:%02u", (unsigned long long)(seconds / 3600),
        (unsigned)(seconds / 60 % 60), (unsigned)(seconds % 60));
}

static bool inside(struct nk_rect r, float x, float y) {
    return x >= r.x && x < r.x+r.w && y >= r.y && y < r.y+r.h;
}

bool yokipet_studio_drag_hit(YokiPetPreferences *v, float x, float y, float width) {
    return y >= YOKIPET_UI_MARGIN && y < YOKIPET_UI_MARGIN + YOKIPET_UI_HEADER_HEIGHT &&
        !inside(v->schedule.header_tabs,x,y) && !inside(v->schedule.header_clock,x,y) &&
        x < width - 68.f && !v->schedule.dialog_open;
}

static bool over(struct nk_context *ctx, struct nk_rect bounds, bool enabled) {
    if (!enabled || !nk_input_is_mouse_hovering_rect(&ctx->input, bounds)) return false;
    yokipet_ui_cursor_hover_rect(ctx, bounds, YOKIPET_UI_CURSOR_POINTER);
    return true;
}

static bool clicked(struct nk_context *ctx, struct nk_rect r) {
    return nk_input_is_mouse_click_in_rect(&ctx->input, NK_BUTTON_LEFT, r);
}

static void text(struct nk_command_buffer *cv, struct nk_rect r,
    const struct nk_user_font *font, const char *s, struct nk_color ink) {
    if (r.w < 2) return;
    r.y += (r.h-font->height)*.5f;
    r.h = font->height;
    nk_draw_text(cv, r, s, nk_strlen(s), font, nk_rgba(0,0,0,0), ink);
}

static void header_clock(YokiPetPreferences *v, struct nk_context *ctx,
    struct nk_rect r, bool enabled, YokiPetUIPalette p) {
    YokiPetApp *app = v->app;
    YokiPetScheduleEntry *entry = yokipet_schedule_find(&app->schedule, app->work.order_id);
    if (!entry || r.w < 166) return;
    struct nk_command_buffer *cv = nk_window_get_canvas(ctx);
    const struct nk_user_font *font = yokipet_ui_caption_font(ctx);
    char clock[32];
    yokipet_studio_duration(clock,sizeof(clock),yokipet_timer_elapsed(&app->timer,SDL_GetTicks()));
    float clock_w = font->width(font->userdata,font->height,clock,nk_strlen(clock))+4;
    float right = r.x+r.w;
    float clock_x = right-74-clock_w;
    const char *session = yokipet_i18n_get(app->i18n,"pages.preference.schedule.session","Session");
    float session_w = font->width(font->userdata,font->height,session,nk_strlen(session))+8;
    if (clock_x-r.x-session_w < 80) session_w = 0;
    struct nk_rect pause = nk_rect(right-68,r.y+2,30,r.h-4);
    struct nk_rect stop = nk_rect(right-35,r.y+2,30,r.h-4);
    struct nk_rect name = nk_rect(r.x,r.y,clock_x-r.x-session_w-6,r.h);
    bool name_over = over(ctx,name,enabled);
    bool pause_over = over(ctx,pause,enabled);
    bool stop_over = over(ctx,stop,enabled);
    yokipet_ui_paint_panel(ctx,r,16,p.surface,p.border_subtle);
    struct nk_color dot = app->work.save_failed ? p.danger :
        (app->timer.running ? p.pink_hover : p.lavender);
    float mid = r.y+r.h*.5f;
    nk_fill_circle(cv,nk_rect(r.x+10,mid-4,8,8),dot);
    if (name.w > 32) {
        char label[YOKIPET_SCHEDULE_TITLE_CAP+8];
        const char *title = app->work.save_failed ? yokipet_i18n_get(app->i18n,
            "pages.preference.schedule.unsaved","Unsaved") : entry->title;
        struct nk_rect bounds = nk_rect(name.x+25,name.y,name.w-25,name.h);
        struct nk_color ink = app->work.save_failed ? p.danger : (name_over ? p.accent : p.text);
        yokipet_schedule_text_fit(&v->schedule.font,title,18,v->ui.raster_scale,
            bounds.w,label,sizeof(label));
        if (!yokipet_schedule_text_draw(&v->schedule.font,cv,bounds,label,18,
            v->ui.raster_scale,ink,false)) text(cv,bounds,font,label,ink);
    }
    if (session_w>0)
        text(cv,nk_rect(clock_x-session_w,r.y,session_w,r.h),font,session,p.muted);
    text(cv,nk_rect(clock_x,r.y,clock_w,r.h),font,clock,p.violet);
    yokipet_ui_paint_rounded_surface(ctx,nk_rect(pause.x,mid-15,30,30),15,
        pause_over ? p.selection : p.lavender_wash);
    yokipet_ui_paint_rounded_surface(ctx,nk_rect(stop.x,mid-15,30,30),15,
        stop_over ? p.selection : p.hover_pink);
    float x = pause.x+pause.w*.5f;
    if (app->timer.running) {
        nk_fill_rect(cv,nk_rect(x-5,mid-6,3,12),1,p.accent);
        nk_fill_rect(cv,nk_rect(x+2,mid-6,3,12),1,p.accent);
    } else nk_fill_triangle(cv,x-4,mid-7,x+7,mid,x-4,mid+7,p.accent);
    nk_fill_rect(cv,nk_rect(stop.x+9,mid-6,12,12),2,p.danger);
    if (name_over && clicked(ctx,name)) {
        v->page = 0;
        yokipet_schedule_dialog_open_entry(&v->schedule,entry->id);
    } else if (pause_over && clicked(ctx,pause)) {
        yokipet_timer_play_pause(app);
    } else if (stop_over && clicked(ctx,stop)) {
        yokipet_timer_mode_exit(app);
    }
}

bool yokipet_studio_header(YokiPetPreferences *v, struct nk_context *ctx,
    float width, float height, bool dark, bool interactive) {
    YokiPetUIPalette p = yokipet_ui_palette(dark);
    struct nk_command_buffer *cv = nk_window_get_canvas(ctx);
    struct nk_rect saved = cv->clip;
    struct nk_rect surface = nk_rect(0,0,width,height);
    nk_push_scissor(cv,surface);
    if (v->transparent_window) yokipet_ui_paint_rounded_surface(ctx,surface,32,p.background);
    else nk_fill_rect(cv,surface,0,p.background);
    nk_push_scissor(cv,saved);
    struct nk_rect row;
    nk_layout_row_dynamic(ctx,YOKIPET_UI_HEADER_HEIGHT,1);
    if (nk_widget(&row,ctx)==NK_WIDGET_INVALID) return false;
    bool enabled = interactive && !v->schedule.drag.id && !v->schedule.cancel_release;
    float mid = row.y + row.h*.5f;
    float right = row.x + row.w;
    float left = row.x+14;
    if (v->logo_texture) {
        struct nk_image logo = nk_image_id((int)v->logo_texture);
        yokipet_ui_paint_rounded_surface(ctx,nk_rect(left,mid-21,42,42),21,p.surface);
        nk_draw_image(cv,nk_rect(left+2,mid-19,38,38),&logo,nk_rgb(255,255,255));
    }
    const struct nk_user_font *label = yokipet_ui_label_font(ctx);
    const struct nk_user_font *font = label;
    text(cv,nk_rect(left+52,row.y,85,row.h),label,YOKIPET_NAME,p.text);
    float x = left+140;
    const char *names[] = {
        yokipet_i18n_get(v->app->i18n,"pages.preference.schedule.title","Schedule"),
        yokipet_i18n_get(v->app->i18n,"native.alarm.title","Events")};
    float cap = NK_MAX(64.f,(row.w - 420.f)*.5f);
    float w = 0;
    for (int i=0; i<2; ++i) {
        float width_needed = font->width(font->userdata,font->height,names[i],nk_strlen(names[i]));
        w = NK_MAX(w,width_needed+62);
    }
    if (w > cap) font = yokipet_ui_caption_font(ctx);
    struct nk_rect track = nk_rect(x,mid-21,2*NK_MIN(cap,w)+8,42);
    int hovered = -1;
    for (int i=0; i<2; ++i) {
        struct nk_rect hit = yokipet_ui_segment(track,2,(float)i);
        if (over(ctx,hit,enabled)) {
            hovered = i;
            if (clicked(ctx,hit)) v->page = i;
        }
    }
    float position = yokipet_ui_animate_eased(ctx,"studio-tab",(float)v->page,210,YOKIPET_UI_EASE_STANDARD);
    yokipet_ui_segments(ctx,track,p,2,position,hovered);
    for (int i=0; i<2; ++i) {
        struct nk_rect item = yokipet_ui_segment(track,2,(float)i);
        struct nk_color ink = i == v->page ? (p.effects ? p.accent : p.accent_text)
            : (hovered == i ? p.violet : p.text);
        float tw = font->width(font->userdata,font->height,names[i],nk_strlen(names[i]));
        bool icon = tw+32 <= item.w;
        float offset = NK_MAX(3.f,(item.w-tw-(icon ? 26 : 0))*.5f);
        if (icon) {
            yokipet_preferences_icon_draw(v,cv,i ? YOKIPET_UI_ICON_ALARM : YOKIPET_UI_ICON_CALENDAR,
                nk_rect(item.x+offset,mid-10,20,20),ink);
            offset += 26;
        }
        text(cv,nk_rect(item.x+offset,item.y,item.w-offset-2,item.h),font,names[i],ink);
    }
    v->schedule.header_tabs = nk_rect(x,row.y,track.w,row.h);
    x += track.w+8;
    v->schedule.header_clock = nk_rect(0,0,0,0);
    if (v->app->work.order_id) {
        float clock_width = NK_MIN(342.f, right-x-75.f);
        v->schedule.header_clock = nk_rect(right-64-clock_width,mid-20,clock_width,40);
        header_clock(v,ctx,v->schedule.header_clock,enabled,p);
    }
    struct nk_rect close = nk_rect(right-52,mid-18,36,36);
    bool hover = over(ctx,close,enabled);
    struct nk_rect face = yokipet_ui_bounce(ctx,"studio-close",close,hover);
    struct nk_color close_ink = yokipet_ui_button_face(ctx,face,p,BTN_QUIET,hover,1.f);
    yokipet_preferences_icon_draw(v,cv,YOKIPET_UI_ICON_CLOSE,
        nk_rect(close.x+9,mid-9,18,18),close_ink);
    return hover && clicked(ctx,close);
}
