#include "preferences_state.h"
#include "preferences_model_cover.h"
#include "preferences_widgets.h"
#include "preferences_notice.h"
#include "ui_backend.h"
#include "ui_catime.h"
#include "ui_animation.h"
#include "ui_paint.h"
#include "ui_icons.h"
#include "yokipet/i18n.h"
#include "yokipet/path.h"
#include "yokipet/platform.h"
#include "yokipet/preferences.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static const char *tr(YokiPetApp *app, const char *key, const char *fallback) {
    return yokipet_i18n_get(app->i18n, key, fallback);
}

void yokipet_preferences_import_complete(YokiPetApp *app,
    YokiPetResult result, const YokiPetError *error, size_t imported_count) {
    if (!app || !app->preferences) return;
    const char *message = result == YOKIPET_OK ? tr(app,
        "pages.preference.model.hints.importSuccess", "PNG imported") :
        (error && error->message[0] ? error->message : "PNG import failed");
    if (app->smoke) {
        if (result != YOKIPET_OK) app->exit_code = 1;
    } else yokipet_preferences_notice_show(app, message, result != YOKIPET_OK);
    if (result == YOKIPET_OK) {
        yokipet_preferences_reload_fonts(app->preferences);
        SDL_Log("Imported %" SDL_PRIu64 " PNG character(s)", (Uint64)imported_count);
    }
    yokipet_preferences_invalidate(app->preferences);
    yokipet_preferences_render(app->preferences);
}

static const char *model_name(YokiPetApp *app, const YokiPetModelEntry *entry) {
    if (!strcmp(entry->id, "standard"))
        return tr(app, "pages.preference.model.labels.defaultCharacter", "Default");
    return entry->display_name[0] ? entry->display_name : entry->id;
}

static void text(struct nk_context *context, struct nk_command_buffer *canvas,
    struct nk_rect bounds, const char *value, struct nk_color color,
    const struct nk_user_font *font) {
    if (!font) font = context->style.font;
    nk_draw_text(canvas, bounds, value, nk_strlen(value), font,
        nk_rgba(0, 0, 0, 0), color);
}

static bool import_card(YokiPetPreferences *value, struct nk_context *context) {
    struct nk_rect bounds;
    if (nk_widget(&bounds, context) == NK_WIDGET_INVALID) return false;
    bounds.y += 5.0f;
    bounds.h += 1.0f;
    YokiPetUIPalette p = yokipet_ui_palette(yokipet_ui_dark(context));
    bool hover = nk_input_is_mouse_hovering_rect(&context->input, bounds);
    float lift = yokipet_ui_animate_eased(context, "model-import-hover",
        hover ? 1.0f : 0.0f, 250.0f, YOKIPET_UI_EASE_STANDARD);
    if (yokipet_ui_motion_enabled()) bounds.y -= 4.f * lift;
    struct nk_command_buffer *canvas = nk_window_get_canvas(context);
    if (hover && p.effects) yokipet_ui_paint_shadow(context,bounds,20,0,5,12,0,p.shadow);
    yokipet_ui_paint_rounded_surface(context,bounds,20,hover ? p.hover_pink : p.hover);
    yokipet_ui_paint_dashed_rounded(context,bounds,20,1.5f,6,5,
        hover ? p.pink_hover : p.lavender);
    float cx = bounds.x + bounds.w * .5f, cy = bounds.y + 90;
    yokipet_ui_paint_rounded_surface(context,nk_rect(cx-28,cy-28,56,56),28,
        hover ? p.selection : p.lavender_wash);
    yokipet_preferences_icon_draw(value,canvas,YOKIPET_UI_ICON_UPLOAD,
        nk_rect(cx-15,cy-15,30,30),hover ? p.accent : p.violet);
    const char *label = tr(value->app,
        "pages.preference.model.hints.clickOrDragToImport", "Import PNG image");
    float width = value->ui.caption_font->width(value->ui.caption_font->userdata,
        value->ui.caption_font->height, label, nk_strlen(label));
    text(context, canvas, nk_rect(cx - NK_MIN(width,bounds.w-20) * .5f, cy + 36,
        NK_MIN(width + 1, bounds.w - 20), 24), label, hover ? p.accent : p.violet,
        value->ui.caption_font);
    if (hover) yokipet_ui_cursor_hover_rect(context, bounds,
        YOKIPET_UI_CURSOR_POINTER);
    return hover && nk_input_is_mouse_click_in_rect(&context->input,
        NK_BUTTON_LEFT, bounds);
}

static void action_icon(YokiPetPreferences *value,
    struct nk_command_buffer *canvas, struct nk_rect bounds, int icon,
    struct nk_color color) {
    yokipet_preferences_icon_draw(value, canvas, icon,
        nk_rect(bounds.x + (bounds.w - 18) * .5f,
        bounds.y + (bounds.h - 18) * .5f, 18, 18), color);
}

static void select_model(YokiPetPreferences *value,
    const YokiPetModelEntry *entry) {
    YokiPetError error = {0};
    if (yokipet_app_select_model_with_error(value->app, entry->id, &error)) {
        yokipet_preferences_reload_fonts(value);
        yokipet_preferences_invalidate(value);
        return;
    }
    yokipet_preferences_notice_show(value->app, tr(value->app,
        "native.modelLoadFailed", "Unable to display this PNG"), true);
    yokipet_preferences_invalidate(value);
}

static void open_model_directory(YokiPetPreferences *value,
    const YokiPetModelEntry *entry) {
    if (yokipet_path_is_dir(entry->directory) &&
        yokipet_platform_open_directory(entry->directory)) return;
    yokipet_preferences_notice_show(value->app, tr(value->app,
        "pages.preference.model.hints.openDirectoryFailed",
        "Unable to open character directory"), true);
}

static void model_card(YokiPetPreferences *value, struct nk_context *context,
    YokiPetModelEntry *entry) {
    YokiPetApp *app = value->app;
    bool selected = !strcmp(entry->id, app->config.current_model);
    struct nk_rect bounds;
    if (nk_widget(&bounds, context) == NK_WIDGET_INVALID) return;
    bounds.y += 5.0f;
    bounds.h += 1.0f;
    YokiPetUIPalette p = yokipet_ui_palette(yokipet_ui_dark(context));
    bool hover = nk_input_is_mouse_hovering_rect(&context->input, bounds);
    char animation_id[YOKIPET_ID_CAP + 24];
    snprintf(animation_id, sizeof(animation_id), "model-hover-%s", entry->id);
    float lift = yokipet_ui_animate_eased(context, animation_id,
        hover ? 1.0f : 0.0f, 250.0f, YOKIPET_UI_EASE_SWIFT);
    if (yokipet_ui_motion_enabled()) bounds.y -= 4.f * lift;
    struct nk_command_buffer *canvas = nk_window_get_canvas(context);
    if (p.effects) yokipet_ui_paint_shadow(context,bounds,20,0,hover ? 5.f : 3.f,
        hover ? 12.f : 7.f,0,p.shadow);
    yokipet_ui_paint_panel(context,bounds,20,p.surface,selected ? p.pink_hover :
        yokipet_ui_color_mix(p.border_subtle,p.pink,lift));
    float preview_height = NK_MIN(120.f, bounds.w * .8f);
    struct nk_rect preview = nk_rect(bounds.x + 8, bounds.y + 8,
        bounds.w - 16, preview_height);
    yokipet_ui_paint_rounded_surface(context,preview,14,selected ? p.hover_pink : p.hover);
    float raster_scale = value->ui.raster_scale > 0.0f ? value->ui.raster_scale : 1.0f;
    const YokiPetModelCover *cover = yokipet_preferences_model_cover(app, entry,
        NK_MAX(1, (int)lroundf(preview.w * raster_scale)),
        NK_MAX(1, (int)lroundf(preview.h * raster_scale)));
    if (cover) {
        float scale = NK_MIN(preview.w / cover->width, preview.h / cover->height);
        struct nk_rect image = nk_rect(preview.x + (preview.w - cover->width * scale) * .5f,
            preview.y + (preview.h - cover->height * scale) * .5f,
            cover->width * scale, cover->height * scale);
        struct nk_image texture = nk_image_id((int)cover->texture);
        nk_draw_image(canvas, image, &texture, nk_rgb(255, 255, 255));
    }
    float info_y = preview.y + preview.h + 8;
    text(context, canvas, nk_rect(bounds.x + 13, info_y, bounds.w - 26, 22),
        model_name(app, entry), p.text, value->ui.label_font);
    text(context, canvas, nk_rect(bounds.x + 13, info_y + 24, bounds.w - 26, 20),
        "PNG", p.muted, value->ui.caption_font);
    struct nk_rect actions = nk_rect(bounds.x+6,bounds.y+bounds.h-43,bounds.w-12,36);
    yokipet_ui_paint_rounded_surface(context,actions,12,p.hover);
    bool deletable = !entry->preset;
    const char *adjust = tr(app, "pages.preference.model.adjust.title", "Position adjustment");
    const struct nk_user_font *caption = value->ui.caption_font;
    float label_width = caption->width(caption->userdata, caption->height, adjust, nk_strlen(adjust));
    float adjustment_width = NK_MIN(actions.w - (deletable ? 84 : 46),
        NK_MAX(actions.w * .5f, label_width + 36));
    float action_width = (actions.w - adjustment_width) / (deletable ? 2.0f : 1.0f);
    struct nk_rect first = nk_rect(actions.x, actions.y, adjustment_width, actions.h);
    struct nk_rect second = nk_rect(first.x + first.w, actions.y, action_width, actions.h);
    struct nk_rect third = nk_rect(second.x + second.w, actions.y, action_width, actions.h);
    nk_stroke_line(canvas, second.x, second.y + 10, second.x,
        second.y + second.h - 10, 1, p.border_subtle);
    bool first_hover = nk_input_is_mouse_hovering_rect(&context->input, first);
    bool second_hover = nk_input_is_mouse_hovering_rect(&context->input, second);
    bool third_hover = deletable && nk_input_is_mouse_hovering_rect(&context->input, third);
    if (first_hover) yokipet_ui_paint_rounded_surface(context,first,12,p.selection);
    if (second_hover) yokipet_ui_paint_rounded_surface(context,second,12,p.selection);
    if (third_hover) yokipet_ui_paint_rounded_surface(context,third,12,p.selection);
    struct nk_color adjust_color = first_hover ? p.accent : p.violet;
    if (first.w >= label_width + 30) {
        float x = first.x + (first.w - label_width - 22) * .5f;
        yokipet_preferences_icon_draw(value, canvas, YOKIPET_UI_ICON_WAND,
            nk_rect(x, first.y + 11, 16, 16), adjust_color);
        text(context, canvas, nk_rect(x + 22, first.y + 8, label_width + 2, 22),
            adjust, adjust_color, caption);
    } else {
        action_icon(value, canvas, first, YOKIPET_UI_ICON_WAND, adjust_color);
        if (first_hover) nk_tooltip(context, adjust);
    }
    action_icon(value, canvas, second, YOKIPET_UI_ICON_FOLDER,
        second_hover ? p.accent : p.violet);
    if (deletable) {
        nk_stroke_line(canvas, third.x, third.y + 10, third.x,
            third.y + third.h - 10, 1, p.border_subtle);
        action_icon(value, canvas, third, YOKIPET_UI_ICON_TRASH,
            third_hover ? p.danger : p.muted);
    }
    if (hover) yokipet_ui_cursor_hover_rect(context, bounds,
        YOKIPET_UI_CURSOR_POINTER);
    if (first_hover && nk_input_is_mouse_click_in_rect(&context->input,
        NK_BUTTON_LEFT, first))
        yokipet_preferences_adjust_dialog_open(app, entry->id);
    else if (second_hover && nk_input_is_mouse_click_in_rect(&context->input,
        NK_BUTTON_LEFT, second)) open_model_directory(value, entry);
    else if (third_hover && nk_input_is_mouse_click_in_rect(&context->input,
        NK_BUTTON_LEFT, third)) yokipet_preferences_remove_dialog_open(app, entry->id);
    else if (hover && nk_input_is_mouse_click_in_rect(&context->input,
        NK_BUTTON_LEFT, bounds)) select_model(value, entry);
}

void yokipet_preferences_page_model(YokiPetPreferences *value,
    struct nk_context *context) {
    YokiPetApp *app = value->app;
    yokipet_preferences_model_covers_begin();
    float width = nk_window_get_content_region(context).w;
    int columns = width >= 780 ? 4 : width >= 620 ? 3 : width >= 400 ? 2 : 1;
    struct nk_vec2 old_spacing = context->style.window.spacing;
    context->style.window.spacing = nk_vec2(14, 17);
    nk_layout_row_dynamic(context, 222, columns);
    if (import_card(value, context))
        yokipet_preferences_request_model_import(app->preferences);
    for (size_t i = 0; i < app->models.count; ++i)
        model_card(value, context, &app->models.entries[i]);
    context->style.window.spacing = old_spacing;
    yokipet_preferences_model_covers_prune(app);
}
