#include "preferences_state.h"
#include "preferences_notice.h"
#include "preferences_overlay.h"
#include "ui_backend.h"
#include "ui_icons.h"
#include "yokipet/i18n.h"
#include "yokipet/preferences.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

typedef struct RemoveDialog {
    YokiPetApp *app;
    char model_id[YOKIPET_ID_CAP];
    uint64_t opened_ns;
    uint64_t closing_ns;
    bool input_armed;
} RemoveDialog;

static RemoveDialog remove_dialog;

static const char *tr(YokiPetApp *app, const char *key,
    const char *fallback) {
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
    float width = font->width(font->userdata, font->height, value,
        nk_strlen(value));
    text(canvas, nk_rect(bounds.x + (bounds.w - width) * .5f,
        bounds.y + (bounds.h - font->height) * .5f, width + 1, font->height),
        value, font, color);
}

static bool hit(struct nk_context *context, struct nk_rect bounds, bool enabled) {
    return enabled && nk_input_is_mouse_hovering_rect(&context->input, bounds) &&
        nk_input_is_mouse_click_in_rect(&context->input, NK_BUTTON_LEFT, bounds);
}

bool yokipet_preferences_remove_dialog_active(const YokiPetApp *app) {
    return app && remove_dialog.app == app && remove_dialog.model_id[0];
}

void yokipet_preferences_remove_dialog_open(YokiPetApp *app,
    const char *id) {
    if (!app || !id || !id[0]) return;
    remove_dialog.app = app;
    snprintf(remove_dialog.model_id, sizeof(remove_dialog.model_id), "%s", id);
    remove_dialog.opened_ns = SDL_GetTicksNS();
    remove_dialog.closing_ns = 0;
    remove_dialog.input_armed = false;
    if (app->preferences) app->preferences->render_dirty = true;
}

void yokipet_preferences_remove_dialog_close(YokiPetApp *app) {
    if (!yokipet_preferences_remove_dialog_active(app) ||
        remove_dialog.closing_ns) return;
    remove_dialog.closing_ns = SDL_GetTicksNS();
    if (app->preferences) app->preferences->render_dirty = true;
}

void yokipet_preferences_remove_dialog_clear(const YokiPetApp *app) {
    if (!app || remove_dialog.app == app)
        memset(&remove_dialog, 0, sizeof(remove_dialog));
}

static bool button(YokiPetApp *app, struct nk_context *context,
    struct nk_command_buffer *canvas, struct nk_rect bounds, const char *label,
    bool danger, YokiPetUIPalette p, float opacity, bool enabled) {
    bool hover = enabled && nk_input_is_mouse_hovering_rect(&context->input, bounds);
    struct nk_color background = danger ?
        (hover ? p.danger : p.danger_background) : (hover ? p.hover : p.field);
    struct nk_color foreground = danger ? (hover ? nk_rgb(255, 255, 255) :
        p.danger) : (hover ? p.accent : p.text);
    nk_fill_rect(canvas, bounds, 10, alpha(background, opacity));
    nk_stroke_rect(canvas, bounds, 10, 1, alpha(danger ? p.danger :
        (hover ? p.accent : p.border_subtle), opacity));
    centered(canvas, bounds, label, app->preferences->ui.caption_font,
        alpha(foreground, opacity));
    if (hover) yokipet_ui_cursor_hover_rect(context, bounds,
        YOKIPET_UI_CURSOR_POINTER);
    return hit(context, bounds, enabled);
}

static bool close_button(YokiPetApp *app, struct nk_context *context,
    struct nk_command_buffer *canvas, struct nk_rect panel,
    YokiPetUIPalette p, float opacity, bool enabled) {
    struct nk_rect bounds = nk_rect(panel.x + panel.w - 52,
        panel.y + 17, 32, 32);
    bool hover = enabled && nk_input_is_mouse_hovering_rect(&context->input, bounds);
    nk_fill_rect(canvas, bounds, 8, alpha(hover ? p.hover : p.field, opacity));
    yokipet_preferences_icon_draw(app->preferences, canvas,
        YOKIPET_UI_ICON_CLOSE, nk_rect(bounds.x + 7,
        bounds.y + 7, 18, 18), alpha(hover ? p.accent : p.muted, opacity));
    if (hover) yokipet_ui_cursor_hover_rect(context, bounds,
        YOKIPET_UI_CURSOR_POINTER);
    return hit(context, bounds, enabled);
}

static void remove_model(YokiPetApp *app) {
    YokiPetError error = {0};
    if (yokipet_app_remove_model(app, remove_dialog.model_id,
        &error) != YOKIPET_OK) {
        yokipet_preferences_notice_show(app, error.message, true);
    } else {
        yokipet_preferences_notice_show(app, tr(app,
            "pages.preference.model.hints.deleteSuccess",
            "Deleted successfully"), false);
    }
    yokipet_preferences_remove_dialog_close(app);
}

void yokipet_preferences_remove_dialog_draw(YokiPetApp *app,
    struct nk_context *context) {
    if (!yokipet_preferences_remove_dialog_active(app)) return;
    yokipet_ui_cursor_reset(context);
    struct nk_rect region = nk_window_get_bounds(context);
    float width = NK_MIN(420.0f, region.w - 48.0f), height = 202.0f;
    YokiPetOverlayFrame frame = yokipet_preferences_overlay_frame(
        region, width, height, remove_dialog.opened_ns, remove_dialog.closing_ns);
    if (frame.finished) {
        yokipet_preferences_remove_dialog_clear(app);
        return;
    }
    YokiPetUIPalette p = yokipet_ui_palette(yokipet_ui_dark(context));
    yokipet_preferences_overlay_draw(context, region, &frame, p);
    bool closing = remove_dialog.closing_ns != 0;
    float opacity = closing ? frame.visibility : 1.0f;
    struct nk_command_buffer *canvas = nk_window_get_canvas(context);
    nk_fill_rect(canvas, frame.panel, 18, alpha(p.surface, opacity));
    nk_stroke_rect(canvas, frame.panel, 18, 1, alpha(p.border, opacity));
    text(canvas, nk_rect(frame.panel.x + 20, frame.panel.y + 21,
        frame.panel.w - 74, 24), tr(app, "native.delete", "Delete"),
        app->preferences->ui.label_font, alpha(p.text, opacity));
    text(canvas, nk_rect(frame.panel.x + 20, frame.panel.y + 75,
        frame.panel.w - 40, 44), tr(app,
        "pages.preference.model.hints.deleteModel",
        "Delete this custom model?"), app->preferences->ui.body_font,
        alpha(p.text, opacity));
    const char *cancel = tr(app, "native.cancel", "Cancel");
    const char *remove = tr(app, "native.delete", "Delete");
    struct nk_rect remove_bounds = nk_rect(frame.panel.x + frame.panel.w - 108,
        frame.panel.y + frame.panel.h - 56, 88, 36);
    struct nk_rect cancel_bounds = nk_rect(remove_bounds.x - 98,
        remove_bounds.y, 88, 36);
    bool enabled = !closing && yokipet_preferences_overlay_input_ready(
        context, &remove_dialog.input_armed);
    bool close = close_button(app, context, canvas, frame.panel,
        p, opacity, enabled);
    if (button(app, context, canvas, cancel_bounds, cancel, false,
        p, opacity, enabled)) close = true;
    if (button(app, context, canvas, remove_bounds, remove, true,
        p, opacity, enabled)) remove_model(app);
    bool outside = hit(context, region, enabled) &&
        !nk_input_is_mouse_hovering_rect(&context->input, frame.panel);
    if (close || outside) yokipet_preferences_remove_dialog_close(app);
    if (frame.visibility < 1.0f || closing) app->preferences->render_dirty = true;
}
