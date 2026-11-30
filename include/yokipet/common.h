#ifndef YOKIPET_COMMON_H
#define YOKIPET_COMMON_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define YOKIPET_NAME "YokiPet"
#define YOKIPET_PET_WINDOW_TITLE "YokiPet - Pet"
#define YOKIPET_SETTINGS_WINDOW_TITLE "YokiPet - Settings"
#define YOKIPET_STUDIO_WINDOW_TITLE "YokiPet - Studio"
#define YOKIPET_SLUG "yoki-pet"
#define YOKIPET_EXECUTABLE "YokiPet"
#define YOKIPET_APP_ID "com.yokipet.desktop"
#define YOKIPET_NAME_W L"YokiPet"
#define YOKIPET_PET_WINDOW_TITLE_W L"YokiPet - Pet"
#define YOKIPET_PATH_CAP 1024
#define YOKIPET_ID_CAP 128
#define YOKIPET_SHORTCUT_CAP 128
#define YOKIPET_MODEL_CAP 128
#define YOKIPET_BEHAVIOR_CAP 128
#define YOKIPET_AUTO_RELEASE_CAP 64

typedef enum YokiPetResult {
    YOKIPET_OK = 0,
    YOKIPET_ERROR_ARGUMENT,
    YOKIPET_ERROR_IO,
    YOKIPET_ERROR_FORMAT,
    YOKIPET_ERROR_MEMORY,
    YOKIPET_ERROR_PLATFORM
} YokiPetResult;

typedef struct YokiPetError {
    YokiPetResult code;
    char message[256];
} YokiPetError;

#ifdef __cplusplus
extern "C" {
#endif

void yokipet_error_set(YokiPetError *error, YokiPetResult code, const char *format, ...);

#ifdef __cplusplus
}
#endif

#endif
