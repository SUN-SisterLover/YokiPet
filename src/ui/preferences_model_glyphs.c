#include "preferences_state.h"
#include "preferences_model_glyphs.h"

#include <string.h>

static bool glyph_covered(const uint32_t *ranges, size_t used, uint32_t rune) {
    for (size_t i = 0; i + 1 < used; i += 2)
        if (rune >= ranges[i] && rune <= ranges[i + 1]) return true;
    return false;
}

static uint32_t next_missing(const uint32_t *ranges, size_t used, const char **cursor) {
    while (*cursor && **cursor) {
        nk_rune rune = 0;
        int decoded = nk_utf_decode(*cursor, &rune, (int)strlen(*cursor));
        *cursor += decoded > 0 ? decoded : 1;
        if (decoded > 0 && rune > 0x7e && !glyph_covered(ranges, used, rune)) return rune;
    }
    return 0;
}

static void add_text(uint32_t *ranges, size_t capacity,
    size_t *used, const char *text) {
    uint32_t rune;
    while (*used + 2 < capacity && (rune = next_missing(ranges, *used, &text)) != 0) {
        ranges[(*used)++] = rune;
        ranges[(*used)++] = rune;
        ranges[*used] = 0;
    }
}

bool yokipet_preferences_text_glyphs(uint32_t *ranges, size_t capacity,
    const char *text, bool check_only) {
    size_t used = 0;
    while (used < capacity && ranges[used]) ++used;
    if (used >= capacity || (used & 1)) return false;
    if (check_only) return next_missing(ranges, used, &text) != 0;
    size_t before = used;
    add_text(ranges, capacity, &used, text);
    return used != before;
}

void yokipet_preferences_model_glyphs(const YokiPetApp *app,
    uint32_t *ranges, size_t capacity) {
    if (!app || !ranges) return;
    size_t used = 0;
    while (used < capacity && ranges[used]) used++;
    if (used >= capacity || (used & 1)) return;
    for (size_t i = 0; i < app->models.count; ++i) {
        const YokiPetModelEntry *entry = &app->models.entries[i];
        add_text(ranges, capacity, &used,
            entry->display_name[0] ? entry->display_name : entry->id);
    }
}

void yokipet_preferences_schedule_glyphs(const YokiPetSchedulePage *page,
    uint32_t *ranges, size_t capacity) {
    if (!page || !page->app || !ranges) return;
    size_t used = 0;
    while (used < capacity && ranges[used]) used++;
    if (used >= capacity || (used & 1)) return;
    if (page->host) add_text(ranges, capacity, &used, page->host->alarm_text);
    for (int i = 0; i < page->app->alarms.count; ++i)
        add_text(ranges, capacity, &used, page->app->alarms.items[i].text);
    add_text(ranges, capacity, &used, page->title);
    add_text(ranges, capacity, &used, page->details);
    add_text(ranges, capacity, &used, page->option_name);
    const YokiPetSchedule *schedule = &page->app->schedule;
    for (size_t i = 0; i < schedule->count; ++i) {
        add_text(ranges, capacity, &used, schedule->entries[i].title);
        add_text(ranges, capacity, &used, schedule->entries[i].details);
    }
    for (size_t i = 0; i < schedule->custom_source_count; ++i)
        add_text(ranges, capacity, &used, schedule->custom_sources[i]);
    for (size_t i = 0; i < schedule->custom_category_count; ++i)
        add_text(ranges, capacity, &used, schedule->custom_categories[i]);
}
