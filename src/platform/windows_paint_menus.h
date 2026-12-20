#ifndef YOKIPET_WINDOWS_PAINT_MENUS_H
#define YOKIPET_WINDOWS_PAINT_MENUS_H
#include <stdbool.h>

typedef enum YokiPetPaintApp {
    YOKIPET_PAINT_SAI, YOKIPET_PAINT_CSP, YOKIPET_PAINT_COUNT
} YokiPetPaintApp;
typedef enum YokiPetPaintMenuStatus {
    YOKIPET_PAINT_CLOSED, YOKIPET_PAINT_UNAVAILABLE, YOKIPET_PAINT_READABLE
} YokiPetPaintMenuStatus;
void yokipet_paint_menus_refresh(void);
YokiPetPaintMenuStatus yokipet_paint_menu_status(YokiPetPaintApp app);
const char *yokipet_paint_menu_command(YokiPetPaintApp app, const char *binding, bool reference);
#endif
