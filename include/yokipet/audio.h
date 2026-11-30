#ifndef YOKIPET_AUDIO_H
#define YOKIPET_AUDIO_H

#include "yokipet/common.h"

typedef struct YokiPetAudio YokiPetAudio;
typedef enum YokiPetAudioChannel {
    YOKIPET_AUDIO_PRESS,
    YOKIPET_AUDIO_REMINDER,
    YOKIPET_AUDIO_CHANNEL_COUNT
} YokiPetAudioChannel;

YokiPetAudio *yokipet_audio_create(void);
void yokipet_audio_destroy(YokiPetAudio *audio);
YokiPetResult yokipet_audio_play(YokiPetAudio *audio, YokiPetAudioChannel channel, const char *path,
    float volume, YokiPetError *error);
bool yokipet_audio_validate(const char *path, YokiPetError *error);
void yokipet_audio_stop(YokiPetAudio *audio, YokiPetAudioChannel channel);

#endif
