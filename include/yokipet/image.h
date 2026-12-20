#ifndef YOKIPET_IMAGE_H
#define YOKIPET_IMAGE_H

#include "yokipet/common.h"

typedef struct SDL_Surface SDL_Surface;

typedef struct YokiPetImage {
    unsigned char *pixels;
    int width;
    int height;
    SDL_Surface *surface;
    bool pixels_stbi;
} YokiPetImage;

#ifdef __cplusplus
extern "C" {
#endif

YokiPetResult yokipet_image_load(const char *path, YokiPetImage *image,
    YokiPetError *error);
/* RGBA8 pixels for local analysis. No GPU or window required. */
#define YOKIPET_IMAGE_PREVIEW_MAX 2048
bool yokipet_image_load_preview(const char *path, YokiPetImage *image);
void yokipet_image_free(YokiPetImage *image);
unsigned int yokipet_image_texture(const char *path, int *width, int *height,
    YokiPetError *error);
unsigned int yokipet_image_texture_thumbnail(const char *path, int max_width,
    int max_height, int *width, int *height, YokiPetError *error);
unsigned int yokipet_image_surface_thumbnail(SDL_Surface *rgba, int max_width, int max_height,
    int *width, int *height, YokiPetError *error);
unsigned int yokipet_image_texture_resampled(const char *path,
    int max_width, int max_height, float rounding, int *width, int *height,
    YokiPetError *error);

#ifdef __cplusplus
}
#endif

#endif
