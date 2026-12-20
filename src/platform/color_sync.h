#ifndef YOKIPET_COLOR_SYNC_H
#define YOKIPET_COLOR_SYNC_H

#include "yokipet/palette.h"

typedef enum YokiPetColorTarget {
    COLOR_OFF, COLOR_AUTO, COLOR_PS, COLOR_CSP
} YokiPetColorTarget;

typedef enum YokiPetLinkStatus {
    LINK_OFF, LINK_WAITING, LINK_CONNECTING, LINK_READY, LINK_BUSY,
    LINK_NEEDS_QR, LINK_REJECTED, LINK_LOST, LINK_FAILED
} YokiPetLinkStatus;

/* Foreground means the current drawing slot. In CSP this can be the sub
   color, in which case background is the main color. */
typedef struct YokiPetColorPair {
    uint32_t foreground, background;
    YokiPetHSB hsb;
    bool has_background, sub, transparent;
} YokiPetColorPair;

typedef struct YokiPetColorView {
    YokiPetColorTarget mode, target;
    YokiPetLinkStatus status;
    YokiPetColorPair pair;
    uint64_t session, revision;
    bool paired;
} YokiPetColorView;

typedef struct YokiPetColorSync YokiPetColorSync;
struct SDL_Surface;

#ifdef _WIN32
YokiPetColorSync *yokipet_sync_create(void);
void yokipet_sync_destroy(YokiPetColorSync *sync);
void yokipet_sync_select(YokiPetColorSync *sync, YokiPetColorTarget mode);
bool yokipet_sync_pair(YokiPetColorSync *sync, struct SDL_Surface *qr);
bool yokipet_sync_snapshot(YokiPetColorSync *sync, YokiPetColorView *view);
bool yokipet_sync_send(YokiPetColorSync *sync, const YokiPetColorView *view,
    const YokiPetColorPair *pair, bool both);
#endif
#endif
