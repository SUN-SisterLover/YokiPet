#include "color_board_internal.h"

#include <math.h>
#include <string.h>

void yokipet_board_copy(YokiPetColorBoard *b) {
    char hex[7];
    SDL_snprintf(hex, sizeof(hex), "%06X", (unsigned)b->book.foreground);
    if (!b->copy_text || !b->copy_text(hex)) {
        yokipet_board_toast(b, "copyError");
        return;
    }
    yokipet_palette_remember(&b->book, b->book.foreground);
    yokipet_board_dirty(b, false);
    b->copied_until = SDL_GetTicks() + 1200;
}

/* Only committed color changes enter this stack. A stroke, hovering,
   refreshing the reference and dragging through intermediate hues do not. */
void yokipet_board_record_color(YokiPetColorBoard *b, uint32_t rgb, bool swap) {
    if (rgb == b->book.foreground) return;
    if (b->color_depth == BOARD_COLOR_UNDO) {
        --b->color_depth;
        memmove(b->color_steps,b->color_steps+1,sizeof(b->color_steps[0])*b->color_depth);
    }
    b->color_steps[b->color_depth++] = (BoardColorStep){
        .color = {b->hsb,b->book.foreground}, .background = b->book.background,
        .swap = swap, .choice = b->choice, .tone = b->mixer.tone, .harmony = b->mixer.harmony
    };
}

static void apply(YokiPetColorBoard *b, BoardWheelColor color, BoardMixMode origin,
        bool swap, bool copy) {
    yokipet_board_record_color(b,color.rgb,swap);
    if (swap) b->book.background = b->book.foreground;
    bool changed = b->book.foreground != color.rgb;
    if (changed) b->choice = (BoardChoice){0};
    b->book.foreground = color.rgb;
    b->hsb = color.hsb;
    b->copied_until = 0;
    /* A channel stopped at its limit should not rebase a trial. Explicit
       swatch clicks still count, including a click on the current color. */
    if (changed || copy) {
        if (origin != MIX_TONE) b->mixer.tone.anchor.ready = false;
        if (origin != MIX_HARMONY) b->mixer.harmony.ready = false;
    }
    yokipet_board_dirty(b,false);
    yokipet_board_send(b,swap);
    if (copy) yokipet_board_copy(b);
}

void yokipet_board_undo_color(YokiPetColorBoard *b) {
    if (!b->color_depth) return;
    const BoardColorStep *step = &b->color_steps[--b->color_depth];
    /* Don't undo a later, independent background change from the host app. */
    bool both = step->swap && b->book.background == step->color.rgb;
    if (both) b->book.background = step->background;
    b->book.foreground = step->color.rgb;
    b->hsb = step->color.hsb;
    b->choice = step->choice;
    b->mixer.tone = step->tone;
    b->mixer.harmony = step->harmony;
    b->mixer.rendered = b->mixer.schemes_ready = false;
    b->copied_until = 0;
    yokipet_board_dirty(b,false);
    yokipet_board_send(b,both);
    yokipet_board_copy(b);
}

static BoardWheelColor from_rgb(const YokiPetColorBoard *b, uint32_t rgb) {
    return (BoardWheelColor){yokipet_palette_hsb(rgb,b->hsb.h),rgb};
}

void yokipet_board_swap(YokiPetColorBoard *b) {
    apply(b,from_rgb(b,b->book.background),MIX_WHEEL,true,true);
}

void yokipet_board_use(YokiPetColorBoard *b, uint32_t rgb, bool copy) {
    apply(b,from_rgb(b,rgb),MIX_WHEEL,false,copy);
}

void yokipet_board_use_generated(YokiPetColorBoard *b, uint32_t rgb) {
    apply(b,from_rgb(b,rgb),b->mixer.mode,false,true);
}

static BoardWheelColor channel_color(const YokiPetColorBoard *b, int channel, float value) {
    if (channel >= 3 && channel < 6) {
        int shift = (5-channel)*8;
        uint32_t component = (uint32_t)lroundf(SDL_clamp(value,0.f,255.f));
        return from_rgb(b,(b->book.foreground & ~(255u<<shift)) | (component<<shift));
    }
    YokiPetHSB hsb = b->hsb;
    if (channel == 0) hsb.h = SDL_clamp(value,0.f,360.f);
    if (channel == 1) hsb.s = SDL_clamp(value,0.f,100.f) / 100;
    if (channel == 2) hsb.b = SDL_clamp(value,0.f,100.f) / 100;
    return (BoardWheelColor){hsb,yokipet_palette_rgb(hsb)};
}

void yokipet_board_change_channel(YokiPetColorBoard *b, int channel, float value) {
    apply(b,channel_color(b,channel,value),MIX_WHEEL,false,false);
}

int yokipet_board_channel(const YokiPetColorBoard *b, int index) {
    BoardWheelColor color = yokipet_board_wheel_color(b);
    if (index >= 3 && index < 6) return (int)(color.rgb >> ((5-index)*8) & 255u);
    return (int)lroundf(index==0 ? color.hsb.h : index==1 ? color.hsb.s*100 : color.hsb.b*100);
}

/* Preview and the magnifier use exactly the mapping used on release. */
BoardWheelColor yokipet_board_wheel_at(const YokiPetColorBoard *b, float x, float y) {
    struct nk_rect r = b->down.rect;
    float t = (x-r.x)/r.w;
    if (b->down.action == BC_SLIDER) {
        int index = b->down.index;
        return channel_color(b,index,t*(index >= 3 ? 255 : index ? 100 : 360));
    }
    float u = 2*t-1, v = (y-r.y)*2/r.h-1;
    YokiPetHSB hsb = b->hsb;
    if (b->down.action == BC_WHEEL) {
        if (u*u+v*v < .0001f) return b->wheel_trial;
        float angle = atan2f(-v,u)*(180/BOARD_PI);
        hsb.h = angle < 0 ? angle+360 : angle;
    } else yokipet_palette_triangle(&hsb,u/BOARD_TRIANGLE,v/BOARD_TRIANGLE);
    return (BoardWheelColor){hsb,yokipet_palette_rgb(hsb)};
}

void yokipet_board_wheel_drag(YokiPetColorBoard *b, bool release) {
    b->wheel_trial = yokipet_board_wheel_at(b,b->mx,b->my);
    if (release) apply(b,b->wheel_trial,MIX_WHEEL,false,false);
}

bool yokipet_board_sampling_color(const YokiPetColorBoard *b) {
    BoardAction action = b->down.action;
    return yokipet_board_wheel_down(action) || action == BC_TONE_FIELD || action == BC_LIGHT ||
        action == BC_PICTURE || (action == BC_PAPER && b->pad.tool == BC_PICK);
}
