#include "color_magnifier.h"

void yokipet_color_grid(struct nk_command_buffer *cv, float left, float top,
        float cell, const void *state, YokiPetLensSample sample) {
    const int mid_x = YOKIPET_LENS_COLS/2, mid_y = YOKIPET_LENS_ROWS/2;
    for (int row = 0; row < YOKIPET_LENS_ROWS; ++row) {
        for (int col = 0; col < YOKIPET_LENS_COLS; ++col) {
            struct nk_rect r = nk_rect(left+col*cell,top+row*cell,cell,cell);
            nk_fill_rect(cv,r,0,sample(state,col-mid_x,row-mid_y));
        }
    }
    float w = YOKIPET_LENS_COLS*cell, h = YOKIPET_LENS_ROWS*cell;
    for (int i = 1; i < YOKIPET_LENS_COLS; ++i) {
        float x = left+i*cell;
        nk_stroke_line(cv,x,top,x,top+h,1,nk_rgba(32,38,47,42));
    }
    for (int i = 1; i < YOKIPET_LENS_ROWS; ++i) {
        float y = top+i*cell;
        nk_stroke_line(cv,left,y,left+w,y,1,nk_rgba(32,38,47,42));
    }
    nk_stroke_rect(cv,nk_rect(left,top,w,h),1,1,nk_rgba(66,75,84,48));
    /* Both outlines are needed against very light or very dark colors. */
    float x = left+mid_x*cell, y = top+mid_y*cell;
    nk_stroke_rect(cv,nk_rect(x-2,y-2,cell+4,cell+4),2,2,nk_rgb(21,28,36));
    nk_stroke_rect(cv,nk_rect(x,y,cell,cell),1,2,nk_rgb(255,255,255));
}
