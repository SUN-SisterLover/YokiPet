#include "ui_backend.h"
#include "ui_font_atlas.h"
#include "ui_paint.h"
#include "ui_animation.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>


typedef struct UIVertex {
    float position[2];
    float uv[2];
    nk_byte color[4];
} UIVertex;

/* Translate only the vertices emitted between these two commands. Both
   pages stay at native resolution without reading back the framebuffer. */
static void slide_mark(void *buffer, short x, short y, unsigned short w, unsigned short h, nk_handle data) {
    (void)x; (void)y; (void)w; (void)h;
    struct nk_draw_list *list = buffer;
    YokiPetUISlide *slide = data.ptr;
    slide->first = list->vertex_count;
}

static void slide_apply(void *buffer, short x, short y, unsigned short w, unsigned short h, nk_handle data) {
    (void)x; (void)y; (void)w; (void)h;
    struct nk_draw_list *list = buffer;
    YokiPetUISlide *slide = data.ptr;
    if (list->config.vertex_size != sizeof(UIVertex) ||
        list->vertex_count > list->vertices->allocated / sizeof(UIVertex)) return;
    UIVertex *vertices = nk_buffer_memory(list->vertices);
    for (unsigned int i=slide->first; i<list->vertex_count; ++i)
        vertices[i].position[0] += slide->dx;
}

void yokipet_ui_slide_begin(struct nk_command_buffer *canvas, YokiPetUISlide *slide, float dx) {
    slide->first = (unsigned int)-1;
    slide->dx = dx;
    nk_push_custom(canvas,canvas->clip,slide_mark,nk_handle_ptr(slide));
}

void yokipet_ui_slide_end(struct nk_command_buffer *canvas, YokiPetUISlide *slide) {
    nk_push_custom(canvas,canvas->clip,slide_apply,nk_handle_ptr(slide));
}

static const char *vertex_source =
    "#version 330 core\n"
    "layout(location=0) in vec2 Position;layout(location=1) in vec2 TexCoord;"
    "layout(location=2) in vec4 Color;uniform mat4 Projection;"
    "out vec2 FragUV;out vec4 FragColor;"
    "void main(){FragUV=TexCoord;FragColor=Color;gl_Position=Projection*vec4(Position,0,1);}";
static const char *fragment_source =
    "#version 330 core\n"
    "in vec2 FragUV;in vec4 FragColor;uniform sampler2D Texture;out vec4 OutColor;"
    "void main(){OutColor=FragColor*texture(Texture,FragUV);}";
static YokiPetUIBackend *backends;

static void register_backend(YokiPetUIBackend *ui) {
    ui->next = backends;
    backends = ui;
}

static void unregister_backend(YokiPetUIBackend *ui) {
    YokiPetUIBackend **slot = &backends;
    while (*slot && *slot != ui) slot = &(*slot)->next;
    if (*slot) *slot = ui->next;
}

static void clipboard_copy(nk_handle user, const char *text, int length) {
    (void)user;
    if (!text || length <= 0) return;
    char *copy = malloc((size_t)length + 1);
    if (!copy) return;
    memcpy(copy, text, (size_t)length);
    copy[length] = '\0';
    SDL_SetClipboardText(copy);
    free(copy);
}

static void clipboard_paste(nk_handle user, struct nk_text_edit *edit) {
    (void)user;
    char *text = SDL_GetClipboardText();
    if (text) {
        nk_textedit_paste(edit, text, nk_strlen(text));
        SDL_free(text);
    }
}

static bool create_device(YokiPetUIBackend *ui, YokiPetError *error) {
    if (!yokipet_gl_load(&ui->gl, error)) return false;
    ui->program = yokipet_gl_program(&ui->gl, vertex_source, fragment_source, error);
    if (!ui->program) return false;
    ui->texture_location = ui->gl.uniform_location(ui->program, "Texture");
    ui->projection_location = ui->gl.uniform_location(ui->program, "Projection");
    ui->gl.gen_vertex_arrays(1, &ui->vao);
    ui->gl.bind_vertex_array(ui->vao);
    ui->gl.gen_buffers(1, &ui->vbo);
    ui->gl.gen_buffers(1, &ui->ebo);
    ui->gl.bind_buffer(GL_ARRAY_BUFFER, ui->vbo);
    ui->gl.bind_buffer(GL_ELEMENT_ARRAY_BUFFER, ui->ebo);
    ui->gl.enable_attribute(0);
    ui->gl.attribute_pointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(UIVertex),
        (void *)offsetof(UIVertex, position));
    ui->gl.enable_attribute(1);
    ui->gl.attribute_pointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(UIVertex),
        (void *)offsetof(UIVertex, uv));
    ui->gl.enable_attribute(2);
    ui->gl.attribute_pointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(UIVertex),
        (void *)offsetof(UIVertex, color));
    return true;
}

bool yokipet_ui_init(YokiPetUIBackend *ui, SDL_Window *window,
    const char *body_font_path, const char *body_fallback_path,
    const char *body_korean_fallback_path, const char *heading_font_path,
    const char *heading_fallback_path,
    const char *heading_korean_fallback_path,
    const nk_rune *glyph_ranges, float layout_scale, float raster_scale,
    YokiPetError *error) {
    memset(ui, 0, sizeof(*ui));
    ui->window = window;
    ui->layout_scale = layout_scale;
    ui->raster_scale = raster_scale;
    ui->vertex_capacity = 256 * 1024;
    ui->element_capacity = 96 * 1024;
    ui->vertices = malloc(ui->vertex_capacity);
    ui->elements = malloc(ui->element_capacity);
    if (!ui->vertices || !ui->elements || !nk_init_default(&ui->context, NULL) ||
        !create_device(ui, error) || !yokipet_ui_font_atlas_create(ui,
            body_font_path, body_fallback_path, body_korean_fallback_path,
            heading_font_path, heading_fallback_path,
            heading_korean_fallback_path, glyph_ranges, raster_scale)) {
        if (error && !error->message[0]) yokipet_error_set(error,
            YOKIPET_ERROR_MEMORY, "Preferences UI resources could not be created");
        yokipet_ui_destroy(ui);
        return false;
    }
    nk_buffer_init_default(&ui->commands);
    register_backend(ui);
    ui->context.clip.copy = clipboard_copy;
    ui->context.clip.paste = clipboard_paste;
    return true;
}

void yokipet_ui_destroy(YokiPetUIBackend *ui) {
    if (!ui) return;
    yokipet_ui_animations_reset(&ui->context);
    unregister_backend(ui);
    yokipet_ui_paint_destroy(ui);
    yokipet_ui_resize_cache_destroy(ui);
    if (ui->atlas.permanent.alloc) yokipet_ui_font_atlas_destroy(ui);
    nk_buffer_free(&ui->commands);
    nk_free(&ui->context);
    if (ui->font_texture) glDeleteTextures(1, &ui->font_texture);
    if (ui->vbo) ui->gl.delete_buffers(1, &ui->vbo);
    if (ui->ebo) ui->gl.delete_buffers(1, &ui->ebo);
    if (ui->vao) ui->gl.delete_vertex_arrays(1, &ui->vao);
    if (ui->program) ui->gl.delete_program(ui->program);
    free(ui->vertices);
    free(ui->elements);
    memset(ui, 0, sizeof(*ui));
}

static void convert(YokiPetUIBackend *ui) {
    static const struct nk_draw_vertex_layout_element layout[] = {
        {NK_VERTEX_POSITION, NK_FORMAT_FLOAT, offsetof(UIVertex, position)},
        {NK_VERTEX_TEXCOORD, NK_FORMAT_FLOAT, offsetof(UIVertex, uv)},
        {NK_VERTEX_COLOR, NK_FORMAT_R8G8B8A8, offsetof(UIVertex, color)},
        {NK_VERTEX_LAYOUT_END}
    };
    struct nk_convert_config config = {0};
    config.vertex_layout = layout;
    config.vertex_size = sizeof(UIVertex);
    config.vertex_alignment = NK_ALIGNOF(UIVertex);
    config.tex_null = ui->null_texture;
    config.global_alpha = 1.0f;
    config.circle_segment_count = 36;
    config.curve_segment_count = 36;
    config.arc_segment_count = 36;
    config.shape_AA = NK_ANTI_ALIASING_ON;
    config.line_AA = NK_ANTI_ALIASING_ON;
    struct nk_buffer vertices, elements;
    nk_buffer_init_fixed(&vertices, ui->vertices, ui->vertex_capacity);
    nk_buffer_init_fixed(&elements, ui->elements, ui->element_capacity);
    ui->last_convert_result = nk_convert(&ui->context,
        &ui->commands, &vertices, &elements, &config);
    ui->last_vertex_bytes = vertices.allocated;
    ui->last_element_bytes = elements.allocated;
    if (vertices.allocated >= sizeof(UIVertex)) {
        const UIVertex *sample = ui->vertices;
        size_t count = vertices.allocated / sizeof(*sample);
        ui->nonzero_alpha_vertices = 0; ui->max_alpha = 0;
        for (size_t i = 0; i < count; ++i) {
            if (sample[i].color[3]) ui->nonzero_alpha_vertices++;
            if (sample[i].color[3] > ui->max_alpha) ui->max_alpha = sample[i].color[3];
        }
    }
    ui->gl.bind_buffer(GL_ARRAY_BUFFER, ui->vbo);
    ui->gl.buffer_data(GL_ARRAY_BUFFER, (GLsizeiptr)vertices.allocated,
        ui->vertices, GL_STREAM_DRAW);
    ui->gl.bind_buffer(GL_ELEMENT_ARRAY_BUFFER, ui->ebo);
    ui->gl.buffer_data(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)elements.allocated,
        ui->elements, GL_STREAM_DRAW);
}

void yokipet_ui_render(YokiPetUIBackend *ui) {
    int pixel_width, pixel_height;
    float width = 0.0f, height = 0.0f;
    yokipet_ui_logical_size(ui, &width, &height);
    SDL_GetWindowSizeInPixels(ui->window, &pixel_width, &pixel_height);
    float projection[4][4] = {{2.0f / width, 0, 0, 0}, {0, -2.0f / height, 0, 0},
        {0, 0, -1, 0}, {-1, 1, 0, 1}};
    yokipet_gl_clear_errors();
    convert(ui);
    glViewport(0, 0, pixel_width, pixel_height);
    glEnable(GL_BLEND);
    ui->gl.blend_equation(GL_FUNC_ADD);
    ui->gl.blend_func_separate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA,
        GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_SCISSOR_TEST);
    ui->gl.use_program(ui->program);
    ui->gl.uniform_1i(ui->texture_location, 0);
    ui->gl.uniform_matrix_4fv(ui->projection_location, 1, GL_FALSE, &projection[0][0]);
    ui->gl.active_texture(GL_TEXTURE0);
    ui->gl.bind_vertex_array(ui->vao);
    const struct nk_draw_command *command;
    const nk_draw_index *offset = NULL;
    float sx = pixel_width / width, sy = pixel_height / height;
    ui->last_draw_commands = 0;
    ui->last_draw_elements = 0;
    nk_draw_foreach(command, &ui->context, &ui->commands) {
        if (!command->elem_count) continue;
        ui->last_draw_commands++;
        ui->last_draw_elements += command->elem_count;
        glBindTexture(GL_TEXTURE_2D, (GLuint)command->texture.id);
        glScissor((GLint)(command->clip_rect.x * sx),
            (GLint)((height - command->clip_rect.y - command->clip_rect.h) * sy),
            (GLsizei)(command->clip_rect.w * sx), (GLsizei)(command->clip_rect.h * sy));
        glDrawElements(GL_TRIANGLES, (GLsizei)command->elem_count,
            sizeof(nk_draw_index) == 2 ? GL_UNSIGNED_SHORT : GL_UNSIGNED_INT, offset);
        offset += command->elem_count;
    }
    nk_clear(&ui->context);
    nk_buffer_clear(&ui->commands);
    glDisable(GL_SCISSOR_TEST);
    ui->last_gl_error = glGetError();
}

bool yokipet_ui_frame_valid(const YokiPetUIBackend *ui) {
    return ui && ui->last_convert_result == NK_CONVERT_SUCCESS &&
        ui->last_vertex_bytes && ui->last_element_bytes &&
        ui->last_draw_commands && ui->last_draw_elements &&
        ui->nonzero_alpha_vertices && ui->max_alpha &&
        ui->font_probe_loaded &&
        ui->last_gl_error == GL_NO_ERROR;
}

YokiPetUIBackend *yokipet_ui_backend_for_context(
    const struct nk_context *context) {
    if (!context) return NULL;
    for (YokiPetUIBackend *ui = backends; ui; ui = ui->next)
        if (context == &ui->context) return ui;
    return NULL;
}

static const YokiPetUIBackend *backend(const struct nk_context *context) {
    return yokipet_ui_backend_for_context(context);
}

const struct nk_user_font *yokipet_ui_caption_font(
    const struct nk_context *context) {
    const YokiPetUIBackend *ui = backend(context);
    return ui && ui->caption_font ? ui->caption_font : context->style.font;
}

const struct nk_user_font *yokipet_ui_body_font(
    const struct nk_context *context) {
    const YokiPetUIBackend *ui = backend(context);
    return ui && ui->body_font ? ui->body_font : context->style.font;
}

const struct nk_user_font *yokipet_ui_label_font(
    const struct nk_context *context) {
    const YokiPetUIBackend *ui = backend(context);
    return ui && ui->label_font ? ui->label_font : context->style.font;
}

const struct nk_user_font *yokipet_ui_heading_font(
    const struct nk_context *context) {
    const YokiPetUIBackend *ui = backend(context);
    return ui && ui->heading_font ? ui->heading_font : context->style.font;
}

const struct nk_user_font *yokipet_ui_hero_font(
    const struct nk_context *context) {
    const YokiPetUIBackend *ui = backend(context);
    return ui && ui->hero_font ? ui->hero_font : context->style.font;
}

SDL_HitTestResult yokipet_ui_resize_hit(const SDL_Point *point, int width, int height, int edge) {
    bool left = point->x < edge, right = point->x >= width - edge;
    bool top = point->y < edge, bottom = point->y >= height - edge;
    if (top && left) return SDL_HITTEST_RESIZE_TOPLEFT;
    if (top && right) return SDL_HITTEST_RESIZE_TOPRIGHT;
    if (bottom && left) return SDL_HITTEST_RESIZE_BOTTOMLEFT;
    if (bottom && right) return SDL_HITTEST_RESIZE_BOTTOMRIGHT;
    if (top) return SDL_HITTEST_RESIZE_TOP;
    if (right) return SDL_HITTEST_RESIZE_RIGHT;
    if (bottom) return SDL_HITTEST_RESIZE_BOTTOM;
    if (left) return SDL_HITTEST_RESIZE_LEFT;
    return SDL_HITTEST_NORMAL;
}
