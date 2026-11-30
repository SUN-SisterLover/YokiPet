#include "../runtime/alarms.h"
#include "preferences_state.h"
#include "ui_font.h"
#include <SDL3/SDL_opengl.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define CARD_MAX_WIDTH 224
#define CARD_MIN_WIDTH 108
#define CARD_INSET 14
#define CLOSE_AREA 30
#define TITLE_SIZE 14
#define MESSAGE_SIZE 18

typedef struct YokiPetAlarmPopup {
    SDL_Window *window;
    SDL_GLContext gl;
    YokiPetUIBackend ui;
    YokiPetScheduleFont font;
    YokiPetReminder notice;
    bool ready, painted, dark, watching_motion;
    float scale, width;
} YokiPetAlarmPopup;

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

/* Split only at Unicode character boundaries. Grow the bubble for longer notes. */
static int wrap(YokiPetAlarmPopup *c, char lines[][YOKIPET_ALARM_TEXT+64], int cap, float text_width) {
    const char *s = c->notice.text;
    int row = 0, used = 0;
    float width = 0;
    while (*s && row < cap) {
        nk_rune rune;
        int n = nk_utf_decode(s,&rune,(int)strlen(s));
        if (n <= 0 || n > 4) break;
        char glyph[5] = {0};
        memcpy(glyph,s,(size_t)n);
        float advance = yokipet_schedule_text_width(&c->font,glyph,MESSAGE_SIZE,c->ui.raster_scale);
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

static void paint(YokiPetApp *app) {
    YokiPetAlarmPopup *c = app->alarm_popup;
    if (!SDL_GL_MakeCurrent(c->window,c->gl)) return;
    float raster = c->ui.raster_scale;
    float title_width = yokipet_schedule_text_width(&c->font, c->notice.title, TITLE_SIZE, raster);
    float message_width = yokipet_schedule_text_width(&c->font, c->notice.text, MESSAGE_SIZE, raster);
    c->width = SDL_clamp(ceilf(SDL_max(title_width + CLOSE_AREA, message_width) + 2 * CARD_INSET),
        CARD_MIN_WIDTH, CARD_MAX_WIDTH);
    float text_width = c->width - 2 * CARD_INSET;
    char title[sizeof(c->notice.title)];
    yokipet_schedule_text_fit(&c->font, c->notice.title, TITLE_SIZE, raster,
        text_width - CLOSE_AREA, title, sizeof(title));
    char lines[20][YOKIPET_ALARM_TEXT+64] = {{0}};
    int rows = wrap(c, lines, SDL_arraysize(lines), text_width);
    float height = 38.0f + 22.0f * rows;
    int wanted_w = (int)ceilf(c->width * c->scale);
    int wanted_h = (int)ceilf(height * c->scale);
    int width, old_h;
    SDL_GetWindowSize(c->window, &width, &old_h);
    if (width != wanted_w || old_h != wanted_h)
        SDL_SetWindowSize(c->window, wanted_w, wanted_h);
    struct nk_context *ctx = &c->ui.context;
    struct nk_color clear = nk_rgba(0,0,0,0);
    ctx->style.window.fixed_background = nk_style_item_color(clear);
    ctx->style.window.padding = nk_vec2(0,0);
    struct nk_color base = c->dark ? nk_rgb(63,47,62) : nk_rgb(255,242,235);
    struct nk_color text = c->dark ? nk_rgb(255,240,235) : nk_rgb(84,54,63);
    struct nk_color accent = c->dark ? nk_rgb(255,191,170) : nk_rgb(160,83,94);
    if (nk_begin(ctx, "reminder-card", nk_rect(0, 0, c->width, height), NK_WINDOW_NO_SCROLLBAR)) {
        struct nk_command_buffer *cv = nk_window_get_canvas(ctx);
        struct nk_rect card = nk_rect(2, 2, c->width - 4, height - 4);
        nk_fill_rect(cv, card, 12, base);
        nk_stroke_rect(cv, card, 12, 1, c->dark ? nk_rgb(116, 85, 103) : nk_rgb(234, 190, 185));
        yokipet_schedule_text_draw(&c->font, cv,
            nk_rect(CARD_INSET, 7, text_width - CLOSE_AREA, 18), title, TITLE_SIZE, raster, accent, false);
        for (int i = 0; i < rows; ++i)
            yokipet_schedule_text_draw(&c->font, cv,
                nk_rect(CARD_INSET, 27 + 22.0f * i, text_width, 22), lines[i], MESSAGE_SIZE, raster, text, false);
        float x = c->width - CLOSE_AREA * 0.5f - 2;
        nk_stroke_line(cv, x - 3.5f, 13, x + 3.5f, 20, 1.5f, accent);
        nk_stroke_line(cv, x + 3.5f, 13, x - 3.5f, 20, 1.5f, accent);
    }
    nk_end(ctx);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0,0,0,0);
    glClear(GL_COLOR_BUFFER_BIT);
    yokipet_ui_render(&c->ui);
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
        c->notice.stamp == notice->stamp && strcmp(c->notice.text,notice->text)==0 &&
        strcmp(c->notice.title,notice->title)==0) return;
    c->notice = *notice;
    c->dark = dark;
    paint(app);
    yokipet_reminder_follow(app);
    if (SDL_GetWindowFlags(c->window) & SDL_WINDOW_HIDDEN) SDL_ShowWindow(c->window);
}

bool yokipet_reminder_event(YokiPetApp *app,const SDL_Event *event) {
    YokiPetAlarmPopup *c = app->alarm_popup;
    if (!c || SDL_GetWindowFromEvent(event) != c->window) return false;
    if (event->type == SDL_EVENT_WINDOW_EXPOSED) paint(app);
    bool click = event->type == SDL_EVENT_MOUSE_BUTTON_UP && event->button.button == SDL_BUTTON_LEFT;
    if (click || event->type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
        bool open = click && !(event->button.x / c->scale >= c->width - CLOSE_AREA &&
            event->button.y / c->scale <= CLOSE_AREA);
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
