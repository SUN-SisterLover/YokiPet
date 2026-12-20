#ifndef YOKIPET_REFERENCE_LAYOUT_H
#define YOKIPET_REFERENCE_LAYOUT_H

#include "nuklear_config.h"
#include <stdbool.h>

enum { REF_FLIP_X, REF_FLIP_Y, REF_ROTATE, REF_UPRIGHT, REF_UNDO, REF_PIN, REF_RANK, REF_PASS, REF_OPACITY, REF_FILE, REF_SNIP, REF_MINIMIZE, REF_MAXIMIZE, REF_CLOSE, REF_TOOLS };
enum { TOOL_SIZE = 22, TOOL_INSET = 6, RANK_STEP = 23, RANK_WIDTH = 68,
    SLIDER_WIDTH = 136, SLIDER_HEIGHT = 23, REFERENCE_MIN_WIDTH = 352 };

static inline bool compact_toolbar(float width) {
    /* Leave at least 44 units for dragging, plus the resize edge. */
    return width < 48 + (REF_TOOLS - 1) * TOOL_SIZE + RANK_WIDTH + TOOL_INSET;
}

static inline struct nk_rect tool_bounds(float width, int tool) {
    float left = width - TOOL_INSET - (REF_TOOLS - tool) * TOOL_SIZE;
    if (compact_toolbar(width)) {
        if (tool == REF_RANK)
            return nk_rect(left - (RANK_WIDTH - TOOL_SIZE) / 2.f,
                TOOL_INSET + TOOL_SIZE + 4, RANK_WIDTH, TOOL_SIZE);
        if (tool < REF_RANK) left += TOOL_SIZE;
    } else if (tool <= REF_RANK) {
        left -= RANK_WIDTH - TOOL_SIZE;
    }
    return nk_rect(left, TOOL_INSET, (float)(tool == REF_RANK ? RANK_WIDTH : TOOL_SIZE), TOOL_SIZE);
}

#endif
