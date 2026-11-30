#include "preferences_shortcut_clear.h"
#include "ui_animation.h"
#include "ui_backend.h"
#include "ui_paint.h"

#include <stdio.h>

bool yokipet_pref_shortcut_clear(struct nk_context *context,
    struct nk_command_buffer *canvas, const char *id, struct nk_rect bounds,
    YokiPetUIPalette p, float opacity, bool enabled) {
    if (!enabled) return false;
    bool hover = nk_input_is_mouse_hovering_rect(&context->input, bounds);
    char animation_id[128];
    snprintf(animation_id, sizeof(animation_id), "shortcut-clear-%s", id);
    float amount = yokipet_ui_animate_eased(context, animation_id,
        hover ? 1.0f : 0.0f, 150, YOKIPET_UI_EASE_STANDARD);
    struct nk_color color = yokipet_ui_color_alpha(
        yokipet_ui_color_mix(p.muted, p.accent, amount), opacity);
    float x = bounds.x + bounds.w * .5f, y = bounds.y + bounds.h * .5f;
    nk_stroke_line(canvas, x - 4, y - 4, x + 4, y + 4, 1.5f, color);
    nk_stroke_line(canvas, x + 4, y - 4, x - 4, y + 4, 1.5f, color);
    if (hover) yokipet_ui_cursor_hover_rect(context, bounds,
        YOKIPET_UI_CURSOR_POINTER);
    return hover && nk_input_is_mouse_click_in_rect(&context->input,
        NK_BUTTON_LEFT, bounds);
}
