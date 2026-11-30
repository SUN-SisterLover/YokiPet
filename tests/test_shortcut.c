#include "test.h"
#include "yokipet/shortcut.h"

#include <string.h>

static YokiPetInputEvent key(YokiPetInputKind kind, const char *name) {
    YokiPetInputEvent event = {.kind = kind};
    snprintf(event.name, sizeof(event.name), "%s", name);
    return event;
}

void test_shortcut(void) {
    YokiPetShortcutState state;
    yokipet_shortcut_init(&state);
    YokiPetInputEvent control = key(YOKIPET_INPUT_KEY_DOWN, "ControlLeft");
    YokiPetInputEvent letter = key(YOKIPET_INPUT_KEY_DOWN, "KeyB");
    CHECK(!yokipet_shortcut_update(&state, &control));
    CHECK(yokipet_shortcut_update(&state, &letter));
    CHECK(yokipet_shortcut_matches(&state, &letter, "Control+B"));
    CHECK(!yokipet_shortcut_matches(&state, &letter, "Control+Shift+B"));
    CHECK(!yokipet_shortcut_update(&state, &letter));
    YokiPetInputEvent up = key(YOKIPET_INPUT_KEY_UP, "KeyB");
    yokipet_shortcut_update(&state, &up);
    control.kind = YOKIPET_INPUT_KEY_UP;
    yokipet_shortcut_update(&state, &control);
    YokiPetInputEvent function = key(YOKIPET_INPUT_KEY_DOWN, "F1");
    CHECK(yokipet_shortcut_update(&state, &function));
    CHECK(yokipet_shortcut_matches(&state, &function, "F1"));
    YokiPetInputEvent comma = key(YOKIPET_INPUT_KEY_DOWN, "Comma");
    up = key(YOKIPET_INPUT_KEY_UP, "F1");
    yokipet_shortcut_update(&state, &up);
    control.kind = YOKIPET_INPUT_KEY_DOWN;
    yokipet_shortcut_update(&state, &control);
    CHECK(yokipet_shortcut_update(&state, &comma));
    CHECK(yokipet_shortcut_matches(&state, &comma, "Control+Comma"));
    up = key(YOKIPET_INPUT_KEY_UP, "Comma");
    yokipet_shortcut_update(&state, &up);
    control.kind = YOKIPET_INPUT_KEY_UP;
    yokipet_shortcut_update(&state, &control);
    YokiPetInputEvent alt = key(YOKIPET_INPUT_KEY_DOWN, "Alt");
    YokiPetInputEvent digit = key(YOKIPET_INPUT_KEY_DOWN, "Num1");
    CHECK(!yokipet_shortcut_update(&state, &alt));
    CHECK(yokipet_shortcut_update(&state, &digit));
    CHECK(yokipet_shortcut_matches(&state, &digit, "Alt+1"));

    YokiPetInputEvent gamepad = {
        .kind = YOKIPET_INPUT_GAMEPAD_BUTTON, .value = 1.0f
    };
    snprintf(gamepad.name, sizeof(gamepad.name), "South");
    CHECK(yokipet_shortcut_matches(&state, &gamepad, "Gamepad:South"));
    CHECK(!yokipet_shortcut_matches(&state, &gamepad, "South"));
    gamepad.value = 0.0f;
    CHECK(!yokipet_shortcut_matches(&state, &gamepad, "Gamepad:South"));
}
