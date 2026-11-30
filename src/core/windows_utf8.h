#ifndef YOKIPET_WINDOWS_UTF8_H
#define YOKIPET_WINDOWS_UTF8_H

#ifdef _WIN32
#include <stdbool.h>
#include <stddef.h>
#include <wchar.h>

wchar_t *yokipet_windows_wide(const char *text);
bool yokipet_windows_utf8(const wchar_t *text, char *output, size_t capacity);
#endif

#endif
