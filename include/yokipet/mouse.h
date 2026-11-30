#ifndef YOKIPET_MOUSE_H
#define YOKIPET_MOUSE_H

#include <stdbool.h>

typedef struct YokiPetMouseTracking {
    double target_x;
    double target_y;
    double current_x;
    double current_y;
    bool initialized;
    bool settled;
} YokiPetMouseTracking;

void yokipet_mouse_target(YokiPetMouseTracking *tracking, double x, double y);
bool yokipet_mouse_step(YokiPetMouseTracking *tracking, float delta_seconds,
    double *x, double *y);
float yokipet_mouse_parameter_value(float minimum, float maximum,
    float x_ratio, float y_ratio, char axis, bool mirror);

#endif
