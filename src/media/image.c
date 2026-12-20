#include "yokipet/file.h"
#include "yokipet/image.h"
#include "yokipet/path.h"

#ifdef _WIN32
#define COBJMACROS
#include <objbase.h>
#include <wincodec.h>
#include <windows.h>
#endif
#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#include <stb_image.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
static wchar_t *wide_path(const char *path) {
    int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
        path, -1, NULL, 0);
    wchar_t *wide = count > 0 ? malloc((size_t)count * sizeof(*wide)) : NULL;
    if (wide && !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
        path, -1, wide, count)) {
        free(wide);
        return NULL;
    }
    return wide;
}

static bool wic_scaled_image(const char *path, YokiPetImage *image,
    UINT max_width, UINT max_height) {
    memset(image, 0, sizeof(*image));
    HRESULT initialized = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    bool uninitialize = initialized == S_OK || initialized == S_FALSE;
    if (FAILED(initialized) && initialized != RPC_E_CHANGED_MODE) return false;
    IWICImagingFactory *factory = NULL;
    IWICBitmapDecoder *decoder = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    IWICBitmapScaler *scaler = NULL;
    IWICFormatConverter *converter = NULL;
    wchar_t *wide = wide_path(path);
    HRESULT result = wide ? CoCreateInstance(&CLSID_WICImagingFactory, NULL,
        CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&factory) : E_FAIL;
    if (SUCCEEDED(result)) result = IWICImagingFactory_CreateDecoderFromFilename(factory,
        wide, NULL, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder);
    if (SUCCEEDED(result)) result = IWICBitmapDecoder_GetFrame(decoder, 0, &frame);
    UINT source_width = 0, source_height = 0;
    if (SUCCEEDED(result)) result = IWICBitmapFrameDecode_GetSize(frame,
        &source_width, &source_height);
    UINT target_width = source_width, target_height = source_height;
    if (max_width && max_height &&
        (source_width > max_width || source_height > max_height)) {
        if ((uint64_t)max_width * source_height <=
            (uint64_t)max_height * source_width) {
            target_width = max_width;
            target_height = (UINT)((uint64_t)source_height * max_width / source_width);
        } else {
            target_height = max_height;
            target_width = (UINT)((uint64_t)source_width * max_height / source_height);
        }
        if (!target_width) target_width = 1;
        if (!target_height) target_height = 1;
        if (SUCCEEDED(result)) result = IWICImagingFactory_CreateBitmapScaler(factory, &scaler);
        if (SUCCEEDED(result)) result = IWICBitmapScaler_Initialize(scaler,
            (IWICBitmapSource *)frame, target_width, target_height,
            WICBitmapInterpolationModeFant);
    }
    IWICBitmapSource *source = scaler ? (IWICBitmapSource *)scaler :
        (IWICBitmapSource *)frame;
    if (SUCCEEDED(result)) result = IWICImagingFactory_CreateFormatConverter(factory, &converter);
    if (SUCCEEDED(result)) result = IWICFormatConverter_Initialize(converter, source,
        &GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, NULL, 0,
        WICBitmapPaletteTypeCustom);
    size_t stride = (size_t)target_width * 4;
    size_t bytes = stride * target_height;
    unsigned char *pixels = bytes <= UINT_MAX ? malloc(bytes) : NULL;
    if (SUCCEEDED(result) && pixels) result = IWICFormatConverter_CopyPixels(converter,
        NULL, (UINT)stride, (UINT)bytes, pixels);
    bool ok = SUCCEEDED(result) && pixels;
    if (ok) {
        image->pixels = pixels;
        image->width = (int)target_width;
        image->height = (int)target_height;
    } else free(pixels);
    if (converter) IWICFormatConverter_Release(converter);
    if (scaler) IWICBitmapScaler_Release(scaler);
    if (frame) IWICBitmapFrameDecode_Release(frame);
    if (decoder) IWICBitmapDecoder_Release(decoder);
    if (factory) IWICImagingFactory_Release(factory);
    free(wide);
    if (uninitialize) CoUninitialize();
    return ok;
}
#endif

YokiPetResult yokipet_image_load(const char *path, YokiPetImage *image,
    YokiPetError *error) {
    if (!path || !image) return YOKIPET_ERROR_ARGUMENT;
    memset(image, 0, sizeof(*image));
    int channels;
    FILE *file = yokipet_file_open(path, "rb");
    image->pixels = file ? stbi_load_from_file(file, &image->width,
        &image->height, &channels, STBI_rgb_alpha) : NULL;
    image->pixels_stbi = image->pixels != NULL;
    if (file) fclose(file);
    if (!image->pixels) {
        yokipet_error_set(error, YOKIPET_ERROR_IO, "Cannot decode image: %s", path);
        return YOKIPET_ERROR_IO;
    }
    image->surface = SDL_CreateSurfaceFrom(image->width, image->height,
        SDL_PIXELFORMAT_RGBA32, image->pixels, image->width * 4);
    if (!image->surface) {
        yokipet_image_free(image);
        yokipet_error_set(error, YOKIPET_ERROR_PLATFORM, "Cannot create image surface");
        return YOKIPET_ERROR_PLATFORM;
    }
    return YOKIPET_OK;
}

bool yokipet_image_load_preview(const char *path, YokiPetImage *image) {
    uint64_t bytes = 0;
    if (!path || !image || !yokipet_path_file_size(path, &bytes) ||
        !bytes || bytes > 256u * 1024u * 1024u) return false;
    memset(image, 0, sizeof(*image));
#ifdef _WIN32
    if (wic_scaled_image(path, image, YOKIPET_IMAGE_PREVIEW_MAX, YOKIPET_IMAGE_PREVIEW_MAX)) return true;
#endif
    FILE *file = yokipet_file_open(path, "rb");
    if (!file) return false;
    int w = 0, h = 0, channels = 0;
    if (stbi_info_from_file(file, &w, &h, &channels) &&
        w > 0 && h > 0 && w <= 16384 && h <= 16384 && w <= (16 * 1024 * 1024) / h) {
        rewind(file);
        image->pixels = stbi_load_from_file(file, &image->width, &image->height,
            &channels, STBI_rgb_alpha);
        image->pixels_stbi = image->pixels != NULL;
    }
    fclose(file);
    return image->pixels != NULL;
}

void yokipet_image_free(YokiPetImage *image) {
    if (!image) return;
    if (image->surface) SDL_DestroySurface(image->surface);
    if (image->pixels) {
        if (image->pixels_stbi) stbi_image_free(image->pixels);
        else free(image->pixels);
    }
    memset(image, 0, sizeof(*image));
}

static unsigned int upload(const YokiPetImage *image) {
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, image->width, image->height,
        0, GL_RGBA, GL_UNSIGNED_BYTE, image->pixels);
    return texture;
}

unsigned int yokipet_image_texture(const char *path, int *width, int *height,
    YokiPetError *error) {
    YokiPetImage image;
    if (yokipet_image_load(path, &image, error) != YOKIPET_OK) return 0;
    GLuint texture = upload(&image);
    if (width) *width = image.width;
    if (height) *height = image.height;
    yokipet_image_free(&image);
    return texture;
}

unsigned int yokipet_image_texture_thumbnail(const char *path, int max_width,
    int max_height, int *width, int *height, YokiPetError *error) {
    YokiPetImage image;
#ifdef _WIN32
    if (max_width > 0 && max_height > 0 && wic_scaled_image(path, &image,
        (UINT)max_width, (UINT)max_height)) {
        GLuint texture = upload(&image);
        if (width) *width = image.width;
        if (height) *height = image.height;
        yokipet_image_free(&image);
        return texture;
    }
#endif
    if (yokipet_image_load(path, &image, error) != YOKIPET_OK) return 0;
    GLuint texture = yokipet_image_surface_thumbnail(image.surface, max_width, max_height, width, height, error);
    yokipet_image_free(&image);
    return texture;
}

/* RGBA32 surfaces produced by the image loader and the desktop selector. */
unsigned int yokipet_image_surface_thumbnail(SDL_Surface *rgba, int max_width, int max_height,
    int *width, int *height, YokiPetError *error) {
    if (!rgba || rgba->format != SDL_PIXELFORMAT_RGBA32) {
        yokipet_error_set(error, YOKIPET_ERROR_ARGUMENT, "Expected an RGBA image");
        return 0;
    }
    SDL_Surface *scaled = NULL;
    if (max_width > 0 && max_height > 0 && (rgba->w > max_width || rgba->h > max_height)) {
        float scale = SDL_min((float)max_width / rgba->w, (float)max_height / rgba->h);
        int w = SDL_max(1, (int)(rgba->w * scale + .5f));
        int h = SDL_max(1, (int)(rgba->h * scale + .5f));
        scaled = SDL_ScaleSurface(rgba, w, h, SDL_SCALEMODE_LINEAR);
        if (!scaled) {
            yokipet_error_set(error, YOKIPET_ERROR_PLATFORM, "%s", SDL_GetError());
            return 0;
        }
        rgba = scaled;
    }
    YokiPetImage image = {.pixels = rgba->pixels, .width = rgba->w, .height = rgba->h};
    GLuint texture = upload(&image);
    if (width) *width = image.width;
    if (height) *height = image.height;
    SDL_DestroySurface(scaled);
    return texture;
}
