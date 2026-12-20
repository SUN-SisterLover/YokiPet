#include "test.h"
#include "color_board_internal.h"
#include "ui_catime.h"
#include "radial_menu.h"
#include "floating_views.h"
#ifdef _WIN32
#include <windows.h>
#include "../src/platform/windows_color_sync.h"
#endif
#include <SDL3/SDL_opengl.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* No native input, clipboard, screen capture or visible window is involved. */
static char clipboard[64];
static bool SDLCALL copy_color(const char *text) {
    SDL_strlcpy(clipboard,text,sizeof(clipboard));
    return true;
}

static uint32_t frame_pixel(const SDL_Surface *image, float x, float y) {
    int px = SDL_clamp((int)(x*image->w/BOARD_WIDTH),0,image->w-1);
    int py = SDL_clamp((int)(y*image->h/BOARD_HEIGHT),0,image->h-1);
    const unsigned char *p = (const unsigned char *)image->pixels + py*image->pitch+px*4;
    return (uint32_t)p[0]<<16 | (uint32_t)p[1]<<8 | p[2];
}

static void draw_frame(YokiPetColorBoard *b, const char *file) {
    CHECK(SDL_GetWindowFlags(b->window) & SDL_WINDOW_HIDDEN);
    CHECK(SDL_GetWindowFlags(b->window) & SDL_WINDOW_NOT_FOCUSABLE);
    CHECK(SDL_GL_MakeCurrent(b->window,b->gl));
    if (file && !b->sort.phase && !b->turn.kind && !b->down.action) {
        b->mx = b->my = -1;
        b->toast_until = b->copied_until = 0;
    }
    yokipet_board_draw(b);
    if (!yokipet_ui_frame_valid(&b->ui))
        fprintf(stderr,"Invalid frame. convert %u, GL %u, glyphs %d, vertices %u\n",
            (unsigned)b->ui.last_convert_result,(unsigned)b->ui.last_gl_error,
            (int)b->ui.font_probe_loaded,(unsigned)b->ui.last_vertex_bytes);
    CHECK(yokipet_ui_frame_valid(&b->ui));
    CHECK(b->region_count && b->region_count < (int)SDL_arraysize(b->regions));
    if (!file) return;
    int w,h;
    CHECK(SDL_GetWindowSizeInPixels(b->window,&w,&h));
    SDL_Surface *out = SDL_CreateSurface(w,h,SDL_PIXELFORMAT_RGBA32);
    CHECK(out);
    if (!out) return;
    glReadPixels(0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,out->pixels);
    CHECK(glGetError() == GL_NO_ERROR);
    CHECK(SDL_FlipSurface(out,SDL_FLIP_VERTICAL));
    if (yokipet_board_sampling_color(b)) {
        uint32_t sample = 0;
        CHECK(yokipet_board_hover(b,&sample));
        struct nk_rect lens = yokipet_board_lens_bounds(b);
        CHECK(lens.y>190 && lens.y+lens.h<BOARD_HEIGHT && lens.x>0 && lens.x+lens.w<BOARD_WIDTH);
        CHECK(b->mx<lens.x-12 || b->mx>lens.x+lens.w+12);
        CHECK(frame_pixel(out,52,90)==sample);
        CHECK(frame_pixel(out,82,116)==b->book.background);
        CHECK(frame_pixel(out,lens.x+87,lens.y+47)==sample);
        CHECK(frame_pixel(out,lens.x+29,lens.y+107)==sample);
        if (b->down.action==BC_TONE_FIELD || b->down.action==BC_LIGHT) {
            CHECK(lens.y>319 && lens.y+lens.h<464);
            CHECK(frame_pixel(out,324,301)==b->mixer.tone.anchor.source);
            CHECK(frame_pixel(out,392,301)==sample);
        }
    }
    for (int i = 0; i < b->region_count; ++i) {
        BoardRegion r = b->regions[i];
        CHECK(r.rect.x >= 0 && r.rect.y >= 0 && r.rect.x+r.rect.w <= BOARD_WIDTH &&
            r.rect.y+r.rect.h <= BOARD_HEIGHT);
        if (b->sort.phase || b->turn.kind) continue;
        if (r.action != BC_COLOR && r.action != BC_SWATCH && r.action != BC_RECENT) continue;
        const YokiPetSwatches *card = r.action == BC_COLOR ? &b->book.cards[b->book.active] :
            r.action == BC_RECENT ? &b->book.recent : &b->variants[b->variant];
        if (card->colors[r.index] == b->book.foreground || (b->editing && r.index == b->selected)) continue;
        int x = (int)((r.rect.x + r.rect.w*.5f) * w / BOARD_WIDTH);
        int y = (int)((r.rect.y + r.rect.h*.5f) * h / BOARD_HEIGHT);
        const unsigned char *pixel = (unsigned char *)out->pixels + y*out->pitch+x*4;
        uint32_t rgb = ((uint32_t)pixel[0]<<16) | ((uint32_t)pixel[1]<<8) | pixel[2];
        CHECK(rgb == card->colors[r.index]);
    }
    CHECK(SDL_SaveBMP(out,file));
    SDL_DestroySurface(out);
}

static void frame(YokiPetColorBoard *b, const char *file) {
    /* Normal input fixtures exercise the settled layout. Motion tests below
       advance the same clock explicitly and also sample intermediate frames. */
    if (b->turn.kind) yokipet_board_motion_tick(b,b->turn.since+BOARD_TURN_MS);
    draw_frame(b,file);
}

static struct nk_rect region(YokiPetColorBoard *b, BoardAction action, int index) {
    for (int i = 0; i < b->region_count; ++i)
        if (b->regions[i].action == action && b->regions[i].index == index) return b->regions[i].rect;
    fprintf(stderr,"Missing action %d index %d, tab %d\n",(int)action,index,(int)b->tab);
    CHECK(false);
    return nk_rect(0,0,1,1);
}

static void pointer(YokiPetColorBoard *b, Uint32 type, float x, float y) {
    SDL_Event event = {0};
    event.type = type;
    if (type == SDL_EVENT_MOUSE_MOTION) {
        event.motion.windowID = SDL_GetWindowID(b->window);
        event.motion.x = x * b->ui.layout_scale;
        event.motion.y = y * b->ui.layout_scale;
    } else {
        event.button.windowID = SDL_GetWindowID(b->window);
        event.button.button = SDL_BUTTON_LEFT;
        event.button.x = x * b->ui.layout_scale;
        event.button.y = y * b->ui.layout_scale;
    }
    CHECK(yokipet_color_board_event(b->app,&event));
}

static void tap(YokiPetColorBoard *b, float x, float y) {
    pointer(b,SDL_EVENT_MOUSE_BUTTON_DOWN,x,y);
    pointer(b,SDL_EVENT_MOUSE_BUTTON_UP,x,y);
}

static void press(YokiPetColorBoard *b, BoardAction action, int index) {
    struct nk_rect r = region(b,action,index);
    tap(b,r.x+r.w*.5f,r.y+r.h*.5f);
    frame(b,NULL);
}

static void enter(YokiPetColorBoard *b, const char *text) {
    SDL_Event e = {0};
    e.type = SDL_EVENT_TEXT_INPUT;
    e.text.text = text;
    yokipet_board_input(b,&e);
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.key = SDLK_RETURN;
    e.key.mod = 0;
    yokipet_board_input(b,&e);
    frame(b,NULL);
}

static void visible_labels(YokiPetColorBoard *b) {
    const char *keys[] = {"title","mix","cards","pad","image","copy","screen","saveCard","badImage","snip","snipFailed",
        "sync","syncTitle","syncOff","syncAuto","syncWaiting","syncConnecting","syncReady",
        "syncTransparent","syncBusy","syncUnpaired","syncRejected","syncLost","syncFailed",
        "syncPair","syncRePair","syncInvalid",
        "wheel","tones","harmonies","focused","fullGamut","original","current","lightness","rebase",
        "analogous","complement","split","triad","rectangle","badRGB"};
    const struct nk_user_font *faces[] = {b->ui.caption_font,b->ui.label_font,b->ui.heading_font};
    for (size_t i=0; i<SDL_arraysize(keys); ++i) {
        const char *text = yokipet_board_word(b,keys[i]);
        while (*text) {
            nk_rune cp;
            int bytes = nk_utf_decode(text,&cp,(int)strlen(text));
            CHECK(bytes > 0);
            if (!bytes) return;
            text += bytes;
            if (cp <= ' ') continue;
            for (size_t j=0; j<SDL_arraysize(faces); ++j) {
                const struct nk_font_glyph *g = nk_font_find_glyph(faces[j]->userdata.ptr,cp);
                CHECK(g && g->codepoint == cp && g->x1 > g->x0 && g->y1 > g->y0 && g->xadvance > 0);
            }
        }
    }
}

#ifdef _WIN32
static volatile LONG remote_fg, remote_bg, sent;

static void simulated_apps(YokiPetPaintApps *apps, bool refresh) {
    (void)refresh;
    *apps = (YokiPetPaintApps){.ps=1,.front=COLOR_PS,.active=true};
}

static bool simulated_colors(const YokiPetColorPair *write, bool both, YokiPetColorPair *result) {
    if (write) {
        InterlockedExchange(&remote_fg,(LONG)write->foreground);
        if (both) InterlockedExchange(&remote_bg,(LONG)write->background);
        InterlockedIncrement(&sent);
    }
    *result = (YokiPetColorPair){.foreground=(uint32_t)remote_fg,.background=(uint32_t)remote_bg,
        .has_background=true,.hsb=yokipet_palette_hsb((uint32_t)remote_fg,0)};
    return true;
}

static bool received(YokiPetColorBoard *b, uint32_t color) {
    uint64_t end = SDL_GetTicks()+2000;
    while (SDL_GetTicks() < end) {
        yokipet_color_board_update(b->app);
        if (b->link.status == LINK_READY && b->link.pair.foreground == color &&
            b->book.foreground == color) return true;
        SDL_Delay(5);
    }
    return false;
}

static void sync_controls(YokiPetColorBoard *b) {
    remote_fg = 0x91ccee;
    remote_bg = 0x110088;
    b->sync = yokipet_sync_create_with((YokiPetPaintIO){simulated_apps,simulated_colors});
    CHECK(b->sync);
    if (!b->sync) return;
    char before[64];
    SDL_strlcpy(before,clipboard,sizeof(before));
    YokiPetSwatches recent = b->book.recent;
    press(b,BC_SYNC,0);
    press(b,BC_LINK,COLOR_PS);
    CHECK(received(b,0x91ccee) && b->book.background == 0x110088);
    press(b,BC_CANCEL,0);
    CHECK(!sent && !strcmp(clipboard,before) && !memcmp(&b->book.recent,&recent,sizeof(recent)));
    /* An external change during a local gesture must not move the thumb
       or send a stream of intermediate colors. */
    struct nk_rect slider = region(b,BC_SLIDER,2);
    pointer(b,SDL_EVENT_MOUSE_BUTTON_DOWN,slider.x+30,slider.y+8);
    InterlockedExchange(&remote_fg,0x331122);
    for (int i = 0; i < 40; ++i)
        pointer(b,SDL_EVENT_MOUSE_MOTION,slider.x+5+i,slider.y+8);
    uint32_t drag = b->wheel_trial.rgb;
    SDL_Delay(300);
    yokipet_color_board_update(b->app);
    CHECK(!sent && b->book.foreground == 0x91ccee && b->wheel_trial.rgb == drag);
    pointer(b,SDL_EVENT_MOUSE_BUTTON_UP,slider.x+44,slider.y+8);
    CHECK(received(b,drag) && sent == 1 && remote_bg == 0x110088);
    press(b,BC_SWAP,0);
    CHECK(received(b,0x110088) && sent == 2 && (uint32_t)remote_bg == drag);
    press(b,BC_HEX,0);
    enter(b,"#ABCDEF");
    CHECK(received(b,0xabcdef) && sent == 3);
    press(b,BC_COLOR,0);
    CHECK(received(b,b->book.cards[b->book.active].colors[0]) && sent == 4);
    SDL_strlcpy(before,clipboard,sizeof(before));
    recent = b->book.recent;
    InterlockedExchange(&remote_fg,0xa1b2c3);
    CHECK(received(b,0xa1b2c3) && sent == 4 && !strcmp(before,clipboard) &&
        !memcmp(&b->book.recent,&recent,sizeof(recent)));
    press(b,BC_SAMPLE,0);
    yokipet_color_board_update(b->app);
    CHECK(!b->sampling && sent == 4 && b->book.foreground == 0xa1b2c3);
    press(b,BC_SAMPLE,0);
    yokipet_color_board_picked(b->app,"209AE1");
    CHECK(received(b,0x209ae1) && sent == 5);
    CHECK(!strcmp(before,clipboard));
    frame(b,NULL);
    press(b,BC_MIX_MODE,MIX_TONE);
    CHECK(b->mixer.tone.anchor.source==0x209ae1);
    InterlockedExchange(&remote_fg,0x988090);
    CHECK(received(b,0x988090));
    frame(b,NULL);
    CHECK(b->mixer.tone.anchor.source==0x988090 && sent==5);
    struct nk_rect map = region(b,BC_TONE_FIELD,0);
    float x = map.x+map.w*.5f, y = map.y+map.h*.5f;
    pointer(b,SDL_EVENT_MOUSE_BUTTON_DOWN,x,y);
    for (int i = 1; i < 40; ++i)
        pointer(b,SDL_EVENT_MOUSE_MOTION,x+i,y-12);
    frame(b,NULL);
    CHECK(sent==5 && !strcmp(before,clipboard) && b->book.foreground==0x988090);
    uint32_t picked = yokipet_lab_rgb(b->mixer.preview);
    pointer(b,SDL_EVENT_MOUSE_BUTTON_UP,x+39,y-12);
    CHECK(received(b,picked) && sent==6 && b->mixer.tone.anchor.source==0x988090);
    press(b,BC_REBASE,0);
    CHECK(sent==6 && b->mixer.tone.anchor.source==picked);
    press(b,BC_COLOR_UNDO,0);
    CHECK(received(b,0x988090));
    CHECK(sent==7 && !strcmp(clipboard,"988090"));
    CHECK(b->mixer.tone.anchor.source==0x988090 && (uint32_t)remote_bg==drag);
    press(b,BC_MIX_MODE,MIX_WHEEL);
    press(b,BC_SYNC,0);
    press(b,BC_LINK,COLOR_OFF);
    press(b,BC_CANCEL,0);
    yokipet_board_use(b,0xffffff,false);
    CHECK(remote_fg == 0x988090 && sent == 7 && !b->link.mode);
    yokipet_sync_destroy(b->sync);
    b->sync = NULL;
}

static void sync_dialog(YokiPetColorBoard *b) {
    int count = b->book.count;
    uint32_t color = b->book.foreground;
    frame(b,NULL);
    CHECK(b->link.mode == COLOR_OFF && !b->sync);
    press(b,BC_SYNC,0);
    CHECK(b->modal == BC_SYNC && b->region_count == 5);
    press(b,BC_LINK,COLOR_AUTO);
    CHECK(!b->sync && b->link.mode == COLOR_AUTO && b->region_count == 6);
    b->link.target = COLOR_PS;
    b->link.status = LINK_READY;
    frame(b,"sync.bmp");
    press(b,BC_LINK,COLOR_CSP);
    b->link.status = LINK_NEEDS_QR;
    frame(b,"sync-csp.bmp");
    press(b,BC_QR,0);
    CHECK(b->sampling && !b->snip && b->modal == BC_SYNC);
    yokipet_board_finish_sampling(b,NULL,false);
    CHECK(!b->sampling && !b->job && b->visible && b->modal == BC_SYNC);
    frame(b,NULL);
    press(b,BC_QR,0);
    SDL_Surface *fake = SDL_CreateSurface(60,60,SDL_PIXELFORMAT_RGBA32);
    CHECK(fake);
    yokipet_board_finish_sampling(b,fake,false);
    CHECK(b->toast_until && !b->job && !b->image.pixels && !b->sync && !clipboard[0]);
    b->link.status = LINK_READY;
    b->link.paired = true;
    press(b,BC_CANCEL,0);
    CHECK(b->modal == BC_NONE && b->link.mode == COLOR_CSP);
    frame(b,"sync-active.bmp");
    press(b,BC_SYNC,0);
    press(b,BC_LINK,COLOR_PS);
    CHECK(b->link.mode == COLOR_PS);
    enter(b,"");
    CHECK(!b->modal && b->book.count == count && b->book.foreground == color);
    press(b,BC_SYNC,0);
    press(b,BC_LINK,COLOR_OFF);
    press(b,BC_CANCEL,0);
    CHECK(!b->link.mode && !b->sync);
}
#endif

static void palette_undo_and_lens(YokiPetColorBoard *b) {
    YokiPetPaletteBook old = b->book;
    YokiPetHSB hsb = b->hsb;
    b->color_depth = 0;
    frame(b,NULL);
    for (int i=0; i<b->region_count; ++i) CHECK(b->regions[i].action!=BC_COLOR_UNDO);

    /* Use the same neutral base as the compact reminder/palette example. */
    press(b,BC_HEX,0);
    enter(b,"E3E2EA");
    press(b,BC_MIX_MODE,MIX_TONE);
    BoardMixer *m = &b->mixer;
    const uint32_t base = b->book.foreground;
    int depth = b->color_depth;
    uint32_t nearby[YOKIPET_NEAR_COLORS];
    memcpy(nearby,m->nearby,sizeof(nearby));
    struct nk_rect area = region(b,BC_TONE_FIELD,0);
    float x = area.x+area.w*.31f, y = area.y+area.h*.29f;
    pointer(b,SDL_EVENT_MOUSE_BUTTON_DOWN,x,y);
    CHECK(b->down.action==BC_TONE_FIELD);
    for (int i=1; i<=15; ++i) pointer(b,SDL_EVENT_MOUSE_MOTION,x-i,y-2);
    uint32_t sample = 0;
    CHECK(yokipet_board_hover(b,&sample) && sample!=base);
    CHECK(b->book.foreground==base && depth==b->color_depth);
    frame(b,"lens-tone.bmp");
    pointer(b,SDL_EVENT_MOUSE_BUTTON_UP,x-15,y-2);
    frame(b,"tone-held-base.bmp");
    CHECK(b->book.foreground==sample && m->tone.anchor.source==base && b->color_depth==depth+1);
    press(b,BC_MIX_MODE,MIX_WHEEL);
    press(b,BC_MIX_MODE,MIX_HARMONY);
    CHECK(m->harmony.source==sample);
    press(b,BC_MIX_MODE,MIX_TONE);
    press(b,BC_TAB,BOARD_PAD);
    press(b,BC_TAB,BOARD_MIX);
    press(b,BC_RANGE,1);
    press(b,BC_RANGE,0);
    CHECK(m->tone.anchor.source==base && b->book.foreground==sample);
    CHECK(!memcmp(nearby,m->nearby,sizeof(nearby)) && b->color_depth==depth+1);
    press(b,BC_REBASE,0);
    CHECK(m->tone.anchor.source==sample && b->book.foreground==sample);
    CHECK(memcmp(nearby,m->nearby,sizeof(nearby)) && b->color_depth==depth+1);
    frame(b,"tone-refresh.bmp");
    press(b,BC_COLOR_UNDO,0);
    CHECK(b->book.foreground==base && b->color_depth==depth && !strcmp(clipboard,"E3E2EA"));
    CHECK(m->tone.anchor.source==base && !memcmp(nearby,m->nearby,sizeof(nearby)));
    press(b,BC_NEAR,4);
    uint32_t trial = b->book.foreground;
    press(b,BC_MIX_MODE,MIX_WHEEL);
    press(b,BC_MIX_MODE,MIX_TONE);
    CHECK(m->tone.anchor.source==base && m->tone.anchor.picked==4 && b->book.foreground==trial);
    press(b,BC_COLOR,10);
    CHECK(m->tone.anchor.source==b->book.foreground && m->tone.anchor.source!=base);
    press(b,BC_COLOR_UNDO,0);
    CHECK(m->tone.anchor.source==base && m->tone.anchor.picked==4 && b->book.foreground==trial);
    press(b,BC_ORIGINAL,0);
    CHECK(b->book.foreground==base);

    /* Picking in Harmony is an explicit external choice, switching tabs is not. */
    press(b,BC_MIX_MODE,MIX_HARMONY);
    press(b,BC_HARMONY,3);
    uint32_t chosen = b->book.foreground;
    press(b,BC_MIX_MODE,MIX_TONE);
    CHECK(m->tone.anchor.source==chosen);
    press(b,BC_COLOR_UNDO,0);
    CHECK(m->tone.anchor.source==base && b->book.foreground==base);
    uint32_t background = b->book.background;
    press(b,BC_SWAP,0);
    CHECK(b->book.foreground==background && b->book.background==base);
    press(b,BC_COLOR_UNDO,0);
    CHECK(b->book.background==background && b->book.foreground==base);

    press(b,BC_MIX_MODE,MIX_WHEEL);
    press(b,BC_HEX,0);
    enter(b,"B377C4");
    depth = b->color_depth;
    uint32_t start = b->book.foreground;
    struct nk_rect wheel = region(b,BC_WHEEL,0);
    float cx = wheel.x+wheel.w*.5f, cy = wheel.y+wheel.h*.5f;
    pointer(b,SDL_EVENT_MOUSE_BUTTON_DOWN,cx,cy);
    for (int i=0; i<25; ++i) pointer(b,SDL_EVENT_MOUSE_MOTION,cx+i,cy+6);
    CHECK(b->down.action==BC_TRIANGLE && yokipet_board_hover(b,&sample));
    CHECK(b->book.foreground==start && sample!=start && b->color_depth==depth);
    frame(b,"lens-wheel.bmp");
    pointer(b,SDL_EVENT_MOUSE_BUTTON_UP,cx+24,cy+6);
    frame(b,NULL);
    CHECK(b->book.foreground==sample && b->color_depth==depth+1);
    press(b,BC_COLOR_UNDO,0);
    CHECK(b->book.foreground==start && b->color_depth==depth && !strcmp(clipboard,"B377C4"));
    pointer(b,SDL_EVENT_MOUSE_BUTTON_DOWN,cx,cy-wheel.h*.45f);
    frame(b,"lens-ring.bmp");
    CHECK(yokipet_board_hover(b,&sample) && sample!=start);
    SDL_Event e = {0};
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.key = SDLK_ESCAPE;
    yokipet_board_input(b,&e);
    pointer(b,SDL_EVENT_MOUSE_BUTTON_UP,cx,cy-wheel.h*.45f);
    CHECK(!b->down.action && b->book.foreground==start && b->color_depth==depth);
    struct nk_rect slider = region(b,BC_SLIDER,1);
    pointer(b,SDL_EVENT_MOUSE_BUTTON_DOWN,slider.x+11,slider.y+9);
    frame(b,"lens-slider.bmp");
    CHECK(yokipet_board_hover(b,&sample) && sample!=start);
    e.type = SDL_EVENT_WINDOW_FOCUS_LOST;
    yokipet_board_input(b,&e);
    CHECK(!b->down.action && b->book.foreground==start && b->color_depth==depth);

    /* Roll over at capacity, suppress duplicate picks and stop at the oldest
       retained color without turning undo into another selection. */
    for (unsigned i=1; i<=BOARD_COLOR_UNDO+4; ++i) {
        yokipet_board_use(b,i,false);
        yokipet_board_use(b,i,false);
    }
    CHECK(b->color_depth==BOARD_COLOR_UNDO);
    for (unsigned i=BOARD_COLOR_UNDO+4; i>4; --i) {
        yokipet_board_undo_color(b);
        CHECK(b->book.foreground==i-1);
    }
    yokipet_board_undo_color(b);
    CHECK(b->color_depth==0 && b->book.foreground==4);
    b->book = old;
    b->hsb = hsb;
    b->color_depth = 0;
    m->tone.anchor.ready = m->harmony.ready = false;
    b->choice = (BoardChoice){0};
    clipboard[0] = 0;
    frame(b,NULL);
}

static void mixer_variations(YokiPetColorBoard *b) {
    YokiPetPaletteBook old = b->book;
    YokiPetHSB old_hsb = b->hsb;
    const uint32_t six[] = {0xffffff,0x583958,0xbc85d7,0x95d32f,0xa577a7,0x201434};
    char name[YOKIPET_PALETTE_NAME];
    SDL_snprintf(name,sizeof(name),"%s 3",yokipet_board_word(b,"imageCard"));
    CHECK(yokipet_palette_create(&b->book,name,six,6));
    frame(b,NULL);
    press(b,BC_CHANNELS,1);
    CHECK(b->mixer.rgb && yokipet_board_channel(b,3) == (int)(old.foreground>>16));
    CHECK(yokipet_board_channel(b,4) == (int)((old.foreground>>8)&255));
    CHECK(yokipet_board_channel(b,5) == (int)(old.foreground&255));
    press(b,BC_HSB,3);
    enter(b,"256");
    CHECK(b->field == BC_HSB && b->book.foreground == old.foreground);
    press(b,BC_HSB,3);
    enter(b,"017");
    CHECK(b->book.foreground == ((old.foreground&65535)|0x110000));
    press(b,BC_SLIDER,4);
    CHECK((b->book.foreground>>8 & 255) == 128);
    press(b,BC_HSB,5);
    enter(b,"241");
    CHECK(b->book.foreground == 0x1180f1);
    CHECK(yokipet_palette_rgb(b->hsb)==0x1180f1);
    frame(b,"rgb.bmp");
    press(b,BC_CHANNELS,0);
    press(b,BC_COLOR,0);
    CHECK(b->book.foreground == 0xffffff);
    frame(b,"short-card.bmp");

    press(b,BC_MIX_MODE,MIX_TONE);
    BoardMixer *m = &b->mixer;
    CHECK(b->book.foreground == 0xffffff && m->tone.anchor.source == 0xffffff && m->texture);
    CHECK(m->nearby[0] != m->nearby[5]);
    frame(b,"tints-white.bmp");
    press(b,BC_NEAR,0);
    CHECK(b->book.foreground == m->nearby[0] && b->book.foreground != 0xffffff);
    press(b,BC_ORIGINAL,0);
    CHECK(b->book.foreground == 0xffffff && !strcmp(clipboard,"FFFFFF"));
    press(b,BC_COLOR,2);
    CHECK(m->tone.anchor.source == six[2] && b->book.foreground == six[2]);
    frame(b,"tints.bmp");

    struct nk_rect map = region(b,BC_TONE_FIELD,0);
    tap(b,map.x+1,map.y+1);
    CHECK(b->book.foreground == six[2] && !strcmp(clipboard,"BC85D7"));
    float x = map.x+map.w*.5f, y = map.y+map.h*.5f;
    uint32_t preview = 0;
    pointer(b,SDL_EVENT_MOUSE_BUTTON_DOWN,x,y);
    CHECK(b->down.action == BC_TONE_FIELD);
    pointer(b,SDL_EVENT_MOUSE_MOTION,x-34,y-15);
    CHECK(yokipet_board_hover(b,&preview) && preview != six[2]);
    CHECK(!strcmp(clipboard,"BC85D7") && b->book.foreground == six[2]);
    SDL_Event cancel = {0};
    cancel.type = SDL_EVENT_KEY_DOWN;
    cancel.key.key = SDLK_ESCAPE;
    yokipet_board_input(b,&cancel);
    pointer(b,SDL_EVENT_MOUSE_BUTTON_UP,x-34,y-15);
    CHECK(!b->down.action && !strcmp(clipboard,"BC85D7") && b->book.foreground == six[2]);
    pointer(b,SDL_EVENT_MOUSE_BUTTON_DOWN,x,y);
    pointer(b,SDL_EVENT_MOUSE_MOTION,x-34,y-15);
    pointer(b,SDL_EVENT_MOUSE_BUTTON_UP,x-34,y-15);
    char code[10];
    SDL_snprintf(code,sizeof(code),"%06X",(unsigned)preview);
    CHECK(m->tone.anchor.source==six[2] && b->book.foreground==preview && !strcmp(clipboard,code));
    CHECK(fabsf(yokipet_lab(preview).l-m->tone.base.l)<.003f);
    frame(b,NULL);
    press(b,BC_RANGE,1);
    CHECK(m->full && !m->field.focused && m->tone.anchor.source == six[2] && b->book.foreground==preview);
    frame(b,"tints-full.bmp");
    struct nk_rect r = region(b,BC_LIGHT,0);
    pointer(b,SDL_EVENT_MOUSE_BUTTON_DOWN,r.x+1,r.y+12);
    pointer(b,SDL_EVENT_MOUSE_MOTION,r.x+r.w*.62f,r.y+12);
    frame(b,"lens-light.bmp");
    CHECK(fabsf(m->field.center.l-.62f)<.001f && b->book.foreground==preview);
    cancel.type = SDL_EVENT_WINDOW_FOCUS_LOST;
    yokipet_board_input(b,&cancel);
    frame(b,NULL);
    CHECK(!b->down.action && b->book.foreground==preview && m->field.center.l==m->tone.point.l);
    tap(b,r.x+r.w*.62f,r.y+10);
    frame(b,NULL);
    CHECK(fabsf(m->tone.point.l-.62f)<.001f && fabsf(yokipet_lab(b->book.foreground).l-.62f)<.003f);
    SDL_Event scroll = {0};
    scroll.type = SDL_EVENT_MOUSE_WHEEL;
    scroll.wheel.y = 1;
    yokipet_board_input(b,&scroll);
    frame(b,NULL);
    CHECK(fabsf(m->tone.point.l-.63f)<.001f && m->tone.anchor.source == six[2]);
    press(b,BC_RANGE,0);
    CHECK(!m->full && m->tone.anchor.source==six[2] && m->field.focused);
    uint32_t restored = b->book.foreground;
    press(b,BC_LIGHT_VALUE,0);
    enter(b,"101");
    CHECK(b->field==BC_LIGHT_VALUE && b->book.foreground==restored);
    press(b,BC_LIGHT_VALUE,0);
    enter(b,"100");
    CHECK(m->full && b->book.foreground==0xffffff);
    press(b,BC_RANGE,0);
    CHECK(!m->full && b->book.foreground==0xffffff && m->tone.anchor.source==six[2]);
    CHECK(yokipet_board_focused_point(m).l==m->tone.base.l && m->rendered_l==m->tone.base.l);
    press(b,BC_MIX_MODE,MIX_WHEEL);
    yokipet_board_change_channel(b,2,101);
    press(b,BC_MIX_MODE,MIX_TONE);
    CHECK(m->tone.anchor.source==six[2] && b->book.foreground==0xffffff);
    press(b,BC_RANGE,1);
    CHECK(yokipet_board_focused_point(m).l==1.f && b->book.foreground==0xffffff);
    press(b,BC_LIGHT_VALUE,0);
    enter(b,"0");
    CHECK(b->book.foreground==0);
    press(b,BC_LIGHT_VALUE,0);
    enter(b,"63");
    CHECK(b->book.foreground==restored && m->tone.anchor.source==six[2]);
    press(b,BC_RANGE,0);
    press(b,BC_ORIGINAL,0);
    CHECK(b->book.foreground==six[2] && m->tone.base.l==m->tone.point.l);
    uint32_t near_color = m->nearby[3];
    press(b,BC_NEAR,3);
    CHECK(m->tone.anchor.picked == 3 && b->book.foreground==near_color && m->nearby[3]==near_color);
    pointer(b,SDL_EVENT_MOUSE_BUTTON_DOWN,r.x+5,r.y+12);
    frame(b,NULL);
    cancel.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    cancel.button.button = SDL_BUTTON_RIGHT;
    yokipet_board_input(b,&cancel);
    pointer(b,SDL_EVENT_MOUSE_BUTTON_UP,r.x+5,r.y+12);
    frame(b,NULL);
    CHECK(!b->down.action && m->tone.anchor.picked == 3 && b->book.foreground==near_color && m->nearby[3]==near_color);
    int n = b->book.count;
    press(b,BC_STORE,-1);
    CHECK(b->modal == BC_STORE && b->field == BC_NAME);
    press(b,BC_CANCEL,0);
    CHECK(b->book.count == n && !b->modal);
    press(b,BC_STORE,-1);
    enter(b,"Tones 1");
    YokiPetSwatches *card = &b->book.cards[b->book.active];
    CHECK(b->book.count==n+1 && b->tab==BOARD_CARDS && card->count==7);
    CHECK(card->colors[0] == m->tone.anchor.source && yokipet_palette_find(card,near_color)>=0);
    CHECK(!strcmp(card->name,"Tones 1"));
    press(b,BC_TAB,BOARD_MIX);
    press(b,BC_MIX_MODE,MIX_HARMONY);
    CHECK(m->harmony.source==near_color && m->harmony.picked==-1);
    frame(b,"harmony.bmp");
    uint32_t chosen = m->schemes[2][4];
    press(b,BC_HARMONY,14);
    CHECK(b->book.foreground==chosen && m->harmony.source==near_color && m->harmony.picked==14);
    press(b,BC_STORE,2);
    enter(b,"Harmony 1");
    card=&b->book.cards[b->book.active];
    CHECK(b->book.count==n+2 && b->tab==BOARD_CARDS && card->count==YOKIPET_HARMONY_COLORS);
    CHECK(!memcmp(card->colors,m->schemes[2],sizeof(m->schemes[2])));
    press(b,BC_TAB,BOARD_MIX);
    press(b,BC_REBASE,0);
    CHECK(m->harmony.source == chosen && m->harmony.picked==-1);
    press(b,BC_HEX,0);
    enter(b,"0000FF");
    CHECK(m->harmony.source==0xff && m->schemes[2][2]==0xff);
    press(b,BC_MIX_MODE,MIX_TONE);
    frame(b,"tints-blue.bmp");
    press(b,BC_MIX_MODE,MIX_WHEEL);
    b->book = old;
    b->hsb = old_hsb;
    b->choice = (BoardChoice){0};
    b->list_page = b->book.active / BOARD_LIST_ROWS;
    clipboard[0] = 0;
    frame(b,NULL);
}

static void mix(YokiPetColorBoard *b) {
    frame(b,"mixer.bmp");
    struct nk_rect r = region(b,BC_WHEEL,0);
    tap(b,r.x+r.w*.5f,r.y+9);
    CHECK(fabsf(b->hsb.h-90) < .1f);
    tap(b,r.x+r.w*.5f,r.y+r.h*.5f);
    CHECK(fabsf(b->hsb.s-.5f)<.001f && fabsf(b->hsb.b-.666667f)<.001f);
    press(b,BC_SLIDER,1);
    CHECK(fabsf(b->hsb.s-.5f)<.001f);
    press(b,BC_HSB,0);
    enter(b,"203");
    CHECK(b->hsb.h == 203);
    press(b,BC_HEX,0);
    enter(b,"#03a1fe");
    CHECK(b->book.foreground == 0x03a1fe);
    press(b,BC_COPY,0);
    CHECK(b->copied_until && !strcmp(clipboard,"03A1FE"));
    struct nk_rect hover = region(b,BC_COLOR,10);
    pointer(b,SDL_EVENT_MOUSE_MOTION,hover.x+10,hover.y+10);
    uint32_t rgb = 0;
    CHECK(yokipet_board_hover(b,&rgb) && rgb == 0xF67C99);
    CHECK(b->book.foreground == 0x03a1fe && !strcmp(clipboard,"03A1FE"));
    press(b,BC_FAVORITE,0);
    CHECK(b->book.cards[0].count == 1);
    press(b,BC_SWAP,0);
    CHECK(b->book.background == 0x03a1fe);
    press(b,BC_COLOR,10);
    CHECK(!strcmp(clipboard,"F67C99"));
    press(b,BC_FAVORITE,0);
    press(b,BC_PREVIOUS,0);
    CHECK(b->book.active == 1);
    press(b,BC_COLOR,12);
    CHECK(!strcmp(clipboard,"F5B199"));
    press(b,BC_FAVORITE,0);
    frame(b,"portrait.bmp");
}

static void cards(YokiPetColorBoard *b) {
    press(b,BC_TAB,BOARD_CARDS);
    frame(b,"cards.bmp");
    press(b,BC_CARD,0);
    CHECK(b->book.active == 0);
    press(b,BC_COLOR,0);
    CHECK(!strcmp(clipboard,"03A1FE"));
    press(b,BC_NEW,0);
    frame(b,"new.bmp");
    enter(b,"我的试色 01");
    CHECK(b->book.count == 3 && !strcmp(b->book.cards[3].name,"我的试色 01"));
    press(b,BC_APPEND,0);
    press(b,BC_HEX,0);
    enter(b,"F84");
    press(b,BC_APPEND,0);
    press(b,BC_EDIT,0);
    press(b,BC_COLOR,1);
    CHECK(b->selected == 1);
    press(b,BC_MOVE,-1);
    CHECK(b->book.cards[3].colors[0] == 0xFF8844);
    press(b,BC_COLOR,1);
    press(b,BC_REPLACE,0);
    CHECK(b->book.cards[3].colors[1] == 0xFF8844);
    press(b,BC_REMOVE,0);
    CHECK(b->book.cards[3].count == 1);
    press(b,BC_RENAME,0);
    SDL_Event key = {0};
    key.type = SDL_EVENT_KEY_DOWN;
    key.key.key = SDLK_HOME;
    yokipet_board_input(b,&key);
    key.key.key = SDLK_RIGHT;
    yokipet_board_input(b,&key);
    key.key.key = SDLK_DELETE;
    yokipet_board_input(b,&key);
    enter(b,"Clouds");
    CHECK(!strcmp(b->book.cards[3].name,"我Clouds试色 01"));
    press(b,BC_EDIT,0);
    press(b,BC_DELETE,0);
    press(b,BC_CANCEL,0);
    CHECK(b->book.count == 3);
    press(b,BC_DELETE,0);
    press(b,BC_OK,0);
    CHECK(b->book.count == 2);
    press(b,BC_EDIT,0);
    press(b,BC_COLOR,13);
    frame(b,"editor.bmp");
    press(b,BC_EDIT,0);
    press(b,BC_APPEND,0);
    CHECK(b->page == 1 && b->book.cards[2].count == 31);
    press(b,BC_PAGE,-1);
    CHECK(!b->page);
}

static void drawing(YokiPetColorBoard *b) {
    press(b,BC_TAB,BOARD_PAD);
    struct nk_rect r = region(b,BC_PAPER,0);
    uint32_t colors[] = {0xF8969A,0xF6B876,0xECC66F,0x66C1AF,0x81A2E6,0xA18AD9};
    b->pad.diameter = 34;
    for (int i=0; i<6; ++i) {
        yokipet_board_use(b,colors[i],false);
        for (int j=0; j<=40; ++j) {
            float t = j/40.f;
            float x = r.x+62+i*51.f+17*sinf(t*6.283185f);
            float y = r.y+44+t*133+8*cosf((float)i);
            pointer(b,j == 0 ? SDL_EVENT_MOUSE_BUTTON_DOWN :
                j == 40 ? SDL_EVENT_MOUSE_BUTTON_UP : SDL_EVENT_MOUSE_MOTION,x,y);
        }
    }
    CHECK(b->pad.depth == 6);
    tap(b,r.x+62,r.y+52);
    CHECK(!strcmp(clipboard,"F8969A") && b->pad.depth == 6);
    frame(b,"pad.bmp");
    press(b,BC_PICK,0);
    int before = b->pad.depth;
    pointer(b,SDL_EVENT_MOUSE_BUTTON_DOWN,r.x+62,r.y+52);
    pointer(b,SDL_EVENT_MOUSE_MOTION,r.x+62+3*51,r.y+40);
    uint32_t picked = 0;
    CHECK(yokipet_board_hover(b,&picked) && picked==colors[3]);
    CHECK(!strcmp(clipboard,"F8969A") && b->book.foreground==colors[0]);
    frame(b,"lens-pad.bmp");
    pointer(b,SDL_EVENT_MOUSE_BUTTON_UP,r.x+62+3*51,r.y+40);
    frame(b,NULL);
    CHECK(!strcmp(clipboard,"66C1AF") && b->book.foreground==colors[3] && b->pad.depth==before);
    press(b,BC_COLOR_UNDO,0);
    CHECK(!strcmp(clipboard,"F8969A") && b->book.foreground==colors[0] && b->pad.depth==before);
    press(b,BC_BRUSH,0);
    press(b,BC_CLEAR,0);
    CHECK(b->pad.depth == 7);
    press(b,BC_UNDO,0);
    tap(b,r.x+62,r.y+52);
    CHECK(!strcmp(clipboard,"F8969A") && b->pad.depth == 6);
    press(b,BC_ERASER,0);
    tap(b,r.x+62,r.y+52);
    press(b,BC_PICK,0);
    tap(b,r.x+62,r.y+52);
    CHECK(!strcmp(clipboard,"FFFFFF"));
    press(b,BC_UNDO,0);
    tap(b,r.x+62,r.y+52);
    CHECK(!strcmp(clipboard,"F8969A"));
}

static void wait_image(YokiPetColorBoard *b) {
    Uint64 start = SDL_GetTicks();
    while (b->job && SDL_GetTicks() - start < 10000) {
        yokipet_board_check_image(b);
        if (b->job) SDL_Delay(1);
    }
    CHECK(!b->job);
}

static void picture(YokiPetColorBoard *b) {
    press(b,BC_TAB,BOARD_IMAGE);
    int initial = b->variant;
    for (int step = 1; step <= BOARD_VARIANTS; ++step) {
        int i = (initial + step) % BOARD_VARIANTS;
        press(b,BC_VARIANT,i);
        CHECK(b->variant == i);
        for (int j = 0; j < b->region_count; ++j) {
            CHECK(b->regions[j].action != BC_SWATCH);
            CHECK(b->regions[j].action != BC_SAVE);
        }
        char file[32];
        SDL_snprintf(file,sizeof(file),"empty-%d.bmp",yokipet_board_limits[i]);
        frame(b,i == initial ? "empty.bmp" : file);
    }
    /* The scissors work without first opening a file. The preview guard
       exercises the real button and window suspension, never the desktop. */
    press(b,BC_SNIP,0);
    CHECK(b->sampling && !b->snip && !b->browsing && !b->job);
    SDL_Surface *pixel = SDL_CreateSurface(1,1,SDL_PIXELFORMAT_RGBA32);
    CHECK(pixel && SDL_FillSurfaceRect(pixel,NULL,SDL_MapSurfaceRGB(pixel,19,67,255)));
    yokipet_board_finish_sampling(b,pixel,false);
    wait_image(b);
    CHECK(b->image.width == 1 && b->image.height == 1 && b->variant == initial);
    CHECK(b->variants[initial].count == 1 && b->variants[initial].colors[0] == 0x1343ff);
    SDL_Event drop = {0};
    drop.type = SDL_EVENT_DROP_FILE;
    drop.drop.windowID = SDL_GetWindowID(b->window);
    drop.drop.data = YOKIPET_TEST_ASSETS "/logo.png";
    CHECK(yokipet_color_board_event(b->app,&drop));
    CHECK(b->job);
    wait_image(b);
    CHECK(b->image.pixels && b->book.count == 2);
    if (!b->image.pixels) return;
    frame(b,"photo.bmp");
    press(b,BC_VARIANT,3);
    CHECK(b->variant == 3);
    frame(b,"image.bmp");
    press(b,BC_SWATCH,0);
    CHECK(b->book.foreground == b->variants[3].colors[0]);
    struct nk_rect pic = region(b,BC_PICTURE,0);
    float cx = pic.x+pic.w*.5f, cy = pic.y+pic.h*.5f;
    pointer(b,SDL_EVENT_MOUSE_BUTTON_DOWN,cx,cy);
    frame(b,"lens-image.bmp");
    pointer(b,SDL_EVENT_MOUSE_BUTTON_UP,cx,cy);
    frame(b,NULL);
    const unsigned char *p = b->image.pixels + (b->image.width / 2 + b->image.height / 2 * b->image.width) * 4;
    if (p[3] >= 16) CHECK(b->book.foreground == (((uint32_t)p[0]<<16) | ((uint32_t)p[1]<<8) | p[2]));
    yokipet_board_request_image(b,YOKIPET_TEST_ASSETS "/missing.png",NULL);
    wait_image(b);
    CHECK(b->image.pixels && b->variants[3].count > 0);
    press(b,BC_SAVE,0);
    enter(b,"Saved");
    CHECK(b->book.count == 3 && b->book.active == 3 && b->tab == BOARD_CARDS);
    CHECK(b->book.cards[3].count == b->variants[3].count);
    CHECK(!memcmp(b->book.cards[3].colors,b->variants[3].colors,(size_t)b->variants[3].count*4));
}

static void snipping(YokiPetColorBoard *b) {
    press(b,BC_TAB,BOARD_IMAGE);
    press(b,BC_VARIANT,0);
    press(b,BC_SWATCH,0);
    YokiPetSwatches previous = b->variants[0];
    const unsigned char *image = b->image.pixels;
    char before[64];
    SDL_strlcpy(before,clipboard,sizeof(before));
    bool pinned = b->pinned;
    for (int failure = 0; failure < 2; ++failure) {
        press(b,BC_SNIP,0);
        CHECK(b->sampling && !b->snip && yokipet_color_board_focused(b->app));
        CHECK(SDL_GetWindowFlags(b->window) & SDL_WINDOW_HIDDEN);
        if (failure) yokipet_board_finish_sampling(b,NULL,true);
        else yokipet_color_board_update(b->app);
        CHECK(!b->sampling && !b->job && b->visible && b->pinned == pinned);
        CHECK(SDL_GetWindowOpacity(b->window) == 1.f && !!b->toast_until == !!failure);
        CHECK(b->image.pixels == image && !memcmp(&b->variants[0],&previous,sizeof(previous)));
        CHECK(b->choice.card == &b->variants[0] && !strcmp(clipboard,before));
    }

    /* Known screen colors with overlap and a white background. */
    SDL_Surface *shot = SDL_CreateSurface(730,328,SDL_PIXELFORMAT_RGBA32);
    CHECK(shot);
    if (!shot) return;
    const uint32_t colors[] = {0x9bd332,0xa276a5,0xbe89d0,0x1d1231,0x553b56};
    CHECK(SDL_FillSurfaceRect(shot,NULL,SDL_MapSurfaceRGB(shot,255,255,255)));
    for (int i=0; i<5; ++i) {
        uint32_t c = colors[i];
        Uint32 fill = SDL_MapSurfaceRGB(shot,(Uint8)(c>>16),(Uint8)(c>>8),(Uint8)c);
        for (int y=-103; y<=103; ++y) {
            int x = (int)sqrtf((float)(104*104-y*y));
            SDL_Rect line = {125+120*i-x,164+y,2*x,1};
            CHECK(SDL_FillSurfaceRect(shot,&line,fill));
        }
    }
    press(b,BC_SNIP,0);
    CHECK(b->sampling && !b->snip);
    yokipet_board_finish_sampling(b,shot,false);
    CHECK(!b->sampling && b->visible && b->pinned == pinned && b->job);
    frame(b,NULL);
    for (int i=0; i<b->region_count; ++i)
        CHECK(b->regions[i].action != BC_SNIP && b->regions[i].action != BC_OPEN);
    wait_image(b);
    CHECK(b->image.width == 730 && b->image.height == 328 && !b->choice.card);
    CHECK(b->variant == 0 && b->tab == BOARD_IMAGE && !strcmp(clipboard,before));
    CHECK(b->book.count == 3 && b->book.foreground == previous.colors[0]);
    for (int i=0; i<BOARD_VARIANTS; ++i) {
        CHECK(b->variants[i].count == 6);
        for (int j=0; j<5; ++j) CHECK(yokipet_palette_find(&b->variants[i],colors[j]) >= 0);
    }
    frame(b,"snip.bmp");
    press(b,BC_PICTURE,0);
    CHECK(!strcmp(clipboard,"BE89D0"));
}

/* Drive the actual input and rendering paths with a virtual clock. Set
   YOKIPET_TEST_MOTION_FRAMES to also emit a 30 fps sequence for review. */
static void animate(YokiPetColorBoard *b, uint64_t start, int ms, float dx, float dy) {
    static int frame_index;
    float x=b->mx, y=b->my;
    bool record = SDL_getenv("YOKIPET_TEST_MOTION_FRAMES") != NULL;
    int steps = record ? (ms*30+500)/1000 : 4;
    for (int i=1; i<=steps; ++i) {
        float pos = i/(float)steps;
        if (dx || dy) pointer(b,SDL_EVENT_MOUSE_MOTION,x+pos*dx,y+pos*dy);
        yokipet_board_motion_tick(b,start+(uint64_t)(i*ms/steps));
        char name[40];
        SDL_snprintf(name,sizeof(name),"motion-%03d.bmp",frame_index++);
        draw_frame(b,record ? name : NULL);
    }
}

static void motion(YokiPetColorBoard *b) {
    YokiPetPaletteBook *original = malloc(sizeof(*original));
    CHECK(original);
    if (!original) return;
    *original = b->book;
    b->toast_until = b->copied_until = 0;
    b->page = b->list_page = 0;
    b->tab = BOARD_CARDS;
    b->book.active = 1;
    YokiPetSwatches *card = &b->book.cards[1];
    for (int i=0; i<30; ++i) CHECK(yokipet_palette_add(card,b->book.cards[2].colors[i]));
    CHECK(yokipet_palette_create(&b->book,"柔雾晨光",card->colors,9));
    CHECK(yokipet_palette_create(&b->book,"落日余晖",card->colors+10,10));
    CHECK(yokipet_palette_create(&b->book,"深海",card->colors+50,10));
    CHECK(yokipet_palette_create(&b->book,"春日花园",card->colors+30,14));
    b->book.active = 1;
    uint32_t rgb = card->colors[12], foreground = b->book.foreground;
    char old[64];
    SDL_strlcpy(old,clipboard,sizeof(old));
    frame(b,NULL);
    struct nk_rect from = region(b,BC_COLOR,12);
    pointer(b,SDL_EVENT_MOUSE_BUTTON_DOWN,from.x+16,from.y+16);
    CHECK(b->sort.phase == SORT_HOLD && yokipet_color_board_needs_frame(b->app));
    uint64_t t = b->sort.since;
    animate(b,t,800,0,0);
    draw_frame(b,"hold.bmp");
    animate(b,t+800,600,0,0);
    CHECK(b->sort.phase == SORT_DRAG && b->sort.from == 12);
    animate(b,t+1400,520,195,0);
    draw_frame(b,"sorting.bmp");
    animate(b,t+1920,340,45,39);
    CHECK(b->sort.to == 28 && card->colors[12] == rgb);
    pointer(b,SDL_EVENT_MOUSE_BUTTON_UP,b->mx,b->my);
    animate(b,b->sort.since,480,0,0);
    CHECK(card->colors[28] == rgb && !b->sort.phase);
    CHECK(!strcmp(clipboard,old) && b->book.foreground == foreground);
    frame(b,"sorted.bmp");
    const BoardAction actions[] = {BC_PAGE,BC_LIST_PAGE,BC_LIST_PAGE,BC_PAGE};
    for (int i=0; i<4; ++i) {
        struct nk_rect r = region(b,actions[i],i<2 ? 1 : -1);
        tap(b,r.x+10,r.y+12);
        t = b->turn.since;
        animate(b,t,70,0,0);
        if (i<2) draw_frame(b,i ? "turn-list.bmp" : "turn-grid.bmp");
        animate(b,t+70,480,0,0);
        CHECK(!b->turn.kind);
    }
    CHECK(!b->page && !b->list_page);
    const int tabs[] = {BOARD_MIX,BOARD_IMAGE,BOARD_PAD,BOARD_CARDS};
    for (int i=0; i<4; ++i) {
        struct nk_rect r = region(b,BC_TAB,tabs[i]);
        tap(b,r.x+10,r.y+12);
        t = b->turn.since;
        animate(b,t,70,0,0);
        if (b->turn.kind) {
            for (int j=0; j<b->region_count; ++j) CHECK(b->regions[j].rect.y<195);
        }
        if (!i) draw_frame(b,"turn-tabs.bmp");
        animate(b,t+70,590,0,0);
        CHECK(!b->turn.kind && (int)b->tab == tabs[i]);
    }
    b->book = *original;
    free(original);
    frame(b,NULL);
}

/* Inspect the actual two-pixel selection outline, independent of the
   selection model. Equal RGB cells must not acquire a second outline. */
static void check_visible_slot(YokiPetColorBoard *b, int expected, const char *file) {
    b->mx = b->my = -1;
    frame(b,file);
    int w,h,marks=0;
    CHECK(SDL_GetWindowSizeInPixels(b->window,&w,&h));
    struct nk_color ink = yokipet_ui_palette(b->dark).text;
    for (int i=0; i<b->region_count; ++i) {
        BoardRegion r = b->regions[i];
        if (r.action != BC_COLOR) continue;
        int x = (int)((r.rect.x-2)*w/BOARD_WIDTH);
        int y = (int)((r.rect.y+r.rect.h*.5f)*h/BOARD_HEIGHT);
        unsigned char pixel[4] = {0};
        glReadPixels(x,h-1-y,1,1,GL_RGBA,GL_UNSIGNED_BYTE,pixel);
        bool mark = abs(pixel[0]-ink.r)+abs(pixel[1]-ink.g)+abs(pixel[2]-ink.b) < 12;
        if (mark) ++marks;
        CHECK(mark == (r.index==expected));
    }
    CHECK(glGetError()==GL_NO_ERROR);
    CHECK(marks == (expected>=0 ? 1 : 0));
}

static void duplicates(YokiPetColorBoard *b) {
    YokiPetPaletteBook *saved = malloc(sizeof(*saved));
    CHECK(saved);
    if (!saved) return;
    *saved = b->book;
    BoardChoice choice = b->choice;
    b->book.active = 1;
    b->tab = BOARD_CARDS;
    b->page = b->list_page = 0;
    YokiPetSwatches *card = &b->book.cards[1];
    CHECK(card->count == 30);
    uint32_t rgb = card->colors[3];
    const int copies[] = {2,25,27,28,29};
    for (int i=0; i<5; ++i) card->colors[copies[i]] = rgb;
    for (int i=0; i<5; ++i) CHECK(yokipet_palette_add(card,i==2 ? rgb : card->colors[7+i]));
    YokiPetSwatches before = *card;
    frame(b,NULL);
    press(b,BC_COLOR,27);
    check_visible_slot(b,27,"same-color.bmp");
    press(b,BC_COLOR,29);
    check_visible_slot(b,29,NULL);
    press(b,BC_PAGE,1);
    check_visible_slot(b,-1,NULL);
    press(b,BC_COLOR,32);
    check_visible_slot(b,32,NULL);
    press(b,BC_PAGE,-1);
    check_visible_slot(b,-1,NULL);
    CHECK(!memcmp(&before,card,sizeof(before)) && b->book.foreground==rgb);

    press(b,BC_COLOR,27);
    press(b,BC_TAB,BOARD_MIX);
    check_visible_slot(b,27,NULL);
    press(b,BC_TAB,BOARD_CARDS);
    press(b,BC_EDIT,0);
    check_visible_slot(b,27,NULL);
    press(b,BC_MOVE,1);
    press(b,BC_EDIT,0);
    check_visible_slot(b,28,NULL);

    /* Drag the chosen cell through other identical colors. */
    struct nk_rect src = region(b,BC_COLOR,28);
    struct nk_rect dst = region(b,BC_COLOR,25);
    pointer(b,SDL_EVENT_MOUSE_BUTTON_DOWN,src.x+16,src.y+16);
    yokipet_board_motion_tick(b,b->sort.since+BOARD_HOLD_MS+200);
    pointer(b,SDL_EVENT_MOUSE_MOTION,dst.x+16,dst.y+16);
    pointer(b,SDL_EVENT_MOUSE_BUTTON_UP,dst.x+16,dst.y+16);
    yokipet_board_motion_tick(b,b->sort.since+BOARD_DROP_MS);
    check_visible_slot(b,25,NULL);

    /* Removing an earlier cell shifts the chosen occurrence. Adding the
       foreground again selects just the new copy on the last page. */
    press(b,BC_EDIT,0);
    press(b,BC_COLOR,0);
    press(b,BC_REMOVE,0);
    press(b,BC_EDIT,0);
    check_visible_slot(b,24,NULL);
    press(b,BC_APPEND,0);
    check_visible_slot(b,34,NULL);
    press(b,BC_PAGE,-1);
    check_visible_slot(b,-1,NULL);
    press(b,BC_EDIT,0);
    press(b,BC_COLOR,10);
    press(b,BC_REPLACE,0);
    press(b,BC_EDIT,0);
    check_visible_slot(b,10,NULL);

    b->book = *saved;
    b->choice = choice;
    b->hsb = yokipet_palette_hsb(b->book.foreground,0);
    free(saved);
    frame(b,NULL);
}

static void screen_pick(YokiPetColorBoard *b) {
    YokiPetApp *app = b->app;
    SDL_Window *window = b->window;
    uint32_t old = b->book.foreground;
    BoardTab tab = b->tab;
    bool pinned = b->pinned;
    frame(b,NULL);
    /* Preview performs the real hide, but never opens the desktop sampler. */
    press(b,BC_SAMPLE,0);
    CHECK(b->sampling && b->visible && !app->color_picker);
#ifdef _WIN32
    HWND hwnd = SDL_GetPointerProperty(SDL_GetWindowProperties(window),
        SDL_PROP_WINDOW_WIN32_HWND_POINTER,NULL);
    BYTE alpha = 255;
    DWORD flags = 0;
    CHECK(hwnd && !IsWindowVisible(hwnd));
    CHECK(GetLayeredWindowAttributes(hwnd,NULL,&alpha,&flags) && (flags & LWA_ALPHA) && !alpha);
#endif
#ifndef __APPLE__
    /* Keep the board suspended for the entire lifetime of a capture. */
    YokiPetColorPicker *picker = calloc(1,sizeof(*picker));
    CHECK(picker);
    if (picker) {
        app->color_picker = picker;
        picker->overlay = window;
        yokipet_color_board_update(app);
        CHECK(b->sampling);
        picker->overlay = NULL;
        app->color_picker = NULL;
        free(picker);
    }
#endif
    /* A cancelled pick must keep the previous color and panel state. */
    yokipet_color_board_update(app);
    CHECK(!b->sampling && b->visible && b->window == window && b->book.foreground == old);
    CHECK(SDL_GetWindowOpacity(window) == 1.f);
    /* The independent eyedropper petal must also hide an already-open palette. */
    yokipet_radial_menu_activate(app,4);
    CHECK(b->sampling && (SDL_GetWindowFlags(window) & SDL_WINDOW_HIDDEN));
    yokipet_radial_menu_activate(app,5);
    CHECK(b->sampling);
    yokipet_color_board_picked(app,"03A1FE");
    yokipet_color_board_update(app);
    CHECK(!b->sampling && b->visible && b->window == window && b->book.foreground == 0x03a1fe);
    CHECK(b->book.recent.colors[0] == 0x03a1fe && b->pinned == pinned && b->tab == tab);
    CHECK(SDL_GetWindowOpacity(window) == 1.f);
#ifdef _WIN32
    /* A driver can apply the layered style before rejecting the alpha.
       SDL's cached opacity then stays at 1. Restore the style anyway. */
    LONG_PTR style = GetWindowLongPtrW(hwnd,GWL_EXSTYLE);
    CHECK(!(style & WS_EX_LAYERED));
    SetWindowLongPtrW(hwnd,GWL_EXSTYLE,style | WS_EX_LAYERED);
    CHECK((GetWindowLongPtrW(hwnd,GWL_EXSTYLE) & WS_EX_LAYERED) != 0);
    b->sampling = true;
    yokipet_color_board_update(app);
    CHECK(!b->sampling && GetWindowLongPtrW(hwnd,GWL_EXSTYLE) == style);
#endif
    frame(b,NULL);
}

int test_palette_visual(void) {
    if (!SDL_Init(SDL_INIT_VIDEO)) return 2;
    YokiPetApp *app = calloc(1,sizeof(*app));
    if (!app) return 3;
    YokiPetError error = {0};
    YokiPetLanguage language = YOKIPET_LANG_ZH_CN;
    const char *code = SDL_getenv("YOKIPET_TEST_LANGUAGE");
    for (int i=0; code && i<YOKIPET_LANG_COUNT; ++i)
        if (!strcmp(code,yokipet_language_name((YokiPetLanguage)i))) language = (YokiPetLanguage)i;
    app->config.app.language = language;
    app->i18n = yokipet_i18n_create(YOKIPET_TEST_ASSETS "/locales",language,&error);
    if (!app->i18n) return 4;
    app->config.app.theme = SDL_getenv("YOKIPET_TEST_DARK") ? YOKIPET_THEME_DARK : YOKIPET_THEME_LIGHT;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE,8);
    if (!yokipet_board_create_window(app,true)) {
        fprintf(stderr,"Palette GL initialization failed: %s\n",SDL_GetError());
        return 5;
    }
    YokiPetColorBoard *b = app->color_board;
    b->copy_text = copy_color;
    CHECK(b->preview && b->ready);
    /* Activating the petal should reuse the hidden test board. */
    yokipet_radial_menu_activate(app,5);
    CHECK(b->visible && !app->color_picker);
    visible_labels(b);
#ifdef _WIN32
    sync_dialog(b);
#endif
    palette_undo_and_lens(b);
    mixer_variations(b);
    mix(b);
    cards(b);
    drawing(b);
    picture(b);
    snipping(b);
    motion(b);
    duplicates(b);
    screen_pick(b);
    press(b,BC_TAB,BOARD_MIX);
    press(b,BC_MIX_MODE,MIX_TONE);
    CHECK(b->mixer.texture && b->mixer.pixels);
    press(b,BC_CLOSE,0);
    CHECK(!b->visible);
    yokipet_radial_menu_activate(app,4);
    yokipet_color_board_picked(app,"0A0B0C");
    yokipet_color_board_update(app);
    CHECK(!b->visible && !b->sampling && b->book.foreground == 0x0a0b0c);
    /* Retire the GL context, then open the same temporary palette again. */
    b->retire_at = 1;
    yokipet_color_board_update(app);
    CHECK(!b->ready && !b->window && b->image.pixels && b->pad.pixels);
    CHECK(!b->mixer.texture && !b->mixer.pixels);
    CHECK(yokipet_board_create_window(app,true));
    if (b->ready) {
        /* Opening a hidden preview clears the system clipboard callback. */
        b->copy_text = copy_color;
        b->visible = true;
        frame(b,NULL);
        press(b,BC_TAB,BOARD_IMAGE);
        CHECK(b->image_texture != 0);
        press(b,BC_TAB,BOARD_PAD);
        CHECK(b->pad_texture != 0);
        press(b,BC_TAB,BOARD_MIX);
        CHECK(b->mixer.texture && b->mixer.pixels && b->mixer.tone.anchor.source == 0x0a0b0c);
        press(b,BC_MIX_MODE,MIX_WHEEL);
        CHECK(b->wheel_texture != 0);
#ifdef _WIN32
        sync_controls(b);
#endif
    }
    yokipet_color_board_shutdown(app);
    yokipet_i18n_destroy(app->i18n);
    free(app);
    SDL_Quit();
    return yokipet_test_failures ? 1 : 0;
}
