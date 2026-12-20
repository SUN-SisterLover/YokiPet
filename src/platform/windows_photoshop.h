#ifndef YOKIPET_WINDOWS_PHOTOSHOP_H
#define YOKIPET_WINDOWS_PHOTOSHOP_H
#include <stdbool.h>
typedef enum YokiPetPhotoshopStatus {
    YOKIPET_PS_CLOSED, YOKIPET_PS_READING, YOKIPET_PS_BUSY, YOKIPET_PS_READY
} YokiPetPhotoshopStatus;
bool yokipet_photoshop_refresh(bool requested);
const char *yokipet_photoshop_command(const char *binding, bool reference);
#endif
