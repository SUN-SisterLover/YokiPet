#ifndef YOKIPET_PREFERENCES_THEME_H
#define YOKIPET_PREFERENCES_THEME_H

#include "nuklear_config.h"

int yokipet_pref_theme(struct nk_context *context, const char *id,
    const char *title, const char *const *labels, int selected);

#endif
