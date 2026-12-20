#include "yokipet/palette.h"
#include "yokipet/utf8.h"

#include <ctype.h>
#include <math.h>
#include <string.h>

static float unit(float v) { return fminf(1.0f, fmaxf(0.0f, v)); }

bool yokipet_palette_parse(const char *text, uint32_t *rgb) {
    if (!text || !rgb) return false;
    while (isspace((unsigned char)*text)) ++text;
    if (*text == '#') ++text;
    int n = 0;
    uint32_t value = 0;
    while (isxdigit((unsigned char)*text)) {
        if (++n > 6) return false;
        int c = toupper((unsigned char)*text++);
        value = value * 16 + (uint32_t)(c >= 'A' ? c - 'A' + 10 : c - '0');
    }
    while (isspace((unsigned char)*text)) ++text;
    if (*text || (n != 3 && n != 6)) return false;
    if (n == 3)
        value = ((value & 0xf00) << 8 | (value & 0xf0) << 4 | (value & 15)) * 17;
    *rgb = value;
    return true;
}

static uint32_t channel(float value) { return (uint32_t)(unit(value) * 255.0f + .5f); }

uint32_t yokipet_palette_rgb(YokiPetHSB hsb) {
    float h = fmodf(isfinite(hsb.h) ? hsb.h : 0.0f, 360.0f) / 60.0f;
    if (h < 0) h += 6;
    float high = unit(hsb.b), c = high * unit(hsb.s), low = high - c;
    float mid = low + c * (1.0f - fabsf(fmodf(h, 2.0f) - 1.0f));
    float r, g, b;
    switch ((int)h) {
    case 1: r = mid; g = high; b = low; break;
    case 2: r = low; g = high; b = mid; break;
    case 3: r = low; g = mid; b = high; break;
    case 4: r = mid; g = low; b = high; break;
    case 5: r = high; g = low; b = mid; break;
    default: r = high; g = mid; b = low; break;
    }
    return channel(r) << 16 | channel(g) << 8 | channel(b);
}

YokiPetHSB yokipet_palette_hsb(uint32_t rgb, float previous_hue) {
    float r = (float)((rgb >> 16) & 255), g = (float)((rgb >> 8) & 255);
    float b = (float)(rgb & 255), v = fmaxf(r, fmaxf(g, b));
    float c = v - fminf(r, fminf(g, b));
    YokiPetHSB result = {previous_hue, v > 0 ? c / v : 0, v / 255.0f};
    if (c > 0) {
        float h = v == r ? (g - b) / c : v == g ? (b - r) / c + 2 : (r - g) / c + 4;
        result.h = 60 * (h < 0 ? h + 6 : h);
    }
    return result;
}

void yokipet_palette_point(YokiPetHSB hsb, float *x, float *y) {
    float chroma = hsb.s * hsb.b;
    *x = 1.5f * chroma - .5f;
    *y = .8660254f * (1 - 2 * hsb.b + chroma);
}

void yokipet_palette_triangle(YokiPetHSB *hsb, float x, float y) {
    /* Resolve the closest edge when the drag goes beyond the triangle. */
    float ay = fabsf(y);
    if (x < -.5f) x = -.5f;
    if (ay > (1 - x) * .57735027f) {
        float t = unit((1 - x) * .5f + ay * .28867513f);
        x = 1 - 1.5f * t;
        y = copysignf(.8660254f * t, y);
    }
    float chroma = unit((x + .5f) / 1.5f);
    hsb->b = unit((1 + chroma - y / .8660254f) * .5f);
    if (hsb->b > .00001f) hsb->s = unit(chroma / hsb->b);
}

void yokipet_palette_defaults(YokiPetPaletteBook *book) {
    static const uint32_t portrait[] = {
        0xFFF1D3,0xFFE4BF,0xFFDECE,0xFFD4BF,0xFFC8AC,0xF6C7BF,0xEAB193,0xE19C7D,0xCC917E,0xB57F71,
        0xF3C48D,0xEEB47A,0xF5B199,0xFB9A89,0xF09370,0xD38E8F,0xC37E65,0xB2684E,0x9F6358,0x88575A,
        0xBB8051,0xB57046,0xC97260,0xBA5861,0xAC4F44,0x93525F,0x824736,0x69382E,0x57333B,0x402B35
    };
    static const uint32_t garden[] = {
        0xFFDAE2,0xFFD6BD,0xFFE9A5,0xE1EDAC,0xB6E7CD,0xB3E6EC,0xBFDCFA,0xD4CCFA,0xEACDF2,0xF5EEE6,
        0xF67C99,0xF2946E,0xE9B64B,0x98BF64,0x55BB91,0x4BAFC0,0x628FDD,0x9382DB,0xC479C4,0xA79D99,
        0xAC4662,0xB95A3E,0xA27432,0x597D41,0x2C7966,0x2B6A79,0x36558D,0x584E91,0x784979,0x3D394B
    };
    memset(book, 0, sizeof(*book));
    book->foreground = 0xB86B91;
    book->background = 0xFFF1D3;
    yokipet_palette_create(book, "Portrait", portrait, 30);
    yokipet_palette_create(book, "Garden", garden, 30);
}

int yokipet_palette_find(const YokiPetSwatches *card, uint32_t rgb) {
    for (int i = 0; i < card->count; ++i)
        if (card->colors[i] == rgb) return i;
    return -1;
}

bool yokipet_palette_add(YokiPetSwatches *card, uint32_t rgb) {
    if (card->count >= YOKIPET_PALETTE_COLORS || rgb > 0xffffff) return false;
    card->colors[card->count++] = rgb;
    return true;
}

bool yokipet_palette_remove(YokiPetSwatches *card, int slot) {
    if (slot < 0 || slot >= card->count) return false;
    --card->count;
    memmove(card->colors + slot, card->colors + slot + 1,
        (size_t)(card->count - slot) * sizeof(uint32_t));
    return true;
}

bool yokipet_palette_move(YokiPetSwatches *card, int from, int to) {
    if (from < 0 || from >= card->count || to < 0 || to >= card->count) return false;
    uint32_t rgb = card->colors[from];
    if (from < to)
        memmove(card->colors + from, card->colors + from + 1, (size_t)(to-from) * sizeof(rgb));
    else if (from > to)
        memmove(card->colors + to + 1, card->colors + to, (size_t)(from-to) * sizeof(rgb));
    card->colors[to] = rgb;
    return true;
}

void yokipet_palette_remember(YokiPetPaletteBook *book, uint32_t rgb) {
    YokiPetSwatches *list = &book->recent;
    int pos = yokipet_palette_find(list, rgb);
    if (pos < 0) {
        if (list->count >= YOKIPET_PALETTE_RECENT) --list->count;
        pos = list->count;
        yokipet_palette_add(list, rgb);
    }
    yokipet_palette_move(list, pos, 0);
}

static bool set_name(YokiPetSwatches *card, const char *name) {
    if (!name || !yokipet_utf8_valid(name)) return false;
    while (*name == ' ') ++name;
    size_t n = strlen(name);
    while (n && name[n-1] == ' ') --n;
    if (!n || n >= sizeof(card->name)) return false;
    for (size_t i = 0; i < n; ++i)
        if ((unsigned char)name[i] < 32) return false;
    memmove(card->name, name, n);
    card->name[n] = 0;
    return true;
}

bool yokipet_palette_create(YokiPetPaletteBook *book, const char *name,
    const uint32_t *colors, int count) {
    if (book->count >= YOKIPET_PALETTE_CARDS || count < 0 ||
        count > YOKIPET_PALETTE_COLORS || (count && !colors)) return false;
    YokiPetSwatches card = {0};
    if (!set_name(&card, name)) return false;
    for (int i = 0; i < count; ++i)
        if (!yokipet_palette_add(&card, colors[i])) return false;
    book->active = ++book->count;
    book->cards[book->active] = card;
    return true;
}

bool yokipet_palette_rename(YokiPetPaletteBook *book, int index, const char *name) {
    return index > 0 && index <= book->count && set_name(&book->cards[index], name);
}

bool yokipet_palette_delete(YokiPetPaletteBook *book, int index) {
    if (index <= 0 || index > book->count) return false;
    memmove(book->cards + index, book->cards + index + 1,
        (size_t)(book->count - index) * sizeof(*book->cards));
    --book->count;
    if (book->active > index || book->active > book->count) --book->active;
    return true;
}
