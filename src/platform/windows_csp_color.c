#include "windows_color_sync.h"
#include <yyjson.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

/* A missing component is not zero. The companion sometimes acknowledges a
   poll with no colors or only a changed property. Never flash black then. */
static bool channel(yyjson_val *obj, const char *model, const char *slot,
        char component, double *out) {
    char name[32];
    snprintf(name,sizeof(name),"%sColor%s%c",model,slot,component);
    yyjson_val *value = yyjson_obj_get(obj,name);
    if (!yyjson_is_uint(value) || yyjson_get_uint(value) > UINT32_MAX) return false;
    *out = (double)yyjson_get_uint(value) / (double)UINT32_MAX;
    return true;
}

static bool color_slot(yyjson_val *obj, bool hls, const char *slot, YokiPetHSB *out) {
    const char *model = hls ? "HLS" : "HSV";
    double h, s, v;
    if (!channel(obj,model,slot,'H',&h) || !channel(obj,model,slot,'S',&s) ||
        !channel(obj,model,slot,hls ? 'L' : 'V',&v)) return false;
    if (hls) {
        double l = v;
        v = l + s * fmin(l,1-l);
        s = v > 0 ? 2*(1-l/v) : 0;
    }
    *out = (YokiPetHSB){(float)(360*h),(float)s,(float)v};
    return true;
}

bool yokipet_csp_color(const char *detail, YokiPetColorPair *result) {
    if (!detail || !result) return false;
    yyjson_doc *doc = yyjson_read(detail,strlen(detail),0);
    if (!doc) return false;
    yyjson_val *obj = yyjson_doc_get_root(doc);
    yyjson_val *model = yyjson_obj_get(obj,"ColorSelectionModel");
    yyjson_val *index = yyjson_obj_get(obj,"CurrentColorIndex");
    bool hls = yyjson_equals_str(model,"HLS");
    bool valid = (!model || hls || yyjson_equals_str(model,"HSV")) &&
        (!index || (yyjson_is_uint(index) && yyjson_get_uint(index) < 2));
    bool sub = yyjson_get_uint(index) == 1;
    YokiPetColorPair pair = {.sub=sub,
        .transparent=yyjson_is_true(yyjson_obj_get(obj,"IsCurrentColorTransparent"))};
    if (valid && (color_slot(obj,hls,sub ? "Sub" : "Main",&pair.hsb) ||
                  color_slot(obj,hls,"",&pair.hsb))) {
        pair.foreground = yokipet_palette_rgb(pair.hsb);
        YokiPetHSB other;
        pair.has_background = color_slot(obj,hls,sub ? "Main" : "Sub",&other);
        if (pair.has_background) pair.background = yokipet_palette_rgb(other);
        *result = pair;
    } else valid = false;
    yyjson_doc_free(doc);
    return valid;
}

static unsigned scaled(double unit) {
    if (!(unit > 0)) return 0;
    if (unit >= 1) return UINT32_MAX;
    return (unsigned)(unit * (double)UINT32_MAX + .5);
}

bool yokipet_csp_set_detail(char *detail, size_t capacity,
        const YokiPetColorPair *pair, bool other) {
    YokiPetHSB color = other ? yokipet_palette_hsb(pair->background,pair->hsb.h) : pair->hsb;
    int n = snprintf(detail,capacity,
        "{\"ColorSpaceKind\":\"HSV\",\"IsColorTransparent\":false,"
        "\"HSVColorH\":%u,\"HSVColorS\":%u,\"HSVColorV\":%u,\"ColorIndex\":%d}",
        scaled(color.h/360.0),scaled(color.s),scaled(color.b),pair->sub != other);
    return n > 0 && (size_t)n < capacity;
}
