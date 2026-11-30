#include "preferences_state.h"
#include "../runtime/runtime.h"
#include "../runtime/radial_menu.h"
#include "preferences_model_cover.h"
#include "preferences_overlay.h"
#include "ui_backend.h"
#include "ui_icons.h"
#include "ui_paint.h"
#include "yokipet/i18n.h"
#include "yokipet/image.h"
#include <SDL3/SDL_opengl.h>

#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct AdjustDialog {
    YokiPetApp *app;
    char model_id[YOKIPET_ID_CAP];
    uint64_t opened_ns;
    uint64_t closing_ns;
    float original_x;
    float original_y;
    float original_scale;
    float preview_opacity;
    float preview_radius;
    int preview_texture;
    YokiPetModelCover owned_image;
    bool image_load_attempted;
    float drag_start_x;
    float drag_start_y;
    float drag_mouse_x;
    float drag_mouse_y;
    bool input_armed;
    bool dragging;
    bool captured;
} AdjustDialog;

static AdjustDialog adjust_dialog;

static const char *tr(YokiPetApp *app, const char *key, const char *fallback) {
    return yokipet_i18n_get(app->i18n, key, fallback);
}

static struct nk_color alpha(struct nk_color color, float amount) {
    return yokipet_preferences_overlay_alpha(color, amount);
}

static void text(struct nk_command_buffer *canvas, struct nk_rect bounds,
    const char *value, const struct nk_user_font *font, struct nk_color color) {
    nk_draw_text(canvas, bounds, value, nk_strlen(value), font,
        nk_rgba(0, 0, 0, 0), color);
}

static void centered(struct nk_command_buffer *canvas, struct nk_rect bounds,
    const char *value, const struct nk_user_font *font, struct nk_color color) {
    float width = font->width(font->userdata, font->height, value, nk_strlen(value));
    text(canvas, nk_rect(bounds.x + (bounds.w - width) * .5f,
        bounds.y + (bounds.h - font->height) * .5f, width + 1, font->height),
        value, font, color);
}

static bool hit(struct nk_context *context, struct nk_rect bounds, bool enabled) {
    return enabled && nk_input_is_mouse_hovering_rect(&context->input, bounds) &&
        nk_input_is_mouse_click_in_rect(&context->input, NK_BUTTON_LEFT, bounds);
}

static void stop_dragging(void) {
    if (adjust_dialog.captured) SDL_CaptureMouse(false);
    adjust_dialog.dragging = false;
    adjust_dialog.captured = false;
}

bool yokipet_preferences_adjust_dialog_active(const YokiPetApp *app) {
    return app && adjust_dialog.app == app && adjust_dialog.model_id[0];
}

void yokipet_preferences_adjust_dialog_open(YokiPetApp *app, const char *id) {
    if (!app || !id || !yokipet_models_find(&app->models, id)) return;
    yokipet_preferences_adjust_dialog_clear(NULL);
    adjust_dialog.app = app;
    snprintf(adjust_dialog.model_id, sizeof(adjust_dialog.model_id), "%s", id);
    const YokiPetModelAdjustment *saved =
        yokipet_config_find_adjustment(&app->config, id);
    adjust_dialog.original_scale = saved ? saved->scale_percent : 100.0f;
    adjust_dialog.original_x = saved ? saved->offset_x : 0.0f;
    adjust_dialog.original_y = saved ? saved->offset_y : 0.0f;
    adjust_dialog.opened_ns = SDL_GetTicksNS();
    if (app->preferences) app->preferences->render_dirty = true;
}

void yokipet_preferences_adjust_dialog_clear(const YokiPetApp *app) {
    if (!app || adjust_dialog.app == app) {
        stop_dragging();
        if (adjust_dialog.owned_image.texture) glDeleteTextures(1, &adjust_dialog.owned_image.texture);
        memset(&adjust_dialog, 0, sizeof(adjust_dialog));
    }
}

static YokiPetModelAdjustment *adjustment(void) {
    return yokipet_config_adjustment(&adjust_dialog.app->config,
        adjust_dialog.model_id, true);
}

static void changed(float x, float y, float scale_percent) {
    YokiPetModelAdjustment *value = adjustment();
    if (!value) return;
    x = NK_CLAMP(-YOKIPET_MODEL_OFFSET_LIMIT, x, YOKIPET_MODEL_OFFSET_LIMIT);
    y = NK_CLAMP(-YOKIPET_MODEL_OFFSET_LIMIT, y, YOKIPET_MODEL_OFFSET_LIMIT);
    scale_percent = NK_CLAMP(YOKIPET_MODEL_MIN_SCALE, scale_percent, YOKIPET_MODEL_MAX_SCALE);
    if (value->offset_x == x && value->offset_y == y && value->scale_percent == scale_percent) return;
    value->scale_percent = scale_percent;
    value->offset_x = x;
    value->offset_y = y;
    YokiPetApp *app = adjust_dialog.app;
    if (!strcmp(app->config.current_model, adjust_dialog.model_id)) {
        app->dirty = true;
        yokipet_window_mark_hit_dirty(app);
    }
    if (app->preferences) app->preferences->render_dirty = true;
}

void yokipet_preferences_adjust_dialog_close(YokiPetApp *app, bool save) {
    if (!yokipet_preferences_adjust_dialog_active(app) || adjust_dialog.closing_ns)
        return;
    if (!save && yokipet_config_find_adjustment(&app->config, adjust_dialog.model_id))
        changed(adjust_dialog.original_x, adjust_dialog.original_y, adjust_dialog.original_scale);
    stop_dragging();
    adjust_dialog.closing_ns = SDL_GetTicksNS();
    app->preferences->render_dirty = true;
}

static bool button(YokiPetApp *app, struct nk_context *context,
    struct nk_command_buffer *canvas, struct nk_rect bounds, const char *label,
    bool primary, YokiPetUIPalette p, float opacity, bool enabled) {
    bool hover = enabled && nk_input_is_mouse_hovering_rect(&context->input, bounds);
    struct nk_color background = primary ? (hover ? p.accent : p.selection) :
        (hover ? p.hover : p.field);
    nk_fill_rect(canvas, bounds, 10, alpha(background, opacity));
    nk_stroke_rect(canvas, bounds, 10, 1,
        alpha(primary ? p.accent : p.border_subtle, opacity));
    centered(canvas, bounds, label, app->preferences->ui.caption_font,
        alpha(primary ? p.accent : p.text, opacity));
    if (hover) yokipet_ui_cursor_hover_rect(context, bounds,
        YOKIPET_UI_CURSOR_POINTER);
    return hit(context, bounds, enabled);
}

static bool close_button(YokiPetApp *app, struct nk_context *context,
    struct nk_command_buffer *canvas, struct nk_rect panel,
    YokiPetUIPalette p, float opacity, bool enabled) {
    struct nk_rect bounds = nk_rect(panel.x + panel.w - 52, panel.y + 17, 32, 32);
    bool hover = enabled && nk_input_is_mouse_hovering_rect(&context->input, bounds);
    nk_fill_rect(canvas, bounds, 8, alpha(hover ? p.hover : p.field, opacity));
    yokipet_preferences_icon_draw(app->preferences, canvas, YOKIPET_UI_ICON_CLOSE,
        nk_rect(bounds.x + 7, bounds.y + 7, 18, 18),
        alpha(hover ? p.accent : p.muted, opacity));
    return hit(context, bounds, enabled);
}

static void axis_control(YokiPetApp *app, struct nk_context *context,
    struct nk_command_buffer *canvas, struct nk_rect bounds, const char *label,
    float value, const char *unit, YokiPetUIPalette p, float opacity, bool enabled, int *direction,
    bool *reset) {
    const struct nk_user_font *font = app->preferences->ui.label_font;
    float label_width = NK_MIN(bounds.w - 108, NK_MAX(40.0f,
        font->width(font->userdata, font->height, label, nk_strlen(label)) + 8));
    text(canvas, nk_rect(bounds.x, bounds.y, label_width, bounds.h), label,
        font, alpha(p.text, opacity));
    struct nk_rect control = nk_rect(bounds.x + label_width, bounds.y,
        bounds.w - label_width, bounds.h);
    struct nk_rect minus = nk_rect(control.x, control.y, 36, control.h);
    struct nk_rect plus = nk_rect(control.x + control.w - 36, control.y, 36, control.h);
    struct nk_rect number = nk_rect(control.x + 36, control.y,
        control.w - 72, control.h);
    nk_fill_rect(canvas, control, 10, alpha(p.field, opacity));
    nk_stroke_rect(canvas, control, 10, 1, alpha(p.border_subtle, opacity));
    bool minus_hover = enabled && nk_input_is_mouse_hovering_rect(&context->input, minus);
    bool plus_hover = enabled && nk_input_is_mouse_hovering_rect(&context->input, plus);
    if (minus_hover) nk_fill_rect(canvas, minus, 10, alpha(p.hover, opacity));
    if (plus_hover) nk_fill_rect(canvas, plus, 10, alpha(p.hover, opacity));
    float cy = control.y + control.h * .5f;
    nk_stroke_line(canvas, minus.x + 12, cy, minus.x + 24, cy, 2, alpha(p.muted, opacity));
    nk_stroke_line(canvas, plus.x + 12, cy, plus.x + 24, cy, 2, alpha(p.muted, opacity));
    nk_stroke_line(canvas, plus.x + 18, cy - 6, plus.x + 18, cy + 6,
        2, alpha(p.muted, opacity));
    char number_text[32];
    snprintf(number_text, sizeof(number_text), "%.0f %s", value, unit);
    centered(canvas, number, number_text, app->preferences->ui.caption_font,
        alpha(p.text, opacity));
    if (hit(context, minus, enabled)) *direction = -1;
    if (hit(context, plus, enabled)) *direction = 1;
    if (enabled && nk_input_is_mouse_click_in_rect(&context->input,
        NK_BUTTON_DOUBLE, number)) *reset = true;
}

static void preview_pet(void *list, short x, short y, unsigned short w,
    unsigned short h, nk_handle data) {
    AdjustDialog *dialog = data.ptr;
    bool mirror = dialog->app->config.model.mirror;
    yokipet_ui_image_quad(list, dialog->preview_texture, x + w * .5f,
        y + h * .5f, w, h, 0, mirror ? 1.0f : 0.0f, mirror ? 0.0f : 1.0f,
        nk_rgba_f(1, 1, 1, dialog->preview_opacity));
}

static void preview_ring(void *list, short x, short y, unsigned short w,
    unsigned short h, nk_handle data) {
    AdjustDialog *dialog = data.ptr;
    const YokiPetRadialMenu *menu = dialog->app->radial;
    if (!menu || !menu->ready) return;
    const YokiPetRadialItem *items = yokipet_radial_items();
    float radius = dialog->preview_radius;
    float height = radius * YOKIPET_RADIAL_PETAL_HEIGHT;
    float step = 6.28318530718f / YOKIPET_RADIAL_COUNT;
    float width = (2 * radius + height) * sinf(step * .5f) *
        YOKIPET_RADIAL_PETAL_WIDTH_FACTOR;
    float icon = width * YOKIPET_RADIAL_ICON_FACTOR;
    for (int i = 0; i < YOKIPET_RADIAL_COUNT; ++i) {
        float angle = i * step;
        float cx = x + w * .5f + radius * sinf(angle);
        float cy = y + h * .5f - radius * cosf(angle);
        yokipet_ui_image_quad(list, menu->petal, cx, cy,
            width * menu->petal_ratio_x, height * menu->petal_ratio_y, angle,
            0, 1, nk_rgba_f(1, 1, 1, .97f * dialog->preview_opacity));
        float u = (float)items[i].icon / menu->icon_cells;
        yokipet_ui_image_quad(list, menu->icons, cx, cy, icon, icon, angle,
            u, u + 1.0f / menu->icon_cells, nk_rgba_f(items[i].red,
            items[i].green, items[i].blue, dialog->preview_opacity));
    }
}

static YokiPetModelCover preview_image(YokiPetApp *app, const YokiPetModelEntry *entry) {
    if (!strcmp(entry->id, app->loaded_model) && yokipet_pet_ready(app->pet)) {
        return (YokiPetModelCover){app->pet->texture, app->pet->width, app->pet->height};
    }
    // Only the model being edited needs desktop resolution. Cards keep their small textures.
    YokiPetModelCover *image = &adjust_dialog.owned_image;
    if (!adjust_dialog.image_load_attempted) {
        adjust_dialog.image_load_attempted = true;
        YokiPetError error = {0};
        image->texture = yokipet_image_texture_thumbnail(entry->image_path,
            YOKIPET_PET_TEXTURE_LIMIT, YOKIPET_PET_TEXTURE_LIMIT,
            &image->width, &image->height, &error);
        if (!image->texture)
            SDL_LogWarn(SDL_LOG_CATEGORY_VIDEO, "Cannot load model preview: %s", error.message);
    }
    return *image;
}

static void draw_dial(YokiPetApp *app, struct nk_context *context,
    struct nk_command_buffer *canvas, struct nk_rect dial,
    const YokiPetModelEntry *entry, const YokiPetModelAdjustment *value,
    YokiPetUIPalette p, float opacity, bool enabled) {
    float cx = dial.x + dial.w * .5f, cy = dial.y + dial.h * .5f;
    float radius = dial.w * .5f;
    nk_fill_circle(canvas, dial, alpha(p.field, opacity));
    YokiPetModelCover image = preview_image(app, entry);
    // The dial represents the desktop at 100% overall size, for every model.
    float ring_radius = YOKIPET_RADIAL_BASE_SIZE * YOKIPET_RADIAL_RADIUS_FACTOR;
    float scale = (dial.w - 12) / (ring_radius * (2 + YOKIPET_RADIAL_PETAL_HEIGHT));
    float model_scale = value ? value->scale_percent : 100.0f;
    float offset_x = value ? value->offset_x : 0.0f;
    float offset_y = value ? value->offset_y : 0.0f;
    adjust_dialog.preview_opacity = opacity;
    adjust_dialog.preview_radius = ring_radius * scale;
    nk_stroke_line(canvas, cx - radius, cy, cx + radius, cy, 1, alpha(p.border_subtle, opacity));
    nk_stroke_line(canvas, cx, cy - radius, cx, cy + radius, 1, alpha(p.border_subtle, opacity));
    if (image.texture) {
        float aspect = (float)image.width / image.height;
        if (!strcmp(entry->id, app->config.current_model) && app->config.window.height > 0)
            aspect = (float)app->config.window.width / app->config.window.height;
        float height = YOKIPET_PET_BASE_SIZE * scale;
        float width = height * aspect;
        float fit = NK_MIN(width / image.width, height / image.height) * model_scale / 100.0f;
        float w = image.width * fit, h = image.height * fit;
        float clip_w = NK_MIN(width, dial.w), clip_h = NK_MIN(height, dial.h);
        nk_push_scissor(canvas, nk_rect(cx - clip_w * .5f, cy - clip_h * .5f, clip_w, clip_h));
        adjust_dialog.preview_texture = (int)image.texture;
        nk_push_custom(canvas, nk_rect(cx + offset_x * scale - w * .5f,
            cy + offset_y * scale - h * .5f, w, h), preview_pet, nk_handle_ptr(&adjust_dialog));
    }
    nk_push_scissor(canvas, dial);
    nk_push_custom(canvas, dial, preview_ring, nk_handle_ptr(&adjust_dialog));
    nk_push_scissor(canvas, nk_window_get_bounds(context));
    if (enabled && nk_input_is_mouse_click_down_in_rect(&context->input,
        NK_BUTTON_LEFT, dial, nk_true)) {
        stop_dragging();
        adjust_dialog.dragging = true;
        adjust_dialog.captured = SDL_CaptureMouse(true);
        adjust_dialog.drag_mouse_x = context->input.mouse.pos.x;
        adjust_dialog.drag_mouse_y = context->input.mouse.pos.y;
        adjust_dialog.drag_start_x = offset_x;
        adjust_dialog.drag_start_y = offset_y;
    }
    if (adjust_dialog.dragging) {
        if (!nk_input_is_mouse_down(&context->input, NK_BUTTON_LEFT)) stop_dragging();
        else {
            float x = adjust_dialog.drag_start_x +
                (context->input.mouse.pos.x - adjust_dialog.drag_mouse_x) / scale;
            float y = adjust_dialog.drag_start_y +
                (context->input.mouse.pos.y - adjust_dialog.drag_mouse_y) / scale;
            changed(x, y, model_scale);
        }
    }
    if (nk_input_is_mouse_hovering_rect(&context->input, dial))
        yokipet_ui_cursor_hover_rect(context, dial, YOKIPET_UI_CURSOR_POINTER);
}

void yokipet_preferences_adjust_dialog_draw(YokiPetApp *app,
    struct nk_context *context) {
    if (!yokipet_preferences_adjust_dialog_active(app)) return;
    const YokiPetModelEntry *entry = yokipet_models_find(&app->models,
        adjust_dialog.model_id);
    if (!entry) {
        yokipet_preferences_adjust_dialog_clear(app);
        return;
    }
    yokipet_ui_cursor_reset(context);
    struct nk_rect region = nk_window_get_bounds(context);
    float width = NK_MIN(660.0f, region.w - 48.0f);
    float height = NK_MIN(450.0f, region.h - 48.0f);
    YokiPetOverlayFrame frame = yokipet_preferences_overlay_frame(region,
        width, height, adjust_dialog.opened_ns, adjust_dialog.closing_ns);
    if (frame.finished) {
        yokipet_preferences_adjust_dialog_clear(app);
        return;
    }
    YokiPetUIPalette p = yokipet_ui_palette(yokipet_ui_dark(context));
    yokipet_preferences_overlay_draw(context, region, &frame, p);
    bool closing = adjust_dialog.closing_ns != 0;
    float opacity = closing ? frame.visibility : 1.0f;
    bool enabled = !closing && yokipet_preferences_overlay_input_ready(context,
        &adjust_dialog.input_armed);
    struct nk_command_buffer *canvas = nk_window_get_canvas(context);
    nk_fill_rect(canvas, frame.panel, 18, alpha(p.surface, opacity));
    nk_stroke_rect(canvas, frame.panel, 18, 1, alpha(p.border, opacity));
    text(canvas, nk_rect(frame.panel.x + 22, frame.panel.y + 20,
        frame.panel.w - 84, 26), tr(app, "pages.preference.model.adjust.title",
        "Position adjustment"), app->preferences->ui.label_font, alpha(p.text, opacity));
    text(canvas, nk_rect(frame.panel.x + 22, frame.panel.y + 51,
        frame.panel.w - 84, 22), !strcmp(entry->id, "standard") ? tr(app,
        "pages.preference.model.labels.defaultCharacter", "Default") :
        entry->display_name, app->preferences->ui.caption_font, alpha(p.muted, opacity));
    bool close = close_button(app, context, canvas, frame.panel, p, opacity, enabled);
    float dial_size = NK_MIN(300.0f, frame.panel.h - 116.0f);
    struct nk_rect dial = nk_rect(frame.panel.x + 26,
        frame.panel.y + 82, dial_size, dial_size);
    const YokiPetModelAdjustment *value = yokipet_config_find_adjustment(
        &app->config, adjust_dialog.model_id);
    draw_dial(app, context, canvas, dial, entry, value, p, opacity, enabled);
    value = yokipet_config_find_adjustment(&app->config, adjust_dialog.model_id);
    centered(canvas, nk_rect(dial.x, dial.y + dial.h + 7, dial.w, 22),
        tr(app, "pages.preference.model.adjust.reference", "Tool ring preview"),
        app->preferences->ui.caption_font, alpha(p.muted, opacity));
    float controls_x = dial.x + dial.w + 28;
    float controls_w = frame.panel.x + frame.panel.w - controls_x - 24;
    text(canvas, nk_rect(controls_x, dial.y + 8, controls_w, 44), tr(app,
        "pages.preference.model.adjust.hint", "Drag to move. Scroll over the preview to resize."),
        app->preferences->ui.caption_font, alpha(p.muted, opacity));
    float offset_x = value ? value->offset_x : 0.0f;
    float offset_y = value ? value->offset_y : 0.0f;
    float model_scale = value ? value->scale_percent : 100.0f;
    int direction_x = 0, direction_y = 0;
    bool reset_x = false, reset_y = false;
    struct nk_rect row = nk_rect(controls_x, dial.y + 72, controls_w, 38);
    axis_control(app, context, canvas, row, "X", offset_x, "px", p, opacity, enabled,
        &direction_x, &reset_x);
    row.y += 48;
    axis_control(app, context, canvas, row, "Y", offset_y, "px", p, opacity, enabled,
        &direction_y, &reset_y);
    row.y += 48;
    int size_step = 0;
    bool size_reset = false;
    axis_control(app, context, canvas, row, tr(app, "pages.preference.model.adjust.size", "PNG size"),
        model_scale, "%", p, opacity, enabled, &size_step, &size_reset);
    float wheel = enabled && nk_input_is_mouse_hovering_rect(&context->input, dial)
        ? context->input.mouse.scroll_delta.y : 0.0f;
    bool reset_position = button(app, context, canvas, nk_rect(controls_x, row.y + 48, controls_w, 36),
        tr(app, "pages.preference.model.adjust.reset", "Reset position"), false, p, opacity, enabled);
    if (direction_x || direction_y || reset_x || reset_y || size_step || size_reset ||
        wheel != 0.0f || reset_position) {
        changed((reset_position || reset_x) ? 0.0f : offset_x + direction_x,
            (reset_position || reset_y) ? 0.0f : offset_y + direction_y,
            size_reset ? 100.0f : model_scale + (size_step + wheel) * 5.0f);
    }
    struct nk_rect done = nk_rect(frame.panel.x + frame.panel.w - 112,
        frame.panel.y + frame.panel.h - 56, 88, 36);
    struct nk_rect cancel = nk_rect(done.x - 98, done.y, 88, 36);
    if (button(app, context, canvas, cancel, tr(app, "native.cancel", "Cancel"),
        false, p, opacity, enabled)) yokipet_preferences_adjust_dialog_close(app, false);
    if (button(app, context, canvas, done, tr(app, "native.done", "Done"),
        true, p, opacity, enabled)) yokipet_preferences_adjust_dialog_close(app, true);
    bool outside = hit(context, region, enabled) &&
        !nk_input_is_mouse_hovering_rect(&context->input, frame.panel);
    if (close || outside) yokipet_preferences_adjust_dialog_close(app, true);
    if (frame.visibility < 1.0f || closing || adjust_dialog.dragging)
        app->preferences->render_dirty = true;
}
