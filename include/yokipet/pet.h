#ifndef YOKIPET_PET_H
#define YOKIPET_PET_H

#include "yokipet/config.h"
#include "yokipet/gl_api.h"
#include <SDL3/SDL_rect.h>

#define YOKIPET_PET_TEXTURE_LIMIT 2048

typedef struct YokiPetTimerBar {
    bool visible;
    bool linked;
    int parts[3]; /* hours, minutes, seconds */
    int selected; /* -1 when not editing */
    bool dark;
} YokiPetTimerBar;

typedef struct YokiPetPet {
    YokiPetGL gl;
    unsigned int program;
    unsigned int vao;
    unsigned int vbo;
    unsigned int texture;
    unsigned int timer_program;
    int timer_digits_uniform, timer_running_uniform, timer_selected_uniform;
    int timer_linked_uniform, timer_dark_uniform;
    bool timer_shader_failed;
    SDL_FRect timer_bounds; /* top-left origin, normalized to the pet viewport */
    int width;
    int height;
} YokiPetPet;

YokiPetPet *yokipet_pet_create(YokiPetError *error);
void yokipet_pet_destroy(YokiPetPet *pet);
YokiPetResult yokipet_pet_load(YokiPetPet *pet, const char *path,
    YokiPetError *error);
bool yokipet_pet_ready(const YokiPetPet *pet);
void yokipet_pet_draw(YokiPetPet *pet, int pixel_width, int pixel_height,
    bool mirror, const YokiPetModelAdjustment *adjustment, float press,
    const YokiPetTimerBar *timer, bool running);

#endif
