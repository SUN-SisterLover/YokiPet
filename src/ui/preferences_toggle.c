#include "preferences_controls.h"
#include "ui_animation.h"
#include "ui_backend.h"
#include "ui_catime.h"
#include "ui_paint.h"

#include <stdio.h>

bool yokipet_pref_control_toggle(struct nk_context *context,
    const char *id, bool *value) {
    struct nk_rect cell;
    if (nk_widget(&cell, context) == NK_WIDGET_INVALID) return false;
    const float width = 48.0f, height = 26.0f, inset = 3.0f;
    struct nk_rect track = nk_rect(cell.x + cell.w - width - 3.0f,
        cell.y + (cell.h - height) * .5f, width, height);
    struct nk_rect interaction = nk_rect(cell.x + cell.w - 64.0f, cell.y, 64.0f, cell.h);
    bool hover = nk_input_is_mouse_hovering_rect(&context->input, interaction);
    bool changed = hover && nk_input_is_mouse_click_in_rect(&context->input,
        NK_BUTTON_LEFT, interaction);
    if (changed) *value = !*value;
    float progress = yokipet_ui_animate_eased(context, id,
        *value ? 1.0f : 0.0f, 200.0f, YOKIPET_UI_EASE_SPRING);
    char hover_id[80];
    snprintf(hover_id, sizeof(hover_id), "toggle-hover-%s", id);
    float hover_amount = yokipet_ui_animate_eased(context, hover_id,
        hover ? 1.0f : 0.0f, 110.0f, YOKIPET_UI_EASE_STANDARD);
    YokiPetUIPalette p = yokipet_ui_palette(yokipet_ui_dark(context));
    struct nk_color on = yokipet_ui_color_mix(p.pink, p.pink_hover, hover_amount);
    struct nk_color off = p.effects
        ? yokipet_ui_color_mix(p.surface, p.muted, .18f + .14f * hover_amount) : p.field;
    struct nk_color edge = p.effects
        ? yokipet_ui_color_mix(p.surface, p.muted, .23f + .15f * hover_amount) : p.text;
    yokipet_ui_paint_rounded_surface(context, track, height * .5f,
        yokipet_ui_color_mix(edge, on, progress));
    struct nk_rect fill = nk_rect(track.x + 1, track.y + 1, width - 2, height - 2);
    yokipet_ui_paint_rounded_surface(context, fill, fill.h * .5f,
        yokipet_ui_color_mix(off, on, progress));

    float diameter = height - 2.0f * inset;
    struct nk_rect knob = nk_rect(track.x + inset + (width - height) * NK_CLAMP(-.04f,progress,1.04f),
        track.y + inset, diameter, diameter);
    if (p.effects)
        yokipet_ui_paint_shadow(context, knob, diameter * .5f, 0, 1, 3, 0, nk_rgba(114, 75, 94, 52));
    struct nk_color thumb = p.effects ? p.accent_text
        : yokipet_ui_color_mix(p.text, p.accent_text, progress);
    yokipet_ui_paint_rounded_surface(context, knob, diameter * .5f, thumb);
    if (hover) yokipet_ui_cursor_hover_rect(context, interaction,
        YOKIPET_UI_CURSOR_POINTER);
    return changed;
}
