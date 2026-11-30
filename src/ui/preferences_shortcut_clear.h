#ifndef YOKIPET_PREFERENCES_SHORTCUT_CLEAR_H
#define YOKIPET_PREFERENCES_SHORTCUT_CLEAR_H

#include "ui_catime.h"

bool yokipet_pref_shortcut_clear(struct nk_context *context,
    struct nk_command_buffer *canvas, const char *id, struct nk_rect bounds,
    YokiPetUIPalette palette, float opacity, bool enabled);

#endif
