#ifndef YOKIPET_UI_CATIME_H
#define YOKIPET_UI_CATIME_H

#include <stdbool.h>
#include "nuklear_config.h"

#define YOKIPET_UI_MARGIN 8.0f
#define YOKIPET_UI_HEADER_HEIGHT 56.0f
#define YOKIPET_UI_SIDEBAR_WIDTH 184.0f
#define YOKIPET_UI_SIDEBAR_NARROW 152.0f
#define YOKIPET_UI_SETTINGS_HEADER 72.0f
#define YOKIPET_UI_LOGO_CORNER_RATIO .5f

typedef struct YokiPetUIPalette {
    struct nk_color background;
    struct nk_color surface;
    struct nk_color surface_glass;
    struct nk_color field;
    struct nk_color border;
    struct nk_color border_subtle;
    struct nk_color text;
    struct nk_color muted;
    struct nk_color accent;
    struct nk_color accent_text;
    struct nk_color accent_hover;
    struct nk_color accent_pressed;
    struct nk_color pink;
    struct nk_color pink_hover;
    struct nk_color lavender;
    struct nk_color violet;
    struct nk_color lavender_wash;
    struct nk_color shadow;
    struct nk_color hover;
    struct nk_color hover_pink;
    struct nk_color selection;
    struct nk_color danger;
    struct nk_color danger_background;
    bool effects;
} YokiPetUIPalette;

YokiPetUIPalette yokipet_ui_palette(bool dark);
bool yokipet_ui_dark(const struct nk_context *context);
void yokipet_ui_apply_theme(struct nk_context *context, bool dark);
void yokipet_ui_shell_draw(struct nk_context *context, float width,
    float height, bool dark, bool native_frame);
typedef void (*YokiPetUIIconDraw)(void *userdata,
    struct nk_command_buffer *canvas, int icon, struct nk_rect bounds,
    struct nk_color color);
typedef enum YokiPetButtonStyle {
    BTN_QUIET, BTN_ROSE, BTN_LILAC, BTN_OUTLINE, BTN_DANGER, BTN_DISABLED
} YokiPetButtonStyle;

void yokipet_ui_card(struct nk_context *context, struct nk_rect bounds, YokiPetUIPalette p);
struct nk_rect yokipet_ui_segment(struct nk_rect track, int count, float index);
void yokipet_ui_segments(struct nk_context *context, struct nk_rect track,
    YokiPetUIPalette p, int count, float position, int hovered);
struct nk_color yokipet_ui_button_face(struct nk_context *context, struct nk_rect bounds,
    YokiPetUIPalette p, YokiPetButtonStyle style, bool hover, float opacity);
struct nk_color yokipet_ui_action(struct nk_context *context, const char *id,
    struct nk_rect bounds, YokiPetUIPalette p, YokiPetButtonStyle style, bool hover, float opacity);
bool yokipet_ui_header(struct nk_context *context, const char *title,
    const struct nk_user_font *font, unsigned int logo_texture,
    bool *title_clicked, bool interactive, bool dark);
bool yokipet_ui_content_header(struct nk_context *context,
    const char *title, int icon, bool interactive, bool dark);
void yokipet_ui_tabs(struct nk_context *context, const char *const *labels,
    const int *icons, int count, int *active, bool interactive, bool dark,
    bool compact_spacing, float available_height,
    YokiPetUIIconDraw draw_icon, void *icon_userdata);
void yokipet_ui_set_icons(YokiPetUIIconDraw draw_icon,
    void *icon_userdata);
bool yokipet_ui_draw_icon(struct nk_command_buffer *canvas, int icon,
    struct nk_rect bounds, struct nk_color color);
void yokipet_ui_fallback_icon(struct nk_command_buffer *canvas,
    int icon, struct nk_rect bounds, struct nk_color color);
float yokipet_ui_sidebar_width(float window_width);
float yokipet_ui_page_inset(float width, float minimum);
bool yokipet_ui_close_hit(float x, float y, float width);
bool yokipet_ui_title_link_hit(float x, float y, float width);
bool yokipet_ui_title_drag_hit(float x, float y, float width);

#endif
