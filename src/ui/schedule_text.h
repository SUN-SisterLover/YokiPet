#ifndef YOKIPET_SCHEDULE_TEXT_H
#define YOKIPET_SCHEDULE_TEXT_H

#include "nuklear_config.h"
#include <stb_truetype.h>

#include <stdbool.h>
#include <stdint.h>

typedef struct YokiPetScheduleGlyph {
    uint32_t codepoint;
    int x;
    int y;
    int width;
    int height;
    float offset_x;
    float offset_y;
    float advance;
} YokiPetScheduleGlyph;

typedef struct YokiPetScheduleFont {
    unsigned char *data;
    size_t data_size;
    struct stbtt_fontinfo info;
    bool ready;
    bool failed;
    bool prefer_korean;
    unsigned int texture;
    int atlas_size;
    int pen_x;
    int pen_y;
    int row_height;
    int pixel_size;
    float raster_scale;
    YokiPetScheduleGlyph glyphs[1024];
    int glyph_count;
} YokiPetScheduleFont;

void yokipet_schedule_font_reset(YokiPetScheduleFont *font);
bool yokipet_schedule_font_load(YokiPetScheduleFont *font);
float yokipet_schedule_text_width(YokiPetScheduleFont *font,
    const char *text, float size, float raster_scale);
bool yokipet_schedule_text_draw(YokiPetScheduleFont *font,
    struct nk_command_buffer *canvas, struct nk_rect bounds,
    const char *text, float size, float raster_scale, struct nk_color color,
    bool center);
void yokipet_schedule_text_fit(YokiPetScheduleFont *font, const char *text,
    float size, float raster_scale, float width, char *output,
    size_t capacity);

#endif
