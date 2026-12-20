#ifndef YOKIPET_I18N_H
#define YOKIPET_I18N_H

#include "yokipet/config.h"

typedef struct YokiPetI18n YokiPetI18n;

YokiPetI18n *yokipet_i18n_create(const char *root, YokiPetLanguage language, YokiPetError *error);
void yokipet_i18n_destroy(YokiPetI18n *i18n);
YokiPetResult yokipet_i18n_reload(YokiPetI18n *i18n, YokiPetLanguage language,
    YokiPetError *error);
const char *yokipet_i18n_get(const YokiPetI18n *i18n, const char *key,
    const char *fallback);
size_t yokipet_i18n_glyph_ranges(const YokiPetI18n *i18n, uint32_t *ranges,
    size_t capacity);
size_t yokipet_i18n_current_section_glyph_ranges(const YokiPetI18n *value,
    const char *section, uint32_t *ranges, size_t capacity);
size_t yokipet_i18n_section_glyph_ranges(const YokiPetI18n *value, const char *section, uint32_t *ranges, size_t capacity);
size_t yokipet_i18n_all_glyph_ranges(const YokiPetI18n *i18n, uint32_t *ranges,
    size_t capacity);

#endif
