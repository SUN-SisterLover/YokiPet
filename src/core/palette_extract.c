#include "yokipet/palette.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>

#define BIN_COUNT (32 * 32 * 32)
#define MIN_DISTANCE_SQ (.021f * .021f)

typedef struct Lab { float l, a, b; } Lab;
typedef struct Sample {
    uint32_t rgb;
    unsigned char alpha;
    float weight, nearest;
    Lab color;
} Sample;

static float linear(unsigned int v) {
    float x = (float)v / 255;
    return x <= .04045f ? x / 12.92f : powf((x + .055f) / 1.055f, 2.4f);
}

static Lab oklab(uint32_t rgb) {
    float r = linear(rgb >> 16), g = linear((rgb >> 8) & 255), b = linear(rgb & 255);
    float l = cbrtf(.41222147f * r + .53633254f * g + .05144599f * b);
    float m = cbrtf(.21190350f * r + .68069955f * g + .10739696f * b);
    float s = cbrtf(.08830246f * r + .28171884f * g + .62997870f * b);
    Lab out = { .21045426f * l + .79361779f * m - .00407205f * s,
        1.97799850f * l - 2.42859221f * m + .45059371f * s,
        .02590404f * l + .78277177f * m - .80867577f * s };
    return out;
}

static float distance_sq(Lab x, Lab y) {
    float l = x.l - y.l, a = x.a - y.a, b = x.b - y.b;
    return l * l + a * a + b * b;
}

/* Only opaque or substantially visible areas contribute. Keep an actual source
   pixel for each bin so the final palette never contains averaged "mud". */
static int histogram(Sample *bins, const unsigned char *p, size_t pixels) {
    for (size_t i = 0; i < pixels; ++i, p += 4) {
        if (p[3] < 16) continue;
        int index = (p[0] >> 3) * 1024 + (p[1] >> 3) * 32 + (p[2] >> 3);
        Sample *bin = &bins[index];
        float alpha = (float)p[3] / 255;
        bin->weight += alpha * alpha;
        if (p[3] > bin->alpha) {
            bin->alpha = p[3];
            bin->rgb = (uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2];
        }
    }
    int count = 0;
    for (int i = 0; i < BIN_COUNT; ++i) {
        if (!bins[i].alpha) continue;
        bins[count] = bins[i];
        bins[count].color = oklab(bins[i].rgb);
        bins[count++].nearest = FLT_MAX;
    }
    return count;
}

/* Deterministic farthest-first seeding. Square-root weighting keeps small
   accent colors from disappearing under a dominant background. */
static int seed(Sample *samples, int n, Lab *centers, int limit) {
    int k = 0;
    for (; k < limit; ++k) {
        float best = 0;
        int pick = -1;
        for (int i = 0; i < n; ++i) {
            Sample *s = samples + i;
            if (k) s->nearest = fminf(s->nearest, distance_sq(s->color, centers[k-1]));
            if (s->nearest < MIN_DISTANCE_SQ) continue;
            float score = k ? sqrtf(s->weight) * s->nearest : s->weight;
            if (score > best) {
                best = score;
                pick = i;
            }
        }
        if (pick < 0) break;
        centers[k] = samples[pick].color;
    }
    return k;
}

static int closest(Lab color, const Lab *centers, int count) {
    int closest_index = 0;
    float best = FLT_MAX;
    for (int j = 0; j < count; ++j) {
        float d = distance_sq(color, centers[j]);
        if (d < best) {
            closest_index = j;
            best = d;
        }
    }
    return closest_index;
}

static void refine(const Sample *samples, int n, Lab *centers, int k) {
    for (int pass = 0; pass < 10; ++pass) {
        Lab sums[YOKIPET_PALETTE_EXTRACT] = {0};
        float weight[YOKIPET_PALETTE_EXTRACT] = {0};
        for (int i = 0; i < n; ++i) {
            const Sample *s = &samples[i];
            int j = closest(s->color, centers, k);
            weight[j] += s->weight;
            sums[j].l += s->weight * s->color.l;
            sums[j].a += s->weight * s->color.a;
            sums[j].b += s->weight * s->color.b;
        }
        float change = 0;
        for (int j = 0; j < k; ++j) {
            if (!weight[j]) continue;
            Lab next = {sums[j].l / weight[j], sums[j].a / weight[j], sums[j].b / weight[j]};
            change += distance_sq(centers[j], next);
            centers[j] = next;
        }
        if (change < .000001f) break;
    }
}

int yokipet_palette_extract(const unsigned char *rgba, int width, int height,
    int limit, uint32_t *colors) {
    if (!rgba || !colors || width <= 0 || height <= 0 || limit <= 0 ||
        limit > YOKIPET_PALETTE_EXTRACT || (size_t)width > SIZE_MAX / 4 / (size_t)height)
        return 0;
    Sample *bins = calloc(BIN_COUNT, sizeof(*bins));
    if (!bins) return 0;
    int n = histogram(bins, rgba, (size_t)width * (size_t)height);
    Lab centers[YOKIPET_PALETTE_EXTRACT] = {0};
    int k = seed(bins, n, centers, limit);
    refine(bins, n, centers, k);
    float coverage[YOKIPET_PALETTE_EXTRACT] = {0};
    int representative[YOKIPET_PALETTE_EXTRACT];
    for (int j = 0; j < k; ++j) representative[j] = -1;
    for (int i = 0; i < n; ++i) {
        int j = closest(bins[i].color, centers, k);
        coverage[j] += bins[i].weight;
        int prev = representative[j];
        if (prev < 0 || distance_sq(centers[j], bins[i].color) <
            distance_sq(centers[j], bins[prev].color)) representative[j] = i;
    }
    int count = 0;
    for (int p = 0; p < k; ++p) {
        int best = 0;
        for (int j = 1; j < k; ++j)
            if (coverage[j] > coverage[best]) best = j;
        if (coverage[best] <= 0) break;
        coverage[best] = 0;
        Sample *s = bins + representative[best];
        bool distinct = true;
        for (int j = 0; j < count; ++j)
            if (distance_sq(s->color, oklab(colors[j])) < MIN_DISTANCE_SQ) distinct = false;
        if (distinct) colors[count++] = s->rgb;
    }
    free(bins);
    return count;
}
