#include "yokipet/audio.h"

#include <miniaudio.h>
#include <stdlib.h>

#ifdef _WIN32
#include "../core/windows_utf8.h"
#endif

struct YokiPetAudio {
    ma_engine engine;
    ma_sound sounds[YOKIPET_AUDIO_CHANNEL_COUNT];
    bool initialized;
    bool ready[YOKIPET_AUDIO_CHANNEL_COUNT];
};

YokiPetAudio *yokipet_audio_create(void) {
    return calloc(1, sizeof(YokiPetAudio));
}

void yokipet_audio_stop(YokiPetAudio *audio, YokiPetAudioChannel channel) {
    if (!audio || (unsigned)channel >= YOKIPET_AUDIO_CHANNEL_COUNT || !audio->ready[channel]) return;
    ma_sound_stop(&audio->sounds[channel]);
    ma_sound_uninit(&audio->sounds[channel]);
    audio->ready[channel] = false;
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

YokiPetResult yokipet_audio_play(YokiPetAudio *audio, YokiPetAudioChannel channel, const char *path,
    float volume, YokiPetError *error) {
    if (!audio || (unsigned)channel >= YOKIPET_AUDIO_CHANNEL_COUNT || !path || !path[0]) return YOKIPET_ERROR_ARGUMENT;
    if (!audio->initialized) {
        ma_result result = ma_engine_init(NULL, &audio->engine);
        if (result != MA_SUCCESS) {
            yokipet_error_set(error, YOKIPET_ERROR_PLATFORM,
                "Audio initialization failed: %d", result);
            return YOKIPET_ERROR_PLATFORM;
        }
        audio->initialized = true;
    }
    yokipet_audio_stop(audio, channel);
    ma_sound *sound = &audio->sounds[channel];
    ma_result result = init_sound(&audio->engine, path, sound);
    if (result != MA_SUCCESS) {
        yokipet_error_set(error, YOKIPET_ERROR_IO,
            "Cannot load sound: %s", path);
        return YOKIPET_ERROR_IO;
    }
    audio->ready[channel] = true;
    if (volume < 0.0f) volume = 0.0f;
    if (volume > 1.0f) volume = 1.0f;
    ma_sound_set_volume(sound, volume);
    result = ma_sound_start(sound);
    if (result != MA_SUCCESS) {
        yokipet_audio_stop(audio, channel);
        yokipet_error_set(error, YOKIPET_ERROR_PLATFORM,
            "Cannot start sound: %s", path);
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
    for (int i = 0; i < YOKIPET_AUDIO_CHANNEL_COUNT; ++i)
        yokipet_audio_stop(audio, (YokiPetAudioChannel)i);
    if (audio->initialized) ma_engine_uninit(&audio->engine);
    free(audio);
}
