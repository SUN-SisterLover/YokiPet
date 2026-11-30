#ifndef YOKIPET_AUDIO_H
#define YOKIPET_AUDIO_H

#include "yokipet/common.h"

typedef struct YokiPetAudio YokiPetAudio;

YokiPetAudio *yokipet_audio_create(void);
void yokipet_audio_destroy(YokiPetAudio *audio);
YokiPetResult yokipet_audio_play(YokiPetAudio *audio, const char *path,
    float volume, YokiPetError *error);
bool yokipet_audio_validate(const char *path, YokiPetError *error);
void yokipet_audio_stop(YokiPetAudio *audio);

#endif
