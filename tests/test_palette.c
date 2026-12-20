#include "test.h"
#include "color_board_internal.h"
#include "ui_animation.h"
#include "yokipet/file.h"
#include "yokipet/path.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

int yokipet_test_failures;
int test_palette_visual(void);

static void colors(void) {
    uint32_t rgb = 0;
    CHECK(yokipet_palette_parse("  #a1F\n",&rgb) && rgb == 0xAA11FF);
    CHECK(yokipet_palette_parse("00aaFE",&rgb) && rgb == 0x00aafe);
    CHECK(!yokipet_palette_parse("#00aaFE00",&rgb));
    CHECK(!yokipet_palette_parse("12345",&rgb));
    CHECK(!yokipet_palette_parse("rgb",&rgb));
    CHECK(yokipet_palette_hsb(0x555555,270).h == 270);
    for (uint32_t c = 0; c <= 0xffffff; c += 251) {
        YokiPetHSB h = yokipet_palette_hsb(c,185.f);
        CHECK(yokipet_palette_rgb(h) == c);
        float x,y;
        yokipet_palette_point(h,&x,&y);
        yokipet_palette_triangle(&h,x,y);
        CHECK(yokipet_palette_rgb(h) == c);
    }
    YokiPetHSB h = {120,1,1};
    yokipet_palette_triangle(&h,-.5f,-.8660254f);
    CHECK(yokipet_palette_rgb(h) == 0xffffff);
    yokipet_palette_triangle(&h,-2,2);
    CHECK(!yokipet_palette_rgb(h));
    yokipet_palette_triangle(&h,2,0);
    CHECK(yokipet_palette_rgb(h) == 0x00ff00);
}

static void variations(void) {
    YokiPetLab red = yokipet_lab(0xff0000);
    CHECK(fabsf(red.l-.627955f)<.00001f && fabsf(red.a-.224863f)<.00001f &&
        fabsf(red.b-.125846f)<.00001f);
    CHECK(yokipet_lab_rgb((YokiPetLab){-1,.1f,.2f})==0);
    CHECK(yokipet_lab_rgb((YokiPetLab){2,-.3f,.8f})==0xffffff);
    for (unsigned i = 0; i <= 0xffffff; i+=251)
        CHECK(yokipet_lab_rgb(yokipet_lab(i))==i);

    const uint32_t colors[] = {0,0xffffff,0x808080,0x333333,0x0f1234,0x0011ff,
        0xff0000,0x00ff00,0x0000ff,0xffff00,0xff00ff,0xffff,0xbc85d7,0xea9691};
    enum { width = 101, height = 67 };
    uint8_t pixels[height][width][4];
    for (size_t c = 0; c < SDL_arraysize(colors); ++c) {
        YokiPetLab base = yokipet_lab(colors[c]);
        for (int mode = 0; mode < 2; ++mode) {
            YokiPetToneField f = yokipet_tone_field(base,base.l,mode==0);
            CHECK(f.width > 0 && f.height > 0 && f.focused == (mode==0));
            if (c>=2) {
                CHECK(f.center.l==base.l);
                CHECK(base.a >= f.left && base.a <= f.left+f.width &&
                    base.b <= f.top && base.b >= f.top-f.height);
            }
            uint32_t near_rgb[YOKIPET_NEAR_COLORS];
            yokipet_near_colors(&f,near_rgb);
            for (int j=0; j<YOKIPET_NEAR_COLORS; ++j) {
                float l = yokipet_lab(near_rgb[j]).l;
                CHECK(fabsf(l-f.center.l) < (f.center.l < .2f ? .013f : .003f));
                for (int k=0; k<j; ++k) CHECK(near_rgb[j]!=near_rgb[k]);
            }
            YokiPetLab p;
            CHECK(!yokipet_tone_sample(&f,-1.f,-2.f,false,&p));
            CHECK(!yokipet_tone_sample(&f,NAN,.3f,true,&p));
            CHECK(yokipet_tone_sample(&f,-1.f,-2.f,true,&p) && p.l==f.center.l);
            yokipet_tone_render(&f,&pixels[0][0][0],width,height);
            int coverage = 0, edges = 0, mismatch = 0;
            for (int y=0; y<height; ++y) {
                for (int x=0; x<width; ++x) {
                    uint8_t *px = pixels[y][x];
                    bool pick = yokipet_tone_sample(&f,(x+.5f)/width,(y+.5f)/height,false,&p);
                    if (px[3]>0 && px[3]<255) ++edges;
                    if (pick != (px[3]>=128)) ++mismatch;
                    if (!pick) continue;
                    ++coverage;
                    CHECK(p.l==f.center.l);
                    uint32_t rgb = yokipet_lab_rgb(p);
                    for (int k=0; k<3; ++k)
                        if (abs((int)px[k]-(int)(rgb>>(16-8*k)&255))>1) ++mismatch;
                }
            }
            CHECK(!mismatch && edges && coverage > width*height/6);
        }
        for (int k=0; k<YOKIPET_HARMONIES; ++k) {
            uint32_t row[YOKIPET_HARMONY_COLORS];
            yokipet_harmony(colors[c],(YokiPetHarmony)k,row);
            CHECK(row[2]==colors[c]);
            for (int i=0; i<YOKIPET_HARMONY_COLORS; ++i) {
                CHECK(row[i]<=0xffffff);
                for (int j=0; j<i; ++j) CHECK(row[i]!=row[j]);
            }
        }
    }
}

static void extract(void) {
    const unsigned char pixels[] = {
        4, 69, 252, 255, 4, 69, 252, 255, 4, 69, 252, 255,
        255, 0, 0, 255, 255, 0, 0, 255, 0, 198, 66, 200,
        166, 23, 70, 0, 255, 255, 255, 1, 0, 0, 0, 0
    };
    uint32_t card[30];
    CHECK(yokipet_palette_extract(pixels,3,3,10,card) == 3);
    CHECK(card[0] == 0x0445fc && card[1] == 0xff0000 && card[2] == 0x00c642);
    CHECK(yokipet_palette_extract(pixels,3,1,30,card) == 1);
    CHECK(yokipet_palette_extract(pixels+24,3,1,10,card) == 0);
    CHECK(yokipet_palette_extract(pixels,3,3,2,card) == 2);
    CHECK(!yokipet_palette_extract(pixels,-1,3,10,card));
    CHECK(!yokipet_palette_extract(NULL,3,3,10,card));
    CHECK(!yokipet_palette_extract(pixels,3,3,31,card));
}

static void import_selection(YokiPetColorBoard *b, SDL_Surface *shot) {
    CHECK(shot);
    if (!shot) return;
    yokipet_board_request_image(b,NULL,shot);
    CHECK(b->job);
    Uint64 start = SDL_GetTicks();
    while (b->job && SDL_GetTicks()-start < 10000) {
        yokipet_board_check_image(b);
        if (b->job) SDL_Delay(1);
    }
    CHECK(!b->job);
}

static void selections(void) {
    YokiPetApp *app = calloc(1,sizeof(*app));
    YokiPetColorBoard *b = calloc(1,sizeof(*b));
    CHECK(app && b);
    if (!app || !b) { free(b); free(app); return; }
    b->app = app;
    b->tab = BOARD_IMAGE;
    b->variant = 2;
    /* Odd row padding must not appear as extra colors. */
    Uint8 bgra[] = {0xfe,0x89,0x21,255, 0,0,0,0, 0x05,0xf0,0xc0,255, 0,0,0,0};
    import_selection(b,SDL_CreateSurfaceFrom(1,2,SDL_PIXELFORMAT_BGRA32,bgra,8));
    CHECK(b->image.width == 1 && b->image.height == 2 && b->variant == 2);
    CHECK(b->image.pixels && b->image.pixels[0] == 0x21 && b->image.pixels[4] == 0xc0);
    CHECK(b->variants[2].count == 2 && yokipet_palette_find(&b->variants[2],0xc0f005) >= 0);
    unsigned char *previous = b->image.pixels;
    SDL_Surface *empty = SDL_CreateSurface(3,1,SDL_PIXELFORMAT_RGBA32);
    CHECK(empty && SDL_FillSurfaceRect(empty,NULL,0));
    import_selection(b,empty);
    CHECK(b->image.pixels == previous && b->variants[2].count == 2 && b->toast_until);
    /* Very thin selections on a large desktop still have a nonzero preview. */
    SDL_Surface *large = SDL_CreateSurface(1,4600,SDL_PIXELFORMAT_RGBA32);
    CHECK(large && SDL_FillSurfaceRect(large,NULL,SDL_MapSurfaceRGB(large,19,105,72)));
    import_selection(b,large);
    CHECK(b->image.width == 1 && b->image.height == YOKIPET_IMAGE_PREVIEW_MAX);
    CHECK(b->variants[2].count == 1 && b->variants[2].colors[0] == 0x136948);
    CHECK(!b->changed && !b->book.count);
    yokipet_board_drop_image(b);
    free(b);
    free(app);
}

static void storage(void) {
    char path[96];
    SDL_snprintf(path,sizeof(path),"palette-%llu.json",(unsigned long long)SDL_GetPerformanceCounter());
    CHECK(yokipet_path_is_missing(path));
    YokiPetPaletteBook *a = calloc(1,sizeof(*a)), *b = calloc(1,sizeof(*b));
    CHECK(a && b);
    if (!a || !b) { free(a); free(b); return; }
    yokipet_palette_defaults(a);
    CHECK(!yokipet_palette_create(a,"   ",NULL,0));
    CHECK(!yokipet_palette_delete(a,0));
    CHECK(!yokipet_palette_rename(a,0,"x"));
    CHECK(yokipet_palette_create(a,"  自定义 · 01  ",NULL,0));
    CHECK(!strcmp(a->cards[3].name,"自定义 · 01"));
    for (unsigned i=0; i<120; ++i) {
        CHECK(yokipet_palette_add(&a->cards[3],i));
        yokipet_palette_remember(a,i);
    }
    CHECK(!yokipet_palette_add(&a->cards[3],0xffffff));
    CHECK(yokipet_palette_move(&a->cards[3],0,119));
    CHECK(a->cards[3].colors[0] == 1 && a->cards[3].colors[119] == 0);
    CHECK(yokipet_palette_remove(&a->cards[3],5));
    CHECK(a->cards[3].colors[5] == 7);
    yokipet_palette_remember(a,114);
    CHECK(a->recent.count == 10 && a->recent.colors[0] == 114 && a->recent.colors[1] == 119);
    CHECK(yokipet_palette_add(a->cards,0x000001));
    CHECK(yokipet_palette_delete(a,1));
    CHECK(a->active == 2 && a->count == 2);
    CHECK(yokipet_palette_save(a,path));
    CHECK(yokipet_palette_load(b,path));
    CHECK(b->active == 2 && b->count == 2 && b->cards[2].count == 119);
    CHECK(!strcmp(b->cards[2].name,"自定义 · 01") && b->cards[2].colors[5] == 7);
    CHECK(b->cards[0].count == 1 && b->cards[0].colors[0] == 1);
    CHECK(b->foreground == a->foreground && b->background == a->background);
    CHECK(b->recent.count == 10 && b->recent.colors[0] == 114);
    FILE *file = yokipet_file_open(path,"wb");
    CHECK(file);
    if (file) {
        fputs("{\"format\":\"yokipet/palette\",\"version\":2,\"cards\":[],\"active\":2}",file);
        fclose(file);
        CHECK(!yokipet_palette_load(b,path));
        CHECK(b->count == 2 && b->cards[2].count == 119);
    }
    CHECK(yokipet_file_remove(path));
    while (a->count < YOKIPET_PALETTE_CARDS && yokipet_palette_create(a,"card",NULL,0)) {}
    CHECK(a->count == YOKIPET_PALETTE_CARDS && !yokipet_palette_create(a,"next",NULL,0));
    free(a);
    free(b);
}


static void restart(void) {
    YokiPetApp *app = calloc(1,sizeof(*app));
    CHECK(app);
    if (!app) return;
    SDL_snprintf(app->data_root,sizeof(app->data_root),"palette-data-%llu",
        (unsigned long long)SDL_GetPerformanceCounter());
    if (!yokipet_path_is_missing(app->data_root) || !yokipet_path_create_directory(app->data_root)) {
        CHECK(false);
        free(app);
        return;
    }
    char path[YOKIPET_PATH_CAP], png[YOKIPET_PATH_CAP];
    CHECK(yokipet_path_join(path,sizeof(path),app->data_root,"palette.json"));
    CHECK(yokipet_path_join(png,sizeof(png),app->data_root,"palette-pad.png"));

    /* A quick screen sample must not create a window, and a temporary
       image palette must stay temporary. */
    yokipet_color_board_picked(app,"123456");
    YokiPetColorBoard *b = app->color_board;
    CHECK(b && !b->window && b->book.foreground == 0x123456 && b->book.recent.count == 1);
    if (!b) { free(app); return; }
    CHECK(yokipet_palette_add(b->book.cards,0x123456));
    CHECK(yokipet_palette_create(&b->book,"试色",b->book.cards[0].colors,1));
    b->variants[0].count = 1;
    b->variants[0].colors[0] = 0xAABBCC;
    b->down = (BoardRegion){.action=BC_PAPER,.rect=nk_rect(0,0,392,224)};
    b->mx = b->my = 40;
    yokipet_board_pad_start(b);
    for (int i=1; i<=15; ++i) {
        b->mx = 40+i*10.f;
        yokipet_board_pad_move(b,i==15);
    }
    yokipet_board_pad_end(b);
    CHECK(b->pad.depth == 1 && b->pad.changed);
    yokipet_color_board_shutdown(app);
    CHECK(yokipet_path_is_file(path) && yokipet_path_is_file(png));
    yokipet_color_board_picked(app,"998877");
    b = app->color_board;
    CHECK(!b->locked && b->book.active == 3 && b->book.count == 3);
    CHECK(b->book.cards[0].count == 1 && b->book.cards[0].colors[0] == 0x123456);
    CHECK(b->book.recent.count == 2 && b->book.recent.colors[1] == 0x123456);
    CHECK(!b->variants[0].count);
    yokipet_board_pad_prepare(&b->pad);
    const unsigned char *pixel = b->pad.pixels + (80 * BOARD_PAD_WIDTH + 140) * 4;
    CHECK(!b->pad.locked && pixel[0] == 0x12 && pixel[1] == 0x34 && pixel[2] == 0x56 && pixel[3] == 255);
    CHECK(!b->pad.pixels[3]);
    yokipet_color_board_shutdown(app);

    /* A bad file must never get overwritten by an empty library. */
    FILE *file = yokipet_file_open(path,"wb");
    CHECK(file);
    if (file) {
        fputs("{?",file);
        fclose(file);
        yokipet_color_board_picked(app,"001122");
        CHECK(app->color_board->locked);
        yokipet_color_board_shutdown(app);
        uint64_t bytes = 0;
        CHECK(yokipet_path_file_size(path,&bytes) && bytes == 2);
    }
    CHECK(yokipet_file_remove(path));
    CHECK(yokipet_file_remove(png));
    CHECK(SDL_RemovePath(app->data_root));
    free(app);
}

static void arm(YokiPetColorBoard *b, BoardAction action, int index) {
    int count = action == BC_COLOR ? b->book.cards[b->book.active].count : b->variants[b->variant].count;
    struct nk_rect r = yokipet_board_slot(yokipet_board_grid_layout(b->tab,count),index%BOARD_PAGE);
    b->down = (BoardRegion){action,index,r};
    b->mx = r.x+r.w*.5f;
    b->my = r.y+r.h*.5f;
    yokipet_board_sort_press(b);
    CHECK(b->sort.phase == SORT_HOLD);
    uint64_t start = b->sort.since;
    yokipet_board_motion_tick(b,start+BOARD_HOLD_MS-1);
    CHECK(b->sort.phase == SORT_HOLD);
    yokipet_board_motion_tick(b,start+BOARD_HOLD_MS+200);
    CHECK(b->sort.phase == SORT_DRAG && b->sort.inside && b->sort.to == index);
}

static void release_swatch(YokiPetColorBoard *b) {
    SDL_Event e = {0};
    e.type = SDL_EVENT_MOUSE_BUTTON_UP;
    e.button.button = SDL_BUTTON_LEFT;
    e.button.x = b->mx*b->ui.layout_scale;
    e.button.y = b->my*b->ui.layout_scale;
    yokipet_board_input(b,&e);
    yokipet_board_motion_tick(b,b->sort.since+BOARD_DROP_MS+BOARD_TURN_MS);
    CHECK(b->sort.phase == SORT_IDLE && !b->down.action);
}

static void compact_cards(void) {
    YokiPetColorBoard *b = calloc(1,sizeof(*b));
    CHECK(b);
    if (!b) return;
    b->preview = true;
    b->ui.layout_scale = .875f;
    b->tab = BOARD_MIX;
    b->book.active = b->book.count = 1;
    YokiPetSwatches *card = &b->book.cards[1];
    for (int n=1; n<=BOARD_PAGE; ++n) {
        CHECK(yokipet_palette_add(card,(uint32_t)n));
        BoardGrid layout = yokipet_board_grid_layout(b->tab,n);
        CHECK(layout.rows == (n <= 10 ? 1 : 2) && layout.rows*layout.columns >= n);
        if (n>10) CHECK(layout.rows*layout.columns-n <= 1);
        for (int i=0; i<n; ++i) {
            struct nk_rect r = yokipet_board_slot(layout,i);
            CHECK(r.x>=30 && r.x+r.w<=422 && r.y>=562 && r.y+r.h<=612 && r.w>=20 && r.h>=22);
            if (n==1) continue;
            arm(b,BC_COLOR,(i+1)%n);
            b->mx = r.x+r.w*.5f;
            b->my = r.y+r.h*.5f;
            CHECK(yokipet_board_sort_pointer(b,false) && b->sort.to == i);
            yokipet_board_motion_stop(b);
            CHECK(!b->changed);
        }
    }
    free(b);
}

static void rearrange(void) {
    YokiPetColorBoard *b = calloc(1,sizeof(*b));
    CHECK(b);
    if (!b) return;
    b->preview = true;
    b->ui.layout_scale = 1.5f;
    b->tab = BOARD_CARDS;
    b->book.active = b->book.count = 1;
    YokiPetSwatches *card = &b->book.cards[1];
    for (int i=0; i<93; ++i) CHECK(yokipet_palette_add(card,(uint32_t)(i%19)));
    YokiPetSwatches original = *card;
    for (int grid=0; grid<2; ++grid) {
        b->tab = grid ? BOARD_MIX : BOARD_CARDS;
        for (int from=0; from<card->count; ++from) {
            for (int to=0; to<card->count; ++to) {
                *card = original;
                b->page = from / BOARD_PAGE;
                /* Five slots have RGB 0. Vary which occurrence is selected,
                   then track it independently of the editor's cursor. */
                int marked = ((from+to)%5)*19;
                b->choice = (BoardChoice){card,marked};
                b->editing = !grid && from % 2 == 0;
                b->selected = b->editing ? from : -1;
                arm(b,BC_COLOR,from);
                yokipet_board_sort_scroll(b,to/BOARD_PAGE-b->page);
                struct nk_rect dst = yokipet_board_slot(yokipet_board_grid_layout(b->tab,card->count),to%BOARD_PAGE);
                b->mx = dst.x+dst.w*.5f;
                b->my = dst.y+dst.h*.5f;
                CHECK(yokipet_board_sort_pointer(b,false));
                CHECK(!memcmp(card,&original,sizeof(original)));
                release_swatch(b);
                YokiPetSwatches expected = original;
                CHECK(yokipet_palette_move(&expected,from,to));
                CHECK(!memcmp(&expected,card,sizeof(expected)));
                int position = marked - (from < marked);
                position = marked == from ? to : position + (to <= position);
                CHECK(yokipet_board_foreground_slot(b,card) == position);
                CHECK(b->page == to/BOARD_PAGE && b->selected == (b->editing ? to : -1));
            }
        }
    }
    CHECK(!b->book.foreground && !b->book.recent.count && b->changed);
    /* Hovering at the edge changes pages without a mouse-move callback. */
    *card = original;
    b->changed = false;
    b->page = 0;
    b->tab = BOARD_MIX;
    b->editing = false;
    arm(b,BC_COLOR,0);
    b->mx = 424;
    CHECK(yokipet_board_sort_pointer(b,false));
    uint64_t edge = b->sort.edge_since;
    yokipet_board_motion_tick(b,edge+BOARD_EDGE_MS-1);
    CHECK(b->page == 0);
    yokipet_board_motion_tick(b,edge+BOARD_EDGE_MS);
    CHECK(b->page == 1);
    SDL_Event e = {0};
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.key = SDLK_ESCAPE;
    yokipet_board_input(b,&e);
    CHECK(!b->down.action && !b->page && !b->changed && !b->turn.kind);
    /* The lower padding belongs to the last visible row. */
    arm(b,BC_COLOR,9);
    b->mx = 421;
    BoardGrid compact = yokipet_board_grid_layout(b->tab,card->count);
    b->my = compact.top + compact.height + 6;
    CHECK(yokipet_board_sort_pointer(b,false));
    CHECK(b->sort.inside && b->sort.to == 29);
    e.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    e.button.button = SDL_BUTTON_RIGHT;
    yokipet_board_input(b,&e);
    CHECK(!b->down.action && !b->sort.phase && !b->changed);

    /* Holding without moving at the last pixel isn't an instruction to
       scroll. Wheels still work there, and an immediate release is safe. */
    arm(b,BC_COLOR,9);
    b->mx = b->sort.hold_x = 421;
    b->sort.moved = false;
    yokipet_board_motion_tick(b,b->sort.last+2*BOARD_EDGE_MS);
    CHECK(!b->page && !b->sort.edge && b->sort.to==9);
    yokipet_board_sort_scroll(b,1);
    uint64_t turn = b->turn.since;
    CHECK(yokipet_board_sort_pointer(b,true));
    b->down.action = BC_NONE;
    if (yokipet_ui_motion_enabled()) {
        yokipet_board_motion_tick(b,turn+BOARD_TURN_MS-1);
        CHECK(b->sort.phase==SORT_DROP && b->turn.kind==BC_PAGE);
    }
    yokipet_board_motion_tick(b,b->sort.since+BOARD_TURN_MS+BOARD_DROP_MS);
    CHECK(b->sort.phase==SORT_IDLE && b->page == 1 && card->colors[44]==original.colors[9]);
    *card = original;
    b->changed = false;
    b->page = 0;
    arm(b,BC_COLOR,2);
    b->mx = 258;
    e.type = SDL_EVENT_WINDOW_FOCUS_LOST;
    yokipet_board_input(b,&e);
    CHECK(!b->down.action && !b->sort.phase && !b->changed);
    arm(b,BC_COLOR,4);
    b->my = 0;
    release_swatch(b);
    CHECK(!b->changed && !memcmp(card,&original,sizeof(original)));
    if (yokipet_ui_motion_enabled()) {
        /* Reversing at any fraction of a turn preserves the on-screen
           position, including when cycling from the last card to favorites. */
        yokipet_board_turn(b,BC_PAGE,1,1);
        yokipet_board_motion_tick(b,b->turn.since+72);
        float pos = b->page + b->turn.offset;
        CHECK(pos > 0 && pos < 1);
        yokipet_board_turn(b,BC_PAGE,0,-1);
        CHECK(fabsf(b->turn.offset - pos) < .001f);
        yokipet_board_turn(b,BC_CARD,0,1);
        yokipet_board_motion_tick(b,b->turn.since+72);
        float offset = b->turn.offset;
        yokipet_board_turn(b,BC_CARD,1,-1);
        CHECK(b->turn.circular && fabsf(b->turn.offset-offset-1) < .001f);
        yokipet_board_turn(b,BC_VARIANT,2,0);
        yokipet_board_motion_tick(b,b->turn.since+72);
        offset = b->turn.offset;
        yokipet_board_turn(b,BC_VARIANT,0,0);
        CHECK(fabsf(b->turn.offset-offset-1) < .001f);
        yokipet_board_motion_stop(b);
    }
    b->book.active = 0;
    b->book.cards[0] = (YokiPetSwatches){.count=3,.colors={1,2,3}};
    arm(b,BC_COLOR,2);
    b->mx = 31;
    release_swatch(b);
    CHECK(b->book.cards[0].colors[0] == 3 && b->changed);
    b->tab = BOARD_IMAGE;
    b->changed = false;
    for (int n=2; n<=30; ++n) {
        b->variants[0] = original;
        b->variants[0].count = n;
        arm(b,BC_SWATCH,n-1);
        b->mx = 41;
        b->my = 523;
        release_swatch(b);
        CHECK(b->variants[0].colors[0] == original.colors[n-1] && !b->changed);
    }
    free(b);
}

int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1],"--preview")) return test_palette_visual();
    compact_cards();
    rearrange();
    colors();
    variations();
    extract();
    selections();
    storage();
    restart();
    return yokipet_test_failures ? 1 : 0;
}
