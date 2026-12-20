#include "preferences_internal.h"
#include "preferences_state.h"
#include "preferences_model_cover.h"
#include "../runtime/model_import.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct YokiPetImportJob {
    size_t count;
    char **paths;
    char data_root[YOKIPET_PATH_CAP];
    char first_id[YOKIPET_ID_CAP];
    size_t imported_count;
    YokiPetResult result;
    YokiPetError error;
    YokiPetImportDialog *dialog;
    bool completion;
} YokiPetImportJob;

enum {
    YOKIPET_IMPORT_EVENT_CODE = 0x42434e49,
    YOKIPET_IMPORT_COMPLETE_CODE = 0x42434e4a
};

struct YokiPetImportDialog {
    SDL_Mutex *mutex;
    Uint32 event_type;
    SDL_WindowID window_id;
    YokiPetFilePurpose purpose;
    Uint64 draft;
    SDL_Thread *worker;
    YokiPetImportJob *worker_job;
    int references;
    bool active;
    bool open;
    bool busy;
};

static void free_job(YokiPetImportJob *job) {
    if (!job) return;
    for (size_t i = 0; i < job->count; ++i) SDL_free(job->paths[i]);
    SDL_free(job->paths);
    SDL_free(job);
}

static void release_dialog(YokiPetImportDialog *dialog) {
    bool destroy = false;
    SDL_LockMutex(dialog->mutex);
    destroy = --dialog->references == 0;
    SDL_UnlockMutex(dialog->mutex);
    if (destroy) {
        SDL_DestroyMutex(dialog->mutex);
        SDL_free(dialog);
    }
}

YokiPetImportDialog *yokipet_preferences_import_create(void) {
    YokiPetImportDialog *dialog = SDL_calloc(1, sizeof(*dialog));
    if (!dialog) return NULL;
    dialog->event_type = SDL_RegisterEvents(1);
    dialog->mutex = SDL_CreateMutex();
    if (dialog->event_type == (Uint32)-1 || !dialog->mutex) {
        if (dialog->mutex) SDL_DestroyMutex(dialog->mutex);
        SDL_free(dialog);
        return NULL;
    }
    dialog->references = 1;
    dialog->active = true;
    return dialog;
}

void yokipet_preferences_import_destroy(YokiPetImportDialog *dialog) {
    if (!dialog) return;
    SDL_LockMutex(dialog->mutex);
    dialog->active = false;
    dialog->open = false;
    SDL_Thread *worker = dialog->worker;
    SDL_UnlockMutex(dialog->mutex);
    if (worker) SDL_WaitThread(worker, NULL);
    bool release_worker = false;
    SDL_LockMutex(dialog->mutex);
    dialog->worker = NULL;
    SDL_Event event;
    while (SDL_PeepEvents(&event, 1, SDL_GETEVENT, dialog->event_type,
        dialog->event_type) > 0) {
        if (event.user.data2 != dialog) continue;
        YokiPetImportJob *job = (YokiPetImportJob *)event.user.data1;
        release_worker = release_worker || (job && job->completion);
        free_job(job);
    }
    dialog->worker_job = NULL;
    dialog->busy = false;
    SDL_UnlockMutex(dialog->mutex);
    if (release_worker) release_dialog(dialog);
    release_dialog(dialog);
}

bool yokipet_preferences_import_is_open(const YokiPetImportDialog *dialog) {
    if (!dialog) return false;
    SDL_LockMutex(dialog->mutex);
    bool open = dialog->open || dialog->busy;
    SDL_UnlockMutex(dialog->mutex);
    return open;
}

static YokiPetImportJob *copy_job(const char *const *files) {
    if (!files || !files[0]) return NULL;
    size_t count = 0;
    while (files[count]) ++count;
    YokiPetImportJob *job = SDL_calloc(1, sizeof(*job));
    if (!job) return NULL;
    job->paths = SDL_calloc(count, sizeof(*job->paths));
    if (!job->paths) { SDL_free(job); return NULL; }
    job->count = count;
    for (size_t i = 0; i < count; ++i) {
        job->paths[i] = SDL_strdup(files[i]);
        if (!job->paths[i]) { free_job(job); return NULL; }
    }
    return job;
}

static YokiPetImportJob *copy_path(const char *path) {
    const char *files[] = {path, NULL};
    return path && path[0] ? copy_job(files) : NULL;
}

static int SDLCALL import_worker(void *userdata) {
    YokiPetImportJob *job = userdata;
    job->result = YOKIPET_ERROR_FORMAT;
    for (size_t i = 0; i < job->count; ++i) {
        YokiPetImportReceipt receipt;
        YokiPetError error = {0};
        YokiPetResult result = yokipet_import_install(job->paths[i],
            job->data_root, &receipt, &error);
        if (result == YOKIPET_OK) {
            if (!job->first_id[0] && receipt.count)
                snprintf(job->first_id, sizeof(job->first_id), "%s", receipt.ids[0]);
            job->imported_count += receipt.count;
            job->result = YOKIPET_OK;
        } else if (!job->error.message[0]) {
            job->result = result;
            job->error = error;
        }
    }
    if (!job->imported_count && !job->error.message[0])
        yokipet_error_set(&job->error, job->result,
            "No model could be imported");
    SDL_Event event = {0};
    SDL_LockMutex(job->dialog->mutex);
    bool notify = job->dialog->active;
    if (notify) {
        job->completion = true;
        event.type = job->dialog->event_type;
        event.user.windowID = job->dialog->window_id;
        event.user.code = YOKIPET_IMPORT_COMPLETE_CODE;
        event.user.data1 = job;
        event.user.data2 = job->dialog;
        notify = SDL_PushEvent(&event);
    }
    if (!notify) {
        job->dialog->worker_job = NULL;
        job->dialog->busy = false;
    }
    SDL_UnlockMutex(job->dialog->mutex);
    if (!notify) {
        YokiPetImportDialog *dialog = job->dialog;
        free_job(job);
        release_dialog(dialog);
    }
    return 0;
}

static bool start_job(YokiPetImportDialog *dialog, YokiPetApp *app,
    SDL_WindowID window_id, YokiPetImportJob *job) {
    if (!dialog || !app || !job || !app->data_root[0]) return false;
    snprintf(job->data_root, sizeof(job->data_root), "%s", app->data_root);
    job->dialog = dialog;
    SDL_LockMutex(dialog->mutex);
    if (!dialog->active || dialog->busy || dialog->open) {
        SDL_UnlockMutex(dialog->mutex);
        return false;
    }
    dialog->window_id = window_id;
    dialog->busy = true;
    dialog->worker_job = job;
    ++dialog->references;
    dialog->worker = SDL_CreateThread(import_worker, "yokipet-model-import", job);
    if (!dialog->worker) {
        dialog->worker_job = NULL;
        dialog->busy = false;
        --dialog->references;
    }
    SDL_UnlockMutex(dialog->mutex);
    return dialog->worker != NULL;
}

static void SDLCALL import_callback(void *userdata, const char *const *files,
    int filter) {
    (void)filter;
    YokiPetImportDialog *dialog = userdata;
    YokiPetImportJob *job = copy_job(files);
    SDL_Event event = {0};
    bool pushed = false;
    SDL_LockMutex(dialog->mutex);
    event.type = dialog->event_type;
    event.user.windowID = dialog->window_id;
    event.user.code = YOKIPET_IMPORT_EVENT_CODE;
    event.user.data1 = job;
    event.user.data2 = dialog;
    if (dialog->active && !dialog->busy && job) pushed = SDL_PushEvent(&event);
    if (!pushed) dialog->open = false;
    SDL_UnlockMutex(dialog->mutex);
    if (!pushed) free_job(job);
    release_dialog(dialog);
}

bool yokipet_preferences_import_open(YokiPetImportDialog *dialog,
    SDL_Window *window) {
    return yokipet_preferences_pick_file(dialog, window, YOKIPET_FILE_MODEL, 0);
}

/* SDL can finish the file dialog on a worker thread. Pass paths back through
 * the app's event queue and keep the original draft identity until dispatch. */
bool yokipet_preferences_pick_file(YokiPetImportDialog *dialog,
    SDL_Window *window, YokiPetFilePurpose purpose, Uint64 draft) {
    if (!dialog || !window) return false;
    SDL_LockMutex(dialog->mutex);
    if (!dialog->active || dialog->open || dialog->busy) {
        SDL_UnlockMutex(dialog->mutex);
        return false;
    }
    dialog->open = true;
    dialog->purpose = purpose;
    dialog->draft = draft;
    dialog->window_id = SDL_GetWindowID(window);
    ++dialog->references;
    SDL_UnlockMutex(dialog->mutex);
    static const SDL_DialogFileFilter filters[] = {
        [YOKIPET_FILE_MODEL] = {"PNG images", "png"},
        [YOKIPET_FILE_ORDER_IMAGE] = {"Images", "png;jpg;jpeg;webp;bmp"},
        [YOKIPET_FILE_SOUND] = {"Audio files", "wav;mp3;flac"}
    };
    SDL_ShowOpenFileDialog(import_callback, dialog, window, &filters[purpose], 1,
        NULL, purpose == YOKIPET_FILE_MODEL);
    return true;
}

static void complete_job(YokiPetImportDialog *dialog, YokiPetApp *app,
    YokiPetImportJob *job) {
    SDL_Thread *worker = NULL;
    SDL_LockMutex(dialog->mutex);
    if (dialog->worker_job == job) {
        worker = dialog->worker;
        dialog->worker = NULL;
        dialog->worker_job = NULL;
        dialog->busy = false;
    }
    SDL_UnlockMutex(dialog->mutex);
    if (worker) SDL_WaitThread(worker, NULL);
    if (job->result == YOKIPET_OK && job->first_id[0]) {
        SDL_GL_MakeCurrent(app->window, app->gl_context);
        yokipet_app_rescan_models(app);
        if (!yokipet_app_select_model(app, job->first_id)) {
            job->result = YOKIPET_ERROR_FORMAT;
            yokipet_error_set(&job->error, job->result,
                "PNG imported but could not be loaded");
        }
    }
    yokipet_preferences_import_complete(app, job->result, &job->error,
        job->imported_count);
    free_job(job);
    release_dialog(dialog);
}

bool yokipet_preferences_import_event(YokiPetImportDialog *dialog,
    YokiPetApp *app, const SDL_Event *event) {
    if (!dialog || !event || event->type != dialog->event_type ||
        event->user.data2 != dialog) return false;
    YokiPetImportJob *job = (YokiPetImportJob *)event->user.data1;
    if (event->user.code == YOKIPET_IMPORT_EVENT_CODE) {
        SDL_Window *owner = SDL_GetWindowFromID(event->user.windowID);
        SDL_LockMutex(dialog->mutex);
        dialog->open = false;
        bool accept = dialog->active && owner && app && job && job->count;
        YokiPetFilePurpose purpose = dialog->purpose;
        Uint64 draft = dialog->draft;
        SDL_UnlockMutex(dialog->mutex);
        if (accept && purpose == YOKIPET_FILE_MODEL) {
            if (start_job(dialog, app, event->user.windowID, job)) return true;
        } else if (accept && purpose == YOKIPET_FILE_ORDER_IMAGE && app->studio &&
            owner == app->studio->window) {
            YokiPetSchedulePage *page = &app->studio->schedule;
            if (page->dialog_open && !page->closing_ns && page->opened_ns == draft)
                yokipet_schedule_drop_file(page, job->paths[0]);
        } else if (accept && purpose == YOKIPET_FILE_SOUND && app->preferences &&
            owner == app->preferences->window) {
            yokipet_preferences_apply_sound(app, job->paths[0]);
        }
        free_job(job);
        return true;
    }
    if (event->user.code == YOKIPET_IMPORT_COMPLETE_CODE && app && job) {
        complete_job(dialog, app, job);
        return true;
    }
    return false;
}

void yokipet_preferences_import_path(YokiPetApp *app,
    SDL_Window *window, const char *path) {
    if (!app || !app->preferences || !window || !path || !path[0]) return;
    YokiPetImportJob *job = copy_path(path);
    if (!job || !start_job(app->preferences->import_dialog, app,
        SDL_GetWindowID(window), job)) free_job(job);
    else app->preferences->render_dirty = true;
}
