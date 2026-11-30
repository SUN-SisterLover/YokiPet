#ifndef YOKIPET_UTF8_H
#define YOKIPET_UTF8_H

#include <stdbool.h>
#include <stddef.h>

bool yokipet_utf8_valid(const char *text);
bool yokipet_utf8_normalize_legacy(const char *text,
    char *output, size_t capacity);

#endif
