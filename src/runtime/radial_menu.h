#ifndef YOKIPET_RADIAL_MENU_H
#define YOKIPET_RADIAL_MENU_H

#include "yokipet/app.h"
#include "yokipet/gl_api.h"

#include <SDL3/SDL.h>
#include <stdint.h>

#define YOKIPET_RADIAL_COUNT 10
#define YOKIPET_RADIAL_BASE_SIZE 560.0f
#define YOKIPET_RADIAL_RADIUS_FACTOR 0.32f
#define YOKIPET_RADIAL_PETAL_HEIGHT 0.68f
#define YOKIPET_RADIAL_PETAL_WIDTH_FACTOR 0.93f
#define YOKIPET_RADIAL_ICON_FACTOR (0.352f / 0.84f)
#define YOKIPET_RADIAL_OPEN_SECONDS 0.20f
#define YOKIPET_RADIAL_CLOSE_SECONDS 0.16f

/* Items have stable IDs so closing a window never retargets a pending action. */
typedef struct YokiPetRingEntry {
    unsigned id, texture;
    int width, height;
    bool locked, flip_x, flip_y;
    float angle;
} YokiPetRingEntry;

typedef struct YokiPetSubring {
    int (*count)(YokiPetApp *app);
    YokiPetRingEntry (*entry)(YokiPetApp *app, int index);
    void (*activate)(YokiPetApp *app, unsigned id);
} YokiPetSubring;

typedef struct YokiPetRadialItem {
    const char *label;
    int icon;
    float red;
    float green;
    float blue;
    void (*run)(YokiPetApp *app);
    const YokiPetSubring *subring;
} YokiPetRadialItem;

typedef struct YokiPetRadialMenu {
    YokiPetApp *app;
    YokiPetGL gl;
    SDL_Window *overlay;
    SDL_GLContext overlay_context;
    unsigned int program;
    unsigned int vao;
    unsigned int vbo;
    unsigned int petal, tile;
    unsigned int shadow;
    unsigned int icons;
    unsigned int glow;
    unsigned int labels;
    int icon_cells;
    float petal_ratio_x;
    float petal_ratio_y;
    bool ready;
    bool open;
    bool closing;
    bool pinned;
    bool dragged;
    bool captured;
    uint64_t open_ns;
    uint64_t last_open_draw_ns;
    uint64_t close_ns;
    uint64_t last_ns;
    float radius;
    float center_x;
    float center_y;
    float press_x;
    float press_y;
    int selected;
    int pending_action;
    const YokiPetSubring *subring;
    int parent, page, child;
    int layout_slots;
    float first_slot_angle, slot_step;
    bool pending_child;
    unsigned child_id;
    float highlight[YOKIPET_RADIAL_COUNT];
    bool expanded;
    int saved_x;
    int saved_y;
    int saved_w;
    int saved_h;
    int content_x;
    int content_y;
    int content_w;
    int content_h;
} YokiPetRadialMenu;

enum { YOKIPET_RING_CLOSE, YOKIPET_RING_ADD, YOKIPET_RING_FIRST_ENTRY };
enum { YOKIPET_RING_PAGE = 8 };
int yokipet_subring_slots(YokiPetRadialMenu *menu);
SDL_FRect yokipet_subring_tile(YokiPetRadialMenu *menu, int slot);
const YokiPetRadialItem *yokipet_radial_items(void);
YokiPetRadialMenu *yokipet_radial_menu_create(YokiPetApp *app);
void yokipet_radial_menu_destroy(YokiPetRadialMenu *menu);
bool yokipet_radial_menu_event(YokiPetApp *app, const SDL_Event *event);
void yokipet_radial_menu_update(YokiPetApp *app, uint64_t now);
void yokipet_radial_menu_draw(YokiPetApp *app, int pixel_width,
    int pixel_height);
bool yokipet_radial_menu_active(const YokiPetApp *app);
bool yokipet_radial_menu_expanded(const YokiPetApp *app);
bool yokipet_radial_menu_content_viewport(const YokiPetApp *app,
    int *x, int *y, int *width, int *height);
bool yokipet_radial_menu_cancelable(const YokiPetApp *app,
    uint64_t event_ns);
void yokipet_radial_menu_show(YokiPetApp *app);
void yokipet_radial_menu_close(YokiPetApp *app);
void yokipet_radial_menu_cancel(YokiPetApp *app);
void yokipet_radial_menu_activate(YokiPetApp *app, int index);

#endif
