#include "ui_paint_cache.h"

#include <SDL3/SDL_opengl.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

struct YokiPetUIPaintTexture {
    YokiPetUIBackend *backend;
    YokiPetUIPaintKey key;
    GLuint texture;
    uint64_t used;
    size_t bytes;
};

#define PAINT_CACHE_COUNT 48
#define PAINT_CACHE_BYTE_LIMIT (32u * 1024u * 1024u)

static uint64_t use_counter;

static void release_texture(YokiPetUIPaintTexture *item) {
    if (item->texture) glDeleteTextures(1, &item->texture);
    memset(item, 0, sizeof(*item));
}

static bool reserve_bytes(YokiPetUIBackend *backend,
    YokiPetUIPaintTexture *keep, size_t required) {
    if (required > PAINT_CACHE_BYTE_LIMIT) return false;
    for (;;) {
        size_t used = 0;
        YokiPetUIPaintTexture *oldest = NULL;
        for (size_t i = 0; i < PAINT_CACHE_COUNT; ++i) {
            YokiPetUIPaintTexture *item = &backend->paint_cache[i];
            if (item == keep || !item->texture)
                continue;
            used += item->bytes;
            bool stale = !backend->paint_frame_marker ||
                item->used < backend->paint_frame_marker;
            if (stale && (!oldest || item->used < oldest->used)) oldest = item;
        }
        if (used <= PAINT_CACHE_BYTE_LIMIT &&
            required <= PAINT_CACHE_BYTE_LIMIT - used) return true;
        if (!oldest) return false;
        release_texture(oldest);
    }
}

YokiPetUIPaintTexture *yokipet_ui_paint_cache_get(
    YokiPetUIBackend *backend, const YokiPetUIPaintKey *key) {
    if (!backend->paint_cache) {
        backend->paint_cache = calloc(PAINT_CACHE_COUNT,sizeof(*backend->paint_cache));
        if (!backend->paint_cache) return NULL;
    }
    YokiPetUIPaintTexture *empty = NULL, *oldest = NULL;
    for (size_t i = 0; i < PAINT_CACHE_COUNT; ++i) {
        YokiPetUIPaintTexture *item = &backend->paint_cache[i];
        if (item->texture &&
            memcmp(&item->key, key, sizeof(*key)) == 0) {
            item->used = ++use_counter;
            return item;
        }
        if (!item->texture && !empty) empty = item;
        bool reusable = !backend->paint_frame_marker || item->used < backend->paint_frame_marker;
        if (reusable && (!oldest || item->used < oldest->used)) oldest = item;
    }
    YokiPetUIPaintTexture *item = empty ? empty : oldest;
    if (!item) return NULL;
    release_texture(item);
    item->backend = backend;
    item->key = *key;
    item->used = ++use_counter;
    return item;
}

bool yokipet_ui_paint_cache_ready(
    const YokiPetUIPaintTexture *item) {
    return item && item->texture != 0;
}

bool yokipet_ui_paint_cache_upload(YokiPetUIPaintTexture *item,
    const unsigned char *pixels, bool single_channel) {
    if (!item || !pixels || item->key.width <= 0 || item->key.height <= 0)
        return false;
    size_t channels = single_channel ? 1u : 4u;
    if ((size_t)item->key.width > SIZE_MAX / (size_t)item->key.height ||
        (size_t)item->key.width * (size_t)item->key.height >
            SIZE_MAX / channels) return false;
    size_t bytes = (size_t)item->key.width * item->key.height * channels;
    if (!reserve_bytes(item->backend, item, bytes)) {
        SDL_LogWarn(SDL_LOG_CATEGORY_VIDEO,
            "UI paint cache limit rejected a %llu-byte texture",
            (unsigned long long)bytes);
        return false;
    }
    yokipet_gl_clear_errors();
    glGenTextures(1, &item->texture);
    glBindTexture(GL_TEXTURE_2D, item->texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    if (single_channel) {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_R, GL_ONE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_G, GL_ONE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_B, GL_ONE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_A, GL_RED);
    }
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, single_channel ? GL_R8 : GL_RGBA8,
        item->key.width, item->key.height, 0,
        single_channel ? GL_RED : GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    GLenum upload_error = glGetError();
    if (item->texture && upload_error == GL_NO_ERROR) {
        item->bytes = bytes;
        return true;
    }
    SDL_LogWarn(SDL_LOG_CATEGORY_VIDEO,
        "UI paint texture upload failed for %dx%d (0x%x)",
        item->key.width, item->key.height, (unsigned)upload_error);
    if (item->texture) glDeleteTextures(1, &item->texture);
    item->texture = 0;
    return false;
}

void yokipet_ui_paint_cache_draw(struct nk_context *context,
    struct nk_rect bounds, const YokiPetUIPaintTexture *item,
    struct nk_color tint) {
    struct nk_image image = nk_image_id((int)item->texture);
    nk_draw_image(nk_window_get_canvas(context), bounds, &image, tint);
}

/* The texture is in physical pixels, but its corners have a fixed logical
   radius. Share one alpha mask for all widths, including animated buttons. */
void yokipet_ui_paint_cache_slices(struct nk_context *context,
    struct nk_rect bounds, const YokiPetUIPaintTexture *item,
    int corner, struct nk_color tint) {
    int w = (int)bounds.w, h = (int)bounds.h;
    int cx = NK_MIN(corner, w / 2), cy = NK_MIN(corner, h / 2);
    int x[] = {0,cx,w-cx,w}, y[] = {0,cy,h-cy,h};
    int n = item->key.width, r = item->key.radius;
    int src[] = {0,r,n-r,n};
    struct nk_command_buffer *canvas = nk_window_get_canvas(context);
    for (int j=0; j<3; ++j) for (int i=0; i<3; ++i) {
        int dx = x[i+1]-x[i], dy = y[j+1]-y[j];
        if (!dx || !dy) continue;
        struct nk_image image = nk_subimage_id((int)item->texture,
            (nk_ushort)n,(nk_ushort)n,nk_rect((float)src[i],(float)src[j],
            (float)(src[i+1]-src[i]),(float)(src[j+1]-src[j])));
        nk_draw_image(canvas,nk_rect((float)((int)bounds.x+x[i]),
            (float)((int)bounds.y+y[j]),(float)dx,(float)dy),&image,tint);
    }
}

void yokipet_ui_paint_cache_begin_frame(YokiPetUIBackend *backend) {
    if (!backend) return;
    uint64_t marker = backend->paint_frame_marker;
    if (marker && backend->paint_cache) for (size_t i = 0; i < PAINT_CACHE_COUNT; ++i) {
        YokiPetUIPaintTexture *item = &backend->paint_cache[i];
        if (item->texture && item->used < marker)
            release_texture(item);
    }
    backend->paint_frame_marker = use_counter + 1;
}

size_t yokipet_ui_paint_cache_usage(YokiPetUIBackend *backend,
    size_t *texture_count) {
    size_t bytes = 0, count = 0;
    if (backend && backend->paint_cache) for (size_t i = 0; i < PAINT_CACHE_COUNT; ++i) {
        const YokiPetUIPaintTexture *item = &backend->paint_cache[i];
        if (!item->texture) continue;
        bytes += item->bytes;
        count++;
    }
    if (texture_count) *texture_count = count;
    return bytes;
}

void yokipet_ui_paint_cache_destroy(YokiPetUIBackend *backend) {
    if (!backend) return;
    if (backend->paint_cache) {
        for (size_t i = 0; i < PAINT_CACHE_COUNT; ++i)
            release_texture(&backend->paint_cache[i]);
        free(backend->paint_cache);
        backend->paint_cache = NULL;
    }
    backend->paint_frame_marker = 0;
}
