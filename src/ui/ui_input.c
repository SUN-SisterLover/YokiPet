#include "ui_backend.h"

#include "yokipet/config.h"
#include <stdio.h>
#include <string.h>

static const char *primary_name(SDL_Keycode key, char output[24]) {
    if (key >= SDLK_A && key <= SDLK_Z) {
        output[0] = (char)('A' + key - SDLK_A); output[1] = '\0'; return output;
    }
    if (key >= SDLK_0 && key <= SDLK_9) {
        output[0] = (char)('0' + key - SDLK_0); output[1] = '\0'; return output;
    }
    if (key >= SDLK_F1 && key <= SDLK_F12) {
        snprintf(output, 24, "F%d", (int)(key - SDLK_F1 + 1)); return output;
    }
    if (key >= SDLK_F13 && key <= SDLK_F24) {
        snprintf(output, 24, "F%d", (int)(key - SDLK_F13 + 13)); return output;
    }
    switch (key) {
    case SDLK_RETURN: case SDLK_KP_ENTER: return "Enter";
    case SDLK_ESCAPE: return "Escape";
    case SDLK_TAB: return "Tab"; case SDLK_SPACE: return "Space";
    case SDLK_PAUSE: return "Pause"; case SDLK_PRINTSCREEN: return "PrintScreen";
    case SDLK_INSERT: return "Insert"; case SDLK_HOME: return "Home";
    case SDLK_END: return "End"; case SDLK_PAGEUP: return "PageUp";
    case SDLK_PAGEDOWN: return "PageDown"; case SDLK_UP: return "ArrowUp";
    case SDLK_DOWN: return "ArrowDown"; case SDLK_LEFT: return "ArrowLeft";
    case SDLK_RIGHT: return "ArrowRight"; case SDLK_CAPSLOCK: return "CapsLock";
    case SDLK_NUMLOCKCLEAR: return "NumLock"; case SDLK_SCROLLLOCK: return "ScrollLock";
    case SDLK_GRAVE: return "BackQuote"; case SDLK_MINUS: return "-";
    case SDLK_EQUALS: return "="; case SDLK_LEFTBRACKET: return "BracketLeft";
    case SDLK_RIGHTBRACKET: return "BracketRight"; case SDLK_BACKSLASH: return "Backslash";
    case SDLK_SEMICOLON: return "Semicolon"; case SDLK_APOSTROPHE: return "Quote";
    case SDLK_COMMA: return "Comma"; case SDLK_PERIOD: return "Period";
    case SDLK_SLASH: return "Slash";
    case SDLK_KP_0: return "Kp0"; case SDLK_KP_1: return "Kp1";
    case SDLK_KP_2: return "Kp2"; case SDLK_KP_3: return "Kp3";
    case SDLK_KP_4: return "Kp4"; case SDLK_KP_5: return "Kp5";
    case SDLK_KP_6: return "Kp6"; case SDLK_KP_7: return "Kp7";
    case SDLK_KP_8: return "Kp8"; case SDLK_KP_9: return "Kp9";
    case SDLK_KP_MULTIPLY: return "KpMultiply"; case SDLK_KP_PLUS: return "KpPlus";
    case SDLK_KP_MINUS: return "KpMinus"; case SDLK_KP_DECIMAL: return "KpDecimal";
    case SDLK_KP_DIVIDE: return "KpDivide"; default: return NULL;
    }
}

static void append(char *output, size_t capacity, const char *token) {
    size_t length = strlen(output);
    if (length >= capacity) return;
    snprintf(output + length, capacity - length, "%s%s", length ? "+" : "", token);
}

bool yokipet_ui_shortcut_name(const SDL_KeyboardEvent *event, bool reference, char *shortcut) {
    char primary[24]; const char *key = primary_name(event->key, primary);
    bool zoom_chord = reference && (event->mod & SDL_KMOD_CTRL) &&
        !(event->mod & (SDL_KMOD_ALT | SDL_KMOD_GUI));
    bool zoom_plus = zoom_chord && (event->key == SDLK_EQUALS || event->key == SDLK_PLUS ||
        event->key == SDLK_KP_PLUS);
    if (zoom_plus) key = "=";
    if (zoom_chord && event->key == SDLK_KP_MINUS) key = "-";
    if (!key) return false;
    shortcut[0] = 0;
    if (event->mod & SDL_KMOD_CTRL) append(shortcut, YOKIPET_SHORTCUT_CAP, "Control");
    if ((event->mod & SDL_KMOD_SHIFT) && !zoom_plus) append(shortcut, YOKIPET_SHORTCUT_CAP, "Shift");
    if (event->mod & SDL_KMOD_ALT) append(shortcut, YOKIPET_SHORTCUT_CAP, "Alt");
    if (event->mod & SDL_KMOD_GUI) append(shortcut, YOKIPET_SHORTCUT_CAP, "Meta");
    append(shortcut, YOKIPET_SHORTCUT_CAP, key);
    return true;
}

#define DOUBLE_CLICK_NS 500000000ull
#define DOUBLE_CLICK_RADIUS 6

void yokipet_ui_input_begin(YokiPetUIBackend *ui) {
    if (ui) nk_input_begin(&ui->context);
}

void yokipet_ui_input_end(YokiPetUIBackend *ui) {
    if (ui) nk_input_end(&ui->context);
}

static void key_event(YokiPetUIBackend *ui, const SDL_KeyboardEvent *event) {
    bool down = event->down;
    bool control = (event->mod & SDL_KMOD_CTRL) != 0;
    struct nk_context *context = &ui->context;
    switch (event->key) {
    case SDLK_LSHIFT: case SDLK_RSHIFT: nk_input_key(context, NK_KEY_SHIFT, down); break;
    case SDLK_LALT: case SDLK_RALT: nk_input_key(context, NK_KEY_ALT, down); break;
    case SDLK_DELETE: nk_input_key(context, NK_KEY_DEL, down); break;
    case SDLK_RETURN: case SDLK_KP_ENTER: nk_input_key(context, NK_KEY_ENTER, down); break;
    case SDLK_TAB: nk_input_key(context, NK_KEY_TAB, down); break;
    case SDLK_BACKSPACE: nk_input_key(context, NK_KEY_BACKSPACE, down); break;
    case SDLK_HOME:
        nk_input_key(context, NK_KEY_TEXT_START, down);
        nk_input_key(context, NK_KEY_SCROLL_START, down);
        break;
    case SDLK_END:
        nk_input_key(context, NK_KEY_TEXT_END, down);
        nk_input_key(context, NK_KEY_SCROLL_END, down);
        break;
    case SDLK_PAGEUP: nk_input_key(context, NK_KEY_SCROLL_UP, down); break;
    case SDLK_PAGEDOWN: nk_input_key(context, NK_KEY_SCROLL_DOWN, down); break;
    case SDLK_UP: nk_input_key(context, NK_KEY_UP, down); break;
    case SDLK_DOWN: nk_input_key(context, NK_KEY_DOWN, down); break;
    case SDLK_LEFT:
        nk_input_key(context, control ? NK_KEY_TEXT_WORD_LEFT : NK_KEY_LEFT, down);
        break;
    case SDLK_RIGHT:
        nk_input_key(context, control ? NK_KEY_TEXT_WORD_RIGHT : NK_KEY_RIGHT, down);
        break;
    case SDLK_A: if (control) nk_input_key(context, NK_KEY_TEXT_SELECT_ALL, down); break;
    case SDLK_C: if (control) nk_input_key(context, NK_KEY_COPY, down); break;
    case SDLK_V: if (control) nk_input_key(context, NK_KEY_PASTE, down); break;
    case SDLK_X: if (control) nk_input_key(context, NK_KEY_CUT, down); break;
    case SDLK_Z: if (control) nk_input_key(context, NK_KEY_TEXT_UNDO, down); break;
    default: break;
    }
}

static void text_event(YokiPetUIBackend *ui, const char *text) {
    int length = text ? (int)SDL_strlen(text) : 0;
    while (length > 0) {
        nk_rune rune;
        int consumed = nk_utf_decode(text, &rune, length);
        if (consumed <= 0) break;
        nk_input_unicode(&ui->context, rune);
        text += consumed;
        length -= consumed;
    }
}

bool yokipet_ui_event(YokiPetUIBackend *ui, const SDL_Event *event) {
    if (!ui || !event) return false;
    struct nk_context *context = &ui->context;
    float scale = ui->layout_scale > 0.0f ? ui->layout_scale : 1.0f;
    switch (event->type) {
    case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP:
        key_event(ui, &event->key);
        return true;
    case SDL_EVENT_TEXT_INPUT:
        text_event(ui, event->text.text);
        return true;
    case SDL_EVENT_MOUSE_MOTION:
        nk_input_motion(context, (int)(event->motion.x / scale),
            (int)(event->motion.y / scale));
        return true;
    case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP: {
        bool down = event->button.down;
        enum nk_buttons button = event->button.button == SDL_BUTTON_LEFT ? NK_BUTTON_LEFT :
            event->button.button == SDL_BUTTON_MIDDLE ? NK_BUTTON_MIDDLE : NK_BUTTON_RIGHT;
        int x = (int)(event->button.x / scale);
        int y = (int)(event->button.y / scale);
        if (button == NK_BUTTON_LEFT && down) {
            uint64_t now = SDL_GetTicksNS();
            int dx = x - ui->last_left_click_x;
            int dy = y - ui->last_left_click_y;
            if (dx < 0) dx = -dx;
            if (dy < 0) dy = -dy;
            ui->double_click_down = event->button.clicks > 1 ||
                (ui->last_left_click_ns &&
                now - ui->last_left_click_ns <= DOUBLE_CLICK_NS &&
                dx <= DOUBLE_CLICK_RADIUS && dy <= DOUBLE_CLICK_RADIUS);
            if (ui->double_click_down) ui->last_left_click_ns = 0;
            else {
                ui->last_left_click_ns = now;
                ui->last_left_click_x = x;
                ui->last_left_click_y = y;
            }
            if (ui->double_click_down)
                nk_input_button(context, NK_BUTTON_DOUBLE, x, y, nk_true);
        } else if (button == NK_BUTTON_LEFT && ui->double_click_down) {
            nk_input_button(context, NK_BUTTON_DOUBLE, x, y, nk_false);
            ui->double_click_down = false;
        }
        nk_input_button(context, button, x, y, down);
        return true;
    }
    case SDL_EVENT_MOUSE_WHEEL:
        nk_input_scroll(context, nk_vec2(event->wheel.x, event->wheel.y));
        return true;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        ui->last_left_click_ns = 0;
        ui->double_click_down = false;
        return false;
    default: return false;
    }
}
