#include "color_board_internal.h"
#include "color_picker.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static YokiPetSwatches *current(YokiPetColorBoard *b) {
    return &b->book.cards[b->book.active];
}

int yokipet_board_foreground_slot(const YokiPetColorBoard *b, const YokiPetSwatches *card) {
    int slot = b->choice.slot;
    if (card == b->choice.card && slot >= 0 && slot < card->count &&
        card->colors[slot] == b->book.foreground) return slot;
    /* A color set with the picker or sliders has no explicit slot. Resolve
       it once across the entire card, not separately for each page. */
    return yokipet_palette_find(card,b->book.foreground);
}

void yokipet_board_stop_edit(YokiPetColorBoard *b) {
    if (b->field && !b->preview) SDL_StopTextInput(b->window);
    b->field = BC_NONE;
    b->select_all = false;
    b->composition[0] = 0;
    b->dirty = true;
}

static void start_edit(YokiPetColorBoard *b, BoardAction field, int index, const char *initial) {
    b->field = field;
    b->channel = index;
    b->composition[0] = 0;
    b->select_all = true;
    if (field == BC_HEX)
        SDL_snprintf(b->input, sizeof(b->input), "%06X", (unsigned)b->book.foreground);
    else if (field == BC_LIGHT_VALUE)
        SDL_snprintf(b->input,sizeof(b->input),"%d",(int)lroundf(yokipet_board_focused_point(&b->mixer).l*100));
    else if (field == BC_HSB)
        SDL_snprintf(b->input, sizeof(b->input), "%d", yokipet_board_channel(b, index));
    else SDL_strlcpy(b->input, initial, sizeof(b->input));
    b->cursor = strlen(b->input);
    if (!b->preview) {
        SDL_Rect area = {0};
        area.x = (int)(60 * b->ui.layout_scale);
        area.y = (int)((field == BC_NAME ? 308 : 106) * b->ui.layout_scale);
        area.w = (int)(330 * b->ui.layout_scale);
        area.h = (int)(36 * b->ui.layout_scale);
        SDL_SetTextInputArea(b->window, &area, 0);
        SDL_StartTextInput(b->window);
    }
    b->dirty = true;
}

static bool commit_color(YokiPetColorBoard *b) {
    if (b->field == BC_HEX) {
        uint32_t value = 0;
        if (!yokipet_palette_parse(b->input, &value)) {
            yokipet_board_toast(b, "badHex");
            return false;
        }
        if (value != b->book.foreground) yokipet_board_use(b, value, false);
    } else if (b->field == BC_HSB || b->field == BC_LIGHT_VALUE) {
        bool light = b->field == BC_LIGHT_VALUE;
        char *end = NULL;
        long n = strtol(b->input, &end, 10);
        int max_value = light ? 100 : b->channel >= 3 ? 255 : b->channel == 0 ? 360 : 100;
        if (!b->input[0] || !end || *end || n < 0 || n > max_value) {
            yokipet_board_toast(b,max_value == 255 ? "badRGB" : max_value == 100 ? "badPercent" : "badHue");
            return false;
        }
        if (light) {
            if (n != lroundf(yokipet_board_focused_point(&b->mixer).l*100)) yokipet_board_light_set(b,n/100.f,true);
        } else if (n != yokipet_board_channel(b,b->channel))
            yokipet_board_change_channel(b, b->channel, (float)n);
    }
    yokipet_board_stop_edit(b);
    return true;
}

static void set_card(YokiPetColorBoard *b, int index, int direction) {
    if (b->book.active == index) yokipet_board_turn(b,BC_PAGE,0,0);
    else {
        yokipet_board_turn(b,BC_CARD,index,direction);
        b->page = 0;
    }
    b->list_page = index / BOARD_LIST_ROWS;
    b->selected = -1;
    b->editing = false;
    yokipet_board_dirty(b, false);
}

static void modal(YokiPetColorBoard *b, BoardAction action) {
    if ((action == BC_NEW || action == BC_SAVE || action == BC_STORE) && b->book.count >= YOKIPET_PALETTE_CARDS) {
        yokipet_board_toast(b, "libraryFull");
        return;
    }
    yokipet_board_motion_stop(b);
    b->modal = action;
    if (action == BC_DELETE || action == BC_SYNC) return;
    char name[YOKIPET_PALETTE_NAME];
    SDL_snprintf(name, sizeof(name), "%s %d",
        yokipet_board_word(b, action == BC_SAVE ? "imageCard" : "card"), b->book.count + 1);
    start_edit(b, BC_NAME, 0, action == BC_RENAME ? current(b)->name :
        action == BC_STORE ? b->mixer.saved.name : name);
}

static void finish_modal(YokiPetColorBoard *b, bool ok) {
    if (ok && b->modal != BC_SYNC) {
        bool valid;
        if (b->modal == BC_DELETE) valid = yokipet_palette_delete(&b->book, b->book.active);
        else if (b->modal == BC_RENAME)
            valid = yokipet_palette_rename(&b->book, b->book.active, b->input);
        else {
            const YokiPetSwatches *temp = b->modal == BC_SAVE ? &b->variants[b->variant] :
                b->modal == BC_STORE ? &b->mixer.saved : NULL;
            valid = yokipet_palette_create(&b->book, b->input, temp ? temp->colors : NULL,
                temp ? temp->count : 0);
        }
        if (!valid) {
            yokipet_board_toast(b, "badName");
            return;
        }
        /* Deletion compacts the array of cards. A saved extraction, on
           the other hand, retains exactly the same slot order. */
        if (b->modal == BC_DELETE) b->choice = (BoardChoice){0};
        if (b->modal == BC_SAVE && b->choice.card == &b->variants[b->variant])
            b->choice.card = current(b);
        yokipet_board_turn(b,BC_TAB,BOARD_CARDS,0);
        set_card(b,b->book.active,0);
    }
    b->modal = BC_NONE;
    yokipet_board_stop_edit(b);
}

static void favorite(YokiPetColorBoard *b) {
    YokiPetSwatches *fav = b->book.cards;
    int slot = yokipet_palette_find(fav, b->book.foreground);
    if (slot >= 0) {
        yokipet_palette_remove(fav, slot);
        if (b->choice.card == fav) b->choice = (BoardChoice){0};
        yokipet_board_toast(b, "unliked");
    } else if (yokipet_palette_add(fav, b->book.foreground)) {
        if (!b->book.active) yokipet_board_turn(b,BC_PAGE,(fav->count - 1) / BOARD_PAGE,0);
        yokipet_board_toast(b, "liked");
    } else {
        yokipet_board_toast(b, "full");
        return;
    }
    if (!b->book.active) {
        b->selected = -1;
        yokipet_board_turn(b,BC_PAGE,b->page,0);
    }
    yokipet_board_dirty(b, false);
}

static void append(YokiPetColorBoard *b) {
    YokiPetSwatches *card = current(b);
    if (!b->book.active && yokipet_palette_find(card, b->book.foreground) >= 0) {
        yokipet_board_toast(b, "liked");
        return;
    }
    if (!yokipet_palette_add(card, b->book.foreground)) {
        yokipet_board_toast(b, "full");
        return;
    }
    yokipet_board_turn(b,BC_PAGE,(card->count - 1) / BOARD_PAGE,0);
    b->choice = (BoardChoice){card,card->count-1};
    if (b->editing) b->selected = card->count - 1;
    yokipet_board_dirty(b, false);
    yokipet_board_toast(b, b->book.active ? "added" : "liked");
}

static void edit_slot(YokiPetColorBoard *b, BoardAction action, int offset) {
    YokiPetSwatches *card = current(b);
    int pos = b->selected;
    if (pos < 0 || pos >= card->count) return;
    if (action == BC_MOVE) {
        if (!yokipet_board_move_slot(b,card,pos,pos+offset)) return;
        b->selected += offset;
    } else if (action == BC_REMOVE) {
        yokipet_palette_remove(card, pos);
        if (b->choice.card == card) {
            if (b->choice.slot == pos) b->choice = (BoardChoice){0};
            else if (b->choice.slot > pos) --b->choice.slot;
        }
        b->selected = SDL_min(pos, card->count - 1);
    } else {
        int other = yokipet_palette_find(card, b->book.foreground);
        if (!b->book.active && other >= 0 && other != pos) {
            yokipet_board_toast(b, "liked");
            return;
        }
        card->colors[pos] = b->book.foreground;
        b->choice = (BoardChoice){card,pos};
        yokipet_board_toast(b, "replaced");
    }
    yokipet_board_turn(b,BC_PAGE,SDL_max(0,b->selected) / BOARD_PAGE,0);
    yokipet_board_dirty(b, false);
}

bool yokipet_board_image_sample(const YokiPetColorBoard *b, struct nk_rect r,
        int dx, int dy, uint32_t *color) {
    if (!b->image.pixels || b->job || r.w<=0 || r.h<=0) return false;
    int w = b->image.width, h = b->image.height;
    int x = SDL_clamp((int)((b->mx-r.x)/r.w*w)+dx,0,w-1);
    int y = SDL_clamp((int)((b->my-r.y)/r.h*h)+dy,0,h-1);
    const unsigned char *p = b->image.pixels + ((size_t)y * w + x) * 4;
    if (p[3] < 16) return false;
    *color = ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | p[2];
    return true;
}

static void activate(YokiPetColorBoard *b, BoardRegion r) {
    int index = r.index;
    int n = b->book.count + 1;
    YokiPetSwatches *card = current(b);
    switch (r.action) {
    case BC_CLOSE: yokipet_board_hide(b); break;
    case BC_PIN:
        if (b->preview || SDL_SetWindowAlwaysOnTop(b->window, !b->pinned)) b->pinned = !b->pinned;
        break;
    case BC_SAMPLE: yokipet_color_pick(b->app); break;
#ifdef _WIN32
    case BC_SYNC: modal(b,BC_SYNC); break;
    case BC_LINK: yokipet_board_select_link(b,(YokiPetColorTarget)index); break;
    case BC_QR: yokipet_board_snip(b); break;
#endif
    case BC_TAB:
        yokipet_board_turn(b,BC_TAB,index,0);
        b->editing = false;
        b->selected = -1;
        b->list_page = b->book.active / BOARD_LIST_ROWS;
        break;
    case BC_COPY: yokipet_board_copy(b); break;
    case BC_COLOR_UNDO: yokipet_board_undo_color(b); break;
    case BC_SWAP: yokipet_board_swap(b); break;
    case BC_FAVORITE: favorite(b); break;
    case BC_MIX_MODE: yokipet_board_turn(b,BC_MIX_MODE,index,0); break;
    case BC_CHANNELS: b->mixer.rgb = index != 0; break;
    case BC_RANGE: yokipet_board_range(b,index != 0); break;
    case BC_REBASE:
        if (b->mixer.mode == MIX_TONE) b->mixer.tone.anchor.ready = false;
        else b->mixer.harmony.ready = false;
        break;
    case BC_NEAR:
    case BC_ORIGINAL:
    case BC_HARMONY: yokipet_board_pick_tone(b,r); break;
    case BC_STORE:
        yokipet_board_snapshot(b,index);
        modal(b,BC_STORE);
        break;
    case BC_HEX:
    case BC_LIGHT_VALUE:
    case BC_HSB: start_edit(b, r.action, index, NULL); break;
    case BC_COLOR:
        if (index < 0 || index >= card->count) break;
        if (b->editing) b->selected = index;
        else yokipet_board_use(b, card->colors[index], true);
        if (card->colors[index] == b->book.foreground) b->choice = (BoardChoice){card,index};
        break;
    case BC_PREVIOUS:
    case BC_NEXT:
        set_card(b,(b->book.active + (r.action == BC_NEXT ? 1 : n - 1)) % n,
            r.action == BC_NEXT ? 1 : -1);
        break;
    case BC_APPEND: append(b); break;
    case BC_PAGE:
        yokipet_board_turn(b,BC_PAGE,b->page+index,index);
        b->selected = -1;
        break;
    case BC_EDIT: {
        b->editing = !b->editing;
        int slot = yokipet_board_foreground_slot(b,card);
        b->selected = -1;
        if (b->editing && card->count)
            b->selected = slot >= 0 && slot/BOARD_PAGE == b->page ? slot : b->page*BOARD_PAGE;
        break;
    }
    case BC_NEW:
    case BC_RENAME:
    case BC_DELETE:
    case BC_SAVE: modal(b, r.action); break;
    case BC_CARD:
        if (index >= 0 && index < n) set_card(b,index,0);
        break;
    case BC_LIST_PAGE:
        yokipet_board_turn(b,BC_LIST_PAGE,b->list_page+index,index);
        break;
    case BC_REMOVE:
    case BC_MOVE:
    case BC_REPLACE: edit_slot(b, r.action, index); break;
    case BC_BRUSH:
    case BC_ERASER:
    case BC_PICK: b->pad.tool = r.action; break;
    case BC_UNDO: yokipet_board_pad_undo(b); break;
    case BC_CLEAR: yokipet_board_pad_clear(b); break;
    case BC_RECENT:
        if (index < b->book.recent.count)
            yokipet_board_use(b, b->book.recent.colors[index], true);
        break;
    case BC_OPEN: yokipet_board_browse(b); break;
    case BC_SNIP: yokipet_board_snip(b); break;
    case BC_PICTURE: {
        uint32_t rgb;
        if (yokipet_board_image_sample(b,r.rect,0,0,&rgb)) yokipet_board_use(b, rgb, true);
        else yokipet_board_toast(b, "transparent");
        break;
    }
    case BC_VARIANT: yokipet_board_turn(b,BC_VARIANT,index,0); break;
    case BC_SWATCH: {
        YokiPetSwatches *sample = &b->variants[b->variant];
        if (index >= 0 && index < sample->count) {
            yokipet_board_use(b,sample->colors[index],true);
            b->choice = (BoardChoice){sample,index};
        }
        break;
    }
    case BC_OK:
    case BC_CANCEL: finish_modal(b, r.action == BC_OK); break;
    case BC_NAME: b->select_all = true; break;
    default: break;
    }
    b->dirty = true;
}

static BoardRegion find_region(YokiPetColorBoard *b) {
    for (int i = b->region_count - 1; i >= 0; --i) {
        BoardRegion r = b->regions[i];
        /* Avoid picking an outgoing swatch or a row passing under the pointer. */
        if ((b->turn.kind == BC_LIST_PAGE && r.action == BC_CARD) ||
            ((b->turn.kind == BC_PAGE || b->turn.kind == BC_CARD) &&
                (r.action == BC_COLOR || (r.action == BC_APPEND && r.index == 1))) ||
            (b->turn.kind == BC_VARIANT && r.action == BC_SWATCH)) continue;
        if (!yokipet_board_allowed(b->modal,r.action)) continue;
        if (b->mx < r.rect.x || b->my < r.rect.y ||
            b->mx >= r.rect.x + r.rect.w || b->my >= r.rect.y + r.rect.h) continue;
        if (r.action == BC_TONE_FIELD) {
            uint32_t color;
            if (!yokipet_board_tone_at(b,r,&color)) continue;
        }
        if (r.action == BC_WHEEL) {
            float x = (b->mx - r.rect.x) * 2 / r.rect.w - 1;
            float y = (b->my - r.rect.y) * 2 / r.rect.h - 1;
            float rad = sqrtf(x*x + y*y);
            if (rad > 1.035f) continue;
            if (rad < (BOARD_TRIANGLE + BOARD_RING_INNER) * .5f) {
                if (x < -BOARD_TRIANGLE * .5f - .06f ||
                    x + 1.73205f * fabsf(y) > BOARD_TRIANGLE + .12f) continue;
                r.action = BC_TRIANGLE;
            }
        }
        return r;
    }
    return (BoardRegion){0};
}

bool yokipet_board_hover(YokiPetColorBoard *b, uint32_t *color) {
    if (b->down.action == BC_TONE_FIELD || b->down.action == BC_LIGHT) {
        *color = yokipet_lab_rgb(b->mixer.preview);
        return true;
    }
    if (yokipet_board_wheel_down(b->down.action)) {
        *color = b->wheel_trial.rgb;
        return true;
    }
    if (b->down.action == BC_PAPER && b->pad.tool == BC_PICK && b->pad.pixels) {
        *color = yokipet_board_pad_sample(b,b->mx,b->my);
        return true;
    }
    if (b->field || b->modal || b->turn.kind || b->sort.phase >= SORT_DRAG) return false;
    BoardRegion r = find_region(b);
    if (b->down.action && (r.action != b->down.action || r.index != b->down.index)) return false;
    const YokiPetSwatches *card;
    switch (r.action) {
    case BC_PICTURE: return yokipet_board_image_sample(b,r.rect,0,0,color);
    case BC_TONE_FIELD:
    case BC_ORIGINAL:
    case BC_NEAR:
    case BC_HARMONY: return yokipet_board_tone_at(b,r,color) && *color != b->book.foreground;
    case BC_SWATCH: card = &b->variants[b->variant]; break;
    case BC_COLOR: card = current(b); break;
    case BC_RECENT: card = &b->book.recent; break;
    default: return false;
    }
    if (r.index < 0 || r.index >= card->count) return false;
    *color = card->colors[r.index];
    return *color != b->book.foreground;
}

static void drag(YokiPetColorBoard *b, bool release) {
    struct nk_rect r = b->down.rect;
    if (r.w <= 0 || r.h <= 0) return;
    float t = (b->mx - r.x) / r.w;
    switch (b->down.action) {
    case BC_WHEEL:
    case BC_TRIANGLE:
    case BC_SLIDER:
        yokipet_board_wheel_drag(b,release);
        break;
    case BC_TONE_FIELD:
    case BC_LIGHT:
        yokipet_board_tone_drag(b,release);
        break;
    case BC_SIZE:
        b->pad.diameter = roundf(2 + 62 * SDL_clamp(t, 0.f, 1.f));
        break;
    case BC_PAPER: yokipet_board_pad_move(b, release); break;
    default: break;
    }
}

static void insert_text(YokiPetColorBoard *b, const char *text) {
    if (!b->field || !text || !*text) return;
    char normalized[8];
    if (b->field == BC_HEX && strlen(text) > 1) {
        uint32_t rgb;
        if (!yokipet_palette_parse(text, &rgb)) {
            yokipet_board_toast(b, "badHex");
            return;
        }
        SDL_snprintf(normalized, sizeof(normalized), "%06X", (unsigned)rgb);
        text = normalized;
    }
    bool numeric = b->field == BC_HSB || b->field == BC_LIGHT_VALUE;
    for (const char *p = text; *p; ++p) {
        int c = (unsigned char)*p;
        if (c < 32 || (numeric && !isdigit(c)) ||
            (b->field == BC_HEX && !isxdigit(c))) return;
    }
    size_t length = b->select_all ? 0 : strlen(b->input);
    size_t limit = b->field == BC_NAME ? sizeof(b->input) - 1 : numeric ? 3 : 6;
    if (length + strlen(text) > limit) {
        if (b->field == BC_NAME) yokipet_board_toast(b, "badName");
        return;
    }
    if (b->select_all) b->cursor = 0;
    b->select_all = false;
    b->composition[0] = 0;
    size_t added = strlen(text);
    memmove(b->input + b->cursor + added, b->input + b->cursor, length - b->cursor);
    memcpy(b->input + b->cursor, text, added);
    b->cursor += added;
    b->input[length + added] = 0;
}

static size_t adjacent(const char *text, size_t cursor, int step) {
    if (step < 0) {
        if (!cursor) return 0;
        do { --cursor; } while (cursor && ((unsigned char)text[cursor] & 0xc0) == 0x80);
    } else if (text[cursor]) {
        do { ++cursor; } while (((unsigned char)text[cursor] & 0xc0) == 0x80);
    }
    return cursor;
}

static void move_cursor(YokiPetColorBoard *b, SDL_Keycode code) {
    size_t length = strlen(b->input);
    if (code == SDLK_HOME || (b->select_all && code == SDLK_LEFT)) b->cursor = 0;
    else if (code == SDLK_END || (b->select_all && code == SDLK_RIGHT)) b->cursor = length;
    else if (code == SDLK_LEFT || code == SDLK_RIGHT)
        b->cursor = adjacent(b->input, b->cursor, code == SDLK_LEFT ? -1 : 1);
    else if (code == SDLK_BACKSPACE || code == SDLK_DELETE) {
        size_t begin = code == SDLK_BACKSPACE ? adjacent(b->input, b->cursor, -1) : b->cursor;
        size_t end = code == SDLK_DELETE ? adjacent(b->input, b->cursor, 1) : b->cursor;
        if (b->select_all) { begin = 0; end = length; }
        memmove(b->input+begin, b->input+end, length-end+1);
        b->cursor = begin;
    } else return;
    b->select_all = false;
}

static void key_down(YokiPetColorBoard *b, const SDL_KeyboardEvent *key) {
    SDL_Keycode code = key->key;
    bool ctrl = (key->mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0;
    if (code == SDLK_ESCAPE && yokipet_board_sampling_color(b)) {
        b->down.action = BC_NONE;
        return;
    }
    if (code == SDLK_ESCAPE && (b->sort.phase == SORT_DRAG || b->sort.phase == SORT_HOLD)) {
        yokipet_board_motion_stop(b);
        return;
    }
    if (b->down.action || b->composition[0]) return;
    if (b->sort.phase == SORT_DROP) yokipet_board_motion_stop(b);
    if (code == SDLK_ESCAPE) {
        if (b->modal) finish_modal(b, false);
        else if (b->field) yokipet_board_stop_edit(b);
        else if (b->editing) b->editing = false;
        else yokipet_board_hide(b);
        return;
    }
    if (code == SDLK_RETURN || code == SDLK_KP_ENTER || code == SDLK_TAB) {
        if (b->modal && code != SDLK_TAB) finish_modal(b, true);
        else if (b->field && !b->modal) {
            int next = b->field == BC_HEX ? 0 : (b->channel + 1) % 3;
            if (b->mixer.rgb) next += 3;
            if (commit_color(b) && code == SDLK_TAB && b->tab == BOARD_MIX && b->mixer.mode == MIX_WHEEL)
                start_edit(b, BC_HSB, next, NULL);
        }
        return;
    }
    if (b->field) {
        if (ctrl && code == SDLK_A) b->select_all = true;
        if (ctrl && code == SDLK_C && b->copy_text) b->copy_text(b->input);
        if (ctrl && code == SDLK_V && !b->preview) {
            char *text = SDL_GetClipboardText();
            insert_text(b, text);
            SDL_free(text);
        }
        move_cursor(b, code);
        return;
    }
    if (b->modal) return;
    if (ctrl && code == SDLK_C) yokipet_board_copy(b);
    if (ctrl && code == SDLK_Z && b->tab == BOARD_PAD) yokipet_board_pad_undo(b);
    if (ctrl && code == SDLK_V && !b->preview) {
        char *text = SDL_GetClipboardText();
        uint32_t rgb;
        if (yokipet_palette_parse(text, &rgb)) yokipet_board_use(b, rgb, false);
        else yokipet_board_toast(b, "badHex");
        SDL_free(text);
    }
    if (code == SDLK_DELETE && b->editing) edit_slot(b, BC_REMOVE, 0);
    if (!ctrl && code == SDLK_X) activate(b, (BoardRegion){.action = BC_SWAP});
}

void yokipet_board_input(YokiPetColorBoard *b, const SDL_Event *event) {
    float scale = b->ui.layout_scale;
    switch (event->type) {
    case SDL_EVENT_MOUSE_BUTTON_DOWN: {
        if (event->button.button == SDL_BUTTON_RIGHT && yokipet_board_sampling_color(b)) {
            b->down.action = BC_NONE;
            break;
        }
        if (event->button.button == SDL_BUTTON_RIGHT && b->sort.phase) {
            yokipet_board_motion_stop(b);
            return;
        }
        if (event->button.button != SDL_BUTTON_LEFT || b->down.action) return;
        if (b->sort.phase == SORT_DROP) yokipet_board_motion_stop(b);
        b->mx = event->button.x / scale;
        b->my = event->button.y / scale;
        b->toast_until = 0;
        BoardRegion target = find_region(b);
        if (b->field && !b->modal && target.action != BC_CLOSE) {
            uint32_t before = b->book.foreground;
            if (!commit_color(b)) {
                b->select_all = true;
                break;
            }
            /* The field just changed the entire generated palette. Never
               pick a stale color before the new palette is visible. */
            if (before != b->book.foreground && (target.action == BC_TONE_FIELD ||
                target.action == BC_LIGHT || target.action == BC_NEAR || target.action == BC_ORIGINAL ||
                target.action == BC_HARMONY || target.action == BC_STORE)) break;
        }
        b->down = target;
        if (yokipet_board_sampling_color(b)) yokipet_board_place_lens(b,true);
        if (b->down.action == BC_COLOR || b->down.action == BC_SWATCH) yokipet_board_sort_press(b);
        else if (b->down.action == BC_PAPER) yokipet_board_pad_start(b);
        else drag(b, false);
        break;
    }
    case SDL_EVENT_MOUSE_MOTION:
        b->mx = event->motion.x / scale;
        b->my = event->motion.y / scale;
        if (yokipet_board_sampling_color(b)) yokipet_board_place_lens(b,false);
        if (b->down.action && !yokipet_board_sort_pointer(b,false)) drag(b, false);
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP: {
        if (event->button.button != SDL_BUTTON_LEFT || !b->down.action) return;
        b->mx = event->button.x / scale;
        b->my = event->button.y / scale;
        if (yokipet_board_sort_pointer(b,true)) {
            b->down.action = BC_NONE;
            break;
        }
        BoardRegion target = find_region(b);
        BoardRegion down = b->down;
        drag(b, true);
        yokipet_board_pad_end(b);
        b->down.action = BC_NONE;
        if (target.action == down.action && target.index == down.index) activate(b, down);
        break;
    }
    case SDL_EVENT_MOUSE_WHEEL: {
        if (b->field || b->modal || !event->wheel.y) return;
        int step = event->wheel.y > 0 ? 1 : -1;
        if (b->sort.phase == SORT_DRAG) {
            yokipet_board_sort_scroll(b,-step);
            break;
        }
        if (b->down.action) return;
        if (b->sort.phase == SORT_DROP) yokipet_board_motion_stop(b);
        BoardRegion r = find_region(b);
        if (r.action == BC_HSB || r.action == BC_SLIDER)
            yokipet_board_change_channel(b, r.index, (float)(yokipet_board_channel(b, r.index) + step));
        else if (r.action == BC_LIGHT || r.action == BC_LIGHT_VALUE || r.action == BC_TONE_FIELD)
            yokipet_board_light_set(b,yokipet_board_focused_point(&b->mixer).l+step*.01f,false);
        else if (b->tab == BOARD_PAD)
            b->pad.diameter = SDL_clamp(b->pad.diameter + step * 2, 2.f, 64.f);
        else if (b->tab == BOARD_CARDS && b->my > 414 && !b->editing)
            yokipet_board_turn(b,BC_LIST_PAGE,b->list_page-step,-step);
        else if ((b->tab == BOARD_CARDS || (b->tab == BOARD_MIX && b->my >= 517)) &&
                current(b)->count > BOARD_PAGE) {
            yokipet_board_turn(b,BC_PAGE,b->page-step,-step);
            b->selected = -1;
        }
        break;
    }
    case SDL_EVENT_KEY_DOWN: key_down(b, &event->key); break;
    case SDL_EVENT_TEXT_INPUT: insert_text(b, event->text.text); break;
    case SDL_EVENT_TEXT_EDITING:
        if (b->field == BC_NAME)
            SDL_utf8strlcpy(b->composition, event->edit.text ? event->edit.text : "", sizeof(b->composition));
        break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        yokipet_board_motion_stop(b);
        yokipet_board_pad_end(b);
        b->down.action = BC_NONE;
        b->composition[0] = 0;
        break;
    case SDL_EVENT_WINDOW_MOUSE_LEAVE:
        if (!b->down.action) b->mx = b->my = -1;
        break;
    case SDL_EVENT_WINDOW_EXPOSED:
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
    case SDL_EVENT_WINDOW_SHOWN:
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED: break;
    default: return;
    }
    b->dirty = true;
}
