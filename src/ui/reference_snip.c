#include "reference_snip.h"
#ifdef _WIN32
#include <windows.h>
#include <dwmapi.h>
#endif

/* A hidden HWND can still be fading on the composited desktop. Suppress the
   transition on this window only and present zero alpha before hiding it.
   The screen grab also flushes the compositor after the hide. */
bool yokipet_snip_hide(SDL_Window *window) {
#ifdef _WIN32
    HWND hwnd = SDL_GetPointerProperty(SDL_GetWindowProperties(window),
        SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
    if (!hwnd) return false;
    BOOL disable = TRUE;
    bool instant = SUCCEEDED(DwmSetWindowAttribute(hwnd, DWMWA_TRANSITIONS_FORCEDISABLED,
        &disable, sizeof(disable)));
    bool transparent = SDL_SetWindowOpacity(window, 0.f);
    if (transparent) transparent = SUCCEEDED(DwmFlush());
    if (!instant && !transparent) return false;
#else
    SDL_SetWindowOpacity(window, 0.f);
#endif
    if (!SDL_HideWindow(window) || !SDL_SyncWindow(window) ||
        !(SDL_GetWindowFlags(window) & SDL_WINDOW_HIDDEN)) return false;
#ifdef _WIN32
    if (IsWindowVisible(hwnd)) return false;
#endif
    return true;
}

#ifdef __APPLE__
#include "yokipet/image.h"
#include <stdlib.h>
#include <unistd.h>

/* The system picker handles Retina coordinates and screen recording consent. */
struct YokiPetSnip { SDL_Process *process; char *path; };

YokiPetSnip *yokipet_snip_start(SDL_Window *owner) {
    (void)owner;
    YokiPetSnip *s = SDL_calloc(1, sizeof(*s));
    if (!s) return NULL;
    const char *tmp = SDL_getenv("TMPDIR");
    if (SDL_asprintf(&s->path, "%s/yokipet-snip-XXXXXX", tmp ? tmp : "/tmp") < 0) goto fail;
    int fd = mkstemp(s->path);
    if (fd < 0) { SDL_SetError("Cannot prepare screenshot"); goto fail; }
    close(fd);
    const char *args[] = {"/usr/sbin/screencapture", "-i", "-s", "-x", "-t", "png", s->path, NULL};
    s->process = SDL_CreateProcess(args, false);
    if (s->process) return s;
fail:
    yokipet_snip_destroy(s);
    return NULL;
}

bool yokipet_snip_event(YokiPetSnip *s, const SDL_Event *event) {
    (void)s; (void)event; return false;
}

bool yokipet_snip_update(YokiPetSnip *s, SDL_Surface **selection, YokiPetError *error) {
    int code;
    if (!SDL_WaitProcess(s->process, false, &code)) return false;
    SDL_DestroyProcess(s->process);
    s->process = NULL;
    SDL_PathInfo info;
    if (SDL_GetPathInfo(s->path, &info) && info.size > 0) {
        YokiPetImage image = {0};
        if (yokipet_image_load(s->path, &image, error) == YOKIPET_OK) {
            *selection = SDL_DuplicateSurface(image.surface);
            yokipet_image_free(&image);
            if (!*selection) yokipet_error_set(error, YOKIPET_ERROR_PLATFORM, "%s", SDL_GetError());
        }
    }
    return true;
}

void yokipet_snip_destroy(YokiPetSnip *s) {
    if (!s) return;
    if (s->process) {
        SDL_KillProcess(s->process, true);
        SDL_WaitProcess(s->process, true, NULL);
        SDL_DestroyProcess(s->process);
    }
    if (s->path) { unlink(s->path); SDL_free(s->path); }
    SDL_free(s);
}
#else

#ifdef _WIN32
SDL_Surface *yokipet_grab_desktop(SDL_Window *owner, SDL_Rect *bounds) {
    (void)owner;
    *bounds = (SDL_Rect){GetSystemMetrics(SM_XVIRTUALSCREEN), GetSystemMetrics(SM_YVIRTUALSCREEN),
        GetSystemMetrics(SM_CXVIRTUALSCREEN), GetSystemMetrics(SM_CYVIRTUALSCREEN)};
    SDL_Surface *surface = SDL_CreateSurface(bounds->w, bounds->h, SDL_PIXELFORMAT_BGRX32);
    if (!surface) return NULL;
    DwmFlush();
    HDC desktop = GetDC(NULL);
    HDC memory = desktop ? CreateCompatibleDC(desktop) : NULL;
    HBITMAP bitmap = memory ? CreateCompatibleBitmap(desktop, bounds->w, bounds->h) : NULL;
    bool ok = false;
    if (bitmap) {
        HGDIOBJ previous = SelectObject(memory, bitmap);
        ok = previous && BitBlt(memory, 0, 0, bounds->w, bounds->h, desktop,
            bounds->x, bounds->y, SRCCOPY | CAPTUREBLT);
        if (previous) SelectObject(memory, previous);
        BITMAPINFO info = {0};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = bounds->w;
        info.bmiHeader.biHeight = -bounds->h;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        ok = ok && GetDIBits(memory, bitmap, 0, bounds->h, surface->pixels,
            &info, DIB_RGB_COLORS) == bounds->h;
        DeleteObject(bitmap);
    }
    if (memory) DeleteDC(memory);
    if (desktop) ReleaseDC(NULL, desktop);
    if (ok) return surface;
    SDL_DestroySurface(surface);
    SDL_SetError("Could not capture the desktop");
    return NULL;
}
#else
#include <X11/Xlib.h>
#include <X11/Xutil.h>
static Uint8 channel(unsigned long pixel, unsigned long mask) {
    if (!mask) return 0;
    while (!(mask & 1)) { pixel >>= 1; mask >>= 1; }
    return (Uint8)((pixel & mask) * 255 / mask);
}
SDL_Surface *yokipet_grab_desktop(SDL_Window *owner, SDL_Rect *bounds) {
    Display *d = SDL_GetPointerProperty(SDL_GetWindowProperties(owner), SDL_PROP_WINDOW_X11_DISPLAY_POINTER, NULL);
    if (!d) { SDL_SetError("Screen capture requires X11"); return NULL; }
    XSync(d, False);
    int n = DefaultScreen(d);
    *bounds = (SDL_Rect){0, 0, DisplayWidth(d,n), DisplayHeight(d,n)};
    XImage *im = XGetImage(d, RootWindow(d,n), 0, 0, bounds->w, bounds->h, AllPlanes, ZPixmap);
    if (!im) { SDL_SetError("Could not capture the desktop"); return NULL; }
    SDL_Surface *surface = SDL_CreateSurface(bounds->w, bounds->h, SDL_PIXELFORMAT_RGBA32);
    if (surface) {
        for (int y=0; y<im->height; ++y) {
            Uint8 *row = (Uint8 *)surface->pixels + (size_t)y * surface->pitch;
            for (int x=0; x<im->width; ++x) {
                unsigned long pixel = XGetPixel(im,x,y);
                row[4*x] = channel(pixel, im->red_mask);
                row[4*x+1] = channel(pixel, im->green_mask);
                row[4*x+2] = channel(pixel, im->blue_mask);
                row[4*x+3] = 255;
            }
        }
    }
    XDestroyImage(im);
    return surface;
}
#endif

struct YokiPetSnip {
    SDL_Surface *desktop;
    SDL_Window *overlay;
    SDL_Surface *dimmed;
    SDL_Cursor *cursor, *previous_cursor;
    SDL_Point anchor, pointer;
    bool dragging, dirty, finished, accepted;
};

static SDL_Rect selection_rect(const YokiPetSnip *s) {
    return (SDL_Rect){SDL_min(s->anchor.x, s->pointer.x), SDL_min(s->anchor.y, s->pointer.y),
        SDL_abs(s->pointer.x - s->anchor.x), SDL_abs(s->pointer.y - s->anchor.y)};
}

static bool draw_selection(YokiPetSnip *s) {
    SDL_Rect rect = selection_rect(s);
    SDL_Surface *frame = SDL_GetWindowSurface(s->overlay);
    if (!frame || !SDL_BlitSurfaceScaled(s->dimmed, NULL, frame, NULL, SDL_SCALEMODE_NEAREST))
        return false;
    if (rect.w && rect.h) {
        SDL_Rect box = { (int)((Sint64)rect.x * frame->w / s->desktop->w),
            (int)((Sint64)rect.y * frame->h / s->desktop->h),
            (int)((Sint64)rect.w * frame->w / s->desktop->w),
            (int)((Sint64)rect.h * frame->h / s->desktop->h) };
        SDL_BlitSurfaceScaled(s->desktop, &rect, frame, &box, SDL_SCALEMODE_NEAREST);
        SDL_Rect border[] = {{box.x, box.y, box.w, 1}, {box.x, box.y+box.h-1, box.w, 1},
            {box.x, box.y, 1, box.h}, {box.x+box.w-1, box.y, 1, box.h}};
        SDL_FillSurfaceRects(frame, border, SDL_arraysize(border), SDL_MapSurfaceRGB(frame, 255,255,255));
    }
    return SDL_UpdateWindowSurface(s->overlay);
}

YokiPetSnip *yokipet_snip_start(SDL_Window *owner) {
    YokiPetSnip *s = SDL_calloc(1, sizeof(*s));
    if (!s) return NULL;
    SDL_Rect bounds;
    s->desktop = yokipet_grab_desktop(owner, &bounds);
    if (!s->desktop) goto fail;
    s->overlay = SDL_CreateWindow("YokiPet - Screen Selection", bounds.w, bounds.h,
        SDL_WINDOW_BORDERLESS | SDL_WINDOW_ALWAYS_ON_TOP | SDL_WINDOW_UTILITY | SDL_WINDOW_HIDDEN);
    if (!s->overlay || !SDL_SetWindowPosition(s->overlay, bounds.x, bounds.y)) goto fail;
    s->dimmed = SDL_CreateSurface(bounds.w, bounds.h, s->desktop->format);
    if (!s->dimmed) goto fail;
    SDL_SetSurfaceBlendMode(s->desktop, SDL_BLENDMODE_NONE);
    SDL_SetSurfaceColorMod(s->desktop, 155, 155, 155);
    if (!SDL_BlitSurface(s->desktop, NULL, s->dimmed, NULL)) goto fail;
    SDL_SetSurfaceColorMod(s->desktop, 255, 255, 255);
    if (!SDL_ShowWindow(s->overlay) || !draw_selection(s)) goto fail;
    SDL_RaiseWindow(s->overlay);
    s->cursor = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_CROSSHAIR);
    s->previous_cursor = SDL_GetCursor();
    if (s->cursor) SDL_SetCursor(s->cursor);
    s->dirty = true;
    return s;
fail:
    yokipet_snip_destroy(s);
    return NULL;
}

bool yokipet_snip_event(YokiPetSnip *s, const SDL_Event *e) {
    if (SDL_GetWindowFromEvent(e) != s->overlay) return false;
    if (e->type == SDL_EVENT_WINDOW_CLOSE_REQUESTED || e->type == SDL_EVENT_WINDOW_FOCUS_LOST ||
        (e->type == SDL_EVENT_KEY_DOWN && e->key.key == SDLK_ESCAPE) ||
        (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN && e->button.button == SDL_BUTTON_RIGHT)) {
        s->finished = true;
    } else if (!s->finished && (e->type == SDL_EVENT_MOUSE_MOTION ||
        ((e->type == SDL_EVENT_MOUSE_BUTTON_DOWN || e->type == SDL_EVENT_MOUSE_BUTTON_UP) &&
         e->button.button == SDL_BUTTON_LEFT))) {
        bool motion = e->type == SDL_EVENT_MOUSE_MOTION;
        if (motion && !s->dragging) return true;
        int w, h;
        if (!SDL_GetWindowSize(s->overlay, &w, &h) || w <= 0 || h <= 0) return true;
        float x = (motion ? e->motion.x : e->button.x) * s->desktop->w / w;
        float y = (motion ? e->motion.y : e->button.y) * s->desktop->h / h;
        s->pointer = (SDL_Point){SDL_clamp((int)x,0,s->desktop->w), SDL_clamp((int)y,0,s->desktop->h)};
        if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
            s->anchor = s->pointer;
            s->dragging = true;
            SDL_CaptureMouse(true);
        } else if (e->type == SDL_EVENT_MOUSE_BUTTON_UP && s->dragging) {
            SDL_Rect box = selection_rect(s);
            s->accepted = box.w > 0 && box.h > 0;
            s->finished = true;
        }
        s->dirty = true;
    } else if (e->type == SDL_EVENT_WINDOW_EXPOSED) s->dirty = true;
    return true;
}

bool yokipet_snip_update(YokiPetSnip *s, SDL_Surface **selection, YokiPetError *error) {
    if (!s->finished) {
        if (!s->dirty || draw_selection(s)) { s->dirty = false; return false; }
        yokipet_error_set(error, YOKIPET_ERROR_PLATFORM, "%s", SDL_GetError());
    } else if (s->accepted) {
        SDL_Rect rect = selection_rect(s);
        *selection = SDL_CreateSurface(rect.w, rect.h, SDL_PIXELFORMAT_RGBA32);
        if (!*selection || !SDL_BlitSurface(s->desktop, &rect, *selection, NULL)) {
            SDL_DestroySurface(*selection);
            *selection = NULL;
            yokipet_error_set(error, YOKIPET_ERROR_PLATFORM, "%s", SDL_GetError());
        }
    }
    return true;
}

void yokipet_snip_destroy(YokiPetSnip *s) {
    if (!s) return;
    if (s->dragging) SDL_CaptureMouse(false);
    if (s->cursor) {
        SDL_SetCursor(s->previous_cursor);
        SDL_DestroyCursor(s->cursor);
    }
    if (s->dimmed) SDL_DestroySurface(s->dimmed);
    if (s->overlay) SDL_DestroyWindow(s->overlay);
    if (s->desktop) SDL_DestroySurface(s->desktop);
    SDL_free(s);
}
#endif
