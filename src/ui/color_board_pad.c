#include "color_board_internal.h"
#include "yokipet/file.h"
#include "yokipet/path.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stb_image.h>
#include <stb_image_write.h>

#define PAD_BYTES (BOARD_PAD_WIDTH * BOARD_PAD_HEIGHT * 4u)

static void load_pad(BoardPad *pad) {
    pad->pixels = calloc(1, PAD_BYTES);
    if (!pad->pixels) return;
    pad->upload = true;
    if (!pad->path[0] || yokipet_path_is_missing(pad->path)) return;
    FILE *file = yokipet_file_open(pad->path, "rb");
    unsigned char *decoded = NULL;
    if (file) {
        int w, h, channels;
        if (stbi_info_from_file(file, &w, &h, &channels) &&
            w == BOARD_PAD_WIDTH && h == BOARD_PAD_HEIGHT) {
            rewind(file);
            decoded = stbi_load_from_file(file, &w, &h, &channels, STBI_rgb_alpha);
        }
        fclose(file);
    }
    if (decoded) {
        memcpy(pad->pixels, decoded, PAD_BYTES);
        stbi_image_free(decoded);
    } else pad->locked = true;
}

typedef struct PadWriter { FILE *file; bool failed; } PadWriter;
static void write_bytes(void *ctx, void *data, int size) {
    PadWriter *out = ctx;
    if (fwrite(data, 1, (size_t)size, out->file) != (size_t)size) out->failed = true;
}

bool yokipet_board_pad_save(BoardPad *pad) {
    if (!pad->pixels || pad->locked || !pad->path[0]) return false;
    char temp[YOKIPET_PATH_CAP + 8];
    SDL_snprintf(temp, sizeof(temp), "%s.tmp", pad->path);
    PadWriter out = {yokipet_file_open(temp, "wb"), false};
    if (!out.file) return false;
    int ok = stbi_write_png_to_func(write_bytes, &out, BOARD_PAD_WIDTH, BOARD_PAD_HEIGHT,
        4, pad->pixels, BOARD_PAD_WIDTH * 4);
    if (fclose(out.file) || !ok || out.failed || !yokipet_file_replace(temp, pad->path, true)) {
        yokipet_file_remove(temp);
        return false;
    }
    pad->changed = false;
    return true;
}

void yokipet_board_pad_free(BoardPad *pad) {
    free(pad->pixels);
    for (int i = 0; i < pad->depth; ++i) free(pad->history[i]);
    memset(pad, 0, sizeof(*pad));
}

static bool checkpoint(BoardPad *pad) {
    unsigned char *prev;
    if (pad->depth == BOARD_UNDO) {
        prev = pad->history[0];
        memmove(pad->history, pad->history + 1, (BOARD_UNDO - 1) * sizeof(prev));
        --pad->depth;
    } else prev = malloc(PAD_BYTES);
    if (!prev) return false;
    memcpy(prev, pad->pixels, PAD_BYTES);
    pad->history[pad->depth++] = prev;
    return true;
}

void yokipet_board_pad_undo(YokiPetColorBoard *b) {
    BoardPad *pad = &b->pad;
    if (!pad->depth || pad->painting) return;
    free(pad->pixels);
    pad->pixels = pad->history[--pad->depth];
    pad->upload = true;
    yokipet_board_dirty(b, true);
}

void yokipet_board_pad_clear(YokiPetColorBoard *b) {
    BoardPad *pad = &b->pad;
    if (!pad->pixels || pad->painting || !checkpoint(pad)) return;
    memset(pad->pixels, 0, PAD_BYTES);
    pad->upload = true;
    yokipet_board_dirty(b, true);
}

/* Rasterize the complete segment, even when a tablet sends widely spaced
   points. Alpha is kept separate so the white paper cannot tint the sample. */
static void stroke(BoardPad *pad, float x, float y, uint32_t rgb) {
    float dx = x - pad->x, dy = y - pad->y;
    float length_sq = dx * dx + dy * dy;
    float r = pad->diameter; /* two raster pixels per logical pixel */
    int left = SDL_max(0, (int)floorf(fminf(x, pad->x) - r - 1));
    int top = SDL_max(0, (int)floorf(fminf(y, pad->y) - r - 1));
    int right = SDL_min(BOARD_PAD_WIDTH, (int)ceilf(fmaxf(x, pad->x) + r + 1));
    int bottom = SDL_min(BOARD_PAD_HEIGHT, (int)ceilf(fmaxf(y, pad->y) + r + 1));
    for (int j = top; j < bottom; ++j) {
        for (int i = left; i < right; ++i) {
            float px = i + .5f - pad->x, py = j + .5f - pad->y;
            float t = length_sq > 0 ? SDL_clamp((px * dx + py * dy) / length_sq, 0.f, 1.f) : 0;
            px -= dx * t;
            py -= dy * t;
            float coverage = r + .5f - sqrtf(px * px + py * py);
            if (coverage <= 0) continue;
            if (coverage > 1) coverage = 1;
            unsigned char *p = pad->pixels + ((size_t)j * BOARD_PAD_WIDTH + i) * 4;
            if (pad->tool == BC_ERASER) {
                p[3] = (unsigned char)(p[3] * (1 - coverage) + .5f);
                if (!p[3]) p[0] = p[1] = p[2] = 0;
            } else {
                float remaining = (1 - coverage) * p[3] / 255.0f, a = coverage + remaining;
                for (int ch = 0; ch < 3; ++ch) {
                    float v = (float)((rgb >> (16 - ch * 8)) & 255);
                    p[ch] = (unsigned char)((v * coverage + p[ch] * remaining) / a + .5f);
                }
                p[3] = (unsigned char)(255 * a + .5f);
            }
        }
    }
    pad->x = x;
    pad->y = y;
    pad->upload = true;
}

uint32_t yokipet_board_pad_pixel(const BoardPad *pad, int x, int y) {
    if (!pad->pixels) return 0xffffff;
    x = SDL_clamp(x,0,BOARD_PAD_WIDTH-1);
    y = SDL_clamp(y,0,BOARD_PAD_HEIGHT-1);
    const unsigned char *p = pad->pixels+(y*BOARD_PAD_WIDTH+x)*4;
    return p[3] ? ((uint32_t)p[0]<<16) | ((uint32_t)p[1]<<8) | p[2] : 0xffffff;
}

uint32_t yokipet_board_pad_sample(const YokiPetColorBoard *b, float x, float y) {
    struct nk_rect r = b->down.rect;
    if (r.w<=0 || r.h<=0) return 0xffffff;
    return yokipet_board_pad_pixel(&b->pad,(int)((x-r.x)*BOARD_PAD_WIDTH/r.w),
        (int)((y-r.y)*BOARD_PAD_HEIGHT/r.h));
}

void yokipet_board_pad_start(YokiPetColorBoard *b) {
    BoardPad *pad = &b->pad;
    if (!pad->pixels) load_pad(pad);
    pad->x = (b->mx - b->down.rect.x) * 2;
    pad->y = (b->my - b->down.rect.y) * 2;
}

void yokipet_board_pad_move(YokiPetColorBoard *b, bool release) {
    BoardPad *pad = &b->pad;
    if (!pad->pixels) return;
    if (pad->tool == BC_PICK) {
        if (release) yokipet_board_use(b,yokipet_board_pad_sample(b,b->mx,b->my),true);
        return;
    }
    float x = (b->mx - b->down.rect.x) * 2, y = (b->my - b->down.rect.y) * 2;
    float dx = x - pad->x, dy = y - pad->y;
    if (!pad->painting) {
        bool tap = dx * dx + dy * dy < 25;
        if (!release && tap) return;
        int px = SDL_clamp((int)pad->x, 0, BOARD_PAD_WIDTH - 1);
        int py = SDL_clamp((int)pad->y, 0, BOARD_PAD_HEIGHT - 1);
        const unsigned char *p = pad->pixels + (py * BOARD_PAD_WIDTH + px) * 4;
        if (tap && p[3] && pad->tool == BC_BRUSH) {
            yokipet_board_use(b, yokipet_board_pad_pixel(pad,px,py),true);
            return;
        }
        if (!checkpoint(pad)) return;
        pad->painting = true;
    }
    stroke(pad, x, y, b->book.foreground);
    b->dirty = true;
}

void yokipet_board_pad_end(YokiPetColorBoard *b) {
    if (!b->pad.painting) return;
    if (b->pad.tool == BC_BRUSH) {
        yokipet_palette_remember(&b->book, b->book.foreground);
        yokipet_board_dirty(b, false);
    }
    b->pad.painting = false;
    yokipet_board_dirty(b, true);
}

void yokipet_board_pad_prepare(BoardPad *pad) {
    if (!pad->pixels) load_pad(pad);
}
