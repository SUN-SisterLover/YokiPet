#include "radial_menu.h"

#include "runtime.h"
#include "../ui/timer_mode.h"
#include "../ui/quick_reference.h"
#include "../ui/ui_icons.h"
#include "yokipet/preferences.h"

#include <float.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>

#define RADIAL_PI 3.14159265358979323846f
#define RADIAL_DRAG_DISTANCE 10.0f

static void run_preferences(YokiPetApp *app) {
    yokipet_window_menu_action(app, YOKIPET_MENU_PREFERENCES);
}


static void run_reset_scale(YokiPetApp *app) {
    yokipet_window_cancel_wheel_animation(app);
    yokipet_window_set_scale(app, 100.0f);
}

static void run_mirror(YokiPetApp *app) {
    app->config.model.mirror = !app->config.model.mirror;
    app->dirty = true;
    yokipet_preferences_invalidate(app->preferences);
}

static void run_schedule(YokiPetApp *app) {
    yokipet_preferences_show_page(app->studio, 0);
}

static void run_pass_through(YokiPetApp *app) {
    yokipet_window_menu_action(app, YOKIPET_MENU_PASS_THROUGH);
}

static void run_hide(YokiPetApp *app) {
    yokipet_window_menu_action(app, YOKIPET_MENU_HIDE);
}

static void run_add_model(YokiPetApp *app) {
    yokipet_window_menu_action(app, YOKIPET_MENU_MODEL_ADD);
}

static void run_exit(YokiPetApp *app) {
    yokipet_window_menu_action(app, YOKIPET_MENU_EXIT);
}

static const YokiPetRadialItem items[YOKIPET_RADIAL_COUNT] = {
    {"设置", YOKIPET_UI_ICON_SETTINGS, 0.23f, 0.51f, 0.96f, run_preferences},
    {"排单", YOKIPET_UI_ICON_SCHEDULE, 0.84f, 0.51f, 0.08f, run_schedule},
    {"计时", YOKIPET_UI_ICON_STOPWATCH, 0.95f, 0.37f, 0.46f, yokipet_timer_mode_toggle},
    {"快速参考", YOKIPET_UI_ICON_REFERENCE, 0.65f, 0.43f, 0.82f, NULL, &yokipet_reference_ring},
    {"还原", YOKIPET_UI_ICON_PLAY, 0.96f, 0.62f, 0.04f, run_reset_scale},
    {"镜像", YOKIPET_UI_ICON_SYNC, 0.08f, 0.72f, 0.65f, run_mirror},
    {"穿透", YOKIPET_UI_ICON_WAND, 0.39f, 0.40f, 0.95f, run_pass_through},
    {"隐藏", YOKIPET_UI_ICON_CLOSE, 0.39f, 0.45f, 0.55f, run_hide},
    {"导入", YOKIPET_UI_ICON_UPLOAD, 0.13f, 0.77f, 0.37f, run_add_model},
    {"退出", YOKIPET_UI_ICON_CIRCLE_X, 0.94f, 0.27f, 0.27f, run_exit},
};

const YokiPetRadialItem *yokipet_radial_items(void) { return items; }

int yokipet_subring_slots(YokiPetRadialMenu *menu) {
    int count = menu->subring->count(menu->app);
    int pages = SDL_max(1, (count + YOKIPET_RING_PAGE - 1) / YOKIPET_RING_PAGE);
    menu->page %= pages;
    return YOKIPET_RING_FIRST_ENTRY + SDL_min(YOKIPET_RING_PAGE, count - menu->page * YOKIPET_RING_PAGE) + (pages > 1);
}

/* Keep the pet and the primary petals still. Near a screen edge, turn the
 * outer arc toward the available space instead of moving the whole wheel. */
#define SUBRING_ORBIT 1.69f
#define SUBRING_TILE .32f
#define SUBRING_STEP .285f

static SDL_FRect tile_at_angle(const YokiPetRadialMenu *menu, float angle) {
    float orbit = menu->radius * SUBRING_ORBIT;
    float side = menu->radius * SUBRING_TILE;
    return (SDL_FRect){menu->center_x + cosf(angle) * orbit - side * .5f,
        menu->center_y + sinf(angle) * orbit - side * .5f, side, side};
}

SDL_FRect yokipet_subring_tile(YokiPetRadialMenu *menu, int slot) {
    int slots = yokipet_subring_slots(menu);
    if (slots != menu->layout_slots) {
        int w, h;
        SDL_GetWindowSize(menu->overlay ? menu->overlay : menu->app->window, &w, &h);
        float start = -RADIAL_PI * .5f + menu->parent * (2 * RADIAL_PI / YOKIPET_RADIAL_COUNT)
            - (slots - 1) * SUBRING_STEP * .5f;
        float best = FLT_MAX;
        bool reverse = false;
        for (int i = 0; i < 72 && best > 0; ++i) {
            float offset = ((i + 1) / 2) * (RADIAL_PI / 36) * (i % 2 ? 1 : -1);
            float overflow = 0;
            for (int j = 0; j < slots; ++j) {
                SDL_FRect t = tile_at_angle(menu, start + offset + j * SUBRING_STEP);
                overflow += SDL_max(0.f, -t.x) + SDL_max(0.f, -t.y)
                    + SDL_max(0.f, t.x + t.w - w) + SDL_max(0.f, t.y + t.h - h);
            }
            if (overflow < best) {
                best = overflow;
                menu->first_slot_angle = start + offset;
                /* On a left-facing arc, read from the upper end as well. */
                reverse = sinf(start + offset) > sinf(start + offset + (slots - 1) * SUBRING_STEP);
            }
        }
        menu->slot_step = reverse ? -SUBRING_STEP : SUBRING_STEP;
        if (reverse) menu->first_slot_angle += (slots - 1) * SUBRING_STEP;
        menu->layout_slots = slots;
    }
    return tile_at_angle(menu, menu->first_slot_angle + slot * menu->slot_step);
}

static void update_selection(YokiPetApp *app, YokiPetRadialMenu *menu) {
    float pointer_x = 0.0f, pointer_y = 0.0f;
    SDL_MouseButtonFlags buttons = SDL_GetGlobalMouseState(&pointer_x, &pointer_y);
    (void)buttons;
    int window_x = 0, window_y = 0;
    SDL_Window *wheel = menu->overlay ? menu->overlay : app->window;
    if (!SDL_GetWindowPosition(wheel, &window_x, &window_y)) return;
    float x = pointer_x - (float)window_x, y = pointer_y - (float)window_y;
    float dx = x - menu->press_x, dy = y - menu->press_y;
    if (dx * dx + dy * dy > RADIAL_DRAG_DISTANCE * RADIAL_DRAG_DISTANCE)
        menu->dragged = true;
    dx = x - menu->center_x;
    dy = y - menu->center_y;
    float radius = menu->radius;
    menu->child = -1;
    if (menu->subring) {
        int slots = yokipet_subring_slots(menu);
        SDL_FPoint point = {x, y};
        for (int i = 0; i < slots; ++i) {
            SDL_FRect tile = yokipet_subring_tile(menu, i);
            if (SDL_PointInRectFloat(&point, &tile)) {
                menu->child = i;
                menu->selected = menu->parent;
                return;
            }
        }
        if (dx * dx + dy * dy > radius * radius * 1.85f) {
            menu->selected = -1;
            return;
        }
    }
    if (radius <= 0.0f || dx * dx + dy * dy < radius * radius * 0.25f) {
        menu->selected = -1;
        return;
    }
    const float step = 2.0f * RADIAL_PI / YOKIPET_RADIAL_COUNT;
    float angle = atan2f(dy, dx) + RADIAL_PI * 0.5f;
    int index = (int)lroundf(angle / step);
    index %= YOKIPET_RADIAL_COUNT;
    if (index < 0) index += YOKIPET_RADIAL_COUNT;
    menu->selected = index;
}

void yokipet_radial_menu_activate(YokiPetApp *app, int index) {
    if (!app || index < 0 || index >= YOKIPET_RADIAL_COUNT) return;
    if (items[index].run) items[index].run(app);
}

static void radial_window_size(SDL_Window *window, int width, int height,
    float side, int *expanded_width, int *expanded_height) {
    *expanded_width = width;
    *expanded_height = height;
    SDL_DisplayID display = SDL_GetDisplayForWindow(window);
    SDL_Rect bounds = {0, 0, 1920, 1080};
    if (!display || !SDL_GetDisplayUsableBounds(display, &bounds)) return;
    int maximum_width = bounds.w - 32, maximum_height = bounds.h - 32;
    int desired = (int)ceilf(side);
    *expanded_width = SDL_max(width, SDL_min(desired, maximum_width));
    *expanded_height = SDL_max(height, SDL_min(desired, maximum_height));
}

static bool position_wheel(YokiPetApp *app, YokiPetRadialMenu *menu,
    float *center_x, float *center_y) {
    int x = 0, y = 0, width = 0, height = 0;
    if (!SDL_GetWindowPosition(app->window, &x, &y) ||
        !SDL_GetWindowSize(app->window, &width, &height)) return false;
    int target_width, target_height;
    float side = YOKIPET_RADIAL_BASE_SIZE * height / YOKIPET_PET_BASE_SIZE;
    menu->radius = side * YOKIPET_RADIAL_RADIUS_FACTOR;
    radial_window_size(app->window, width, height,
        SDL_max(side, menu->radius * (2 * SUBRING_ORBIT + SUBRING_TILE + .08f)), &target_width, &target_height);
    if (!menu->overlay && target_width == width && target_height == height) return true;
    SDL_Rect bounds;
    if (!SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(app->window), &bounds)) return false;
    int next_x = SDL_clamp(x - (target_width - width) / 2, bounds.x,
        bounds.x + bounds.w - target_width);
    int next_y = SDL_clamp(y - (target_height - height) / 2, bounds.y,
        bounds.y + bounds.h - target_height);
    int offset_x = SDL_clamp(x - next_x, 0, target_width - width);
    int offset_y = SDL_clamp(y - next_y, 0, target_height - height);
    if (menu->overlay) {
        if (!SDL_SetWindowSize(menu->overlay, target_width, target_height) ||
            !SDL_SetWindowPosition(menu->overlay, next_x, next_y) ||
            !SDL_SyncWindow(menu->overlay)) return false;
        SDL_SetWindowOpacity(menu->overlay, app->config.window.opacity_percent / 100.0f);
    } else {
        menu->saved_x = x;
        menu->saved_y = y;
        menu->saved_w = width;
        menu->saved_h = height;
        menu->content_x = offset_x;
        menu->content_y = offset_y;
        menu->content_w = width;
        menu->content_h = height;
        menu->expanded = true;
        if (!yokipet_platform_set_geometry(&app->platform, next_x, next_y,
            target_width, target_height)) {
            menu->expanded = false;
            return false;
        }
    }
    *center_x = (float)offset_x + (float)width * 0.5f;
    *center_y = (float)offset_y + (float)height * 0.5f;
    menu->press_x += (float)offset_x;
    menu->press_y += (float)offset_y;
    return true;
}

static void restore_window(YokiPetApp *app, YokiPetRadialMenu *menu) {
    if (menu->overlay) {
        SDL_HideWindow(menu->overlay);
        return;
    }
    if (!menu->expanded) return;
    menu->expanded = false;
    yokipet_platform_set_geometry(&app->platform, menu->saved_x,
        menu->saved_y, menu->saved_w, menu->saved_h);
    app->resize_pending = false;
    app->dirty = true;
}

void yokipet_radial_menu_show(YokiPetApp *app) {
    YokiPetRadialMenu *menu = app ? app->radial : NULL;
    if (!menu || !menu->ready) return;
    int width = 0, height = 0;
    if (!SDL_GetWindowSize(app->window, &width, &height) ||
        width < 2 || height < 2) return;
    menu->subring = NULL;
    menu->pending_child = false;
    menu->child = -1;
    menu->open = true;
    menu->closing = false;
    menu->pinned = false;
    menu->dragged = false;
    menu->selected = -1;
    menu->pending_action = -1;
    menu->open_ns = SDL_GetTicksNS();
    menu->last_ns = menu->open_ns;
    menu->last_open_draw_ns = menu->open_ns;
    menu->center_x = (float)width * 0.5f;
    menu->center_y = (float)height * 0.5f;
    if (!position_wheel(app, menu, &menu->center_x, &menu->center_y) && menu->overlay) {
        menu->open = false;
        return;
    }
    for (int i = 0; i < YOKIPET_RADIAL_COUNT; ++i) menu->highlight[i] = 0.0f;
    menu->captured = SDL_CaptureMouse(true);
    yokipet_platform_set_click_through(&app->platform, false, false);
    app->click_through_valid = false;
    app->click_through_applied = false;
    app->pointer_hit_dirty = false;
    if (app->hover_hidden) {
        yokipet_platform_set_opacity(&app->platform,
            app->config.window.opacity_percent / 100.0f);
        app->hover_hidden = false;
    }
    app->dirty = true;
}

void yokipet_radial_menu_close(YokiPetApp *app) {
    YokiPetRadialMenu *menu = app ? app->radial : NULL;
    if (!menu || !menu->open) return;
    menu->open = false;
    menu->closing = true;
    menu->pinned = false;
    menu->selected = -1;
    menu->close_ns = SDL_GetTicksNS();
    if (menu->captured) {
        SDL_CaptureMouse(false);
        menu->captured = false;
    }
    app->click_through_valid = false;
    app->pointer_hit_dirty = true;
    yokipet_window_schedule_pointer_hit(app);
    app->dirty = true;
}

void yokipet_radial_menu_cancel(YokiPetApp *app) {
    YokiPetRadialMenu *menu = app ? app->radial : NULL;
    if (!menu) return;
    if (menu->captured) {
        SDL_CaptureMouse(false);
        menu->captured = false;
    }
    menu->open = false;
    menu->closing = false;
    restore_window(app, menu);
    menu->pinned = false;
    menu->selected = -1;
    menu->pending_action = -1;
    app->click_through_valid = false;
    app->pointer_hit_dirty = true;
    app->dirty = true;
}

bool yokipet_radial_menu_active(const YokiPetApp *app) {
    return app && app->radial && (app->radial->open || app->radial->closing);
}

bool yokipet_radial_menu_expanded(const YokiPetApp *app) {
    return app && app->radial && app->radial->expanded;
}

bool yokipet_radial_menu_content_viewport(const YokiPetApp *app,
    int *x, int *y, int *width, int *height) {
    const YokiPetRadialMenu *menu = app ? app->radial : NULL;
    if (!menu || !menu->expanded || !x || !y || !width || !height)
        return false;
    int window_width = 0, window_height = 0;
    int pixel_width = 0, pixel_height = 0;
    if (!SDL_GetWindowSize(app->window, &window_width, &window_height) ||
        !SDL_GetWindowSizeInPixels(app->window, &pixel_width, &pixel_height) ||
        window_width <= 0 || window_height <= 0) return false;
    float scale = (float)pixel_width / (float)window_width;
    int content_width = (int)((float)menu->content_w * scale + 0.5f);
    int content_height = (int)((float)menu->content_h * scale + 0.5f);
    int content_x = (int)((float)menu->content_x * scale + 0.5f);
    int content_y = (int)((float)menu->content_y * scale + 0.5f);
    *x = content_x;
    *y = pixel_height - content_y - content_height;
    *width = content_width;
    *height = content_height;
    return content_width > 1 && content_height > 1;
}

bool yokipet_radial_menu_cancelable(const YokiPetApp *app,
    uint64_t event_ns) {
    const YokiPetRadialMenu *menu = app ? app->radial : NULL;
    return menu && (menu->open || menu->closing) &&
        event_ns >= menu->open_ns;
}

static void choose_item(YokiPetApp *app, YokiPetRadialMenu *menu) {
    update_selection(app, menu);
    if (menu->child >= 0 && menu->subring) {
        if (menu->child == YOKIPET_RING_CLOSE) {
            menu->subring = NULL;
            menu->child = menu->selected = -1;
            return;
        }
        int index = menu->page * YOKIPET_RING_PAGE + menu->child - YOKIPET_RING_FIRST_ENTRY;
        if (menu->child == yokipet_subring_slots(menu) - 1 &&
            menu->subring->count(app) > YOKIPET_RING_PAGE) {
            ++menu->page;
            return;
        }
        menu->child_id = menu->child == YOKIPET_RING_ADD ? 0 : menu->subring->entry(app, index).id;
        menu->pending_child = true;
    } else if (menu->selected >= 0 && items[menu->selected].subring) {
        menu->parent = menu->selected;
        menu->subring = items[menu->parent].subring;
        menu->page = 0;
        menu->pinned = true;
        menu->layout_slots = 0;
        return;
    } else {
        menu->pending_action = menu->selected;
    }
    yokipet_radial_menu_close(app);
}

bool yokipet_radial_menu_event(YokiPetApp *app, const SDL_Event *event) {
    YokiPetRadialMenu *menu = app ? app->radial : NULL;
    if (!menu || !event) return false;
    SDL_WindowID window = SDL_GetWindowID(app->window);
    if (menu->closing && (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
        event->type == SDL_EVENT_MOUSE_BUTTON_UP || event->type == SDL_EVENT_MOUSE_MOTION ||
        event->type == SDL_EVENT_MOUSE_WHEEL)) return true;
    if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
        event->button.button == SDL_BUTTON_RIGHT) {
        if (event->button.windowID != window && !(menu->open && menu->overlay &&
            event->button.windowID == SDL_GetWindowID(menu->overlay))) return false;
        if (menu->open) {
            yokipet_radial_menu_close(app);
            return true;
        }
        if (SDL_GetModState() & (SDL_KMOD_SHIFT | SDL_KMOD_CTRL)) return false;
        menu->press_x = event->button.x;
        menu->press_y = event->button.y;
        yokipet_radial_menu_show(app);
        return true;
    }
    if (!menu->open) return false;
    if (event->type == SDL_EVENT_MOUSE_BUTTON_UP &&
        event->button.button == SDL_BUTTON_RIGHT) {
        update_selection(app, menu);
        if (menu->selected >= 0 && menu->dragged) {
            choose_item(app, menu);
        } else menu->pinned = true;
        return true;
    }
    if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
        event->button.button == SDL_BUTTON_LEFT) {
        choose_item(app, menu);
        return true;
    }
    if (event->type == SDL_EVENT_MOUSE_BUTTON_UP &&
        event->button.button == SDL_BUTTON_LEFT) return true;
    if (event->type == SDL_EVENT_MOUSE_WHEEL) return true;
    if (event->type == SDL_EVENT_MOUSE_MOTION) return true;
    if (event->type == SDL_EVENT_KEY_DOWN && event->key.key == SDLK_ESCAPE) {
        yokipet_radial_menu_close(app);
        return true;
    }
    return false;
}

void yokipet_radial_menu_update(YokiPetApp *app, uint64_t now) {
    YokiPetRadialMenu *menu = app ? app->radial : NULL;
    if (!menu) return;
    float elapsed = menu->last_ns && now > menu->last_ns
        ? (float)(now - menu->last_ns) / 1000000000.0f : 0.016f;
    menu->last_ns = now;
    if (elapsed > 0.1f) elapsed = 0.1f;
    if (menu->closing && now - menu->close_ns >
        (uint64_t)(YOKIPET_RADIAL_CLOSE_SECONDS * 1000000000.0f)) {
        menu->closing = false;
        restore_window(app, menu);
        menu->dragged = false;
        int action = menu->pending_action;
        menu->pending_action = -1;
        app->click_through_valid = false;
        app->pointer_hit_dirty = true;
        app->dirty = true;
        // Present the pet at its restored geometry before a tool can block on startup.
        yokipet_app_render_now(app);
        const YokiPetSubring *subring = menu->subring;
        menu->subring = NULL;
        if (menu->pending_child && subring) subring->activate(app, menu->child_id);
        else if (action >= 0) yokipet_radial_menu_activate(app, action);
        menu->pending_child = false;
        return;
    }
    if (menu->closing) {
        app->dirty = true;
        return;
    }
    if (!menu->open) return;
    update_selection(app, menu);
    float rate = 1.0f - expf(-elapsed * 18.0f);
    for (int i = 0; i < YOKIPET_RADIAL_COUNT; ++i) {
        float target = i == menu->selected ? 1.0f : 0.0f;
        menu->highlight[i] += (target - menu->highlight[i]) * rate;
        if (fabsf(target - menu->highlight[i]) < 0.01f)
            menu->highlight[i] = target;
    }
    app->dirty = true;
}
