#ifndef YOKIPET_UI_BACKEND_H
#define YOKIPET_UI_BACKEND_H

#include "yokipet/gl_api.h"
#include <SDL3/SDL.h>
#include "nuklear_config.h"
#include <stdint.h>

/* An animated layer uses the enclosing clip; keep this handle alive through
   yokipet_ui_render. The translation never modifies layout or input. */
typedef struct YokiPetUISlide {
    unsigned int first;
    float dx;
} YokiPetUISlide;
void yokipet_ui_slide_begin(struct nk_command_buffer *canvas, YokiPetUISlide *slide, float dx);
void yokipet_ui_slide_end(struct nk_command_buffer *canvas, YokiPetUISlide *slide);

typedef enum YokiPetUICursor {
    YOKIPET_UI_CURSOR_DEFAULT,
    YOKIPET_UI_CURSOR_POINTER,
    YOKIPET_UI_CURSOR_TEXT,
    YOKIPET_UI_CURSOR_RESIZE_EW
} YokiPetUICursor;

typedef struct YokiPetUIBackend {
    struct YokiPetUIBackend *next;
    SDL_Window *window;
    float layout_scale;
    float raster_scale;
    YokiPetGL gl;
    struct nk_context context;
    struct nk_font_atlas atlas;
    struct nk_buffer commands;
    struct nk_draw_null_texture null_texture;
    GLuint program;
    GLint texture_location;
    GLint projection_location;
    GLuint vao;
    GLuint vbo;
    GLuint ebo;
    GLuint font_texture;
    /* The sidebar avatar is converted after the immediate-mode layout returns. */
    GLuint avatar_texture;
    float avatar_angle;
    GLuint resize_cache_texture;
    int resize_cache_width;
    int resize_cache_height;
    unsigned resize_cache_presentations;
    unsigned resize_cache_failures;
    int font_atlas_width;
    int font_atlas_height;
    const struct nk_user_font *caption_font;
    const struct nk_user_font *body_font;
    const struct nk_user_font *label_font;
    const struct nk_user_font *heading_font;
    const struct nk_user_font *hero_font;
    nk_rune *latin_glyph_ranges;
    nk_rune *cjk_glyph_ranges;
    nk_rune *korean_glyph_ranges;
    void *vertices;
    void *elements;
    size_t vertex_capacity;
    size_t element_capacity;
    size_t last_vertex_bytes;
    size_t last_element_bytes;
    /* GL object names and paint lifetimes belong to one window. */
    struct YokiPetUIPaintTexture *paint_cache;
    uint64_t paint_frame_marker;
    unsigned last_draw_commands;
    unsigned last_draw_elements;
    int last_convert_result;
    GLenum last_gl_error;
    unsigned nonzero_alpha_vertices;
    unsigned max_alpha;
    uint64_t last_left_click_ns;
    int last_left_click_x;
    int last_left_click_y;
    bool custom_font_loaded;
    bool font_probe_loaded;
    bool font_path_found;
    bool font_file_loaded;
    bool dark_theme;
    bool live_resize_fast;
    bool frame_building;
    bool double_click_down;
    SDL_Cursor *default_cursor;
    SDL_Cursor *pointer_cursor;
    SDL_Cursor *text_cursor;
    SDL_Cursor *resize_ew_cursor;
    YokiPetUICursor requested_cursor;
} YokiPetUIBackend;

bool yokipet_ui_init(YokiPetUIBackend *ui, SDL_Window *window,
    const char *body_font_path, const char *body_fallback_path,
    const char *body_korean_fallback_path, const char *heading_font_path,
    const char *heading_fallback_path,
    const char *heading_korean_fallback_path,
    const nk_rune *glyph_ranges, float layout_scale, float raster_scale,
    YokiPetError *error);
void yokipet_ui_destroy(YokiPetUIBackend *ui);
bool yokipet_ui_shortcut_name(const SDL_KeyboardEvent *event, bool reference, char *shortcut);
void yokipet_ui_input_begin(YokiPetUIBackend *ui);
void yokipet_ui_input_end(YokiPetUIBackend *ui);
bool yokipet_ui_event(YokiPetUIBackend *ui, const SDL_Event *event);
void yokipet_ui_render(YokiPetUIBackend *ui);
bool yokipet_ui_resize_cache_capture(YokiPetUIBackend *ui);
bool yokipet_ui_resize_cache_present(YokiPetUIBackend *ui);
void yokipet_ui_resize_cache_destroy(YokiPetUIBackend *ui);
bool yokipet_ui_frame_valid(const YokiPetUIBackend *ui);
YokiPetUIBackend *yokipet_ui_backend_for_context(
    const struct nk_context *context);
float yokipet_ui_display_layout_scale(SDL_DisplayID display);
void yokipet_ui_query_window_scale(SDL_Window *window,
    float *layout_scale, float *raster_scale);
void yokipet_ui_logical_size(const YokiPetUIBackend *ui,
    float *width, float *height);
const struct nk_user_font *yokipet_ui_caption_font(
    const struct nk_context *context);
const struct nk_user_font *yokipet_ui_body_font(
    const struct nk_context *context);
const struct nk_user_font *yokipet_ui_label_font(
    const struct nk_context *context);
const struct nk_user_font *yokipet_ui_heading_font(
    const struct nk_context *context);
const struct nk_user_font *yokipet_ui_hero_font(
    const struct nk_context *context);
void yokipet_ui_cursor_begin(YokiPetUIBackend *ui);
void yokipet_ui_cursor_apply(YokiPetUIBackend *ui);
void yokipet_ui_cursor_destroy(YokiPetUIBackend *ui);
void yokipet_ui_cursor_reset(struct nk_context *context);
void yokipet_ui_cursor_hover_rect(struct nk_context *context,
    struct nk_rect bounds, YokiPetUICursor cursor);
void yokipet_ui_cursor_hover_widget(struct nk_context *context,
    YokiPetUICursor cursor);

SDL_HitTestResult yokipet_ui_resize_hit(const SDL_Point *point, int width, int height, int edge);

#endif
