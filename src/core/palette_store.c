#include "yokipet/palette.h"
#include "yokipet/path.h"
#include "config_internal.h"

#include <stdlib.h>
#include <string.h>

#define PALETTE_FORMAT "yokipet/palette"

static bool read_color(yyjson_val *value, uint32_t *rgb) {
    if (!yyjson_is_uint(value) || yyjson_get_uint(value) > 0xffffff) return false;
    *rgb = (uint32_t)yyjson_get_uint(value);
    return true;
}

static bool read_colors(yyjson_val *array, YokiPetSwatches *card, int limit, bool unique) {
    if (!yyjson_is_arr(array) || yyjson_arr_size(array) > (size_t)limit) return false;
    size_t i, n;
    yyjson_val *v;
    yyjson_arr_foreach(array, i, n, v) {
        uint32_t rgb = 0;
        if (!read_color(v, &rgb) || (unique && yokipet_palette_find(card, rgb) >= 0) ||
            !yokipet_palette_add(card, rgb)) return false;
    }
    return true;
}

static bool read_book(YokiPetPaletteBook *book, yyjson_val *root) {
    yyjson_val *cards = yyjson_obj_get(root, "cards");
    yyjson_val *active = yyjson_obj_get(root, "active");
    if (!yyjson_is_arr(cards) || yyjson_arr_size(cards) > YOKIPET_PALETTE_CARDS ||
        !yyjson_is_uint(active) || yyjson_get_uint(active) > yyjson_arr_size(cards) ||
        !read_color(yyjson_obj_get(root, "foreground"), &book->foreground) ||
        !read_color(yyjson_obj_get(root, "background"), &book->background) ||
        !read_colors(yyjson_obj_get(root, "recent"), &book->recent, YOKIPET_PALETTE_RECENT, true) ||
        !read_colors(yyjson_obj_get(root, "favorites"), book->cards, YOKIPET_PALETTE_COLORS, true))
        return false;
    size_t i, n;
    yyjson_val *entry;
    yyjson_arr_foreach(cards, i, n, entry) {
        yyjson_val *name = yyjson_obj_get(entry, "name");
        const char *text = yyjson_get_str(name);
        if (!text || strlen(text) != yyjson_get_len(name) ||
            !yokipet_palette_create(book, text, NULL, 0) ||
            !read_colors(yyjson_obj_get(entry, "colors"), book->cards + book->active,
                YOKIPET_PALETTE_COLORS, false)) return false;
    }
    book->active = (int)yyjson_get_uint(active);
    return true;
}

bool yokipet_palette_load(YokiPetPaletteBook *book, const char *path) {
    uint64_t size = 0;
    if (!book || !path || !yokipet_path_file_size(path, &size) || size > 1024 * 1024) return false;
    YokiPetError error = {0};
    yyjson_doc *doc = yokipet_config_read_document(path, PALETTE_FORMAT, &error);
    if (!doc) return false;
    YokiPetPaletteBook *next = calloc(1, sizeof(*next));
    bool ok = next && read_book(next, yyjson_doc_get_root(doc));
    if (ok) *book = *next;
    free(next);
    yyjson_doc_free(doc);
    return ok;
}

static bool write_colors(yyjson_mut_doc *doc, yyjson_mut_val *parent, const char *key,
    const YokiPetSwatches *card) {
    yyjson_mut_val *colors = yyjson_mut_obj_add_arr(doc, parent, key);
    if (!colors || card->count < 0 || card->count > YOKIPET_PALETTE_COLORS) return false;
    for (int i = 0; i < card->count; ++i)
        if (!yyjson_mut_arr_add_uint(doc, colors, card->colors[i])) return false;
    return true;
}

static bool write_book(const YokiPetPaletteBook *book, yyjson_mut_doc *doc) {
    yyjson_mut_val *root = yyjson_mut_obj(doc);
    yyjson_mut_doc_set_root(doc, root);
    if (!root || !yyjson_mut_obj_add_str(doc, root, "format", PALETTE_FORMAT) ||
        !yyjson_mut_obj_add_int(doc, root, "version", YOKIPET_CONFIG_VERSION) ||
        !yyjson_mut_obj_add_uint(doc, root, "foreground", book->foreground) ||
        !yyjson_mut_obj_add_uint(doc, root, "background", book->background) ||
        !yyjson_mut_obj_add_int(doc, root, "active", book->active) ||
        !write_colors(doc, root, "favorites", book->cards) ||
        !write_colors(doc, root, "recent", &book->recent)) return false;
    yyjson_mut_val *cards = yyjson_mut_obj_add_arr(doc, root, "cards");
    if (!cards) return false;
    for (int i = 1; i <= book->count; ++i) {
        const YokiPetSwatches *card = book->cards + i;
        yyjson_mut_val *entry = yyjson_mut_arr_add_obj(doc, cards);
        if (!entry || !yyjson_mut_obj_add_str(doc, entry, "name", card->name) ||
            !write_colors(doc, entry, "colors", card)) return false;
    }
    return true;
}

bool yokipet_palette_save(const YokiPetPaletteBook *book, const char *path) {
    if (!book || !path || book->count < 0 || book->count > YOKIPET_PALETTE_CARDS ||
        book->active < 0 || book->active > book->count) return false;
    yyjson_mut_doc *doc = yyjson_mut_doc_new(NULL);
    if (!doc) return false;
    YokiPetError error = {0};
    bool ok = write_book(book, doc) &&
        yokipet_config_write_document(path, doc, "palettes", &error) == YOKIPET_OK;
    yyjson_mut_doc_free(doc);
    return ok;
}
