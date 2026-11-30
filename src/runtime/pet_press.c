#include "runtime.h"

#include <math.h>

#include <SDL3/SDL.h>

#define PET_PRESS_STIFFNESS 625.0f
#define PET_PRESS_DAMPING 27.5f

void yokipet_app_pet_press(YokiPetApp *app, bool pressed) {
    if (!app || app->pet_pressed == pressed) return;
    app->pet_pressed = pressed;
    app->pet_press_ns = SDL_GetTicksNS();
    app->dirty = true;
}

void yokipet_app_update_pet_press(YokiPetApp *app, uint64_t now) {
    if (!app) return;
    if (!app->pet_press_ns) {
        app->pet_press_ns = now;
        return;
    }
    float elapsed = (float)(now - app->pet_press_ns) / 1000000000.0f;
    app->pet_press_ns = now;
    if (elapsed > 1.0f / 30.0f) elapsed = 1.0f / 30.0f;
    float target = app->pet_pressed ? 1.0f : 0.0f;
    app->pet_press_velocity += (target - app->pet_press) *
        PET_PRESS_STIFFNESS * elapsed;
    app->pet_press_velocity *= expf(-PET_PRESS_DAMPING * elapsed);
    app->pet_press += app->pet_press_velocity * elapsed;
    if (app->pet_press < -0.25f) {
        app->pet_press = -0.25f;
        if (app->pet_press_velocity < 0.0f) app->pet_press_velocity = 0.0f;
    }
    if (app->pet_press > 1.15f) {
        app->pet_press = 1.15f;
        if (app->pet_press_velocity > 0.0f) app->pet_press_velocity = 0.0f;
    }
    if (fabsf(app->pet_press - target) < 0.002f &&
        fabsf(app->pet_press_velocity) < 0.02f) {
        app->pet_press = target;
        app->pet_press_velocity = 0.0f;
        return;
    }
    app->dirty = true;
}

bool yokipet_app_pet_press_animating(const YokiPetApp *app) {
    if (!app) return false;
    float target = app->pet_pressed ? 1.0f : 0.0f;
    return fabsf(app->pet_press - target) > 0.002f ||
        fabsf(app->pet_press_velocity) > 0.02f;
}
