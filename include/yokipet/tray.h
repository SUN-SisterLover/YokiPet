#ifndef YOKIPET_TRAY_H
#define YOKIPET_TRAY_H

#include "yokipet/common.h"

typedef struct YokiPetApp YokiPetApp;
typedef struct YokiPetTray YokiPetTray;

YokiPetTray *yokipet_tray_create(YokiPetApp *app, YokiPetError *error);
void yokipet_tray_destroy(YokiPetTray *tray);
void yokipet_tray_sync(YokiPetTray *tray);
bool yokipet_tray_self_test(YokiPetTray *tray);

#endif
