#ifndef YOKIPET_UI_FONT_H
#define YOKIPET_UI_FONT_H

#include <stddef.h>
#include <stdbool.h>

const char *yokipet_ui_system_font(char *path, size_t capacity, bool multilingual);
const char *yokipet_ui_system_heading_font(char *path, size_t capacity,
    bool multilingual);
const char *yokipet_ui_system_korean_font(char *path, size_t capacity);
const char *yokipet_ui_system_korean_heading_font(char *path, size_t capacity);

#endif
