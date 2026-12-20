#include "color_board_internal.h"

#include <stdlib.h>
#include <string.h>

const int yokipet_board_limits[BOARD_VARIANTS] = {6, 10, 20, 30};

/* Pack the SDL crop into the same owned RGBA buffer as a file preview.
   Nearest sampling avoids inventing new colors along edges on large screens. */
static bool preview_selection(SDL_Surface *src, YokiPetImage *img) {
    if (!src || !src->pixels || src->w <= 0 || src->h <= 0) return false;
    int w = src->w, h = src->h, longest = SDL_max(w,h);
    if (longest > YOKIPET_IMAGE_PREVIEW_MAX) {
        w = SDL_max(1, (int)((int64_t)w * YOKIPET_IMAGE_PREVIEW_MAX / longest));
        h = SDL_max(1, (int)((int64_t)h * YOKIPET_IMAGE_PREVIEW_MAX / longest));
    }
    unsigned char *pixels = malloc((size_t)w * h * 4);
    if (!pixels) return false;
    SDL_Surface *dst = SDL_CreateSurfaceFrom(w,h,SDL_PIXELFORMAT_RGBA32,pixels,w*4);
    bool ok = dst && SDL_SetSurfaceBlendMode(src,SDL_BLENDMODE_NONE) &&
        SDL_BlitSurfaceScaled(src,NULL,dst,NULL,SDL_SCALEMODE_NEAREST);
    SDL_DestroySurface(dst);
    if (!ok) {
        free(pixels);
        return false;
    }
    img->pixels = pixels;
    img->width = w;
    img->height = h;
    return true;
}

/* The worker owns its input and output exclusively until the main thread
   joins it. It never references a window, an OpenGL context or the library. */
static int SDLCALL analyze(void *data) {
    BoardImageJob *job = data;
    YokiPetImage *img = &job->image;
    bool ready = job->selection ? preview_selection(job->selection, img) :
        yokipet_image_load_preview(job->path, img);
    SDL_DestroySurface(job->selection);
    job->selection = NULL;
    if (ready) {
        for (int i = 0; i < BOARD_VARIANTS; ++i) {
            YokiPetSwatches *card = &job->variants[i];
            card->count = yokipet_palette_extract(img->pixels, img->width,
                img->height, yokipet_board_limits[i], card->colors);
            if (!card->count) break;
        }
    }
    SDL_SetAtomicInt(&job->done, 1);
    return 0;
}

static void discard(BoardImageJob *job) {
    yokipet_image_free(&job->image);
    SDL_DestroySurface(job->selection);
    SDL_free(job->path);
    free(job);
}

void yokipet_board_request_image(YokiPetColorBoard *b, const char *path, SDL_Surface *selection) {
    if ((!selection && (!path || !*path)) || b->job || b->modal || b->down.action ||
        b->sampling || b->browsing) {
        SDL_DestroySurface(selection);
        return;
    }
    yokipet_board_stop_edit(b);
    b->editing = false;
    yokipet_board_motion_stop(b);
    yokipet_board_turn(b,BC_TAB,BOARD_IMAGE,0);
    b->dirty = true;
    b->toast_until = 0;
    BoardImageJob *job = calloc(1, sizeof(*job));
    if (job) {
        job->selection = selection;
        if (!selection) job->path = SDL_strdup(path);
        if (selection || job->path) job->thread = SDL_CreateThread(analyze, "palette", job);
        if (job->thread) {
            b->job = job;
            return;
        }
        discard(job);
    } else SDL_DestroySurface(selection);
    yokipet_board_toast(b, path ? "badImage" : "snipFailed");
}

void yokipet_board_check_image(YokiPetColorBoard *b) {
    BoardImageJob *job = b->job;
    if (!job || !SDL_GetAtomicInt(&job->done)) return;
    SDL_WaitThread(job->thread, NULL);
    if (job->variants[BOARD_VARIANTS-1].count) {
        yokipet_image_free(&b->image);
        b->image = job->image;
        memset(&job->image, 0, sizeof(job->image));
        for (int i=0; i<BOARD_VARIANTS; ++i)
            if (b->choice.card == &b->variants[i]) b->choice = (BoardChoice){0};
        memcpy(b->variants, job->variants, sizeof(b->variants));
        b->image_upload = true;
    } else yokipet_board_toast(b, job->image.pixels ? "noColors" : job->path ? "badImage" : "snipFailed");
    discard(job);
    b->job = NULL;
    b->dirty = true;
}

void yokipet_board_drop_image(YokiPetColorBoard *b) {
    if (b->job) {
        SDL_WaitThread(b->job->thread, NULL);
        discard(b->job);
        b->job = NULL;
    }
    yokipet_image_free(&b->image);
}
