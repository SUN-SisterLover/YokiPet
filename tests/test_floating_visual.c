/* --preview draws only fixture content in the hidden GL back buffer.
   No desktop reads, visible windows, input events or clipboard changes. */
#include "test.h"
#include "floating_views.h"
#include "color_picker.h"
#include "ui_font.h"
#include "yokipet/i18n.h"
#include "yokipet/image.h"
#include <string.h>
#include <math.h>

static bool init_view(YokiPetApp *app, YokiPetUIBackend *ui,
    const char *section, float scale) {
    char path[YOKIPET_PATH_CAP];
    const char *font = yokipet_ui_system_font(path,sizeof(path),true);
    static nk_rune ranges[1024];
    yokipet_i18n_section_glyph_ranges(app->i18n,section,ranges,SDL_arraysize(ranges));
    YokiPetError error = {0};
    bool ready = yokipet_ui_init(ui,app->window,font,NULL,NULL,NULL,NULL,NULL,
        ranges,scale,SDL_max(1.5f,scale),&error);
    CHECK(ready);
    return ready;
}

static void resize_buffer(SDL_Window *window, int w, int h, float scale) {
    CHECK(SDL_GetWindowFlags(window) & SDL_WINDOW_HIDDEN);
    CHECK(SDL_SetWindowSize(window,(int)roundf(w*scale),(int)roundf(h*scale)));
    CHECK(SDL_SyncWindow(window));
}

static void frame(YokiPetUIBackend *ui, const char *file, int swatch_y) {
    int w=0, h=0;
    CHECK(yokipet_ui_frame_valid(ui));
    CHECK(SDL_GetWindowFlags(ui->window) & SDL_WINDOW_HIDDEN);
    CHECK(SDL_GetWindowSizeInPixels(ui->window,&w,&h));
    SDL_Surface *out = SDL_CreateSurface(w,h,SDL_PIXELFORMAT_RGBA32);
    CHECK(out != NULL);
    if (!out) return;
    glReadPixels(0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,out->pixels);
    CHECK(glGetError()==GL_NO_ERROR);
    CHECK(SDL_FlipSurface(out,SDL_FLIP_VERTICAL));
    if (swatch_y) {
        char hex[7];
        SDL_Color c;
        SDL_Point swatch = {35*w/208,swatch_y*w/208};
        CHECK(yokipet_color_sample(out,swatch,&c,hex) && !strcmp(hex,"03A1FE"));
        if (swatch_y==130)
            CHECK(yokipet_color_sample(out,(SDL_Point){w/2,56*w/208},&c,hex) && !strcmp(hex,"03A1FE"));
    }
    CHECK(SDL_SaveBMP(out,file));
    SDL_DestroySurface(out);
}

static void reference(YokiPetApp *app, float scale) {
    YokiPetReference r = {.app=app, .window=app->window, .opacity=75, .zoom=1};
    if (!init_view(app,&r.ui,"reference",scale)) return;
    r.small_font = *yokipet_ui_caption_font(&r.ui.context);
    r.small_font.height = 13;
    resize_buffer(r.window,365,300,scale);
    yokipet_reference_draw_frame(app,&r);
    frame(&r.ui,"reference-empty.bmp",0);
    YokiPetError error = {0};
    r.picture = yokipet_image_texture(YOKIPET_TEST_ASSETS "/windows-icon.png",&r.width,&r.height,&error);
    CHECK(r.picture!=0);
    r.rank = 1;
    r.opacity_open = r.global_target = true;
    resize_buffer(r.window,470,320,scale);
    yokipet_reference_draw_frame(app,&r);
    frame(&r.ui,"reference.bmp",0);
    resize_buffer(r.window,352,210,scale);
    r.pending_picture = r.picture;
    yokipet_reference_draw_frame(app,&r);
    frame(&r.ui,"reference-replace.bmp",0);
    glDeleteTextures(1,&r.picture);
    yokipet_ui_destroy(&r.ui);
}

static void picker(YokiPetApp *app, float scale) {
    YokiPetColorPicker p = {.point={7,3}};
    if (!init_view(app,&p.ui,"picker",scale)) return;
    p.snapshot = SDL_CreateSurface(15,7,SDL_PIXELFORMAT_RGBA32);
    CHECK(p.snapshot!=NULL);
    if (p.snapshot) {
        CHECK(SDL_FillSurfaceRect(p.snapshot,NULL,SDL_MapSurfaceRGB(p.snapshot,168,199,244)));
        CHECK(SDL_WriteSurfacePixel(p.snapshot,7,3,3,161,254,255));
        CHECK(yokipet_color_sample(p.snapshot,p.point,&p.color,p.hex));
        resize_buffer(app->window,208,194,scale);
        yokipet_color_draw_frame(app,&p);
        frame(&p.ui,"picker.bmp",130);
        p.receipt_until = 1;
        resize_buffer(app->window,208,66,scale);
        yokipet_color_draw_frame(app,&p);
        frame(&p.ui,"receipt.bmp",33);
        SDL_DestroySurface(p.snapshot);
    }
    yokipet_ui_destroy(&p.ui);
}

static void reminder(YokiPetApp *app, float scale) {
    YokiPetAlarmPopup c = {.window=app->window,.scale=scale,
        .dark=app->config.app.theme==YOKIPET_THEME_DARK};
    if (!init_view(app,&c.ui,"reference",scale)) return;
    SDL_strlcpy(c.notice.title,yokipet_i18n_get(app->i18n,"native.alarm.orders","Unfinished orders"),
        sizeof(c.notice.title));
    c.notice.order_count = 4;
    SDL_strlcpy(c.notice.text,"999",sizeof(c.notice.text));
    SDL_strlcpy(c.notice.deadline,"2026-11-29",sizeof(c.notice.deadline));
    yokipet_reminder_draw_frame(&c);
    frame(&c.ui,"reminder.bmp",0);
    CHECK(c.width<=232 && c.width>=156);
    CHECK(yokipet_reminder_close_hit(&c,(c.width-20)*scale,21*scale));
    CHECK(!yokipet_reminder_close_hit(&c,(c.width-23)*scale,46*scale));
    CHECK(!yokipet_reminder_close_hit(&c,22*scale,19*scale));
    c.notice.order_count = 12;
    c.close_hover = true;
    SDL_strlcpy(c.notice.text,"星轨 · 双人海报",sizeof(c.notice.text));
    yokipet_reminder_draw_frame(&c);
    frame(&c.ui,"reminder-hover.bmp",0);
    c.close_hover = false;
    c.notice.order_count = 123;
    SDL_strlcpy(c.notice.text,"冬日星轨 · 双人海报与特典插画定稿",sizeof(c.notice.text));
    yokipet_reminder_draw_frame(&c);
    frame(&c.ui,"reminder-long.bmp",0);
    c.notice = (YokiPetReminder){.kind=YOKIPET_REMINDER_ALARM,
        .title="2026-12-21 16:30",.text="给委托人发草稿"};
    yokipet_reminder_draw_frame(&c);
    frame(&c.ui,"reminder-event.bmp",0);
    SDL_strlcpy(c.notice.text,"시안 보내기",sizeof(c.notice.text));
    yokipet_reminder_draw_frame(&c);
    CHECK(c.korean.prefer_korean && c.korean.ready);
    frame(&c.ui,"reminder-hangul.bmp",0);
    c.notice = (YokiPetReminder){.kind=YOKIPET_REMINDER_TIMER,.title="倒计时",.text="时间到啦！"};
    yokipet_reminder_draw_frame(&c);
    frame(&c.ui,"reminder-timer.bmp",0);
    c.notice.kind = YOKIPET_REMINDER_HOTKEYS;
    CHECK(!yokipet_reminder_close_hit(&c,(c.width-20)*scale,21*scale));
    c.notice.stamp = 1;
    SDL_strlcpy(c.notice.text,"全局快捷键已开启",sizeof(c.notice.text));
    yokipet_reminder_draw_frame(&c);
    frame(&c.ui,"hotkeys.bmp",0);
    yokipet_schedule_font_reset(&c.font);
    yokipet_schedule_font_reset(&c.korean);
    yokipet_ui_destroy(&c.ui);
}

void test_floating_visual(YokiPetApp *app) {
    float scale;
    yokipet_ui_query_window_scale(app->window,&scale,NULL);
    reference(app,scale);
    picker(app,scale);
    reminder(app,scale);
}
