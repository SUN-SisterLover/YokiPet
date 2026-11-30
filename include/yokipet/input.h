#ifndef YOKIPET_INPUT_H
#define YOKIPET_INPUT_H

#include "yokipet/common.h"
#include <stdatomic.h>

#define YOKIPET_INPUT_QUEUE_CAP 256u
#define YOKIPET_INPUT_RECOVERY_CAP 65u
#define YOKIPET_INPUT_KEY_STATE_CAP 256u

typedef enum YokiPetInputKind {
    YOKIPET_INPUT_NONE,
    YOKIPET_INPUT_KEY_DOWN,
    YOKIPET_INPUT_KEY_UP,
    YOKIPET_INPUT_MOUSE_DOWN,
    YOKIPET_INPUT_MOUSE_UP,
    YOKIPET_INPUT_MOUSE_MOVE,
    YOKIPET_INPUT_GAMEPAD_BUTTON,
    YOKIPET_INPUT_GAMEPAD_AXIS
} YokiPetInputKind;

typedef struct YokiPetInputEvent {
    YokiPetInputKind kind;
    uint64_t timestamp_ms;
    char name[YOKIPET_ID_CAP];
    float value;
    double x;
    double y;
    uint64_t sequence;
} YokiPetInputEvent;

typedef struct YokiPetAutoRelease {
    uint64_t deadline_ms;
    char name[YOKIPET_ID_CAP];
} YokiPetAutoRelease;

typedef struct YokiPetInputState {
    YokiPetInputEvent queue[YOKIPET_INPUT_QUEUE_CAP];
    atomic_uint_fast16_t head;
    atomic_uint_fast16_t tail;
    _Atomic double mouse_x;
    _Atomic double mouse_y;
    atomic_bool mouse_dirty;
    atomic_uint_fast8_t control;
    atomic_uint_fast8_t shift;
    atomic_uint_fast64_t dropped;
    atomic_uint_fast64_t next_sequence;
    YokiPetInputEvent recovery[YOKIPET_INPUT_RECOVERY_CAP];
    atomic_uint_fast8_t recovery_head;
    atomic_uint_fast8_t recovery_tail;
    YokiPetAutoRelease releases[YOKIPET_AUTO_RELEASE_CAP];
    size_t release_count;
} YokiPetInputState;

void yokipet_input_init(YokiPetInputState *state);
bool yokipet_input_edge(bool states[YOKIPET_INPUT_KEY_STATE_CAP],
    unsigned code, bool down);
bool yokipet_input_push(YokiPetInputState *state, const YokiPetInputEvent *event);
bool yokipet_input_pop(YokiPetInputState *state, YokiPetInputEvent *event);
bool yokipet_input_mouse(YokiPetInputState *state, double x, double y);
bool yokipet_input_take_mouse(YokiPetInputState *state, double *x, double *y);
bool yokipet_input_control_down(const YokiPetInputState *state);
bool yokipet_input_shift_down(const YokiPetInputState *state);
void yokipet_input_auto_release(YokiPetInputState *state,
    const YokiPetInputEvent *event, uint64_t delay_ms);
bool yokipet_input_take_release(YokiPetInputState *state, uint64_t now_ms,
    YokiPetInputEvent *event);

#endif
