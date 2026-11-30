#include "runtime.h"
#include "yokipet/audio.h"
#include "yokipet/file.h"
#include "yokipet/path.h"

#include <SDL3/SDL.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>

static bool sound_path(YokiPetApp *app, char *path, size_t capacity) {
    if (app->config.sound.custom_path[0]) {
        snprintf(path, capacity, "%s", app->config.sound.custom_path);
        return true;
    }
    return yokipet_path_join(path, capacity, app->asset_root, "press.wav");
}

YokiPetResult yokipet_app_play_press_sound(YokiPetApp *app, bool preview,
    YokiPetError *error) {
    if (!app || !app->audio) return YOKIPET_ERROR_ARGUMENT;
    if (!preview && (!app->config.sound.enabled ||
        app->config.sound.volume_percent <= 0.0f)) return YOKIPET_OK;
    char path[YOKIPET_PATH_CAP];
    if (!sound_path(app, path, sizeof(path))) return YOKIPET_ERROR_FORMAT;
    return yokipet_audio_play(app->audio, YOKIPET_AUDIO_PRESS, path,
        app->config.sound.volume_percent / 100.0f, error);
}

YokiPetResult yokipet_app_play_reminder_sound(YokiPetApp *app, YokiPetError *error) {
    if (!app || !app->audio) return YOKIPET_ERROR_ARGUMENT;
    if (app->config.sound.reminder_volume_percent <= 0.0f) return YOKIPET_OK;
    char path[YOKIPET_PATH_CAP];
    if (!yokipet_path_join(path, sizeof(path), app->asset_root, "chime.wav")) return YOKIPET_ERROR_FORMAT;
    return yokipet_audio_play(app->audio, YOKIPET_AUDIO_REMINDER, path,
        app->config.sound.reminder_volume_percent / 100.0f, error);
}

static bool audio_extension(const char *path, const char **extension) {
    const char *dot = strrchr(path, '.');
    if (!dot || strlen(dot) > 5) return false;
    static const char *allowed[] = {".wav", ".mp3", ".flac"};
    for (size_t i = 0; i < sizeof(allowed) / sizeof(allowed[0]); ++i) {
        const char *left = dot, *right = allowed[i];
        while (*left && *right && tolower((unsigned char)*left) == *right) {
            left++;
            right++;
        }
        if (!*left && !*right) {
            *extension = allowed[i];
            return true;
        }
    }
    return false;
}

YokiPetResult yokipet_app_import_press_sound(YokiPetApp *app,
    const char *source, YokiPetError *error) {
    const char *extension = NULL;
    if (!app || !source || !audio_extension(source, &extension) ||
        !yokipet_path_is_file(source)) {
        yokipet_error_set(error, YOKIPET_ERROR_ARGUMENT,
            "Select a WAV, MP3 or FLAC audio file");
        return YOKIPET_ERROR_ARGUMENT;
    }
    if (!yokipet_audio_validate(source, error)) return YOKIPET_ERROR_FORMAT;
    char directory[YOKIPET_PATH_CAP], target[YOKIPET_PATH_CAP];
    char temporary[YOKIPET_PATH_CAP], name[64];
    snprintf(name, sizeof(name), "press%s", extension);
    if (!yokipet_path_join(directory, sizeof(directory), app->data_root,
        "custom-audio") || !yokipet_path_create_directory(directory) ||
        !yokipet_path_join(target, sizeof(target), directory, name) ||
        !yokipet_path_join(temporary, sizeof(temporary), directory,
            ".press-upload.tmp")) {
        yokipet_error_set(error, YOKIPET_ERROR_IO,
            "Cannot prepare custom audio storage");
        return YOKIPET_ERROR_IO;
    }
    if (strcmp(source, target) != 0) {
        yokipet_file_remove(temporary);
        if (!yokipet_path_copy_file(source, temporary)) {
            yokipet_error_set(error, YOKIPET_ERROR_IO,
                "Cannot copy custom audio: %s", SDL_GetError());
            return YOKIPET_ERROR_IO;
        }
        yokipet_audio_stop(app->audio, YOKIPET_AUDIO_PRESS);
        if (!yokipet_path_rename(temporary, target)) {
            yokipet_file_remove(temporary);
            yokipet_error_set(error, YOKIPET_ERROR_IO,
                "Cannot install custom audio: %s", SDL_GetError());
            return YOKIPET_ERROR_IO;
        }
    }
    snprintf(app->config.sound.custom_path,
        sizeof(app->config.sound.custom_path), "%s", target);
    return YOKIPET_OK;
}
