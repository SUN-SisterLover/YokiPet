#include "windows_color_sync.h"
#include <windows.h>
#include <tlhelp32.h>
#include <objbase.h>
#include <stdlib.h>

/* No SDL/window objects are retained by the worker. Neither COM nor the
   companion socket ever runs under the lock shared with the render thread. */
struct YokiPetColorSync {
    SRWLOCK lock;
    HANDLE wake, thread;
    DWORD thread_id;
    LONG owners;
    YokiPetPaintIO io;
    YokiPetColorView view;
    YokiPetCspTicket ticket;
    YokiPetColorPair write;
    bool queued, sending, both, stop, disconnect;
};

typedef struct SyncWorker {
    YokiPetPaintApps apps;
    YokiPetCspClient *csp;
    uint32_t paired_pid, pid;
    uint64_t scan_at, poll_at, session;
    int failures;
    YokiPetLinkStatus csp_state;
} SyncWorker;

static void detect(YokiPetPaintApps *apps, bool refresh) {
    DWORD front = 0;
    GetWindowThreadProcessId(GetForegroundWindow(),&front);
    if (refresh) {
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
        if (snap != INVALID_HANDLE_VALUE) {
            PROCESSENTRY32W p = {.dwSize=sizeof(p)};
            uint32_t ps = 0, csp = 0;
            int ps_count = 0;
            if (Process32FirstW(snap,&p)) do {
                if (!_wcsicmp(p.szExeFile,L"Photoshop.exe")) {
                    ps = p.th32ProcessID;
                    ++ps_count;
                } else if (!_wcsicmp(p.szExeFile,L"CLIPStudioPaint.exe") &&
                        (!csp || p.th32ProcessID == front)) csp = p.th32ProcessID;
            } while (Process32NextW(snap,&p));
            CloseHandle(snap);
            /* GetActiveObject cannot disambiguate two Photoshop instances. */
            apps->ps = ps_count == 1 ? ps : 0;
            apps->csp = csp;
        }
    }
    apps->front = front && front == apps->ps ? COLOR_PS :
        front && front == apps->csp ? COLOR_CSP : COLOR_OFF;
    LASTINPUTINFO last = {.cbSize=sizeof(last)};
    apps->active = (apps->front || front == GetCurrentProcessId()) &&
        (!GetLastInputInfo(&last) || GetTickCount()-last.dwTime < 15000);
    /* Entering Photoshop's scripting engine during a brush stroke can
       disrupt tablet pressure. Wait for pen up, also for Alt+eyedropper. */
    apps->drawing = apps->front == COLOR_PS &&
        ((GetAsyncKeyState(VK_LBUTTON) | GetAsyncKeyState(VK_RBUTTON)) & 0x8000);
}

static void release_sync(YokiPetColorSync *s) {
    if (InterlockedDecrement(&s->owners)) return;
    CloseHandle(s->wake);
    SecureZeroMemory(s,sizeof(*s));
    free(s);
}

static void reset_link(YokiPetColorSync *s, YokiPetColorTarget mode, YokiPetColorTarget target) {
    s->view = (YokiPetColorView){.mode=mode,.target=target,
        .status=mode == COLOR_OFF ? LINK_OFF : LINK_CONNECTING,
        .session=s->view.session+1,.revision=s->view.revision+1};
    s->queued = s->both = s->sending = false;
}

static void status(YokiPetColorView *v, YokiPetLinkStatus state, bool paired) {
    if (v->status == state && v->paired == paired) return;
    v->status = state;
    v->paired = paired;
    ++v->revision;
}

static bool same_color(YokiPetColorPair a, YokiPetColorPair b) {
    return a.foreground == b.foreground && a.background == b.background &&
        a.sub == b.sub && a.has_background == b.has_background &&
        a.transparent == b.transparent &&
        a.hsb.h == b.hsb.h && a.hsb.s == b.hsb.s && a.hsb.b == b.hsb.b;
}

static void close_csp(SyncWorker *w, YokiPetLinkStatus state) {
    yokipet_csp_close(w->csp);
    w->csp = NULL;
    w->paired_pid = 0;
    w->csp_state = state;
}

static YokiPetColorTarget target_for(const YokiPetColorView *v, const YokiPetPaintApps *apps) {
    if (v->mode != COLOR_AUTO) return v->mode;
    if (apps->front) return apps->front;
    if (v->target == COLOR_CSP && apps->csp) return COLOR_CSP;
    if (apps->ps) return COLOR_PS;
    return apps->csp ? COLOR_CSP : COLOR_OFF;
}

static void tick(YokiPetColorSync *s, SyncWorker *w) {
    uint64_t now = GetTickCount64();
    AcquireSRWLockExclusive(&s->lock);
    if (s->stop || s->view.mode == COLOR_OFF) {
        ReleaseSRWLockExclusive(&s->lock);
        return;
    }
    YokiPetCspTicket ticket = s->ticket;
    SecureZeroMemory(&s->ticket,sizeof(s->ticket));
    bool disconnect = s->disconnect;
    s->disconnect = false;
    uint64_t session = s->view.session;
    bool refresh = session != w->session || now >= w->scan_at || s->queued;
    ReleaseSRWLockExclusive(&s->lock);

    if (disconnect) close_csp(w,LINK_NEEDS_QR);
    s->io.detect(&w->apps,refresh);
    if (refresh) w->scan_at = now+1600;
    if (w->csp && w->paired_pid != w->apps.csp) close_csp(w,LINK_LOST);
    bool pairing = ticket.port != 0;
    if (pairing) {
        close_csp(w,LINK_REJECTED);
        w->csp = yokipet_csp_open(&ticket,w->apps.csp);
        SecureZeroMemory(&ticket,sizeof(ticket));
        if (w->csp) w->paired_pid = w->apps.csp;
    }

    AcquireSRWLockExclusive(&s->lock);
    YokiPetColorView *v = &s->view;
    if (s->stop || session != v->session) {
        ReleaseSRWLockExclusive(&s->lock);
        return;
    }
    YokiPetColorTarget target = pairing ? COLOR_CSP : target_for(v,&w->apps);
    uint32_t pid = target == COLOR_PS ? w->apps.ps : target == COLOR_CSP ? w->apps.csp : 0;
    if (target != v->target || pid != w->pid) reset_link(s,v->mode,target);
    if (w->session != v->session) {
        w->session = v->session;
        w->pid = pid;
        w->poll_at = 0;
        w->failures = 0;
    }
    if (!pid) status(v,LINK_WAITING,w->csp != NULL);
    else if (target == COLOR_CSP && !w->csp) status(v,w->csp_state,false);
    bool active = w->apps.active && (w->apps.front == target || !w->apps.front);
    bool writing = s->queued;
    bool both = s->both;
    bool work = pid && (target != COLOR_CSP || w->csp) &&
        !(target == COLOR_PS && w->apps.drawing) &&
        (writing || (now >= w->poll_at && (active || !w->poll_at)));
    YokiPetColorPair write = s->write;
    if (writing && work) {
        s->sending = true;
        s->queued = s->both = false;
    }
    ReleaseSRWLockExclusive(&s->lock);

    if (w->csp && !yokipet_csp_heartbeat(w->csp,target == COLOR_CSP && (active || work)))
        close_csp(w,LINK_LOST);
    if (!work) return;
    /* A user can disconnect or switch apps during a socket heartbeat.
       Recheck the generation before starting an external write. */
    if (writing) {
        AcquireSRWLockShared(&s->lock);
        bool stale = s->stop || w->session != v->session;
        ReleaseSRWLockShared(&s->lock);
        if (stale) return;
    }
    YokiPetColorPair result = {0};
    const YokiPetColorPair *request = writing ? &write : NULL;
    bool ok = target == COLOR_PS ? s->io.photoshop(request,both,&result) :
        yokipet_csp_exchange(w->csp,request,both,&result);
    w->failures = ok ? 0 : w->failures+1;
    w->poll_at = GetTickCount64() + (ok ? 210 : 850);
    if (target == COLOR_CSP && w->failures >= 4) close_csp(w,LINK_LOST);

    AcquireSRWLockExclusive(&s->lock);
    s->sending = false;
    /* A later input, target change or disconnect takes precedence over a
       reply already in flight. Never relay an incoming color to another app. */
    if (!s->queued && w->session == v->session && !s->stop) {
        if (ok) {
            if (writing || !same_color(result,v->pair)) ++v->revision;
            v->pair = result;
            status(v,LINK_READY,w->csp != NULL);
        } else if (target == COLOR_CSP && !w->csp) status(v,LINK_LOST,false);
        else if (writing || w->failures >= 2) status(v,LINK_BUSY,w->csp != NULL);
    }
    ReleaseSRWLockExclusive(&s->lock);
}

static DWORD WINAPI run(void *context) {
    YokiPetColorSync *s = context;
    bool com = SUCCEEDED(CoInitializeEx(NULL,COINIT_APARTMENTTHREADED));
    bool cancel = com && SUCCEEDED(CoEnableCallCancellation(NULL));
    SyncWorker w = {.csp_state=LINK_NEEDS_QR};
    for (;;) {
        AcquireSRWLockShared(&s->lock);
        bool stop = s->stop, off = s->view.mode == COLOR_OFF;
        ReleaseSRWLockShared(&s->lock);
        if (stop) break;
        if (off) close_csp(&w,LINK_NEEDS_QR);
        else tick(s,&w);
        WaitForSingleObject(s->wake,off ? INFINITE : 90);
    }
    close_csp(&w,LINK_OFF);
    if (cancel) CoDisableCallCancellation(NULL);
    if (com) CoUninitialize();
    release_sync(s);
    return 0;
}

YokiPetColorSync *yokipet_sync_create_with(YokiPetPaintIO io) {
    YokiPetColorSync *s = calloc(1,sizeof(*s));
    if (!s) return NULL;
    s->owners = 2;
    s->io = io;
    InitializeSRWLock(&s->lock);
    s->wake = CreateEventW(NULL,FALSE,FALSE,NULL);
    if (s->wake) s->thread = CreateThread(NULL,0,run,s,0,&s->thread_id);
    if (!s->thread) {
        if (s->wake) CloseHandle(s->wake);
        free(s);
        return NULL;
    }
    return s;
}

YokiPetColorSync *yokipet_sync_create(void) {
    return yokipet_sync_create_with((YokiPetPaintIO){detect,yokipet_ps_exchange});
}

void yokipet_sync_destroy(YokiPetColorSync *s) {
    if (!s) return;
    AcquireSRWLockExclusive(&s->lock);
    s->stop = true;
    ReleaseSRWLockExclusive(&s->lock);
    SetEvent(s->wake);
    if (WaitForSingleObject(s->thread,350) == WAIT_TIMEOUT) CoCancelCall(s->thread_id,0);
    CloseHandle(s->thread);
    release_sync(s);
}

void yokipet_sync_select(YokiPetColorSync *s, YokiPetColorTarget mode) {
    if (!s) return;
    AcquireSRWLockExclusive(&s->lock);
    SecureZeroMemory(&s->ticket,sizeof(s->ticket));
    if (mode == COLOR_OFF || mode == COLOR_PS) s->disconnect = true;
    reset_link(s,mode,mode == COLOR_AUTO ? COLOR_OFF : mode);
    ReleaseSRWLockExclusive(&s->lock);
    SetEvent(s->wake);
}

bool yokipet_sync_pair(YokiPetColorSync *s, struct SDL_Surface *qr) {
    YokiPetCspTicket ticket = {0};
    if (!s || !yokipet_csp_scan(qr,&ticket)) return false;
    yokipet_sync_accept(s,&ticket);
    SecureZeroMemory(&ticket,sizeof(ticket));
    return true;
}

void yokipet_sync_accept(YokiPetColorSync *s, const YokiPetCspTicket *ticket) {
    AcquireSRWLockExclusive(&s->lock);
    reset_link(s,s->view.mode == COLOR_AUTO ? COLOR_AUTO : COLOR_CSP,COLOR_CSP);
    s->ticket = *ticket;
    ReleaseSRWLockExclusive(&s->lock);
    SetEvent(s->wake);
}

bool yokipet_sync_snapshot(YokiPetColorSync *s, YokiPetColorView *view) {
    if (!s) return false;
    AcquireSRWLockShared(&s->lock);
    bool changed = !s->queued && !s->sending && s->view.revision != view->revision;
    if (changed) *view = s->view;
    ReleaseSRWLockShared(&s->lock);
    return changed;
}

bool yokipet_sync_send(YokiPetColorSync *s, const YokiPetColorView *view,
        const YokiPetColorPair *pair, bool both) {
    if (!s || view->status != LINK_READY) return false;
    AcquireSRWLockExclusive(&s->lock);
    bool ready = s->view.status == LINK_READY && s->view.session == view->session &&
        s->view.pair.sub == view->pair.sub;
    bool changed = s->view.target == COLOR_PS ?
        pair->foreground != s->view.pair.foreground || (both && pair->background != s->view.pair.background) :
        !same_color(*pair,s->view.pair);
    if (ready && (s->queued || s->sending || changed)) {
        uint32_t background = s->both && !both ? s->write.background : pair->background;
        s->write = *pair;
        s->write.background = background;
        s->queued = true;
        s->both |= both;
        SetEvent(s->wake);
    }
    ReleaseSRWLockExclusive(&s->lock);
    return ready;
}
