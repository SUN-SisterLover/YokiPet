#include "yokipet/color_harmony.h"

#include <math.h>
#include <string.h>

/* sRGB <-> OKLab, using the D65 matrices from
   https://bottosson.github.io/posts/oklab/ (2021 revision). */
typedef struct Linear { float r, g, b; } Linear;
static const float radians = 0.01745329251994329577f;

static float unit(float t) { return fmaxf(0,fminf(1,t)); }

static float decode(float c) {
    return c <= .04045f ? c/12.92f : powf((c+.055f)/1.055f,2.4f);
}

static unsigned encode(float c) {
    float t = c <= .0031308f ? 12.92f*c : 1.055f*powf(c,1.f/2.4f)-.055f;
    return (unsigned)(255*unit(t)+.5f);
}

YokiPetLab yokipet_lab(uint32_t rgb) {
    float r = decode(((rgb>>16)&255)/255.f), g = decode(((rgb>>8)&255)/255.f);
    float b = decode((rgb&255)/255.f);
    float l = cbrtf(.4122214708f*r+.5363325363f*g+.0514459929f*b);
    float m = cbrtf(.2119034982f*r+.6806995451f*g+.1073969566f*b);
    float s = cbrtf(.0883024619f*r+.2817188376f*g+.6299787005f*b);
    return (YokiPetLab){unit(.2104542553f*l+.7936177850f*m-.0040720468f*s),
        1.9779984951f*l-2.4285922050f*m+.4505937099f*s,
        .0259040371f*l+.7827717662f*m-.8086757660f*s};
}

static Linear linear(YokiPetLab c) {
    float l = c.l+.3963377774f*c.a+.2158037573f*c.b;
    float m = c.l-.1055613458f*c.a-.0638541728f*c.b;
    float s = c.l-.0894841775f*c.a-1.2914855480f*c.b;
    l *= l*l;
    m *= m*m;
    s *= s*s;
    return (Linear){4.0767416621f*l-3.3077115913f*m+.2309699292f*s,
        -1.2684380046f*l+2.6097574011f*m-.3413193965f*s,
        -.0041960863f*l-.7034186147f*m+1.7076147010f*s};
}

static bool in_gamut(Linear rgb) {
    const float eps = .000002f;
    return rgb.r >= -eps && rgb.g >= -eps && rgb.b >= -eps &&
        rgb.r <= 1+eps && rgb.g <= 1+eps && rgb.b <= 1+eps;
}

/* Reduce chroma rather than clipping individual RGB channels. */
YokiPetLab yokipet_lab_fit(YokiPetLab c) {
    c.l = unit(c.l);
    if (c.l <= 0 || c.l >= 1) return (YokiPetLab){c.l,0,0};
    if (in_gamut(linear(c))) return c;
    float lo = 0, hi = 1;
    for (int i = 0; i < 18; ++i) {
        float t = (lo+hi)*.5f;
        if (in_gamut(linear((YokiPetLab){c.l,c.a*t,c.b*t}))) lo = t;
        else hi = t;
    }
    return (YokiPetLab){c.l,c.a*lo,c.b*lo};
}

uint32_t yokipet_lab_rgb(YokiPetLab c) {
    Linear rgb = linear(yokipet_lab_fit(c));
    return encode(rgb.r)<<16 | encode(rgb.g)<<8 | encode(rgb.b);
}

/* A focused slice bounds the perceptual distance from the source color.
   The full slice retains the natural sRGB gamut outline at this lightness. */
static bool inside(const YokiPetToneField *f, YokiPetLab c) {
    if (!f->focused) return true;
    float x = (c.a-f->center.a)/.093f, y = (c.b-f->center.b)/.076f;
    return x*x*x*x + y*y*y*y <= 1;
}

static YokiPetLab bound(const YokiPetToneField *f, YokiPetLab c) {
    YokiPetLab p = f->center;
    for (int i = 0; i < 16; ++i) {
        YokiPetLab mid = {p.l,(p.a+c.a)*.5f,(p.b+c.b)*.5f};
        if (inside(f,mid) && in_gamut(linear(mid))) p = mid;
        else c = mid;
    }
    return p;
}

YokiPetToneField yokipet_tone_field(YokiPetLab base, float lightness, bool focused) {
    /* At the two absolute endpoints there is only one possible RGB color.
       Keep that color in the original swatch and offer the nearest useful
       slice for exploration. Opening a field never changes the foreground. */
    float l = lightness <= .001f ? .08f : lightness >= .999f ? .965f : lightness;
    YokiPetLab ref = yokipet_lab_fit((YokiPetLab){l,base.a,base.b});
    YokiPetLab center = focused ? ref : (YokiPetLab){l,0,0};
    YokiPetToneField f = {.center=center,.focused=focused};
    float left = ref.a, right = ref.a, bottom = ref.b, top = ref.b;
    /* Keep the palette large enough to use even near black, white, or
       highly saturated corners of sRGB. The view stays fixed during a drag. */
    for (int i = 0; i < 128; ++i) {
        float angle = i*(360.f/128)*radians;
        YokiPetLab p = bound(&f,(YokiPetLab){l,center.a+.45f*cosf(angle),center.b+.45f*sinf(angle)});
        left = fminf(left,p.a);
        right = fmaxf(right,p.a);
        bottom = fminf(bottom,p.b);
        top = fmaxf(top,p.b);
    }
    f.width = fmaxf(.005f,(right-left)*1.13f);
    f.height = fmaxf(.005f,(top-bottom)*1.15f);
    f.left = (left+right-f.width)*.5f;
    f.top = (top+bottom+f.height)*.5f;
    return f;
}

static YokiPetLab position(const YokiPetToneField *f, float x, float y) {
    return (YokiPetLab){f->center.l,f->left+x*f->width,f->top-y*f->height};
}

bool yokipet_tone_sample(const YokiPetToneField *f, float x, float y,
        bool clamp_to_edge, YokiPetLab *color) {
    if (!f || !color || !isfinite(x) || !isfinite(y)) return false;
    YokiPetLab c = position(f,x,y);
    if (!inside(f,c) || !in_gamut(linear(c))) {
        if (!clamp_to_edge) return false;
        c = bound(f,c);
    }
    *color = c;
    return true;
}

/* A small inverse table with exact 8-bit transition thresholds avoids
   three powf calls per texel during a lightness drag. */
static uint8_t channel(float value, const uint8_t *table, const float *threshold) {
    if (value <= 0) return 0;
    if (value >= 1) return 255;
    unsigned q = table[(int)(value*4096)];
    return (uint8_t)(q + (value >= threshold[q]));
}

void yokipet_tone_render(const YokiPetToneField *f, uint8_t *rgba, int width, int height) {
    if (!f || !rgba || width <= 0 || height <= 0) return;
    uint8_t table[4096];
    float threshold[256];
    for (int i = 0; i < 255; ++i) threshold[i] = decode((i+.5f)/255);
    threshold[255] = 2.f;
    unsigned n = 0;
    for (int i = 0; i < 4096; ++i) {
        while (i/4096.f >= threshold[n]) ++n;
        table[i] = (uint8_t)n;
    }
    for (int y = 0; y < height; ++y) {
        uint8_t *p = rgba+(size_t)y*width*4;
        for (int x = 0; x < width; ++x,p+=4) {
            YokiPetLab c = position(f,(x+.5f)/width,(y+.5f)/height);
            Linear rgb = linear(c);
            bool valid = inside(f,c) && in_gamut(rgb);
            /* Keep edge RGB even below zero alpha for bilinear filtering. */
            p[0] = channel(rgb.r,table,threshold);
            p[1] = channel(rgb.g,table,threshold);
            p[2] = channel(rgb.b,table,threshold);
            p[3] = valid ? 255 : 0;
        }
    }
    /* Supersample just the boundary. The 128 threshold preserves the
       center classification so subsequent texels can read the same mask. */
    for (int y = 1; y+1 < height; ++y) {
        size_t stride = (size_t)width*4;
        uint8_t *p = rgba+(size_t)y*stride+7;
        for (int x = 1; x+1 < width; ++x,p+=4) {
            int neighbors = p[-4] & p[4] & *(p-stride) & p[stride];
            if (*p ? neighbors >= 128 : (p[-4] | p[4] | *(p-stride) | p[stride]) < 128) continue;
            int covered = 0;
            for (int j = 0; j < 4; ++j) {
                for (int i = 0; i < 4; ++i) {
                    YokiPetLab c = position(f,(x+(i+.5f)*.25f)/width,(y+(j+.5f)*.25f)/height);
                    if (inside(f,c) && in_gamut(linear(c))) ++covered;
                }
            }
            int a = (covered*255+8)/16;
            if (*p) *p = a < 128 ? 128 : (uint8_t)a;
            else *p = a >= 128 ? 127 : (uint8_t)a;
        }
    }
}

static YokiPetLab polar(float l, float chroma, float angle) {
    return (YokiPetLab){l,chroma*cosf(angle),chroma*sinf(angle)};
}

void yokipet_near_colors(const YokiPetToneField *f, uint32_t colors[YOKIPET_NEAR_COLORS]) {
    /* Each row spans the available gamut, even for a narrow corner near
       saturated blue. Quantiles of the covered area avoid collapsing several
       candidates to the same edge when the slice is not rectangular. */
    enum { rows = 36, cols = 48 };
    unsigned char samples[rows][cols], lengths[rows] = {0};
    int total = 0;
    for (int j = 0; j < rows; ++j) {
        for (int i = 0; i < cols; ++i) {
            YokiPetLab c = position(f,(i+.5f)/cols,(j+.5f)/rows);
            if (inside(f,c) && in_gamut(linear(c))) samples[j][lengths[j]++] = (unsigned char)i;
        }
        total += lengths[j];
    }
    for (int row = 0; row < 2; ++row) {
        int target = total*(row ? 76 : 24)/100, y = 0;
        while (y < rows && target >= lengths[y]) target -= lengths[y++];
        for (int col = 0; col < 3; ++col) {
            YokiPetLab c = f->center;
            if (y < rows) {
                int x = samples[y][(lengths[y]*(14+col*36))/100];
                c = position(f,(x+.5f)/cols,(y+.5f)/rows);
            }
            colors[row*3+col] = yokipet_lab_rgb(c);
        }
    }
}

void yokipet_harmony(uint32_t base, YokiPetHarmony kind, uint32_t colors[YOKIPET_HARMONY_COLORS]) {
    static const int angles[YOKIPET_HARMONIES][YOKIPET_HARMONY_COLORS] = {
        {-48,-24,0,24,48}, {0,0,0,180,180}, {150,150,0,210,210},
        {-120,-120,0,120,120}, {-120,-120,0,60,180}
    };
    if ((unsigned)kind >= YOKIPET_HARMONIES) return;
    YokiPetLab c = yokipet_lab(base);
    float chroma = hypotf(c.a,c.b);
    float angle = chroma > .003f ? atan2f(c.b,c.a) : 30*radians;
    float mid = fmaxf(.31f,fminf(.80f,c.l));
    float strength = fmaxf(.054f,chroma);
    for (int i = 0; i < YOKIPET_HARMONY_COLORS; ++i) {
        if (i == 2) { colors[i] = base; continue; }
        bool outer = i == 0 || i == 4;
        float l = mid + (outer ? .115f : -.092f);
        float h = angle+angles[kind][i]*radians;
        colors[i] = yokipet_lab_rgb(polar(l,strength*(outer ? .80f : 1.12f),h));
    }
}
