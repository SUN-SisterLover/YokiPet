#include "yokipet/common.h"

#include <stdarg.h>
#include <stdio.h>

void yokipet_error_set(YokiPetError *error, YokiPetResult code, const char *format, ...) {
    if (!error) return;
    error->code = code;
    if (!format) {
        error->message[0] = '\0';
        return;
    }
    va_list args;
    va_start(args, format);
    vsnprintf(error->message, sizeof(error->message), format, args);
    va_end(args);
}
