#include "../runtime/alarms.h"
#include "preferences_state.h"
#include "ui_font.h"
#include "floating_views.h"
#include "ui_paint.h"
#include "ui_catime.h"
#include <SDL3/SDL_opengl.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define CARD_MAX_WIDTH 232
#define CARD_MIN_WIDTH 156
#define CARD_INSET 17
#define CLOSE_AREA 30
#define TITLE_SIZE 16
#define MESSAGE_SIZE 19
#define DATE_SIZE 15

/* Native dragging can move the window while SDL's normal event loop is blocked. */
static bool SDLCALL follow_pet_move(void *userdata, SDL_Event *event) {
    if (event->type == SDL_EVENT_WINDOW_MOVED && SDL_IsMainThread()) {
        YokiPetApp *app = userdata;
        if (event->window.windowID == SDL_GetWindowID(app->window))
            yokipet_reminder_follow(app);
    }
    return true;
}

void yokipet_reminder_close(YokiPetApp *app) {
    YokiPetAlarmPopup *c = app->alarm_popup;
    if (!c) return;
    if (c->watching_motion) SDL_RemoveEventWatch(follow_pet_move, app);
    if (c->gl) {
        SDL_GL_MakeCurrent(c->window, c->gl);
        yokipet_schedule_font_reset(&c->font);
        yokipet_schedule_font_reset(&c->korean);
        if (c->ready) yokipet_ui_destroy(&c->ui);
        SDL_GL_DestroyContext(c->gl);
    }
    if (c->window) SDL_DestroyWindow(c->window);
    free(c);
    app->alarm_popup = NULL;
    SDL_GL_MakeCurrent(app->window, app->gl_context);
}

void yokipet_reminder_follow(YokiPetApp *app) {
    YokiPetAlarmPopup *c = app->alarm_popup;
    if (!c || !c->window) return;
    SDL_Rect area;
    if (!SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(app->window), &area)) return;
    int x, y, w, h, cw, ch, current_x, current_y;
    SDL_GetWindowPosition(app->window, &x, &y);
    SDL_GetWindowSize(app->window, &w, &h);
    SDL_GetWindowSize(c->window, &cw, &ch);
    int right = x + w + (int)(4*c->scale);
    int left = x - cw - (int)(4*c->scale);
    int target_x = right + cw <= area.x + area.w ? right : left;
    target_x = SDL_max(area.x, SDL_min(target_x, area.x + area.w - cw));
    int target_y = SDL_max(area.y, SDL_min(y + (h-ch)/2, area.y + area.h - ch));
    SDL_GetWindowPosition(c->window, &current_x, &current_y);
    if (target_x != current_x || target_y != current_y)
        SDL_SetWindowPosition(c->window, target_x, target_y);
}

static bool create_card(YokiPetApp *app) {
    YokiPetAlarmPopup *c = calloc(1, sizeof(*c));
    if (!c) return false;
    app->alarm_popup = c;
    c->scale = yokipet_ui_display_layout_scale(SDL_GetDisplayForWindow(app->window));
    SDL_WindowFlags flags = SDL_WINDOW_OPENGL | SDL_WINDOW_BORDERLESS | SDL_WINDOW_UTILITY |
        SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_NOT_FOCUSABLE | SDL_WINDOW_ALWAYS_ON_TOP | SDL_WINDOW_HIDDEN;
    c->window = SDL_CreateWindow("YokiPet Reminder", (int)(CARD_MIN_WIDTH*c->scale),
        (int)(60*c->scale), flags | SDL_WINDOW_TRANSPARENT);
    if (!c->window) c->window = SDL_CreateWindow("YokiPet Reminder", (int)(CARD_MIN_WIDTH*c->scale),
        (int)(60*c->scale), flags);
    if (!c->window) return false;
    c->gl = SDL_GL_CreateContext(c->window);
    if (!c->gl) return false;
    SDL_GL_SetSwapInterval(0);
    char path[YOKIPET_PATH_CAP];
    const char *font = yokipet_ui_system_font(path,sizeof(path),true);
    static const nk_rune ascii[] = {32,126,0};
    YokiPetError error = {0};
    float raster;
    yokipet_ui_query_window_scale(c->window,NULL,&raster);
    c->ready = yokipet_ui_init(&c->ui,c->window,font,NULL,NULL,NULL,NULL,NULL,
        ascii,c->scale,raster,&error);
    if (c->ready) c->watching_motion = SDL_AddEventWatch(follow_pet_move, app);
    return c->ready;
}

/* The order name and the translated heading can use different scripts. */
static YokiPetScheduleFont *font_for(YokiPetAlarmPopup *c, const char *text) {
    int len = (int)strlen(text);
    for (int i = 0; i < len; ) {
        nk_rune cp;
        int n = nk_utf_decode(text+i,&cp,len-i);
        if (n <= 0) break;
        if ((cp >= 0xac00 && cp <= 0xd7ff) || (cp >= 0x3130 && cp <= 0x318f) ||
            (cp >= 0x1100 && cp <= 0x11ff)) {
            c->korean.prefer_korean = true;
            return &c->korean;
        }
        i += n;
    }
    return &c->font;
}

/* Split only at Unicode character boundaries. Grow the bubble for longer notes. */
static int wrap(YokiPetAlarmPopup *c, YokiPetScheduleFont *font,
        char lines[][YOKIPET_ALARM_TEXT+64], int cap, float text_width) {
    const char *s = c->notice.text;
    int row = 0, used = 0;
    float width = 0;
    while (*s && row < cap) {
        nk_rune rune;
        int n = nk_utf_decode(s,&rune,(int)strlen(s));
        if (n <= 0 || n > 4) break;
        char glyph[5] = {0};
        memcpy(glyph,s,(size_t)n);
        float advance = yokipet_schedule_text_width(font,glyph,MESSAGE_SIZE,c->ui.raster_scale);
        if (used && width + advance > text_width) {
            if (++row == cap) break;
            used = 0;
            width = 0;
        }
        memcpy(lines[row]+used,s,(size_t)n);
        used += n; width += advance; s += n;
    }
    return SDL_min(row+1,cap);
}

static void calendar(struct nk_command_buffer *cv, float x, float y, struct nk_color ink) {
    nk_stroke_rect(cv,nk_rect(x,y+2,13,11),3,1.3f,ink);
    nk_stroke_line(cv,x,y+6,x+13,y+6,1.2f,ink);
    nk_stroke_line(cv,x+3,y,x+3,y+4,1.4f,ink);
    nk_stroke_line(cv,x+10,y,x+10,y+4,1.4f,ink);
    nk_fill_circle(cv,nk_rect(x+3,y+8,2,2),ink);
    nk_fill_circle(cv,nk_rect(x+6,y+8,2,2),ink);
}

/* Keep the hit area generous even though the close glyph is small. */
bool yokipet_reminder_close_hit(const YokiPetAlarmPopup *c, float x, float y) {
    return c->notice.kind != YOKIPET_REMINDER_HOTKEYS &&
        x >= (c->width-CLOSE_AREA-5)*c->scale && x <= c->width*c->scale &&
        y >= 0 && y <= (CLOSE_AREA+5)*c->scale;
}

static void close_button(YokiPetAlarmPopup *c, struct nk_command_buffer *cv, YokiPetUIPalette p) {
    float x = c->width-20, y = 21;
    struct nk_color ink = c->close_hover ? p.accent : p.muted;
    if (c->close_hover)
        yokipet_ui_paint_rounded_surface(&c->ui.context,nk_rect(x-11,y-11,22,22),11,p.selection);
    nk_stroke_line(cv,x-4,y-4,x+4,y+4,1.5f,ink);
    nk_stroke_line(cv,x+4,y-4,x-4,y+4,1.5f,ink);
}

static float measure(YokiPetAlarmPopup *c, const char *s, float size) {
    return ceilf(yokipet_schedule_text_width(font_for(c,s),s,size,c->ui.raster_scale));
}

void yokipet_reminder_draw_frame(YokiPetAlarmPopup *c) {
    yokipet_ui_paint_begin_frame(&c->ui);
    const YokiPetReminder *n = &c->notice;
    bool hint = n->kind == YOKIPET_REMINDER_HOTKEYS;
    bool order = n->kind == YOKIPET_REMINDER_ORDER;
    float raster = c->ui.raster_scale;
    char count[16];
    SDL_snprintf(count,sizeof(count),"%d",n->order_count);
    float badge = order && n->order_count ? fmaxf(22,measure(c,count,15)+13) : 0;
    float badge_slot = badge ? badge+7 : 0;
    float date = order && n->deadline[0] ? measure(c,n->deadline,DATE_SIZE)+19 : 0;
    float offset = order || hint ? 0.f : 14.f;
    float title_width = offset+measure(c,n->title,TITLE_SIZE);
    float message_width = measure(c,n->text,MESSAGE_SIZE);
    float body_width = message_width + (date ? date+14 : 0);
    bool separate_date = date && body_width+2*CARD_INSET > CARD_MAX_WIDTH;
    if (separate_date) body_width = SDL_max(message_width,date);
    c->width = SDL_clamp(SDL_max(title_width+badge_slot+CLOSE_AREA,body_width)+2*CARD_INSET,
        date ? 174.f : CARD_MIN_WIDTH,CARD_MAX_WIDTH);
    if (hint) c->width = SDL_clamp(ceilf(measure(c,n->text,18)+46),108.f,320.f);
    float text_width = c->width - 2*CARD_INSET;
    YokiPetScheduleFont *heading = font_for(c,n->title);
    YokiPetScheduleFont *body = font_for(c,n->text);
    char title[sizeof(n->title)];
    yokipet_schedule_text_fit(heading,n->title,TITLE_SIZE,raster,
        text_width-offset-CLOSE_AREA-badge_slot,title,sizeof(title));
    char lines[20][YOKIPET_ALARM_TEXT+64] = {{0}};
    int rows = hint ? 0 : wrap(c,body,lines,SDL_arraysize(lines),text_width);
    float height = hint ? 38.f : 47.f+23*rows+(separate_date ? 21.f : 0.f);
    int wanted_w = (int)ceilf(c->width*c->scale), wanted_h = (int)ceilf(height*c->scale);
    int width, old_h;
    SDL_GetWindowSize(c->window,&width,&old_h);
    if (width != wanted_w || old_h != wanted_h)
        SDL_SetWindowSize(c->window,wanted_w,wanted_h);
    struct nk_context *ctx = &c->ui.context;
    ctx->style.window.fixed_background = nk_style_item_color(nk_rgba(0,0,0,0));
    ctx->style.window.padding = nk_vec2(0,0);
    ctx->style.window.border = ctx->style.window.rounding = 0;
    YokiPetUIPalette p = yokipet_ui_palette(c->dark);
    if (nk_begin(ctx,"reminder-card",nk_rect(0,0,c->width,height),NK_WINDOW_NO_SCROLLBAR)) {
        struct nk_command_buffer *cv = nk_window_get_canvas(ctx);
        if (hint) {
            struct nk_color dot = n->stamp ? p.lavender : p.muted;
            yokipet_ui_paint_pill(ctx,nk_rect(2,2,c->width-4,height-4),p.lavender_wash,p.surface);
            nk_fill_circle(cv,nk_rect(14,15,8,8),dot);
            yokipet_schedule_text_draw(body,cv,nk_rect(32,7,c->width-46,24),
                n->text,18,raster,p.text,false);
        } else {
            struct nk_color ink = order ? p.accent : p.violet;
            struct nk_color tint = order ? p.selection : p.lavender_wash;
            struct nk_rect card = nk_rect(3,3,c->width-6,height-6);
            if (p.effects) yokipet_ui_paint_shadow(ctx,card,16,0,1,3,0,nk_rgba(42,29,46,54));
            yokipet_ui_paint_panel(ctx,card,16,p.surface,order ? p.border : p.border_subtle);
            if (!order)
                yokipet_ui_paint_rounded_surface(ctx,nk_rect(CARD_INSET,17,8,8),4,p.lavender);
            yokipet_schedule_text_draw(heading,cv,
                nk_rect(CARD_INSET+offset,10,text_width-offset-CLOSE_AREA-badge_slot,22),
                title,TITLE_SIZE,raster,ink,false);
            if (badge) {
                struct nk_rect box = nk_rect(CARD_INSET+measure(c,title,TITLE_SIZE)+7,11,badge,20);
                yokipet_ui_paint_pill(ctx,box,tint,tint);
                yokipet_schedule_text_draw(&c->font,cv,box,count,15,raster,ink,true);
            }
            for (int i = 0; i < rows; ++i)
                yokipet_schedule_text_draw(body,cv,nk_rect(CARD_INSET,34+23.f*i,text_width,23),
                    lines[i],MESSAGE_SIZE,raster,p.text,false);
            if (date) {
                float x = separate_date ? CARD_INSET : c->width-CARD_INSET-date;
                float y = separate_date ? 34+23.f*rows : 35;
                calendar(cv,x,y+4,p.muted);
                yokipet_schedule_text_draw(&c->font,cv,nk_rect(x+19,y,date-19,22),
                    n->deadline,DATE_SIZE,raster,p.muted,false);
            }
            close_button(c,cv,p);
        }
    }
    nk_end(ctx);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0,0,0,0);
    glClear(GL_COLOR_BUFFER_BIT);
    yokipet_ui_render(&c->ui);
}

static void paint(YokiPetApp *app) {
    YokiPetAlarmPopup *c = app->alarm_popup;
    if (!SDL_GL_MakeCurrent(c->window,c->gl)) return;
    yokipet_reminder_draw_frame(c);
    SDL_GL_SwapWindow(c->window);
    SDL_GL_MakeCurrent(app->window,app->gl_context);
    c->painted = true;
}

void yokipet_reminder_show(YokiPetApp *app, const YokiPetReminder *notice) {
    if (!app->alarm_popup && !create_card(app)) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,"Reminder window failed: %s",SDL_GetError());
        yokipet_reminder_close(app);
        app->alarm_check_ms = SDL_GetTicks()+2000;
        return;
    }
    YokiPetAlarmPopup *c = app->alarm_popup;
    bool dark = app->config.app.theme == YOKIPET_THEME_DARK ||
        (app->config.app.theme == YOKIPET_THEME_AUTO && SDL_GetSystemTheme() == SDL_SYSTEM_THEME_DARK);
    if (c->painted && c->dark == dark && c->notice.kind == notice->kind &&
        c->notice.stamp == notice->stamp && c->notice.order_count == notice->order_count &&
        strcmp(c->notice.deadline,notice->deadline)==0 && strcmp(c->notice.text,notice->text)==0 &&
        strcmp(c->notice.title,notice->title)==0) return;
    bool hint = notice->kind == YOKIPET_REMINDER_HOTKEYS;
    if (hint != (c->notice.kind == YOKIPET_REMINDER_HOTKEYS) &&
        !yokipet_platform_reference_passthrough(c->window, hint)) {
        /* Do not let a transient hint block the canvas or lock the next reminder. */
        yokipet_reminder_close(app);
        app->hotkey_hint_until_ms = 0;
        return;
    }
    c->notice = *notice;
    c->close_hover = false;
    c->dark = dark;
    paint(app);
    yokipet_reminder_follow(app);
    if (SDL_GetWindowFlags(c->window) & SDL_WINDOW_HIDDEN) SDL_ShowWindow(c->window);
}

bool yokipet_reminder_event(YokiPetApp *app,const SDL_Event *event) {
    YokiPetAlarmPopup *c = app->alarm_popup;
    if (!c || SDL_GetWindowFromEvent(event) != c->window) return false;
    if (event->type == SDL_EVENT_WINDOW_EXPOSED) paint(app);
    if (c->notice.kind == YOKIPET_REMINDER_HOTKEYS) return true;
    if (event->type == SDL_EVENT_MOUSE_MOTION || event->type == SDL_EVENT_WINDOW_MOUSE_LEAVE) {
        bool hover = event->type == SDL_EVENT_MOUSE_MOTION &&
            yokipet_reminder_close_hit(c,event->motion.x,event->motion.y);
        if (c->close_hover != hover) {
            c->close_hover = hover;
            paint(app);
        }
        return true;
    }
    bool click = event->type == SDL_EVENT_MOUSE_BUTTON_UP && event->button.button == SDL_BUTTON_LEFT;
    if (click || event->type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
        bool open = click && !yokipet_reminder_close_hit(c,event->button.x,event->button.y);
        int tab = c->notice.kind;
        if (yokipet_reminder_dismiss(app,&c->notice)) yokipet_reminder_close(app);
        if (open && tab == YOKIPET_REMINDER_TIMER) yokipet_platform_raise_window(app->window);
        else if (open && app->studio) {
            app->studio->alarm_tab = tab;
            yokipet_preferences_show_page(app->studio,1);
        }
    }
    return true;
}
