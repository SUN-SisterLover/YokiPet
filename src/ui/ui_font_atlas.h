#ifndef YOKIPET_UI_FONT_ATLAS_H
#define YOKIPET_UI_FONT_ATLAS_H

#include "ui_backend.h"

bool yokipet_ui_font_atlas_create(YokiPetUIBackend *ui,
    const char *body_path, const char *body_fallback_path,
    const char *body_korean_fallback_path, const char *heading_path,
    const char *heading_fallback_path,
    const char *heading_korean_fallback_path,
    const nk_rune *glyph_ranges, float raster_scale);
bool yokipet_ui_font_atlas_reload(YokiPetUIBackend *ui,
    const char *body_path, const char *body_fallback_path,
    const char *body_korean_fallback_path, const char *heading_path,
    const char *heading_fallback_path,
    const char *heading_korean_fallback_path,
    const nk_rune *glyph_ranges, float raster_scale);
void yokipet_ui_font_atlas_destroy(YokiPetUIBackend *ui);

#endif
