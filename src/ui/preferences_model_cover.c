#include "preferences_model_cover.h"
#include "preferences_internal.h"
#include "yokipet/image.h"

#include <SDL3/SDL_opengl.h>
#include <stdio.h>
#include <string.h>

typedef struct ModelCoverSlot {
    YokiPetModelCover image;
    YokiPetApp *app;
    char path[YOKIPET_PATH_CAP];
    uint64_t generation;
} ModelCoverSlot;

static ModelCoverSlot cover_cache[YOKIPET_MODEL_CAP];
static uint64_t cover_generation;

void yokipet_preferences_model_cover_cache_clear(YokiPetApp *app) {
    for (size_t i = 0; i < YOKIPET_MODEL_CAP; ++i) {
        ModelCoverSlot *slot = &cover_cache[i];
        if ((!app || slot->app == app) && slot->image.texture)
            glDeleteTextures(1, &slot->image.texture);
        if (!app || slot->app == app) memset(slot, 0, sizeof(*slot));
    }
}

void yokipet_preferences_model_cache_clear(YokiPetApp *app) {
    yokipet_preferences_remove_dialog_clear(app);
    yokipet_preferences_model_cover_cache_clear(app);
}

void yokipet_preferences_model_covers_begin(void) {
    cover_generation++;
    if (!cover_generation) cover_generation++;
}

const YokiPetModelCover *yokipet_preferences_model_cover(
    YokiPetApp *app, const YokiPetModelEntry *entry,
    int pixel_width, int pixel_height) {
    if (!entry || !entry->image_path[0]) return NULL;
    ModelCoverSlot *empty = NULL;
    for (size_t i = 0; i < YOKIPET_MODEL_CAP; ++i) {
        ModelCoverSlot *slot = &cover_cache[i];
        if (slot->image.texture && slot->app == app &&
            !strcmp(slot->path, entry->image_path)) {
            slot->generation = cover_generation;
            return &slot->image;
        }
        if (!slot->image.texture && !empty) empty = slot;
    }
    if (!empty) return NULL;
    YokiPetError ignored = {0};
    empty->image.texture = yokipet_image_texture_resampled(entry->image_path,
        pixel_width, pixel_height, 0, &empty->image.width,
        &empty->image.height, &ignored);
    if (!empty->image.texture) return NULL;
    empty->app = app;
    empty->generation = cover_generation;
    snprintf(empty->path, sizeof(empty->path), "%s", entry->image_path);
    return &empty->image;
}

void yokipet_preferences_model_covers_prune(YokiPetApp *app) {
    for (size_t i = 0; i < YOKIPET_MODEL_CAP; ++i) {
        ModelCoverSlot *slot = &cover_cache[i];
        if (slot->app != app || !slot->image.texture ||
            slot->generation == cover_generation) continue;
        glDeleteTextures(1, &slot->image.texture);
        memset(slot, 0, sizeof(*slot));
    }
}
