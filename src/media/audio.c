#include "yokipet/audio.h"

#include <miniaudio.h>
#include <stdlib.h>

#ifdef _WIN32
#include "../core/windows_utf8.h"
#endif

struct YokiPetAudio {
    ma_engine engine;
    ma_sound sound;
    bool initialized;
    bool sound_ready;
};

YokiPetAudio *yokipet_audio_create(void) {
    return calloc(1, sizeof(YokiPetAudio));
}

void yokipet_audio_stop(YokiPetAudio *audio) {
    if (!audio || !audio->sound_ready) return;
    ma_sound_stop(&audio->sound);
    ma_sound_uninit(&audio->sound);
    audio->sound_ready = false;
}

static ma_result init_sound(ma_engine *engine, const char *path, ma_sound *sound) {
#ifdef _WIN32
    wchar_t *wide = yokipet_windows_wide(path);
    if (!wide) return MA_INVALID_ARGS;
    ma_result result = ma_sound_init_from_file_w(engine, wide,
        MA_SOUND_FLAG_DECODE | MA_SOUND_FLAG_ASYNC, NULL, NULL, sound);
    free(wide);
    return result;
#else
    return ma_sound_init_from_file(engine, path,
        MA_SOUND_FLAG_DECODE | MA_SOUND_FLAG_ASYNC, NULL, NULL, sound);
#endif
}

YokiPetResult yokipet_audio_play(YokiPetAudio *audio, const char *path,
    float volume, YokiPetError *error) {
    if (!audio || !path || !path[0]) return YOKIPET_ERROR_ARGUMENT;
    if (!audio->initialized) {
        ma_result result = ma_engine_init(NULL, &audio->engine);
        if (result != MA_SUCCESS) {
            yokipet_error_set(error, YOKIPET_ERROR_PLATFORM,
                "Audio initialization failed: %d", result);
            return YOKIPET_ERROR_PLATFORM;
        }
        audio->initialized = true;
    }
    yokipet_audio_stop(audio);
    ma_result result = init_sound(&audio->engine, path, &audio->sound);
    if (result != MA_SUCCESS) {
        yokipet_error_set(error, YOKIPET_ERROR_IO,
            "Cannot load press sound: %s", path);
        return YOKIPET_ERROR_IO;
    }
    audio->sound_ready = true;
    if (volume < 0.0f) volume = 0.0f;
    if (volume > 1.0f) volume = 1.0f;
    ma_sound_set_volume(&audio->sound, volume);
    result = ma_sound_start(&audio->sound);
    if (result != MA_SUCCESS) {
        yokipet_audio_stop(audio);
        yokipet_error_set(error, YOKIPET_ERROR_PLATFORM,
            "Cannot start press sound: %s", path);
        return YOKIPET_ERROR_PLATFORM;
    }
    return YOKIPET_OK;
}

bool yokipet_audio_validate(const char *path, YokiPetError *error) {
    if (!path || !path[0]) return false;
    ma_decoder decoder;
    ma_result result;
#ifdef _WIN32
    wchar_t *wide = yokipet_windows_wide(path);
    result = wide ? ma_decoder_init_file_w(wide, NULL, &decoder) : MA_INVALID_ARGS;
    free(wide);
#else
    result = ma_decoder_init_file(path, NULL, &decoder);
#endif
    if (result != MA_SUCCESS) {
        yokipet_error_set(error, YOKIPET_ERROR_FORMAT,
            "Unsupported or damaged audio file: %s", path);
        return false;
    }
    ma_decoder_uninit(&decoder);
    return true;
}

void yokipet_audio_destroy(YokiPetAudio *audio) {
    if (!audio) return;
    yokipet_audio_stop(audio);
    if (audio->initialized) ma_engine_uninit(&audio->engine);
    free(audio);
}
