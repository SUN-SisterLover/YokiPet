#ifndef YOKIPET_PREFERENCES_INTERNAL_H
#define YOKIPET_PREFERENCES_INTERNAL_H

#include "yokipet/app.h"
#include "nuklear_config.h"
#include "ui_catime.h"
#include <SDL3/SDL.h>

void yokipet_preferences_page_cat(YokiPetApp *app, struct nk_context *context);
void yokipet_preferences_page_sound(YokiPetApp *app, struct nk_context *context);
void yokipet_preferences_page_general(YokiPetApp *app, struct nk_context *context);
void yokipet_preferences_page_model(YokiPetPreferences *value,
    struct nk_context *context);
bool yokipet_preferences_adjust_dialog_active(const YokiPetApp *app);
void yokipet_preferences_adjust_dialog_open(YokiPetApp *app, const char *id);
void yokipet_preferences_adjust_dialog_draw(YokiPetApp *app,
    struct nk_context *context);
void yokipet_preferences_adjust_dialog_close(YokiPetApp *app, bool save);
void yokipet_preferences_adjust_dialog_clear(const YokiPetApp *app);
void yokipet_preferences_page_shortcuts(YokiPetPreferences *value,
    struct nk_context *context);
void yokipet_preferences_page_schedule(YokiPetPreferences *value,
    struct nk_context *context);
bool yokipet_preferences_shortcut_active(const YokiPetPreferences *value,
    const char *id);
void yokipet_preferences_shortcut_begin(YokiPetPreferences *value,
    const char *id, char *target, int capacity);
bool yokipet_preferences_shortcut_event(YokiPetPreferences *value,
    const SDL_Event *event);
void yokipet_preferences_shortcut_cancel(YokiPetPreferences *value);
void yokipet_preferences_shortcut_smoke(YokiPetPreferences *value);
void yokipet_preferences_import_path(YokiPetApp *app, SDL_Window *window,
    const char *path);
void yokipet_preferences_import_complete(YokiPetApp *app,
    YokiPetResult result, const YokiPetError *error, size_t imported_count);
void yokipet_preferences_model_cache_clear(YokiPetApp *app);
bool yokipet_preferences_remove_dialog_active(const YokiPetApp *app);
void yokipet_preferences_remove_dialog_open(YokiPetApp *app, const char *id);
void yokipet_preferences_remove_dialog_draw(YokiPetApp *app,
    struct nk_context *context);
void yokipet_preferences_remove_dialog_clear(const YokiPetApp *app);
void yokipet_preferences_remove_dialog_close(YokiPetApp *app);

typedef struct YokiPetImportDialog YokiPetImportDialog;
YokiPetImportDialog *yokipet_preferences_import_create(void);
void yokipet_preferences_import_destroy(YokiPetImportDialog *dialog);
bool yokipet_preferences_import_open(YokiPetImportDialog *dialog,
    SDL_Window *window);
bool yokipet_preferences_import_is_open(const YokiPetImportDialog *dialog);
bool yokipet_preferences_import_event(YokiPetImportDialog *dialog,
    YokiPetApp *app, const SDL_Event *event);
typedef enum YokiPetFilePurpose {
    YOKIPET_FILE_MODEL, YOKIPET_FILE_ORDER_IMAGE, YOKIPET_FILE_SOUND
} YokiPetFilePurpose;
bool yokipet_preferences_pick_file(YokiPetImportDialog *dialog,
    SDL_Window *window, YokiPetFilePurpose purpose, Uint64 draft);
void yokipet_preferences_apply_sound(YokiPetApp *app, const char *path);

#endif
