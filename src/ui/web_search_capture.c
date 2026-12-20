#include "web_search_internal.h"

#ifdef _WIN32
#include <windows.h>
#include "yokipet/image.h"
#include <string.h>

/* Our file decoder and region picker both deliver RGBA. DIB rows are
   bottom-up, BGR, DWORD-aligned and opaque. Composite transparent artwork
   onto white so hidden RGB pixels do not appear in the pasted result. */
size_t web_image_dib(const SDL_Surface *image,void *out,size_t capacity) {
    if (!image || !image->pixels || image->format!=SDL_PIXELFORMAT_RGBA32 ||
        image->w<1 || image->h<1 || image->w>image->pitch/4) return 0;
    size_t row=(size_t)image->w*3, stride=(row+3)&~(size_t)3;
    if ((size_t)image->h>(SIZE_MAX-sizeof(BITMAPINFOHEADER))/stride) return 0;
    size_t size=sizeof(BITMAPINFOHEADER)+stride*(size_t)image->h;
    if (!out) return size;
    if (capacity<size) return 0;
    BITMAPINFOHEADER header={0};
    header.biSize=sizeof(header);
    header.biWidth=image->w;
    header.biHeight=image->h;
    header.biPlanes=1;
    header.biBitCount=24;
    header.biCompression=BI_RGB;
    memcpy(out,&header,sizeof(header));
    for (int y=0;y<image->h;++y) {
        const Uint8 *src=(const Uint8 *)image->pixels+(size_t)y*image->pitch;
        Uint8 *dst=(Uint8 *)out+sizeof(header)+(size_t)(image->h-1-y)*stride;
        for (int x=0;x<image->w;++x,src+=4,dst+=3) {
            for (int c=0;c<3;++c)
                dst[c]=(Uint8)(255-((255-src[2-c])*src[3]+127)/255);
        }
        memset(dst,0,stride-row);
    }
    return size;
}

static bool copy_selection(SDL_Window *owner,SDL_Surface *image) {
    HWND hwnd=SDL_GetPointerProperty(SDL_GetWindowProperties(owner),
        SDL_PROP_WINDOW_WIN32_HWND_POINTER,NULL);
    size_t size=web_image_dib(image,NULL,0);
    if (!hwnd || !size) return false;
    HGLOBAL memory=GlobalAlloc(GMEM_MOVEABLE,size);
    void *dib=memory ? GlobalLock(memory) : NULL;
    bool copied=false;
    if (dib) {
        bool ready=web_image_dib(image,dib,size)==size;
        GlobalUnlock(memory);
        if (ready && OpenClipboard(hwnd)) {
            copied=EmptyClipboard() && SetClipboardData(CF_DIB,memory)!=NULL;
            CloseClipboard();
        }
    }
    /* SetClipboardData takes ownership only on success. */
    if (memory && !copied) GlobalFree(memory);
    return copied;
}

/* Only the website's home page is opened. It never receives a path, the
   screenshot, or a simulated paste from us. */
static bool search_image(YokiPetWebSearch *s,SDL_Surface *image) {
    char home[128];
    if (!s->copy_image || !s->copy_image(s->window,image)) return false;
    if (yokipet_web_site("",WEB_SAUCENAO,home,sizeof(home))) web_open_url(s,home);
    return true;
}

static Uint32 picked_event;

typedef struct WebPhoto {
    SDL_Thread *thread;
    SDL_AtomicInt done;
    char *path;
    YokiPetImage image;
} WebPhoto;

void web_image_setup(YokiPetWebSearch *s) {
    if (!picked_event) picked_event=SDL_RegisterEvents(1);
    if (!s->preview) s->copy_image=copy_selection;
}

static void SDLCALL picked(void *data, const char *const *files, int filter) {
    (void)filter;
    SDL_Event event={0};
    event.type=picked_event;
    event.user.windowID=(SDL_WindowID)(uintptr_t)data;
    event.user.data1=files && files[0] ? SDL_strdup(files[0]) : NULL;
    if (!SDL_PushEvent(&event)) SDL_free(event.user.data1);
}

static bool available(YokiPetWebSearch *s) {
    if (!s->visible || s->panel!=WP_VISUAL || s->snip || s->browsing || s->photo) return false;
    if (web_browser(s)>=0) return true;
    web_panel(s,WP_OPTIONS);
    web_notice(s,"missingBrowser");
    return false;
}

void web_image_browse(YokiPetWebSearch *s) {
    if (s->preview || !picked_event || !available(s)) return;
    static const SDL_DialogFileFilter images[]={{"Images","png;jpg;jpeg;bmp;webp;tif;tiff;gif"}};
    s->browsing=true;
    SDL_ShowOpenFileDialog(picked,(void *)(uintptr_t)SDL_GetWindowID(s->window),s->window,
        images,1,NULL,false);
}

static int SDLCALL decode(void *data) {
    WebPhoto *job=data;
    yokipet_image_load_preview(job->path,&job->image);
    SDL_SetAtomicInt(&job->done,1);
    return 0;
}

static void load_file(YokiPetWebSearch *s,const char *path) {
    if (!path || !*path || !available(s)) return;
    WebPhoto *job=SDL_calloc(1,sizeof(*job));
    if (job) {
        job->path=SDL_strdup(path);
        if (job->path) job->thread=SDL_CreateThread(decode,"Search image",job);
        if (job->thread) {
            s->photo=job;
            s->discard_photo=false;
            s->toast_until=0;
            s->dirty=true;
            return;
        }
        SDL_free(job->path);
        SDL_free(job);
    }
    web_notice(s,"badImage");
}

bool web_image_event(YokiPetWebSearch *s,const SDL_Event *e) {
    if (picked_event && e->type==picked_event) {
        if (s->window && s->browsing && e->user.windowID==SDL_GetWindowID(s->window)) {
            s->browsing=false;
            load_file(s,e->user.data1);
        }
        SDL_free(e->user.data1);
        return true;
    }
    if (e->type==SDL_EVENT_DROP_FILE && s->window && SDL_GetWindowFromEvent(e)==s->window) {
        load_file(s,e->drop.data);
        return true;
    }
    return false;
}

void web_image_update(YokiPetWebSearch *s,bool shutdown) {
    WebPhoto *job=s->photo;
    if (!job || (!shutdown && !SDL_GetAtomicInt(&job->done))) return;
    SDL_WaitThread(job->thread,NULL);
    s->photo=NULL;
    if (!shutdown && !s->discard_photo && available(s)) {
        YokiPetImage *img=&job->image;
        SDL_Surface *surface=img->pixels ? SDL_CreateSurfaceFrom(img->width,img->height,
            SDL_PIXELFORMAT_RGBA32,img->pixels,img->width*4) : NULL;
        if (!surface || !search_image(s,surface)) web_notice(s,"badImage");
        SDL_DestroySurface(surface);
        s->dirty=true;
    }
    yokipet_image_free(&job->image);
    SDL_free(job->path);
    SDL_free(job);
}

static void restore(YokiPetWebSearch *s, bool focus) {
    SDL_SetWindowOpacity(s->window,1.f);
    if (!s->visible) return;
    SDL_SetWindowFocusable(s->window,focus);
    SDL_ShowWindow(s->window);
    if (focus) SDL_RaiseWindow(s->window);
    else SDL_SetWindowFocusable(s->window,true);
    web_focus(s,s->field,false);
}

void web_screenshot(YokiPetWebSearch *s) {
    if (s->preview || !available(s)) return;
    SDL_StopTextInput(s->window);
    if (yokipet_snip_hide(s->window)) s->snip=yokipet_snip_start(s->window);
    if (!s->snip) {
        restore(s,true);
        web_notice(s,"snipError");
    }
}

void web_screenshot_update(YokiPetWebSearch *s) {
    SDL_Surface *image=NULL;
    YokiPetError error={0};
    if (!yokipet_snip_update(s->snip,&image,&error)) return;
    yokipet_snip_destroy(s->snip);
    s->snip=NULL;
    bool copied=image && search_image(s,image);
    if ((!copied && image) || error.code!=YOKIPET_OK) web_notice(s,"snipError");
    SDL_DestroySurface(image);
    restore(s,!copied || s->toast_until!=0);
}
#else
void web_image_setup(YokiPetWebSearch *s) { (void)s; }
void web_image_browse(YokiPetWebSearch *s) { (void)s; }
bool web_image_event(YokiPetWebSearch *s,const SDL_Event *e) { (void)s;(void)e;return false; }
void web_image_update(YokiPetWebSearch *s,bool shutdown) { (void)s;(void)shutdown; }
void web_screenshot(YokiPetWebSearch *s) { (void)s; }
void web_screenshot_update(YokiPetWebSearch *s) { (void)s; }
#endif
