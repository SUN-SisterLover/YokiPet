#ifndef YOKIPET_COLOR_BOARD_VIEW_H
#define YOKIPET_COLOR_BOARD_VIEW_H

#include "color_board_internal.h"
#include "ui_catime.h"
#include "ui_paint.h"

typedef struct BoardView {
    YokiPetColorBoard *b;
    struct nk_context *ctx;
    struct nk_command_buffer *canvas;
    YokiPetUIPalette p;
    uint32_t preview_rgb;
    bool has_preview, holding, sliding;
    YokiPetUISlide layers[2];
    struct nk_user_font fonts[2][30];
} BoardView;

typedef enum BoardIcon {
    BI_NONE, BI_PALETTE, BI_CLOSE, BI_PIN, BI_SAMPLE, BI_COPY, BI_HEART, BI_LIKED,
    BI_LEFT, BI_RIGHT, BI_PLUS, BI_CHECK, BI_IMAGE, BI_SNIP, BI_UNDO, BI_BRUSH, BI_ERASE,
    BI_TRASH, BI_EDIT, BI_SWAP, BI_SYNC, BI_QR
} BoardIcon;

struct nk_color board_rgb(uint32_t rgb);
struct nk_rect board_inset(struct nk_rect r, float d);
bool board_hit(BoardView *v, struct nk_rect r, BoardAction action, int index);
void board_panel(BoardView *v, struct nk_rect r);
void board_text(BoardView *v, struct nk_rect r, const char *text, int size,
    bool bold, bool center, struct nk_color ink);
void board_name(BoardView *v, struct nk_rect r, const char *text, struct nk_color ink);
void board_icon(BoardView *v, BoardIcon icon, float x, float y, float size, struct nk_color c);
void board_button(BoardView *v, struct nk_rect r, BoardAction action, int index,
    YokiPetButtonStyle style, BoardIcon icon, const char *key);
void board_texture(BoardView *v, struct nk_rect r, unsigned int texture);
void board_swatch(BoardView *v, struct nk_rect r, uint32_t rgb, bool active, bool hover);
void board_field_text(const YokiPetColorBoard *b, char *text, size_t size);
void board_mixer(BoardView *v);
void board_lens(BoardView *v);
void board_grid(BoardView *v, const YokiPetSwatches *card, BoardTab tab);
void board_floating_swatch(BoardView *v);
void board_cards_view(BoardView *v, bool compact);
void board_image_view(BoardView *v);
void board_pad_view(BoardView *v);
#ifdef _WIN32
void board_sync_button(BoardView *v);
void board_sync_dialog(BoardView *v);
#endif

#endif
