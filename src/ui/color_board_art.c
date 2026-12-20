#include "color_board_internal.h"
#include <SDL3/SDL_opengl.h>
#include <math.h>
#include <stdlib.h>

static void upload(unsigned int *texture, const unsigned char *data, int w, int h, bool replace) {
    if (!data) return;
    if (!*texture) {
        glGenTextures(1, texture);
        glBindTexture(GL_TEXTURE_2D, *texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        replace = true;
    } else glBindTexture(GL_TEXTURE_2D, *texture);
    if (replace) glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    else glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, data);
    glBindTexture(GL_TEXTURE_2D, 0);
}

#define WHEEL_SIDE 448

/* Ring and triangle use the same coordinates as hit-testing. The triangle
   mixes white, black and the pure hue linearly in sRGB, as in an HSB picker. */
static void wheel(YokiPetColorBoard *b) {
    BoardWheelColor color = yokipet_board_wheel_color(b);
    if (b->wheel_texture && b->wheel_hue == color.hsb.h) return;
    /* The hue ring never changes. A drag only recolors the triangle. */
    bool first = !b->wheel_pixels;
    if (first) b->wheel_pixels = calloc(WHEEL_SIDE * WHEEL_SIDE, 4);
    unsigned char *data = b->wheel_pixels;
    if (!data) return;
    uint32_t pure = yokipet_palette_rgb((YokiPetHSB){color.hsb.h, 1, 1});
    const float radius = WHEEL_SIDE * .5f;
    for (int j = 0; j < WHEEL_SIDE; ++j) {
        for (int i = 0; i < WHEEL_SIDE; ++i) {
            float x = (i + .5f) / radius - 1, y = (j + .5f) / radius - 1;
            float d2 = x*x + y*y;
            unsigned char *pixel = data + (j * WHEEL_SIDE + i) * 4;
            if (d2 > .76f * .76f) {
                if (!first) continue;
                float d = sqrtf(d2);
                float a = .5f + fminf(1 - d, d - BOARD_RING_INNER) * radius;
                if (a <= 0) continue;
                float hue = atan2f(-y, x) * (180 / BOARD_PI);
                uint32_t rgb = yokipet_palette_rgb((YokiPetHSB){hue, 1, 1});
                for (int ch = 0; ch < 3; ++ch) pixel[ch] = (unsigned char)(rgb >> (16 - ch * 8));
                pixel[3] = (unsigned char)(255 * fminf(a, 1));
            } else {
                x /= BOARD_TRIANGLE;
                y /= BOARD_TRIANGLE;
                float c = (x + .5f) / 1.5f;
                float white = (1 - c - y / .8660254f) * .5f;
                float black = 1 - c - white;
                float a = .5f + fminf(c, fminf(white, black)) * 1.5f * radius * BOARD_TRIANGLE;
                if (a <= 0) continue;
                for (int ch = 0; ch < 3; ++ch) {
                    float v = (float)((pure >> (16 - ch * 8)) & 255);
                    pixel[ch] = (unsigned char)SDL_clamp(white * 255 + c * v + .5f, 0, 255);
                }
                pixel[3] = (unsigned char)(255 * fminf(a, 1));
            }
        }
    }
    upload(&b->wheel_texture, data, WHEEL_SIDE, WHEEL_SIDE, false);
    b->wheel_hue = color.hsb.h;
}

static void mixer_art(YokiPetColorBoard *b) {
    BoardMixer *m = &b->mixer;
    if (m->mode == MIX_WHEEL) {
        wheel(b);
        return;
    }
    yokipet_board_prepare_mixer(b);
    if (m->mode != MIX_TONE || (m->rendered && m->texture)) return;
    enum { width = 500, height = 368 };
    if (!m->pixels) m->pixels = malloc(width * height * 4);
    if (!m->pixels) return;
    yokipet_tone_render(&m->field,m->pixels,width,height);
    upload(&m->texture,m->pixels,width,height,false);
    m->rendered = true;
}

void yokipet_board_upload_art(YokiPetColorBoard *b) {
    if (b->tab == BOARD_MIX) mixer_art(b);
    if (b->tab == BOARD_PAD) {
        yokipet_board_pad_prepare(&b->pad);
        if (b->pad.upload) {
            upload(&b->pad_texture, b->pad.pixels, BOARD_PAD_WIDTH, BOARD_PAD_HEIGHT, false);
            b->pad.upload = false;
        }
    }
    if (b->tab == BOARD_IMAGE && b->image_upload) {
        upload(&b->image_texture, b->image.pixels, b->image.width, b->image.height, true);
        b->image_upload = false;
    }
}
