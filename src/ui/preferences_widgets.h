#ifndef YOKIPET_PREFERENCES_WIDGETS_H
#define YOKIPET_PREFERENCES_WIDGETS_H

#include <stdbool.h>
#include "nuklear_config.h"

void yokipet_pref_section(struct nk_context *context, const char *title);
bool yokipet_pref_toggle(struct nk_context *context, const char *id,
    const char *title, const char *description, bool *value);
bool yokipet_pref_float(struct nk_context *context, const char *id,
    const char *title, const char *description, float minimum, float *value,
    float maximum, float step, float default_value);
bool yokipet_pref_int(struct nk_context *context, const char *id,
    const char *title, const char *description, int minimum, int *value,
    int maximum, int step, int default_value);
bool yokipet_pref_slider(struct nk_context *context, const char *id,
    const char *title, const char *description, float minimum, float *value,
    float maximum, float step, float default_value);
int yokipet_pref_combo(struct nk_context *context, const char *id,
    const char *title, const char *description, const char *const *items,
    int count, int selected);
int yokipet_pref_edit(struct nk_context *context, const char *id,
    const char *title, const char *description, const char *value,
    bool recording, const char *idle_hint, const char *record_hint);
bool yokipet_pref_button(struct nk_context *context, const char *id,
    const char *title, const char *description, const char *button);
/* Returns the selected action, or -1 when none was clicked. */
int yokipet_pref_audio_actions(struct nk_context *context, const char *title,
    const char *file, const char *select, const char *play, const char *restore);
bool yokipet_pref_check_button(struct nk_context *context, const char *id,
    const char *title, const char *summary, const char *button);

#endif
