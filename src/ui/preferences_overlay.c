#include "preferences_overlay.h"
#include "ui_animation.h"
#include "ui_paint.h"

#include <SDL3/SDL.h>

enum { OVERLAY_OPEN_MS = 200, OVERLAY_CLOSE_MS = 180 };

bool yokipet_preferences_overlay_input_ready(struct nk_context *context,
    bool *armed) {
    if (!context || !armed) return false;
    if (*armed) return true;
    const struct nk_mouse_button *left =
        &context->input.mouse.buttons[NK_BUTTON_LEFT];
    if (!left->down && !left->clicked) *armed = true;
    return false;
}

struct nk_color yokipet_preferences_overlay_alpha(
    struct nk_color color, float visibility) {
    color.a = (nk_byte)(color.a * NK_CLAMP(0.0f, visibility, 1.0f) + .5f);
    return color;
}

YokiPetOverlayFrame yokipet_preferences_overlay_frame(
    struct nk_rect region, float width, float height, uint64_t opened_ns,
    uint64_t closing_ns) {
    uint64_t now = SDL_GetTicksNS();
    float visibility = 1.0f, close = 0.0f;
    bool finished = false;
    if (!yokipet_ui_motion_enabled()) {
        finished = closing_ns != 0;
    } else if (closing_ns) {
        float progress = (float)(now - closing_ns) /
            (OVERLAY_CLOSE_MS * 1000000.0f);
        finished = progress >= 1.0f;
        close = yokipet_ui_ease(YOKIPET_UI_EASE_STANDARD,
            NK_CLAMP(0.0f, progress, 1.0f));
        visibility = 1.0f - close;
    } else if (opened_ns) {
        float progress = (float)(now - opened_ns) /
            (OVERLAY_OPEN_MS * 1000000.0f);
        visibility = yokipet_ui_ease(YOKIPET_UI_EASE_STANDARD,
            NK_CLAMP(0.0f, progress, 1.0f));
    }
    float scale = 1.0f - .015f * close;
    float panel_width = width * scale, panel_height = height * scale;
    YokiPetOverlayFrame frame = {
        .panel = nk_rect(region.x + (region.w - panel_width) * .5f,
            region.y + (region.h - panel_height) * .5f + 6.0f * close,
            panel_width, panel_height),
        .visibility = visibility, .close_amount = close, .finished = finished};
    return frame;
}

void yokipet_preferences_overlay_draw(struct nk_context *context,
    struct nk_rect region, const YokiPetOverlayFrame *frame,
    YokiPetUIPalette palette) {
    struct nk_command_buffer *canvas = nk_window_get_canvas(context);
    bool dark = yokipet_ui_dark(context);
    struct nk_color veil = dark ? nk_rgba(26,17,33,128) : nk_rgba(67,48,67,67);
    nk_push_scissor(canvas,region);
    nk_fill_rect(canvas,region,0,yokipet_ui_color_alpha(veil,frame->visibility));
    struct nk_color shade = palette.shadow;
    shade.a = dark ? 105 : 44;
    if (palette.effects) yokipet_ui_paint_shadow(context,frame->panel,20,0,6,16,0,
        yokipet_ui_color_alpha(shade,frame->visibility));
    yokipet_ui_paint_panel(context,frame->panel,20,
        yokipet_ui_color_alpha(palette.surface,frame->visibility),
        yokipet_ui_color_alpha(palette.border_subtle,frame->visibility));
}
