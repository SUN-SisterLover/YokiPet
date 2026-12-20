#include "color_board_internal.h"
#include <math.h>

const char *yokipet_board_scheme_key(int index) {
    static const char *const names[YOKIPET_HARMONIES] = {
        "analogous", "complement", "split", "triad", "rectangle"
    };
    return (unsigned)index < YOKIPET_HARMONIES ? names[index] : "tones";
}

void yokipet_board_light_bounds(const BoardMixer *m, float *low, float *high) {
    *low = m->full ? 0 : fmaxf(0,m->tone.base.l-YOKIPET_TONE_RADIUS);
    *high = m->full ? 1 : fminf(1,m->tone.base.l+YOKIPET_TONE_RADIUS);
}

/* A full-gamut trial outside Focus stays selected. Keep the focused
   field, lightness control and wheel steps on the original slice. */
YokiPetLab yokipet_board_focused_point(const BoardMixer *m) {
    if (!m->full && fabsf(m->tone.point.l-m->tone.base.l)>YOKIPET_TONE_RADIUS+.00001f)
        return m->tone.base;
    return m->tone.point;
}

void yokipet_board_prepare_mixer(YokiPetColorBoard *b) {
    BoardMixer *m = &b->mixer;
    if (m->mode == MIX_HARMONY) {
        if (!m->harmony.ready) {
            m->harmony = (BoardAnchor){b->book.foreground,-1,true};
            m->schemes_ready = false;
        }
        if (!m->schemes_ready) {
            for (int i = 0; i < YOKIPET_HARMONIES; ++i)
                yokipet_harmony(m->harmony.source,(YokiPetHarmony)i,m->schemes[i]);
            m->schemes_ready = true;
        }
        return;
    }
    if (m->mode != MIX_TONE) return;
    BoardTone *tone = &m->tone;
    if (!tone->anchor.ready) {
        tone->anchor = (BoardAnchor){b->book.foreground,-1,true};
        tone->base = tone->point = tone->intent = yokipet_lab(tone->anchor.source);
        m->rendered = false;
    }
    float l = b->down.action == BC_LIGHT ? m->preview.l : yokipet_board_focused_point(m).l;
    if (!m->rendered || m->rendered_l != l) {
        m->rendered_l = l;
        YokiPetToneField next = yokipet_tone_field(tone->base,l,!m->full);
        if (m->rendered && m->field.focused == next.focused && m->field.center.l == next.center.l)
            return;
        m->field = next;
        yokipet_near_colors(&m->field,m->nearby);
        m->rendered = false;
    }
}

void yokipet_board_range(YokiPetColorBoard *b, bool full) {
    BoardMixer *m = &b->mixer;
    if (m->full == full) return;
    m->full = full;
    m->rendered = false;
    m->tone.anchor.picked = -1;
}

static bool sample(const YokiPetColorBoard *b, struct nk_rect r, bool clamp, YokiPetLab *out) {
    return yokipet_tone_sample(&b->mixer.field,(b->mx-r.x)/r.w,(b->my-r.y)/r.h,clamp,out);
}

bool yokipet_board_tone_at(const YokiPetColorBoard *b, BoardRegion r, uint32_t *color) {
    const BoardMixer *m = &b->mixer;
    const BoardAnchor *anchor = m->mode == MIX_TONE ? &m->tone.anchor : &m->harmony;
    if (!anchor->ready || b->tab != BOARD_MIX || m->mode == MIX_WHEEL) return false;
    if (r.action == BC_TONE_FIELD && m->mode == MIX_TONE) {
        YokiPetLab point;
        if (!sample(b,r.rect,false,&point)) return false;
        *color = yokipet_lab_rgb(point);
    } else if (r.action == BC_ORIGINAL) *color = anchor->source;
    else if (r.action == BC_NEAR && m->mode == MIX_TONE && (unsigned)r.index < YOKIPET_NEAR_COLORS)
        *color = m->nearby[r.index];
    else if (r.action == BC_HARMONY && m->mode == MIX_HARMONY &&
            (unsigned)r.index < YOKIPET_HARMONIES*YOKIPET_HARMONY_COLORS)
        *color = m->schemes[r.index/YOKIPET_HARMONY_COLORS][r.index%YOKIPET_HARMONY_COLORS];
    else return false;
    return true;
}

static void choose(YokiPetColorBoard *b, YokiPetLab point, uint32_t rgb, int index, bool new_hue) {
    yokipet_board_use_generated(b,rgb);
    BoardTone *tone = &b->mixer.tone;
    tone->point = point;
    tone->anchor.picked = index;
    if (new_hue) tone->intent = point;
}

void yokipet_board_pick_tone(YokiPetColorBoard *b, BoardRegion r) {
    uint32_t rgb;
    if (!yokipet_board_tone_at(b,r,&rgb)) return;
    int index = r.action == BC_ORIGINAL ? -1 : r.index;
    if (b->mixer.mode == MIX_HARMONY) {
        yokipet_board_use_generated(b,rgb);
        b->mixer.harmony.picked = index;
        return;
    }
    YokiPetLab point = yokipet_lab(rgb);
    if (r.action == BC_NEAR) point.l = b->mixer.field.center.l;
    choose(b,point,rgb,index,true);
}

static YokiPetLab light_at(const BoardMixer *m, float lightness) {
    float low, high;
    yokipet_board_light_bounds(m,&low,&high);
    /* Keep chroma intent separate from the displayed sRGB. A trip through
       white or black must not permanently desaturate the selected hue. */
    return yokipet_lab_fit((YokiPetLab){SDL_clamp(lightness,low,high),m->tone.intent.a,m->tone.intent.b});
}

bool yokipet_board_tone_point(const YokiPetColorBoard *b, float x, float y, YokiPetLab *out) {
    const BoardMixer *m = &b->mixer;
    struct nk_rect r = b->down.rect;
    if (!m->tone.anchor.ready || r.w<=0 || r.h<=0) return false;
    float t = (x-r.x)/r.w;
    if (b->down.action == BC_TONE_FIELD)
        return yokipet_tone_sample(&m->field,t,(y-r.y)/r.h,true,out);
    float low, high;
    yokipet_board_light_bounds(m,&low,&high);
    *out = light_at(m,low+t*(high-low));
    return true;
}

void yokipet_board_tone_drag(YokiPetColorBoard *b, bool release) {
    BoardMixer *m = &b->mixer;
    if (!yokipet_board_tone_point(b,b->mx,b->my,&m->preview)) return;
    if (release) choose(b,m->preview,yokipet_lab_rgb(m->preview),-1,b->down.action==BC_TONE_FIELD);
}

void yokipet_board_light_set(YokiPetColorBoard *b, float lightness, bool expand) {
    BoardMixer *m = &b->mixer;
    if (expand && fabsf(lightness-m->tone.base.l) > YOKIPET_TONE_RADIUS)
        yokipet_board_range(b,true);
    YokiPetLab point = light_at(m,lightness);
    if (point.l != m->tone.point.l) choose(b,point,yokipet_lab_rgb(point),-1,false);
}

static void add_once(YokiPetSwatches *card, uint32_t rgb) {
    if (yokipet_palette_find(card,rgb) < 0) yokipet_palette_add(card,rgb);
}

void yokipet_board_snapshot(YokiPetColorBoard *b, int index) {
    BoardMixer *m = &b->mixer;
    YokiPetSwatches *snapshot = &m->saved;
    snapshot->count = 0;
    SDL_snprintf(snapshot->name,sizeof(snapshot->name),"%s %d",
        yokipet_board_word(b,yokipet_board_scheme_key(index)),b->book.count+1);
    if ((unsigned)index < YOKIPET_HARMONIES) {
        for (int i = 0; i < YOKIPET_HARMONY_COLORS; ++i) add_once(snapshot,m->schemes[index][i]);
    } else {
        add_once(snapshot,m->tone.anchor.source);
        add_once(snapshot,b->book.foreground);
        for (int i = 0; i < YOKIPET_NEAR_COLORS; ++i) add_once(snapshot,m->nearby[i]);
    }
}
