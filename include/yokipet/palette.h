#ifndef YOKIPET_PALETTE_H
#define YOKIPET_PALETTE_H

#include "yokipet/common.h"

#define YOKIPET_PALETTE_COLORS 120
#define YOKIPET_PALETTE_CARDS 64
#define YOKIPET_PALETTE_NAME 96
#define YOKIPET_PALETTE_RECENT 10
#define YOKIPET_PALETTE_EXTRACT 30

/* Colors are sRGB, 0xRRGGBB. H is in degrees, S and B in [0,1]. */
typedef struct YokiPetHSB { float h, s, b; } YokiPetHSB;
typedef struct YokiPetSwatches {
    char name[YOKIPET_PALETTE_NAME];
    int count;
    uint32_t colors[YOKIPET_PALETTE_COLORS];
} YokiPetSwatches;

typedef struct YokiPetPaletteBook {
    uint32_t foreground, background;
    YokiPetSwatches recent;
    /* Slot zero is always Favorites. Slots 1..count are editable cards. */
    int active, count;
    YokiPetSwatches cards[YOKIPET_PALETTE_CARDS + 1];
} YokiPetPaletteBook;

bool yokipet_palette_parse(const char *text, uint32_t *rgb);
uint32_t yokipet_palette_rgb(YokiPetHSB hsb);
YokiPetHSB yokipet_palette_hsb(uint32_t rgb, float previous_hue);
/* Triangle relative to the center, with unit circumradius. */
void yokipet_palette_point(YokiPetHSB hsb, float *x, float *y);
void yokipet_palette_triangle(YokiPetHSB *hsb, float x, float y);

void yokipet_palette_defaults(YokiPetPaletteBook *book);
int yokipet_palette_find(const YokiPetSwatches *card, uint32_t rgb);
bool yokipet_palette_add(YokiPetSwatches *card, uint32_t rgb);
bool yokipet_palette_remove(YokiPetSwatches *card, int slot);
bool yokipet_palette_move(YokiPetSwatches *card, int from, int to);
void yokipet_palette_remember(YokiPetPaletteBook *book, uint32_t rgb);
bool yokipet_palette_create(YokiPetPaletteBook *book, const char *name,
    const uint32_t *colors, int count);
bool yokipet_palette_rename(YokiPetPaletteBook *book, int index, const char *name);
bool yokipet_palette_delete(YokiPetPaletteBook *book, int index);
bool yokipet_palette_load(YokiPetPaletteBook *book, const char *path);
bool yokipet_palette_save(const YokiPetPaletteBook *book, const char *path);

/* Tightly packed RGBA8. Returns only observed colors, most prevalent first. */
int yokipet_palette_extract(const unsigned char *rgba, int width, int height,
    int limit, uint32_t *colors);

#endif
