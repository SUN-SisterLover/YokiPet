#include "preferences_state.h"
#ifdef _WIN32
#include "../platform/windows_photoshop.h"
#endif
#include "preferences_controls.h"
#include "preferences_notice.h"
#include "studio_ui.h"
#include "ui_catime.h"
#include "ui_animation.h"
#include "ui_icons.h"
#include "ui_paint.h"
#include "yokipet/file.h"
#include "yokipet/memory_policy.h"
#include "yokipet/path.h"
#include "yokipet/tray.h"
#include <SDL3/SDL_opengl.h>
#include <math.h>
#include <stdio.h>
typedef struct RootStyle {
    struct nk_vec2 padding;
    struct nk_vec2 group_padding;
    struct nk_vec2 spacing;
    struct nk_style_item fixed;
    struct nk_color background;
    float group_border;
} RootStyle;
static const char *tr(const YokiPetPreferences *value, const char *key,
    const char *fallback) {
    return yokipet_i18n_get(value->app->i18n, key, fallback);
}
static void draw_icon(void *userdata, struct nk_command_buffer *canvas,
    int icon, struct nk_rect bounds, struct nk_color color) {
    yokipet_preferences_icon_draw(userdata, canvas, icon, bounds, color);
}
static void draw_page(YokiPetPreferences *value, struct nk_context *context) {
    if (value->studio) {
        if (value->page == 1) yokipet_alarm_panel(value, context);
        else yokipet_preferences_page_schedule(value, context);
        return;
    }
    switch (value->page) {
    case 0: yokipet_preferences_page_cat(value->app, context); break;
    case 1: yokipet_preferences_page_general(value->app, context); break;
    case 2: yokipet_preferences_page_model(value, context); break;
    case 3: yokipet_preferences_page_shortcuts(value, context); break;
    case 4: yokipet_preferences_page_sound(value->app, context); break;
    default: break;
    }
}
static RootStyle root_style_save(struct nk_context *context) {
    RootStyle saved;
    saved.padding = context->style.window.padding;
    saved.group_padding = context->style.window.group_padding;
    saved.spacing = context->style.window.spacing;
    saved.fixed = context->style.window.fixed_background;
    saved.background = context->style.window.background;
    saved.group_border = context->style.window.group_border;
    return saved;
}
static void root_style_apply(struct nk_context *context,
    YokiPetUIPalette palette, bool transparent) {
    context->style.window.padding = nk_vec2(YOKIPET_UI_MARGIN,
        YOKIPET_UI_MARGIN);
    context->style.window.group_padding = nk_vec2(0, 0);
    context->style.window.spacing = nk_vec2(0, 0);
    struct nk_color background = transparent ? nk_rgba(0, 0, 0, 0) :
        palette.background;
    context->style.window.fixed_background = nk_style_item_color(background);
    context->style.window.background = background;
    context->style.window.group_border = 0;
}
static void root_style_restore(struct nk_context *context,
    const RootStyle *saved) {
    context->style.window.padding = saved->padding;
    context->style.window.group_padding = saved->group_padding;
    context->style.window.spacing = saved->spacing;
    context->style.window.fixed_background = saved->fixed;
    context->style.window.background = saved->background;
    context->style.window.group_border = saved->group_border;
}
static bool draw_shell(YokiPetPreferences *value, struct nk_context *context,
    float width, float height, bool dark) {
    const char *page_ids[5];
    const char *menus[5];
    int page_icons[5];
    int page_count = value->studio ? 2 : 5;
    if (value->studio) {
        page_ids[0] = "page-schedule";
        page_ids[1] = "page-alarms";
    } else {
        page_ids[0] = "page-cat";
        page_ids[1] = "page-general";
        page_ids[2] = "page-model";
        page_ids[3] = "page-shortcuts";
        page_ids[4] = "page-sound";
        menus[0] = tr(value, "pages.preference.cat.title", "Cat");
        menus[1] = tr(value, "pages.preference.general.title", "General");
        menus[2] = tr(value, "pages.preference.model.title", "Model");
        menus[3] = tr(value, "pages.preference.shortcut.title", "Shortcuts");
        menus[4] = tr(value, "pages.preference.sound.title", "Sound Settings");
        page_icons[0] = YOKIPET_UI_ICON_CAT;
        page_icons[1] = YOKIPET_UI_ICON_SETTINGS;
        page_icons[2] = YOKIPET_UI_ICON_WAND;
        page_icons[3] = YOKIPET_UI_ICON_KEYBOARD;
        page_icons[4] = YOKIPET_UI_ICON_SOUND;
    }
    if (value->page < 0 || value->page >= page_count) value->page = 0;
    bool modal = value->studio ?
        yokipet_schedule_dialog_active(&value->schedule) :
        (yokipet_preferences_remove_dialog_active(value->app) ||
        yokipet_preferences_adjust_dialog_active(value->app));
    YokiPetUIPalette p = yokipet_ui_palette(dark);
    float interior_height = height - YOKIPET_UI_MARGIN * 2.0f;
    float sidebar = value->studio ? 0 : yokipet_ui_sidebar_width(width);
    bool close_requested = false;
    yokipet_ui_set_icons(draw_icon, value);
    if (value->studio) {
        close_requested = yokipet_studio_header(value,context,width,height,dark,!modal);
        modal = yokipet_schedule_dialog_active(&value->schedule);
        interior_height -= YOKIPET_UI_HEADER_HEIGHT;
        nk_layout_row_begin(context, NK_STATIC, interior_height, 1);
    } else {
        yokipet_ui_shell_draw(context, width, height, dark, !value->transparent_window);
        nk_layout_row_begin(context, NK_STATIC, interior_height, 2);
        nk_layout_row_push(context, sidebar);
    }
    struct nk_color clear = nk_rgba(0, 0, 0, 0);
    context->style.window.fixed_background = nk_style_item_color(clear);
    context->style.window.background = clear;
    context->style.window.group_padding = nk_vec2(0, 0);
    if (!value->studio && nk_group_begin(context, "preferences-sidebar", NK_WINDOW_NO_SCROLLBAR)) {
        yokipet_ui_header(context, YOKIPET_NAME,
            value->ui.label_font, value->logo_texture, NULL, !modal, dark);
        yokipet_ui_tabs(context, menus, page_icons, page_count, &value->page,
            !modal, dark, true, interior_height, draw_icon, value);
        nk_group_end(context);
    }
    if (!value->page_seen) {
        value->page_seen = true; value->last_page = value->page;
    } else if (value->last_page != value->page) {
        value->pending_delete_id = 0;
        value->last_page = value->page;
        value->page_transition_ns = yokipet_ui_motion_enabled() ? SDL_GetTicksNS() : 0;
    }
    nk_layout_row_push(context, width - YOKIPET_UI_MARGIN * 2.0f - sidebar - (value->studio ? 0.f : 16.f));
    if (nk_group_begin(context, "preferences-content", NK_WINDOW_NO_SCROLLBAR)) {
    if (!value->studio) close_requested = yokipet_ui_content_header(context, menus[value->page],
        page_icons[value->page], !modal, dark);
    float body_height = interior_height - (value->studio ? 0 : YOKIPET_UI_SETTINGS_HEADER + 16);
    nk_layout_row_dynamic(context, NK_MAX(120.0f, body_height), 1);
    struct nk_rect body_bounds = nk_widget_bounds(context);
    float page_progress = 1.0f;
    if (value->page_transition_ns) {
        float elapsed = (float)(SDL_GetTicksNS() - value->page_transition_ns) /
            220000000.0f;
        if (elapsed >= 1.0f) value->page_transition_ns = 0;
        else {
            page_progress = yokipet_ui_ease(YOKIPET_UI_EASE_SWIFT,
                NK_CLAMP(0.0f, elapsed, 1.0f));
            value->render_dirty = true;
        }
    }
    bool calendar = value->studio && value->page == 0 && !value->app->schedule_load_failed;
    /* Keep form labels close to their controls. The calendar still uses
       available horizontal space for multi-day titles and drag targets. */
    float inset = value->studio ? 16.f : (body_bounds.w > 600 ? 32.f : 24.f);
    if (!calendar) inset = yokipet_ui_page_inset(body_bounds.w,inset);
    context->style.window.group_padding = nk_vec2(inset,
        (calendar ? 8.0f : 12.0f) + 6.0f * (1.0f - page_progress));
    context->style.window.spacing = nk_vec2(10, calendar ? 0.0f : 6.0f);
    int scroll_page = NK_CLAMP(0, value->page, page_count - 1);
    bool scroll_animating = fabsf(value->scroll_current[scroll_page] -
        value->scroll_target[scroll_page]) > .5f;
    struct nk_style_scrollbar saved_scrollv = context->style.scrollv;
    struct nk_rect scrollbar_hit = nk_rect(body_bounds.x + body_bounds.w - 14,
        body_bounds.y, 14, body_bounds.h);
    bool scrollbar_hover = !modal && nk_input_is_mouse_hovering_rect(
        &context->input, scrollbar_hit);
    context->style.scrollv.padding.x = scrollbar_hover ? 1.f : 2.f;
    context->style.scrollv.cursor_hover = nk_style_item_color(p.pink_hover);
    context->style.scrollv.cursor_active = nk_style_item_color(p.pink_hover);
    if (scroll_animating)
        context->style.scrollv.cursor_normal = nk_style_item_color(p.pink);
    if (value->scroll_ready[scroll_page])
        nk_group_set_scroll(context, page_ids[scroll_page], 0,
            (nk_uint)NK_MAX(0.0f, value->scroll_current[scroll_page]));
    struct nk_mouse_button saved_left = context->input.mouse.buttons[NK_BUTTON_LEFT];
    struct nk_vec2 saved_wheel = context->input.mouse.scroll_delta;
    if (modal) {
        context->input.mouse.buttons[NK_BUTTON_LEFT].clicked = 0;
        context->input.mouse.buttons[NK_BUTTON_LEFT].down = nk_false;
        context->input.mouse.scroll_delta = nk_vec2(0, 0);
    }
    /* A short display (e.g. high DPI on a laptop) can force the window
       below its normal minimum. Keep every week and the pool reachable. */
    bool fixed_grid = calendar && body_height>=488;
    if (nk_group_begin(context, page_ids[value->page], fixed_grid ? NK_WINDOW_NO_SCROLLBAR : 0)) {
        draw_page(value, context);
        float wheel = fixed_grid ? 0 : context->input.mouse.scroll_delta.y;
        struct nk_panel *layout = context->current->layout;
        float maximum = layout ? NK_MAX(0.0f,
            layout->at_y + layout->row.height - layout->bounds.y - layout->bounds.h) : 0.0f;
        if (wheel != 0.0f)
            context->style.scrollv.cursor_normal = nk_style_item_color(p.pink);
        context->input.mouse.scroll_delta.y = 0;
        nk_group_end(context);
        context->style.scrollv = saved_scrollv;
        nk_uint group_x = 0, group_y = 0;
        nk_group_get_scroll(context, page_ids[scroll_page], &group_x, &group_y);
        float actual = (float)group_y;
        if (!value->scroll_ready[scroll_page]) {
            value->scroll_ready[scroll_page] = true;
            value->scroll_current[scroll_page] = actual;
            value->scroll_target[scroll_page] = actual;
        }
        value->scroll_target[scroll_page] = NK_CLAMP(0.0f,
            value->scroll_target[scroll_page], maximum);
        if (wheel != 0.0f)
            value->scroll_target[scroll_page] = NK_CLAMP(0.0f,
                actual - wheel * 72.0f, maximum);
        else if (fabsf(actual - value->scroll_current[scroll_page]) > 2.0f)
            value->scroll_target[scroll_page] = NK_CLAMP(0.0f,
                actual, maximum);
        float next = yokipet_ui_motion_enabled() ? actual +
            (value->scroll_target[scroll_page] - actual) * .24f : value->scroll_target[scroll_page];
        if (fabsf(next - value->scroll_target[scroll_page]) < .5f)
            next = value->scroll_target[scroll_page];
        value->scroll_current[scroll_page] = NK_CLAMP(0.0f, next, maximum);
        bool still_animating = fabsf(value->scroll_current[scroll_page] -
            value->scroll_target[scroll_page]) > .5f;
        if (wheel != 0.0f || still_animating ||
            (scroll_animating && !still_animating))
            value->render_dirty = true;
    } else context->style.scrollv = saved_scrollv;
    if (modal) {
        context->input.mouse.buttons[NK_BUTTON_LEFT] = saved_left;
        context->input.mouse.scroll_delta = saved_wheel;
    }
    if (page_progress < 1.0f) {
        struct nk_command_buffer *canvas = nk_window_get_canvas(context);
        struct nk_color base = value->studio ? p.background : p.surface;
        nk_fill_rect(canvas,body_bounds,0,yokipet_ui_color_alpha(base,1.f-page_progress));
    }
    nk_group_end(context);
    }
    nk_layout_row_end(context);
    context->style.window.fixed_background = nk_style_item_color(p.surface);
    context->style.window.background = p.surface;
    if (value->studio)
        yokipet_schedule_dialog_draw(&value->schedule, value, context);
    yokipet_preferences_notice_draw(value, context, width, height);
    if (!value->studio) {
        yokipet_preferences_remove_dialog_draw(value->app, context);
        yokipet_preferences_adjust_dialog_draw(value->app, context);
    }
    return close_requested;
}
bool yokipet_preferences_draw_frame(YokiPetPreferences *value, float width, float height,
    bool dark) {
    struct nk_context *context = &value->ui.context;
    RootStyle saved = root_style_save(context);
    YokiPetUIPalette palette = yokipet_ui_palette(dark);
    root_style_apply(context, palette, value->transparent_window);
    bool close_requested = false;
    if (nk_begin(context, YOKIPET_NAME,
        nk_rect(0, 0, (float)width, (float)height), NK_WINDOW_NO_SCROLLBAR))
        close_requested = draw_shell(value, context, width, height, dark);
    nk_end(context);
    root_style_restore(context, &saved);
    return close_requested;
}

void yokipet_preferences_record_frame(YokiPetPreferences *value) {
    if (!value->app->smoke_frame_series) return;
    char path[YOKIPET_PATH_CAP];
    yokipet_path_join(path, sizeof(path), value->app->data_root,
        "preferences-frames.csv");
    FILE *file = yokipet_file_open(path, "ab");
    if (!file) return;
    fprintf(file, "%llu\n", (unsigned long long)SDL_GetTicksNS());
    fclose(file);
}

void yokipet_preferences_render(YokiPetPreferences *value) {
    if (!value || !value->window) return;
    yokipet_preferences_drag_tick(value);
#ifdef _WIN32
    bool shortcuts_page = !value->studio && value->page == 3 &&
        !(SDL_GetWindowFlags(value->window) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN));
    if (value->page != 3) value->conflicts_checked = false;
    if (shortcuts_page && value->conflicts_checked && yokipet_photoshop_refresh(false))
        value->render_dirty = true;
#endif
    uint64_t now = SDL_GetTicksNS();
    bool raster_due = value->pending_raster_scale > 0.0f &&
        value->raster_retry_ns <= now;
    if (value->render_retry_ns > now ||
        (!value->render_dirty && value->last_render_ns && !raster_due)) return;
    value->render_dirty = false;
    value->last_render_ns = now;
    yokipet_preferences_input_end(value);
    if (!SDL_GL_MakeCurrent(value->window, value->gl_context)) {
        value->render_dirty = true;
        value->render_retry_ns = now + 1000000000ull;
        SDL_LogWarn(SDL_LOG_CATEGORY_VIDEO,
            "Preferences GL context could not be activated: %s", SDL_GetError());
        return;
    }
    value->render_retry_ns = 0;
    yokipet_preferences_refresh_raster(value);
    yokipet_preferences_reload_language(value);
#ifdef _WIN32
    if (shortcuts_page && yokipet_preferences_shortcut_glyphs(value, true))
        value->font_reload_pending = true;
#endif
    if (value->font_reload_pending &&
        !yokipet_preferences_reload_fonts(value)) {
        value->font_reload_pending = false;
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
            "Deferred preferences font atlas rebuild failed");
    }
    yokipet_preferences_apply_theme(value);
    float width = 0.0f, height = 0.0f;
    yokipet_ui_logical_size(&value->ui, &width, &height);
    yokipet_ui_paint_begin_frame(&value->ui);
    yokipet_ui_cursor_begin(&value->ui);
    bool dark = yokipet_preferences_resolved_theme(value) != 0;
    value->ui.frame_building = true;
    bool close_requested = yokipet_preferences_draw_frame(value, width, height, dark);
    value->ui.frame_building = false;
    yokipet_preferences_shortcut_smoke(value);
    YokiPetUIPalette palette = yokipet_ui_palette(dark);
    glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glClearColor(value->transparent_window ? 0.0f : palette.background.r / 255.0f,
        value->transparent_window ? 0.0f : palette.background.g / 255.0f,
        value->transparent_window ? 0.0f : palette.background.b / 255.0f,
        value->transparent_window ? 0.0f : 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    yokipet_ui_render(&value->ui);
    yokipet_preferences_smoke_frame(value);
    if (!SDL_GL_SwapWindow(value->window)) {
        value->render_dirty = true;
        value->render_retry_ns = now + 1000000000ull;
        SDL_LogWarn(SDL_LOG_CATEGORY_VIDEO,
            "Preferences frame presentation failed: %s", SDL_GetError());
    } else yokipet_memory_policy_ui_frame_presented();
    yokipet_preferences_record_frame(value);
    SDL_GL_MakeCurrent(value->app->window, value->app->gl_context);
    yokipet_ui_cursor_apply(&value->ui);
    if (close_requested) {
        yokipet_preferences_close(value);
        return;
    }
    if (value->import_requested && !yokipet_preferences_import_is_open(
        value->import_dialog)) {
        value->import_requested = false;
        if (!yokipet_preferences_import_open(value->import_dialog, value->window))
            value->render_dirty = true;
    }
    if (value->shortcut_recording ||
        yokipet_pref_controls_animating(&value->ui.context) ||
        yokipet_ui_animations_active(&value->ui.context))
        value->render_dirty = true;
}
