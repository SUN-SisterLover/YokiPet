#ifndef YOKIPET_PREFERENCES_NOTICE_H
#define YOKIPET_PREFERENCES_NOTICE_H

#include "yokipet/app.h"
#include "yokipet/preferences.h"
#include "nuklear_config.h"

void yokipet_preferences_notice_show(YokiPetApp *app,
    const char *message, bool error);
void yokipet_preferences_notice_show_window(YokiPetPreferences *preferences,
    const char *message, bool error);
void yokipet_preferences_notice_draw(YokiPetPreferences *preferences,
    struct nk_context *context, float width, float height);

#endif
