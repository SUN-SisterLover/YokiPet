#ifndef YOKIPET_COLOR_BOARD_INTERNAL_H
#define YOKIPET_COLOR_BOARD_INTERNAL_H

#include "color_board.h"
#include "../platform/color_sync.h"
#include "reference_snip.h"
#include "ui_backend.h"
#include "schedule_text.h"
#include "yokipet/palette.h"
#include "yokipet/color_harmony.h"
#include "yokipet/image.h"
#include "yokipet/i18n.h"

#define BOARD_WIDTH 452
#define BOARD_HEIGHT 640
#ifdef _WIN32
#define BOARD_DRAG_WIDTH 144
#else
#define BOARD_DRAG_WIDTH 222
#endif
#define BOARD_PAGE 30
#define BOARD_HOLD_MS 1200
#define BOARD_EDGE_MS 480
#define BOARD_TURN_MS 245
#define BOARD_DROP_MS 175
#define BOARD_LIST_ROWS 4
#define BOARD_PAD_WIDTH 784
#define BOARD_PAD_HEIGHT 448
#define BOARD_UNDO 10
#define BOARD_COLOR_UNDO 32
#define BOARD_VARIANTS 4
#define BOARD_TRIANGLE .718f
#define BOARD_RING_INNER .796f
#define BOARD_PI 3.14159265359f

typedef enum BoardTab { BOARD_MIX, BOARD_CARDS, BOARD_PAD, BOARD_IMAGE } BoardTab;
typedef enum BoardMixMode { MIX_WHEEL, MIX_TONE, MIX_HARMONY } BoardMixMode;
typedef enum BoardAction {
    BC_NONE, BC_CLOSE, BC_PIN, BC_SAMPLE, BC_TAB, BC_COPY, BC_COLOR_UNDO, BC_SWAP, BC_FAVORITE,
    BC_HEX, BC_HSB, BC_SLIDER, BC_WHEEL, BC_TRIANGLE,
    BC_MIX_MODE, BC_CHANNELS, BC_RANGE, BC_TONE_FIELD, BC_LIGHT, BC_LIGHT_VALUE, BC_ORIGINAL,
    BC_NEAR, BC_HARMONY, BC_REBASE, BC_STORE,
    BC_COLOR, BC_PREVIOUS, BC_NEXT, BC_APPEND, BC_PAGE, BC_EDIT, BC_NEW,
    BC_CARD, BC_LIST_PAGE, BC_REMOVE, BC_MOVE, BC_REPLACE, BC_RENAME, BC_DELETE,
    BC_BRUSH, BC_ERASER, BC_PICK, BC_UNDO, BC_CLEAR, BC_SIZE, BC_PAPER, BC_RECENT,
    BC_OPEN, BC_SNIP, BC_PICTURE, BC_VARIANT, BC_SWATCH, BC_SAVE,
    BC_NAME, BC_CANCEL, BC_OK, BC_SYNC, BC_LINK, BC_QR
} BoardAction;

typedef struct BoardRegion {
    BoardAction action;
    int index;
    struct nk_rect rect;
} BoardRegion;

/* Session-only identity of the foreground swatch. A color value can occur
   in multiple slots, including on different pages of the same card. */
typedef struct BoardChoice {
    const YokiPetSwatches *card;
    int slot;
} BoardChoice;

/* Animated positions never become hit boxes or saved palette data. */
typedef enum BoardSortPhase { SORT_IDLE, SORT_HOLD, SORT_DRAG, SORT_DROP } BoardSortPhase;
typedef struct BoardSort {
    BoardSortPhase phase;
    BoardAction action;
    int from, to, page, edge;
    bool inside, moved;
    uint64_t since, last, edge_since;
    float hold_x, hold_y, progress, shift[YOKIPET_PALETTE_COLORS];
    struct nk_rect floating, release;
} BoardSort;

typedef struct BoardTurn {
    BoardAction kind;
    uint64_t since;
    float start, offset;
    int direction, old_page, old_card;
    bool circular;
} BoardTurn;

typedef struct BoardImageJob {
    SDL_Thread *thread;
    SDL_AtomicInt done;
    char *path;
    SDL_Surface *selection;
    YokiPetImage image;
    YokiPetSwatches variants[BOARD_VARIANTS];
} BoardImageJob;

typedef struct BoardPad {
    unsigned char *pixels, *history[BOARD_UNDO];
    int depth;
    BoardAction tool;
    float diameter;
    float x, y;
    bool painting, upload, changed, locked;
    char path[YOKIPET_PATH_CAP];
} BoardPad;

/* The two generators have independent anchors. Merely visiting one must
   not change the other one's reference color or selected chip. */
typedef struct BoardAnchor {
    uint32_t source;
    int picked;
    bool ready;
} BoardAnchor;

typedef struct BoardTone {
    BoardAnchor anchor;
    YokiPetLab base, point, intent;
} BoardTone;

typedef struct BoardWheelColor {
    YokiPetHSB hsb;
    uint32_t rgb;
} BoardWheelColor;

typedef struct BoardColorStep {
    BoardWheelColor color;
    uint32_t background;
    bool swap;
    BoardChoice choice;
    BoardTone tone;
    BoardAnchor harmony;
} BoardColorStep;

typedef struct BoardMixer {
    BoardMixMode mode;
    bool rgb, full, rendered, schemes_ready;
    BoardTone tone;
    BoardAnchor harmony;
    uint32_t nearby[YOKIPET_NEAR_COLORS];
    uint32_t schemes[YOKIPET_HARMONIES][YOKIPET_HARMONY_COLORS];
    YokiPetLab preview;
    YokiPetToneField field;
    float rendered_l;
    unsigned int texture;
    uint8_t *pixels;
    YokiPetSwatches saved;
} BoardMixer;

typedef struct YokiPetColorBoard {
    YokiPetApp *app;
    SDL_Window *window;
    SDL_GLContext gl;
    YokiPetUIBackend ui;
    nk_rune ranges[2048];
    YokiPetScheduleFont names, korean_names;
    bool ready, visible, preview, dirty, dark, pinned, browsing;
    bool sampling, locked, changed, save_failed;
    uint64_t save_at, toast_until, copied_until, retire_at;
    int saved_x, saved_y;
    bool positioned;
    char path[YOKIPET_PATH_CAP], toast[256];
    bool (SDLCALL *copy_text)(const char *text);
    YokiPetLanguage language;
    YokiPetPaletteBook book;
    YokiPetColorSync *sync;
    YokiPetColorView link;
    YokiPetHSB hsb;
    BoardTab tab;
    BoardMixer mixer;
    BoardWheelColor wheel_trial;
    BoardColorStep color_steps[BOARD_COLOR_UNDO];
    int color_depth;
    BoardChoice choice;
    int page, list_page, selected;
    bool editing;
    BoardAction modal, field;
    int channel;
    char input[YOKIPET_PALETTE_NAME], composition[YOKIPET_PALETTE_NAME];
    size_t cursor;
    bool select_all;
    BoardRegion regions[96], down;
    BoardSort sort;
    BoardTurn turn;
    int region_count;
    float mx, my;
    bool lens_left;
    BoardPad pad;
    YokiPetSnip *snip;
    BoardImageJob *job;
    YokiPetImage image;
    YokiPetSwatches variants[BOARD_VARIANTS];
    int variant;
    bool image_upload;
    unsigned int wheel_texture, pad_texture, image_texture;
    float wheel_hue;
    unsigned char *wheel_pixels;
} YokiPetColorBoard;

static inline bool yokipet_board_allowed(BoardAction modal, BoardAction action) {
    if (!modal) return action != BC_LINK && action != BC_QR && action != BC_OK &&
        action != BC_CANCEL && action != BC_NAME;
    if (action == BC_CANCEL) return true;
    return modal == BC_SYNC ? action == BC_LINK || action == BC_QR :
        action == BC_OK || action == BC_NAME;
}

#ifdef _WIN32
void yokipet_board_select_link(YokiPetColorBoard *b, YokiPetColorTarget mode);
void yokipet_board_receive(YokiPetColorBoard *b);
void yokipet_board_send(YokiPetColorBoard *b, bool both);
#else
static inline void yokipet_board_send(YokiPetColorBoard *b, bool both) { (void)b; (void)both; }
#endif

extern const int yokipet_board_limits[BOARD_VARIANTS];
const char *yokipet_board_word(YokiPetColorBoard *b, const char *key);
void yokipet_board_toast(YokiPetColorBoard *b, const char *key);
void yokipet_board_dirty(YokiPetColorBoard *b, bool pad);
void yokipet_board_use(YokiPetColorBoard *b, uint32_t rgb, bool copy);
void yokipet_board_use_generated(YokiPetColorBoard *b, uint32_t rgb);
void yokipet_board_record_color(YokiPetColorBoard *b, uint32_t rgb, bool swap);
void yokipet_board_undo_color(YokiPetColorBoard *b);
void yokipet_board_swap(YokiPetColorBoard *b);
void yokipet_board_copy(YokiPetColorBoard *b);
void yokipet_board_change_channel(YokiPetColorBoard *b, int channel, float value);
BoardWheelColor yokipet_board_wheel_at(const YokiPetColorBoard *b, float x, float y);
void yokipet_board_wheel_drag(YokiPetColorBoard *b, bool release);
static inline bool yokipet_board_wheel_down(BoardAction action) {
    return action == BC_WHEEL || action == BC_TRIANGLE || action == BC_SLIDER;
}
static inline BoardWheelColor yokipet_board_wheel_color(const YokiPetColorBoard *b) {
    if (yokipet_board_wheel_down(b->down.action)) return b->wheel_trial;
    return (BoardWheelColor){b->hsb,b->book.foreground};
}
bool yokipet_board_sampling_color(const YokiPetColorBoard *b);
void yokipet_board_place_lens(YokiPetColorBoard *b, bool start);
struct nk_rect yokipet_board_lens_bounds(const YokiPetColorBoard *b);
bool yokipet_board_image_sample(const YokiPetColorBoard *b, struct nk_rect r,
    int dx, int dy, uint32_t *rgb);
uint32_t yokipet_board_pad_pixel(const BoardPad *pad, int x, int y);
uint32_t yokipet_board_pad_sample(const YokiPetColorBoard *b, float x, float y);
/* Supply a file path or transfer ownership of a screen selection, even on failure. */
void yokipet_board_request_image(YokiPetColorBoard *b, const char *path, SDL_Surface *selection);
void yokipet_board_snip(YokiPetColorBoard *b);
void yokipet_board_finish_sampling(YokiPetColorBoard *b, SDL_Surface *selection, bool failed);
void yokipet_board_check_image(YokiPetColorBoard *b);
void yokipet_board_drop_image(YokiPetColorBoard *b);
void yokipet_board_browse(YokiPetColorBoard *b);
void yokipet_board_hide(YokiPetColorBoard *b);
void yokipet_board_draw(YokiPetColorBoard *b);
bool yokipet_board_create_window(YokiPetApp *app, bool preview);
bool yokipet_board_hover(YokiPetColorBoard *b, uint32_t *color);
int yokipet_board_channel(const YokiPetColorBoard *b, int index);
void yokipet_board_input(YokiPetColorBoard *b, const SDL_Event *event);
void yokipet_board_stop_edit(YokiPetColorBoard *b);

typedef struct BoardGrid {
    int columns, rows;
    float top, height, gap;
} BoardGrid;
BoardGrid yokipet_board_grid_layout(BoardTab tab, int count);
struct nk_rect yokipet_board_slot(BoardGrid grid, int index);
void yokipet_board_turn(YokiPetColorBoard *b, BoardAction kind, int destination, int direction);
void yokipet_board_motion_tick(YokiPetColorBoard *b, uint64_t now);
void yokipet_board_motion_stop(YokiPetColorBoard *b);
void yokipet_board_sort_press(YokiPetColorBoard *b);
bool yokipet_board_sort_pointer(YokiPetColorBoard *b, bool release);
void yokipet_board_sort_scroll(YokiPetColorBoard *b, int step);
int yokipet_board_foreground_slot(const YokiPetColorBoard *b, const YokiPetSwatches *card);
int yokipet_board_insert_index(int from, int to, int index);
bool yokipet_board_move_slot(YokiPetColorBoard *b, YokiPetSwatches *card, int from, int to);
void yokipet_board_pad_start(YokiPetColorBoard *b);
void yokipet_board_pad_move(YokiPetColorBoard *b, bool release);
void yokipet_board_pad_end(YokiPetColorBoard *b);
void yokipet_board_pad_undo(YokiPetColorBoard *b);
void yokipet_board_pad_clear(YokiPetColorBoard *b);
void yokipet_board_pad_prepare(BoardPad *pad);
bool yokipet_board_pad_save(BoardPad *pad);
void yokipet_board_pad_free(BoardPad *pad);
void yokipet_board_upload_art(YokiPetColorBoard *b);

void yokipet_board_prepare_mixer(YokiPetColorBoard *b);
void yokipet_board_range(YokiPetColorBoard *b, bool full);
YokiPetLab yokipet_board_focused_point(const BoardMixer *m);
void yokipet_board_light_bounds(const BoardMixer *m, float *low, float *high);
void yokipet_board_light_set(YokiPetColorBoard *b, float lightness, bool expand);
void yokipet_board_tone_drag(YokiPetColorBoard *b, bool release);
bool yokipet_board_tone_point(const YokiPetColorBoard *b, float x, float y, YokiPetLab *out);
bool yokipet_board_tone_at(const YokiPetColorBoard *b, BoardRegion r, uint32_t *color);
void yokipet_board_pick_tone(YokiPetColorBoard *b, BoardRegion r);
const char *yokipet_board_scheme_key(int index);
void yokipet_board_snapshot(YokiPetColorBoard *b, int index);

#endif
