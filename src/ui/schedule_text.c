#include "schedule_text.h"
#include "ui_font.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "yokipet/file.h"
#include "yokipet/path.h"

#define SCHEDULE_ATLAS_SIZE 1024
#define SCHEDULE_GLYPH_CAP 1024
#define SCHEDULE_FONT_SIZE 20.0f

static void *schedule_allocate(nk_handle userdata, void *old, nk_size size) {
    (void)userdata;
    if (size == 0) {
        free(old);
        return NULL;
    }
    return realloc(old, (size_t)size);
}

static void schedule_release(nk_handle userdata, void *pointer) {
    (void)userdata;
    free(pointer);
}

static struct nk_allocator schedule_allocator = {
    {0}, schedule_allocate, schedule_release};

static void destroy_atlas(YokiPetScheduleFont *font) {
    if (font->texture) {
        glDeleteTextures(1, &font->texture);
        font->texture = 0;
    }
    font->pen_x = 2;
    font->pen_y = 2;
    font->row_height = 0;
    font->glyph_count = 0;
    font->pixel_size = 0;
    font->raster_scale = 0.0f;
}

void yokipet_schedule_font_reset(YokiPetScheduleFont *font) {
    if (!font) return;
    destroy_atlas(font);
    free(font->data);
    memset(font, 0, sizeof(*font));
}

static bool create_atlas(YokiPetScheduleFont *font, int pixel_size,
    float raster_scale) {
    glGenTextures(1, &font->texture);
    if (!font->texture) return false;
    glBindTexture(GL_TEXTURE_2D, font->texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    void *empty = calloc((size_t)SCHEDULE_ATLAS_SIZE * SCHEDULE_ATLAS_SIZE, 4);
    if (!empty) {
        glDeleteTextures(1, &font->texture);
        font->texture = 0;
        return false;
    }
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, SCHEDULE_ATLAS_SIZE,
        SCHEDULE_ATLAS_SIZE, 0, GL_RGBA, GL_UNSIGNED_BYTE, empty);
    free(empty);
    font->atlas_size = SCHEDULE_ATLAS_SIZE;
    font->pen_x = 2;
    font->pen_y = 2;
    font->row_height = 0;
    font->glyph_count = 0;
    font->pixel_size = pixel_size;
    font->raster_scale = raster_scale;
    return glGetError() == GL_NO_ERROR;
}

bool yokipet_schedule_font_load(YokiPetScheduleFont *font) {
    if (!font) return false;
    if (font->ready) return true;
    if (font->failed) return false;
    char path[YOKIPET_PATH_CAP];
    const char *found = font->prefer_korean ? yokipet_ui_system_korean_font(path, sizeof(path)) : NULL;
    if (!found) found = yokipet_ui_system_font(path, sizeof(path), true);
    if (!found) {
        font->failed = true;
        return false;
    }
    FILE *file = yokipet_file_open(path, "rb");
    if (!file) {
        font->failed = true;
        return false;
    }
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        font->failed = true;
        return false;
    }
    long length = ftell(file);
    if (length <= 0 || fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        font->failed = true;
        return false;
    }
    unsigned char *data = malloc((size_t)length);
    if (!data || fread(data, 1, (size_t)length, file) != (size_t)length) {
        free(data);
        fclose(file);
        font->failed = true;
        return false;
    }
    fclose(file);
    int offset = stbtt_GetFontOffsetForIndex(data, 0);
    memset(&font->info, 0, sizeof(font->info));
    font->info.userdata = &schedule_allocator;
    if (offset < 0 || !stbtt_InitFont(&font->info, data, offset)) {
        free(data);
        font->failed = true;
        return false;
    }
    font->info.userdata = &schedule_allocator;
    font->data = data;
    font->data_size = (size_t)length;
    font->ready = true;
    return true;
}

static YokiPetScheduleGlyph *find_glyph(YokiPetScheduleFont *font,
    uint32_t codepoint) {
    for (int i = 0; i < font->glyph_count; ++i)
        if (font->glyphs[i].codepoint == codepoint) return &font->glyphs[i];
    return NULL;
}

static void upload_glyph(YokiPetScheduleFont *font, int x, int y,
    int width, int height, const unsigned char *bitmap) {
    unsigned char *rgba = malloc((size_t)width * (size_t)height * 4);
    if (!rgba) return;
    for (int i = 0; i < width * height; ++i) {
        rgba[i * 4] = 255;
        rgba[i * 4 + 1] = 255;
        rgba[i * 4 + 2] = 255;
        rgba[i * 4 + 3] = bitmap ? bitmap[i] : 0;
    }
    glBindTexture(GL_TEXTURE_2D, font->texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, width, height, GL_RGBA,
        GL_UNSIGNED_BYTE, rgba);
    free(rgba);
}

static YokiPetScheduleGlyph *rasterize_glyph(YokiPetScheduleFont *font,
    uint32_t codepoint) {
    if (!font->texture || font->glyph_count >= SCHEDULE_GLYPH_CAP) return NULL;
    float pixel_scale = stbtt_ScaleForPixelHeight(&font->info,
        (float)font->pixel_size);
    int advance = 0, bearing = 0;
    stbtt_GetCodepointHMetrics(&font->info, (int)codepoint, &advance, &bearing);
    int width = 0, height = 0, offset_x = 0, offset_y = 0;
    unsigned char *bitmap = stbtt_GetCodepointBitmap(&font->info, 0,
        pixel_scale, (int)codepoint, &width, &height, &offset_x, &offset_y);
    if (width > 0 && height > 0) {
        int padding = 1;
        if (font->pen_x + width + padding > font->atlas_size) {
            font->pen_x = padding;
            font->pen_y += font->row_height + padding;
            font->row_height = 0;
        }
        if (font->pen_y + height + padding > font->atlas_size) {
            int pixel_size = font->pixel_size;
            float scale = font->raster_scale;
            destroy_atlas(font);
            if (!create_atlas(font, pixel_size, scale)) {
                stbtt_FreeBitmap(bitmap, &schedule_allocator);
                return NULL;
            }
        }
        int x = font->pen_x;
        int y = font->pen_y;
        upload_glyph(font, x, y, width, height, bitmap);
        font->pen_x += width + padding;
        if (height > font->row_height) font->row_height = height;
        YokiPetScheduleGlyph *glyph = &font->glyphs[font->glyph_count++];
        memset(glyph, 0, sizeof(*glyph));
        glyph->codepoint = codepoint;
        glyph->x = x;
        glyph->y = y;
        glyph->width = width;
        glyph->height = height;
        glyph->offset_x = (float)offset_x / font->raster_scale;
        glyph->offset_y = (float)offset_y / font->raster_scale;
        glyph->advance = (float)advance * pixel_scale / font->raster_scale;
        stbtt_FreeBitmap(bitmap, &schedule_allocator);
        return glyph;
    }
    stbtt_FreeBitmap(bitmap, &schedule_allocator);
    if (font->glyph_count >= SCHEDULE_GLYPH_CAP) return NULL;
    YokiPetScheduleGlyph *glyph = &font->glyphs[font->glyph_count++];
    memset(glyph, 0, sizeof(*glyph));
    glyph->codepoint = codepoint;
    glyph->advance = (float)advance * pixel_scale / font->raster_scale;
    return glyph;
}

static bool ensure_atlas(YokiPetScheduleFont *font, float raster_scale) {
    if (!yokipet_schedule_font_load(font)) return false;
    int pixel_size = (int)(SCHEDULE_FONT_SIZE * raster_scale + .5f);
    if (pixel_size < 6) pixel_size = 6;
    if (font->texture && font->pixel_size == pixel_size &&
        SDL_fabsf(font->raster_scale - raster_scale) < .01f) return true;
    destroy_atlas(font);
    return create_atlas(font, pixel_size, raster_scale);
}

static YokiPetScheduleGlyph *glyph_for(YokiPetScheduleFont *font,
    uint32_t codepoint) {
    YokiPetScheduleGlyph *glyph = find_glyph(font, codepoint);
    return glyph ? glyph : rasterize_glyph(font, codepoint);
}

static bool decode(const char **cursor, uint32_t *codepoint) {
    int length = (int)strlen(*cursor);
    nk_rune rune = 0;
    int consumed = nk_utf_decode(*cursor, &rune, length);
    if (consumed <= 0) return false;
    *codepoint = rune;
    *cursor += consumed;
    return true;
}

float yokipet_schedule_text_width(YokiPetScheduleFont *font,
    const char *text, float size, float raster_scale) {
    if (!font || !text || !text[0]) return 0.0f;
    if (!ensure_atlas(font, raster_scale)) return 0.0f;
    float factor = size / SCHEDULE_FONT_SIZE;
    float total = 0.0f;
    const char *cursor = text;
    uint32_t codepoint = 0;
    while (*cursor && decode(&cursor, &codepoint)) {
        YokiPetScheduleGlyph *glyph = glyph_for(font, codepoint);
        if (glyph) total += glyph->advance * factor;
    }
    return total;
}

bool yokipet_schedule_text_draw(YokiPetScheduleFont *font,
    struct nk_command_buffer *canvas, struct nk_rect bounds,
    const char *text, float size, float raster_scale, struct nk_color color,
    bool center) {
    if (!font || !canvas || !text || !text[0]) return false;
    if (!ensure_atlas(font, raster_scale)) return false;
    int ascent = 0, descent = 0, line_gap = 0;
    stbtt_GetFontVMetrics(&font->info, &ascent, &descent, &line_gap);
    float factor = size / SCHEDULE_FONT_SIZE;
    float pixel_scale = stbtt_ScaleForPixelHeight(&font->info,
        (float)font->pixel_size);
    float ascent_pixels = (float)ascent * pixel_scale / raster_scale * factor;
    float descent_pixels = (float)descent * pixel_scale / raster_scale * factor;
    float baseline = bounds.y + (bounds.h - (ascent_pixels - descent_pixels)) *
        .5f + ascent_pixels;
    float pen_x = bounds.x;
    if (center) {
        float width = yokipet_schedule_text_width(font, text, size,
            raster_scale);
        pen_x += (bounds.w - width) * .5f;
    }
    const char *cursor = text;
    uint32_t codepoint = 0;
    while (*cursor && decode(&cursor, &codepoint)) {
        YokiPetScheduleGlyph *glyph = glyph_for(font, codepoint);
        if (!glyph) continue;
        if (glyph->width > 0 && glyph->height > 0) {
            struct nk_image image = nk_subimage_id((int)font->texture,
                (nk_ushort)font->atlas_size, (nk_ushort)font->atlas_size,
                nk_recti(glyph->x, glyph->y, glyph->width, glyph->height));
            nk_draw_image(canvas, nk_rect(pen_x + glyph->offset_x * factor,
                baseline + glyph->offset_y * factor,
                (float)glyph->width / raster_scale * factor,
                (float)glyph->height / raster_scale * factor), &image, color);
        }
        pen_x += glyph->advance * factor;
    }
    return true;
}

void yokipet_schedule_text_fit(YokiPetScheduleFont *font, const char *text,
    float size, float raster_scale, float width, char *output,
    size_t capacity) {
    if (!output || !capacity) return;
    output[0] = '\0';
    if (!text || !text[0] || width <= 0.0f) return;
    float actual = yokipet_schedule_text_width(font, text, size,
        raster_scale);
    if (actual <= width) {
        snprintf(output, capacity, "%s", text);
        return;
    }
    static const char ellipsis[] = "\xE2\x80\xA6";
    float ellipsis_width = yokipet_schedule_text_width(font, ellipsis, size,
        raster_scale);
    float limit = width - ellipsis_width;
    if (limit <= 0.0f) return;
    const char *cursor = text;
    uint32_t codepoint = 0;
    size_t used = 0;
    float total = 0.0f;
    while (*cursor && decode(&cursor, &codepoint)) {
        YokiPetScheduleGlyph *glyph = glyph_for(font, codepoint);
        if (!glyph) continue;
        float advance = glyph->advance * (size / SCHEDULE_FONT_SIZE);
        if (total + advance > limit) break;
        total += advance;
        size_t length = (size_t)(cursor - text) - used;
        if (used + length + sizeof(ellipsis) > capacity) break;
        memcpy(output + used, text + used, length);
        used += length;
        output[used] = '\0';
    }
    if (used > 0 && used + sizeof(ellipsis) <= capacity) {
        memcpy(output + used, ellipsis, sizeof(ellipsis));
    }
}
