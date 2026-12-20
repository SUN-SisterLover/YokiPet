#ifndef YOKIPET_FLOATING_VIEWS_H
#define YOKIPET_FLOATING_VIEWS_H

/* Internal view state. Drawing into an existing context is independent of
   showing windows, acquiring desktop pixels or installing input handlers. */
#include "../runtime/alarms.h"
#include "reference_snip.h"
#include "ui_backend.h"
#include "schedule_text.h"
#include <SDL3/SDL_opengl.h>

typedef struct ReferenceView {
    float zoom, pan_x, pan_y, angle;
    bool flip_x, flip_y;
    int opacity;
} ReferenceView;

/* The pet, wheel and reference windows share texture objects, but own their UI contexts. */
typedef struct YokiPetReference {
    struct YokiPetReference *next;
    YokiPetApp *app;
    SDL_Window *window;
    SDL_GLContext gl;
    YokiPetUIBackend ui;
    GLuint picture, pending_picture;
    int pending_width, pending_height;
    SDL_Keycode prompt_key;
    YokiPetSnip *snip;
    bool scissors_pressed;
    int width, height, opacity, rank;
    struct nk_user_font small_font;
    float angle, rotation_start, rotation_pointer;
    struct nk_vec2 rotation_offset;
    bool flip_x, flip_y, rotating, rotation_drag;
    float zoom, pan_x, pan_y;
    ReferenceView history[64], gesture_start;
    int history_count;
    Uint64 last_active;
    Uint64 last_wheel;
    SDL_Keycode history_key;
    struct nk_rect view;
    bool ready, dirty, input, locked, panning, browsing, opacity_open, sliding;
    bool watching_resize, rendering, global_target;
} YokiPetReference;

typedef struct YokiPetAlarmPopup {
    SDL_Window *window;
    SDL_GLContext gl;
    YokiPetUIBackend ui;
    YokiPetScheduleFont font, korean;
    YokiPetReminder notice;
    bool ready, painted, dark, watching_motion, close_hover;
    float scale, width;
} YokiPetAlarmPopup;

typedef struct YokiPetColorPicker {
    SDL_Window *overlay, *panel;
    SDL_GLContext gl;
    YokiPetUIBackend ui;
    SDL_Surface *snapshot;
    bool (SDLCALL *copy_text)(const char *);
    SDL_Cursor *cursor;
    SDL_Rect bounds;
    SDL_Point point;
    SDL_Color color;
    char hex[7];
    bool ready, dirty, redraw_desktop, cancelled, accepted, pressed, copy_failed;
    Uint64 receipt_until;
} YokiPetColorPicker;

void yokipet_reference_draw_frame(YokiPetApp *app, YokiPetReference *reference);
void yokipet_reminder_draw_frame(YokiPetAlarmPopup *card);
bool yokipet_reminder_close_hit(const YokiPetAlarmPopup *card, float x, float y);
#ifndef __APPLE__
void yokipet_color_draw_frame(YokiPetApp *app, YokiPetColorPicker *picker);
#endif

#endif
