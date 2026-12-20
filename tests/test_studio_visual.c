/* Optional --preview. Render into our own hidden, unfocusable GL back buffer.
   No visible windows, desktop capture, event processing or cursor handling. */
#include "test.h"
#include "preferences_state.h"
#include "preferences_internal.h"
#include "radial_menu.h"
#include "timer_mode.h"
#include "ui_catime.h"
#include "ui_paint.h"
#include "ui_paint_cache.h"
#include <time.h>
#include "ui_animation.h"
#include "yokipet/i18n.h"
#include <SDL3/SDL_opengl.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static void order(YokiPetApp *app, const char *name, int day, int days,
    int color, int state, int minutes) {
    int first = yokipet_schedule_days_from_civil(2026,12,day ? day : 1);
    YokiPetScheduleDraft draft = {
        .title=name, .start_day=first, .end_day=first+days-1,
        .unscheduled=!day, .color=color, .progress=state, .price=1600,
        .details="交付分层源文件和透明底成图，草稿确认后再上色。",
        .usage=color%2, .source=color%3, .category=(color+1)%3};
    CHECK(yokipet_schedule_add(&app->schedule,&draft));
    app->schedule.entries[app->schedule.count-1].worked_ms = minutes*60000ULL;
}

static void save_frame(const char *file, SDL_Window *window) {
    int width = 0, height = 0;
    CHECK(SDL_GetWindowSizeInPixels(window,&width,&height));
    SDL_Surface *out = SDL_CreateSurface(width,height,SDL_PIXELFORMAT_RGBA32);
    CHECK(out != NULL);
    if (out) {
        glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,out->pixels);
        CHECK(glGetError()==GL_NO_ERROR);
        CHECK(SDL_FlipSurface(out,SDL_FLIP_VERTICAL));
        CHECK(SDL_SaveBMP(out,file));
        SDL_DestroySurface(out);
    }
}

static void preview(YokiPetApp *app, const char *file, int w, int h, bool dark) {
    YokiPetPreferences *v = app->studio;
    CHECK(SDL_GetWindowFlags(v->window) & SDL_WINDOW_HIDDEN);
    float scale = v->ui.layout_scale;
    CHECK(SDL_SetWindowSize(v->window,(int)roundf(w*scale),(int)roundf(h*scale)));
    CHECK(SDL_SyncWindow(v->window));
    CHECK(SDL_GL_MakeCurrent(v->window,v->gl_context));
    app->config.app.theme = dark ? YOKIPET_THEME_DARK : YOKIPET_THEME_LIGHT;
    yokipet_ui_apply_theme(&v->ui.context,dark);
    v->schedule.opened_ns = v->page_transition_ns = 0;
    v->page_seen = false;
    yokipet_ui_animations_reset(&v->ui.context);
    yokipet_ui_paint_begin_frame(&v->ui);
    v->ui.frame_building = true;
    CHECK(!yokipet_preferences_draw_frame(v,(float)w,(float)h,dark));
    v->ui.frame_building = false;
    glDisable(GL_SCISSOR_TEST);
    glClearColor(1,1,1,1);
    glClear(GL_COLOR_BUFFER_BIT);
    yokipet_ui_render(&v->ui);
    CHECK(yokipet_ui_frame_valid(&v->ui));
    size_t count = 0;
    size_t bytes = yokipet_ui_paint_cache_usage(&v->ui,&count);
    CHECK(count > 0 && bytes > 0 && bytes <= (32u << 20));
    if (SDL_getenv("YOKIPET_TEST_PAINT_STATS"))
        SDL_Log("%s  %zu masks  %zu bytes",file,count,bytes);
    save_frame(file,v->window);
}

/* Draw the bundled pet and the actual ten tools into the fixture buffer.
   Never present the desktop overlay or ask the OS to capture input. */
static void preview_wheel(YokiPetApp *app) {
    YokiPetRadialMenu *menu = app->radial;
    if (!menu || !menu->ready) return;
    SDL_Window *target = menu->overlay ? menu->overlay : app->window;
    SDL_GLContext context = menu->overlay ? menu->overlay_context : app->gl_context;
    CHECK(SDL_GetWindowFlags(target)&SDL_WINDOW_HIDDEN);
    CHECK(SDL_GL_MakeCurrent(target,context));
    YokiPetError error = {0};
    YokiPetPet *pet = yokipet_pet_create(&error);
    CHECK(pet);
    if (!pet) {
        SDL_GL_MakeCurrent(app->window, app->gl_context);
        return;
    }
    CHECK(yokipet_pet_load(pet,YOKIPET_TEST_ASSETS "/models/standard/pet.png",&error)==YOKIPET_OK);
    int side = (int)YOKIPET_RADIAL_BASE_SIZE;
    int box = YOKIPET_PET_BASE_SIZE, margin = (side-box)/2;
    CHECK(SDL_SetWindowSize(target,side,side));
    CHECK(SDL_SyncWindow(target));
    glDisable(GL_SCISSOR_TEST);
    glClearColor(.97f,.94f,1,1);
    glClear(GL_COLOR_BUFFER_BIT);
    glViewport(margin,margin,box,box);
    const YokiPetTimerBar hidden = {0};
    const YokiPetModelAdjustment fit = {.scale_percent=74.0f};
    yokipet_pet_draw(pet,box,box,false,&fit,0,&hidden,false);
    glViewport(0,0,side,side);
    SDL_Window *overlay = menu->overlay, *main_window = app->window;
    app->window = target;
    menu->overlay = NULL;
    menu->center_x = menu->center_y = side*.5f;
    menu->radius = side*YOKIPET_RADIAL_RADIUS_FACTOR;
    menu->open = true;
    menu->open_ns = 0;
    yokipet_radial_menu_draw(app,side,side);
    menu->open = false;
    menu->overlay = overlay;
    app->window = main_window;
    save_frame("wheel.bmp",target);
    yokipet_pet_destroy(pet);
    CHECK(SDL_GL_MakeCurrent(app->window,app->gl_context));
}

static void pet_clock(YokiPetApp *app) {
    YokiPetError error = {0};
    YokiPetPet *pet = yokipet_pet_create(&error);
    CHECK(pet != NULL);
    if (!pet) return;
    CHECK(yokipet_pet_load(pet,YOKIPET_TEST_ASSETS "/models/standard/pet.png",&error)==YOKIPET_OK);
    CHECK(SDL_SetWindowSize(app->window,360,360));
    CHECK(SDL_SyncWindow(app->window));
    glViewport(0,0,360,360);
    const char *clock_files[] = {"working.bmp","paused.bmp","clock-dark.bmp","clock-edit.bmp"};
    for (int i=0; i<4; ++i) {
        app->config.app.theme = i==2 ? YOKIPET_THEME_DARK : YOKIPET_THEME_LIGHT;
        yokipet_timer_mode_update(app);
        CHECK(app->timer_bar.dark == (i==2));
        YokiPetTimerBar bar = app->timer_bar;
        if (i==3) { bar.linked = false; bar.selected = 1; }
        glDisable(GL_SCISSOR_TEST);
        if (bar.dark) glClearColor(.14f,.12f,.16f,1);
        else glClearColor(1,.969f,.929f,1);
        glClear(GL_COLOR_BUFFER_BIT);
        yokipet_pet_draw(pet,360,360,false,NULL,0,&bar,i==0 || i==2);
        CHECK(!pet->timer_shader_failed && pet->timer_program && pet->timer_linked_uniform >= 0 && pet->timer_dark_uniform >= 0);
        CHECK(pet->timer_bounds.w>0 && pet->timer_bounds.h>0);
        save_frame(clock_files[i],app->window);
    }
    yokipet_pet_destroy(pet);
}

int test_studio_visual(void) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr,"%s\n",SDL_GetError());
        return 3;
    }
    YokiPetApp *app = calloc(1,sizeof(*app));
    if (!app) return 4;
    YokiPetError error = {0};
    YokiPetLanguage language = YOKIPET_LANG_ZH_CN;
    const char *code = SDL_getenv("YOKIPET_TEST_LANGUAGE");
    for (int i=0; code && i<YOKIPET_LANG_COUNT; ++i)
        if (!strcmp(code,yokipet_language_name((YokiPetLanguage)i))) language = (YokiPetLanguage)i;
    yokipet_config_defaults(&app->config);
    app->config.app.language = language;
    app->i18n = yokipet_i18n_create(YOKIPET_TEST_ASSETS "/locales",language,&error);
    if (!app->i18n) return 5;
    SDL_strlcpy(app->asset_root,YOKIPET_TEST_ASSETS,sizeof(app->asset_root));
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE,8);
    app->window = SDL_CreateWindow("Test",900,680,
        SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN | SDL_WINDOW_NOT_FOCUSABLE);
    if (!app->window || !(SDL_GetWindowFlags(app->window) & SDL_WINDOW_HIDDEN)) return 2;
    if (app->window) app->gl_context = SDL_GL_CreateContext(app->window);
    if (!app->gl_context) {
        fprintf(stderr,"Offscreen GL: %s\n",SDL_GetError());
        return 6;
    }
    yokipet_schedule_init(&app->schedule);
    order(app,"山海志 · 封面插画",1,4,3,2,345);
    order(app,"阿禾 · 冬日头像",6,3,6,2,196);
    order(app,"设定集 / 角色立绘",9,5,1,1,675);
    order(app,"星轨 · 双人海报",15,7,1,1,136);
    order(app,"橘子汽水 · 表情包",17,3,5,0,0);
    order(app,"杂志内页插图",23,3,2,0,0);
    order(app,"月色 · 新年贺图",28,4,3,0,0);
    order(app,"森林茶会 · 邀请函",0,2,6,0,0);
    order(app,"小岛日记 · 扉页",0,4,3,1,48);
    order(app,"蓝调 · 角色设计",0,1,1,0,0);
    app->studio = yokipet_preferences_create_studio(app);
    if (!app->studio) return 7;
    app->studio->window = app->window;
    app->studio->gl_context = app->gl_context;
    float layout, raster;
    yokipet_ui_query_window_scale(app->window,&layout,&raster);
    if (!yokipet_preferences_init_renderer(app->studio,layout,raster)) {
        fprintf(stderr,"Studio: %s\n",SDL_GetError());
        return 7;
    }
    yokipet_preferences_assets_load(app->studio);
    YokiPetSchedulePage *page = &app->studio->schedule;
    page->year=2026;
    page->month=12;
    yokipet_timer_bind_order(app,app->schedule.entries[3].id);
    app->timer.accumulated_ms = 5234000;
    pet_clock(app);
    preview(app,"studio.bmp",900,680,false);
    preview(app,"studio-dark.bmp",900,680,true);
    yokipet_schedule_dialog_open_entry(page,app->work.order_id);
    preview(app,"order.bmp",900,680,false);
    yokipet_schedule_dialog_open(page);
    preview(app,"pending-dark.bmp",900,680,true);
    yokipet_schedule_dialog_clear(page);
    app->studio->page = 1;
    preview(app,"events.bmp",900,680,false);
    preview(app,"events-wide.bmp",1440,760,false);
    app->studio->alarm_tab = 1;
    preview(app,"event-empty.bmp",900,680,false);
    int64_t now = (int64_t)time(NULL);
    CHECK(yokipet_alarm_add(&app->alarms,now + 1800,"确认草稿"));
    CHECK(yokipet_alarm_add(&app->alarms,now + 86400*3,"交付源文件"));
    preview(app,"event-list.bmp",900,680,false);
    app->studio->event_form_open = true;
    SDL_strlcpy(app->studio->alarm_date,"2026-12-24",sizeof(app->studio->alarm_date));
    SDL_strlcpy(app->studio->alarm_clock,"17:30",sizeof(app->studio->alarm_clock));
    /* Synthetic Nuklear input only. The fixture never generates system input. */
    struct nk_context *ctx = &app->studio->ui.context;
    nk_input_begin(ctx);
    nk_input_key(ctx,NK_KEY_TAB,nk_true);
    nk_input_end(ctx);
    preview(app,"event-edit.bmp",900,680,false);
    nk_input_begin(ctx);
    nk_input_key(ctx,NK_KEY_TAB,nk_false);
    nk_input_end(ctx);
    app->studio->alarm_tab = 0;
    app->studio->event_form_open = false;
    app->studio->page = 0;
    yokipet_timer_bind_order(app,0);
    yokipet_schedule_dialog_open(page);
    preview(app,"pending.bmp",900,680,false);
    page->scroll_to_images = true;
    preview(app,"order-files.bmp",900,680,false);
    yokipet_schedule_dialog_open_entry(page,app->schedule.entries[8].id);
    preview(app,"pool-entry.bmp",900,680,false);
    page->confirm_delete = true;
    preview(app,"confirm.bmp",900,680,false);
    yokipet_schedule_dialog_clear(page);
    page->month = 8;
    for (int i=0; i<6; ++i) {
        order(app,"示例稿件",12,3,1+i,1,0);
        int start = yokipet_schedule_days_from_civil(2026,8,10);
        yokipet_schedule_set_range(&app->schedule.entries[app->schedule.count-1],start,start+2);
    }
    preview(app,"small.bmp",720,560,false);
    preview(app,"short.bmp",720,460,true);
    yokipet_schedule_init(&app->schedule);
    preview(app,"empty.bmp",900,680,false);
    /* Use the same renderer and fixture, without opening the system settings window. */
    app->models.count = 1;
    app->models.entries[0] = (YokiPetModelEntry){
        .id="sample",.display_name="YokiPet",.image_path=YOKIPET_TEST_ASSETS "/models/standard/pet.png",
        .preset=true};
    SDL_strlcpy(app->config.current_model,"sample",sizeof(app->config.current_model));
    app->preferences = app->studio;
    app->preferences->studio = false;
    const char *pages[] = {"display.bmp","general.bmp","models.bmp","keys.bmp","sound.bmp"};
    for (int i=0;i<5;++i) {
        app->preferences->page = i;
        preview(app,pages[i],900,680,false);
    }
    app->preferences->page = 0;
    preview(app,"display-small.bmp",720,560,false);
    preview(app,"display-wide.bmp",1440,760,false);
    preview(app,"display-dark.bmp",900,680,true);
    app->radial = yokipet_radial_menu_create(app);
    CHECK(app->radial && app->radial->ready);
    yokipet_preferences_adjust_dialog_open(app,app->config.current_model);
    CHECK(yokipet_preferences_adjust_dialog_active(app));
    SDL_Delay(210); /* Finish the overlay entrance before capturing the fixture. */
    preview(app,"adjust.bmp",900,680,false);
    preview(app,"adjust-small.bmp",720,460,true);
    yokipet_preferences_adjust_dialog_clear(app);
    preview_wheel(app);
    yokipet_radial_menu_destroy(app->radial);
    app->radial = NULL;
    nk_input_begin(ctx);
    nk_input_motion(ctx,96,65);
    nk_input_end(ctx);
    preview(app,"display-hover.bmp",900,680,false);
    app->preferences->studio = true;
    yokipet_preferences_model_cover_cache_clear(app);
    app->preferences = NULL;
    yokipet_schedule_font_reset(&page->font);
    yokipet_preferences_assets_clear(app->studio);
    yokipet_ui_destroy(&app->studio->ui);
    app->studio->window = NULL;
    yokipet_preferences_destroy(app->studio);
    SDL_GL_DestroyContext(app->gl_context);
    SDL_DestroyWindow(app->window);
    yokipet_i18n_destroy(app->i18n);
    free(app);
    SDL_Quit();
    return yokipet_test_failures ? 1 : 0;
}
