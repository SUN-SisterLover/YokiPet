#ifndef YOKIPET_STUDIO_UI_H
#define YOKIPET_STUDIO_UI_H

#include "ui_catime.h"
#include "preferences_schedule.h"

void yokipet_month_title(YokiPetApp *app, int year, int month, char *text, size_t capacity);
void yokipet_weekday_labels(YokiPetApp *app, const char *labels[7], char storage[7][16]);
struct nk_color yokipet_schedule_color(int index);
void yokipet_studio_duration(char *text, size_t capacity, uint64_t ms);
bool yokipet_studio_header(YokiPetPreferences *value, struct nk_context *context,
    float width, float height, bool dark, bool interactive);
bool yokipet_studio_drag_hit(YokiPetPreferences *value, float x, float y, float width);

#endif
