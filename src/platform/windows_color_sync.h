#ifndef YOKIPET_WINDOWS_COLOR_SYNC_H
#define YOKIPET_WINDOWS_COLOR_SYNC_H

#include "color_sync.h"
#include <wchar.h>

typedef struct YokiPetCspTicket {
    uint16_t port;
    char generation[48], credential[129];
} YokiPetCspTicket;
typedef struct YokiPetCspClient YokiPetCspClient;

void yokipet_sync_accept(YokiPetColorSync *sync, const YokiPetCspTicket *ticket);
bool yokipet_csp_auth_detail(const YokiPetCspTicket *ticket, char *detail, size_t capacity);
bool yokipet_csp_scan(struct SDL_Surface *surface, YokiPetCspTicket *ticket);
bool yokipet_csp_set_detail(char *detail, size_t capacity,
    const YokiPetColorPair *pair, bool other);
bool yokipet_csp_color(const char *detail, YokiPetColorPair *result);
YokiPetCspClient *yokipet_csp_open(const YokiPetCspTicket *ticket, uint32_t pid);
void yokipet_csp_close(YokiPetCspClient *client);
bool yokipet_csp_heartbeat(YokiPetCspClient *client, bool active);
bool yokipet_csp_exchange(YokiPetCspClient *client,
    const YokiPetColorPair *write, bool both, YokiPetColorPair *result);

bool yokipet_ps_color_script(wchar_t *script, size_t capacity,
    const YokiPetColorPair *write, bool both);
bool yokipet_ps_color_result(const wchar_t *response, YokiPetColorPair *result);
bool yokipet_ps_exchange(const YokiPetColorPair *write, bool both, YokiPetColorPair *result);

/* Process discovery and COM are separate so tests can drive the real
   worker without accessing the desktop or a user's Photoshop instance. */
typedef struct YokiPetPaintApps {
    uint32_t ps, csp;
    YokiPetColorTarget front;
    bool active, drawing;
} YokiPetPaintApps;
typedef struct YokiPetPaintIO {
    void (*detect)(YokiPetPaintApps *apps, bool refresh);
    bool (*photoshop)(const YokiPetColorPair *write, bool both, YokiPetColorPair *result);
} YokiPetPaintIO;
YokiPetColorSync *yokipet_sync_create_with(YokiPetPaintIO io);
#endif
