#include "test.h"
#include "windows_color_sync.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <SDL3/SDL.h>
#include <math.h>
#include <string.h>
#include <yyjson.h>

int yokipet_test_failures;

static YokiPetColorPair colors(uint32_t fg, uint32_t bg) {
    return (YokiPetColorPair){.foreground=fg,.background=bg,.has_background=true,
        .hsb=yokipet_palette_hsb(fg,0)};
}

static void photoshop(bool print) {
    YokiPetColorPair p = {0};
    CHECK(yokipet_ps_color_result(L"000000:fF99cA",&p));
    CHECK(!p.foreground && p.has_background && p.background == 0xff99ca);
    CHECK(yokipet_ps_color_result(L"F7890A:ffffff",&p));
    CHECK(p.foreground == 0xf7890a && p.background == 0xffffff);
    CHECK(!yokipet_ps_color_result(NULL,&p));
    CHECK(!yokipet_ps_color_result(L"FFFFFF:FF00FFx",&p));
    CHECK(!yokipet_ps_color_result(L"FFZFFF:FF00FF",&p));
    CHECK(!yokipet_ps_color_result(L"FF01FF-FF00FF",&p));
    CHECK(!yokipet_ps_color_result(L"busy",&p));
    wchar_t script[1400];
    CHECK(yokipet_ps_color_script(script,SDL_arraysize(script),NULL,false));
    CHECK(!wcsstr(script,L"executeAction") && wcsstr(script,L"app.foregroundColor"));
    if (print) printf("%ls\n",script);
    p = colors(0x010203,0x804020);
    for (int i = 0; i < 2; ++i) {
        CHECK(yokipet_ps_color_script(script,SDL_arraysize(script),&p,i != 0));
        CHECK(wcsstr(script,L"put(66051,false)") && !wcsstr(script,L"bringToFront"));
        CHECK((wcsstr(script,L"put(8405024,true)") != NULL) == (i != 0));
        if (print) printf("%ls\n",script);
    }
}

static void csp_formats(void) {
    YokiPetColorPair p = {0};
    CHECK(!yokipet_csp_color("{}",&p));
    CHECK(!yokipet_csp_color("{\"CurrentColorIndex\":1}",&p));
    CHECK(!yokipet_csp_color("{\"HSVColorMainH\":0,\"HSVColorMainV\":4}",&p));
    CHECK(!yokipet_csp_color("{\"HSVColorMainH\":-1,\"HSVColorMainS\":0,\"HSVColorMainV\":0}",&p));
    CHECK(!yokipet_csp_color("{\"HSVColorH\":0,\"HSVColorS\":0,\"HSVColorV\":4294967296}",&p));
    CHECK(yokipet_csp_color("{\"HSVColorH\":0,\"HSVColorS\":0,\"HSVColorV\":0}",&p));
    CHECK(!p.foreground && !p.has_background);
    CHECK(yokipet_csp_color("{\"ColorSelectionModel\":\"HLS\",\"CurrentColorIndex\":1,"
        "\"HLSColorMainH\":0,\"HLSColorMainS\":0,\"HLSColorMainL\":0,"
        "\"HLSColorSubH\":2863311530,\"HLSColorSubS\":4294967295,\"HLSColorSubL\":2147483648,"
        "\"IsCurrentColorTransparent\":true}",&p));
    CHECK(p.foreground == 255 && p.has_background && !p.background && p.sub && p.transparent);
    CHECK(fabsf(p.hsb.h - 240.f) < .01f && p.hsb.s > .999f);
    char detail[256];
    CHECK(yokipet_csp_set_detail(detail,sizeof(detail),&p,false));
    CHECK(strstr(detail,"\"ColorIndex\":1") && strstr(detail,"\"IsColorTransparent\":false"));
    CHECK(yokipet_csp_color(detail,&p) && p.foreground == 255);
    CHECK(yokipet_csp_color("{\"HSVColorMainH\":1431655765,"
        "\"HSVColorMainS\":4294967295,\"HSVColorMainV\":0}",&p));
    CHECK(!p.foreground && p.hsb.h == 120.f && p.hsb.s == 1.f);
    /* Exercise profile-independent RGB round trips, including achromatic endpoints. */
    for (unsigned i = 0; i < 4096; ++i) {
        uint32_t color = (i*0x2d39b1u) & 0xffffffu;
        p = colors(color,0);
        CHECK(yokipet_csp_set_detail(detail,sizeof(detail),&p,false));
        CHECK(yokipet_csp_color(detail,&p) && p.foreground == color);
    }
}

static YokiPetCspTicket pairing(void) {
    /* Synthetic localhost pairing QR (OpenCV encoder), no user data. */
    static const uint64_t rows[] = {
    UINT64_C(0x0001fdf0a9367f),UINT64_C(0x0001045821f941),UINT64_C(0x000175c865b45d),
    UINT64_C(0x000175b71fc15d),UINT64_C(0x000174c2c89e5d),UINT64_C(0x0001056f459f41),
    UINT64_C(0x0001fd5555557f),UINT64_C(0x000001052ccc00),UINT64_C(0x0000aa2b12bddf),
    UINT64_C(0x00013ed0ad4f09),UINT64_C(0x0000880c1289e5),UINT64_C(0x00002f98b555b7),
    UINT64_C(0x0000e2fa849dcd),UINT64_C(0x00011da7ddc280),UINT64_C(0x0000641f74597b),
    UINT64_C(0x0000b159714808),UINT64_C(0x0000402fd6795a),UINT64_C(0x00011dd1eb2c01),
    UINT64_C(0x0000897842f1ca),UINT64_C(0x00003799b6a989),UINT64_C(0x0001e3fa01c36b),
    UINT64_C(0x00013ca5fc9012),UINT64_C(0x0000234a6183d5),UINT64_C(0x0000b39478d61e),
    UINT64_C(0x0001c03f57a469),UINT64_C(0x00011f90c85806),UINT64_C(0x0000eb4b359276),
    UINT64_C(0x00010c19f0d890),UINT64_C(0x000061bf0c957c),UINT64_C(0x00019ec2f9e6ad),
    UINT64_C(0x0000525f02195d),UINT64_C(0x000018c4610db5),UINT64_C(0x00007f7e163e4f),
    UINT64_C(0x00015150eb6900),UINT64_C(0x0000d59c53e77f),UINT64_C(0x00019184ef3241),
    UINT64_C(0x00005f6e91c95d),UINT64_C(0x00012133cc935d),UINT64_C(0x0000179d41a15d),
    UINT64_C(0x0000898de0d541),UINT64_C(0x0000683b5fa17f)
    };
    int size = (int)SDL_arraysize(rows)*5;
    SDL_Surface *qr = SDL_CreateSurface(size,size,SDL_PIXELFORMAT_RGBA32);
    YokiPetCspTicket t = {0};
    CHECK(qr);
    if (!qr) return t;
    SDL_FillSurfaceRect(qr,NULL,0xffffffff);
    CHECK(!yokipet_csp_scan(qr,&t));
    for (int y = 0; y < size; ++y) {
        uint8_t *row = (uint8_t *)qr->pixels + (size_t)y*qr->pitch;
        for (int x = 0; x < size; ++x)
            if ((rows[y/5] >> (x/5)) & 1) memset(row+x*4,0,3);
    }
    CHECK(yokipet_csp_scan(qr,&t));
    CHECK(t.port == 43210 && !strcmp(t.generation,"G#1:2022.12"));
    CHECK(!strcmp(t.credential,"d2b0ffabf3c6b2e2"));
    SDL_DestroySurface(qr);
    return t;
}

/* Loopback peer, with an ephemeral port. Split authenticate and combine
   housekeeping replies to exercise framing rather than just JSON parsing. */
typedef struct Companion {
    SOCKET server;
    HANDLE thread;
    bool reject, authenticated, v6;
    volatile LONG writes, reads, slot, fault, disconnect;
    uint32_t h[2], s[2], v[2];
} Companion;

static bool reply(SOCKET peer, const char *name, unsigned serial, const char *body) {
    char frame[1024];
    int n = snprintf(frame,sizeof(frame),"\006$tcp_remote_command_protocol_version=1.0"
        "\036$command=%s\036$serial=%u\036$detail=%s\036",name,serial,body);
    if (n < 8 || (size_t)n >= sizeof(frame)) return false;
    if (!strcmp(name,"Authenticate")) {
        if (send(peer,frame,7,0) != 7) return false;
        Sleep(12);
        return send(peer,frame+7,n+1-7,0) == n+1-7;
    }
    return send(peer,frame,n+1,0) == n+1;
}

static bool handle_frame(Companion *c, SOCKET peer, char *frame) {
    char *cmd = strstr(frame,"$command="), *num = strstr(frame,"$serial=");
    char *detail = strstr(frame,"$detail=");
    if (!cmd || !num || !detail || *frame != 1) return false;
    unsigned serial = (unsigned)strtoul(num+8,NULL,10);
    cmd += 9;
    detail += 8;
    cmd[strcspn(cmd,"\036")] = 0;
    detail[strcspn(detail,"\036")] = 0;
    if (!c->authenticated) {
        if (strcmp(cmd,"Authenticate") || !strstr(detail,"[\"G#1:2022.12\",\"d2b0ffabf3c6b2e2\",\""))
            return false;
        if (c->reject) return reply(peer,cmd,serial,"{\"AuthErrorReason\":\"PasswordMismatch\"}");
        c->authenticated = true;
        return reply(peer,cmd,serial,c->v6 ? "[true,false]" : "{\"AuthErrorReason\":\"Unknown\"}");
    }
    if (!strcmp(cmd,"SetCurrentColor")) {
        yyjson_doc *doc = yyjson_read(detail,strlen(detail),0);
        if (!doc) return false;
        yyjson_val *obj = yyjson_doc_get_root(doc);
        int i = yyjson_get_int(yyjson_obj_get(obj,"ColorIndex"));
        bool valid = i >= 0 && i < 2 && yyjson_equals_str(yyjson_obj_get(obj,"ColorSpaceKind"),"HSV") &&
            yyjson_is_false(yyjson_obj_get(obj,"IsColorTransparent"));
        if (valid) {
            c->h[i] = (uint32_t)yyjson_get_uint(yyjson_obj_get(obj,"HSVColorH"));
            c->s[i] = (uint32_t)yyjson_get_uint(yyjson_obj_get(obj,"HSVColorS"));
            c->v[i] = (uint32_t)yyjson_get_uint(yyjson_obj_get(obj,"HSVColorV"));
            InterlockedExchange(&c->slot,i);
            InterlockedIncrement(&c->writes);
        }
        yyjson_doc_free(doc);
        return valid && reply(peer,cmd,serial,"");
    }
    if (!strcmp(cmd,"SyncColorCircleUIState")) {
        char payload[512];
        snprintf(payload,sizeof(payload),
            "{\"CurrentColorIndex\":%ld,\"HSVColorMainH\":%u,\"HSVColorMainS\":%u,"
            "\"HSVColorMainV\":%u,\"HSVColorSubH\":%u,\"HSVColorSubS\":%u,"
            "\"HSVColorSubV\":%u,\"ColorSelectionModel\":\"HSV\"}",c->slot,
            c->h[0],c->s[0],c->v[0],c->h[1],c->s[1],c->v[1]);
        InterlockedIncrement(&c->reads);
        return reply(peer,cmd,serial,payload);
    }
    if (!strcmp(cmd,"TellHeartbeat") || !strcmp(cmd,"GetModifyKeyString") ||
        !strcmp(cmd,"GetServerSelectedTabKind") || !strcmp(cmd,"SetServerSelectedTabKind"))
        return reply(peer,cmd,serial,"{}");
    return false;
}

static DWORD WINAPI companion_thread(void *userdata) {
    Companion *c = userdata;
    fd_set fd;
    FD_ZERO(&fd);
    FD_SET(c->server,&fd);
    struct timeval wait = {5,0};
    if (select(0,&fd,NULL,NULL,&wait) <= 0) return 1;
    SOCKET peer = accept(c->server,NULL,NULL);
    if (peer == INVALID_SOCKET) return 1;
    DWORD timeout = 5000;
    setsockopt(peer,SOL_SOCKET,SO_RCVTIMEO,(const char *)&timeout,sizeof(timeout));
    char frame[1024];
    int used = 0;
    while (used < (int)sizeof(frame) && recv(peer,frame+used,1,0) == 1) {
        if (frame[used++]) continue;
        if (c->disconnect) break;
        if (!handle_frame(c,peer,frame)) {
            InterlockedExchange(&c->fault,1);
            break;
        }
        used = 0;
    }
    closesocket(peer);
    return 0;
}

static bool launch(Companion *c, YokiPetCspTicket *t, bool reject, bool v6) {
    int family = v6 ? AF_INET6 : AF_INET;
    *c = (Companion){.server=socket(family,SOCK_STREAM,IPPROTO_TCP),.reject=reject,.v6=v6,
        .h={1431655765,0},.s={UINT32_MAX,0},.v={UINT32_MAX,UINT32_MAX}};
    SOCKADDR_INET addr = {0};
    addr.si_family = (ADDRESS_FAMILY)family;
    if (v6) addr.Ipv6.sin6_addr = in6addr_loopback;
    else addr.Ipv4.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int len = v6 ? sizeof(addr.Ipv6) : sizeof(addr.Ipv4);
    if (bind(c->server,(const struct sockaddr *)&addr,len) ||
        listen(c->server,1) || getsockname(c->server,(struct sockaddr *)&addr,&len)) return false;
    t->port = ntohs(v6 ? addr.Ipv6.sin6_port : addr.Ipv4.sin_port);
    c->thread = CreateThread(NULL,0,companion_thread,c,0,NULL);
    return c->thread != NULL;
}

static void finish(Companion *c) {
    CHECK(WaitForSingleObject(c->thread,6000) == WAIT_OBJECT_0);
    CloseHandle(c->thread);
    closesocket(c->server);
    CHECK(!c->fault);
}

static volatile LONG front, ps_reads, ps_writes, ps_color, ps_back, drawing;
static HANDLE blocked, resume;

static void fake_apps(YokiPetPaintApps *apps, bool refresh) {
    (void)refresh;
    apps->ps = 7;
    apps->csp = GetCurrentProcessId();
    apps->front = (YokiPetColorTarget)front;
    apps->active = true;
    apps->drawing = drawing != 0;
}

static bool mock_photoshop(const YokiPetColorPair *write, bool both, YokiPetColorPair *result) {
    if (write) {
        InterlockedIncrement(&ps_writes);
        InterlockedExchange(&ps_color,(LONG)write->foreground);
        if (both) InterlockedExchange(&ps_back,(LONG)write->background);
    } else InterlockedIncrement(&ps_reads);
    *result = colors((uint32_t)ps_color,(uint32_t)ps_back);
    SetEvent(blocked);
    return WaitForSingleObject(resume,3000) == WAIT_OBJECT_0;
}

static bool expect(YokiPetColorSync *s, YokiPetColorView *view, YokiPetColorTarget target,
        YokiPetLinkStatus status, uint32_t color) {
    ULONGLONG end = GetTickCount64()+3000;
    do {
        yokipet_sync_snapshot(s,view);
        if (view->target == target && view->status == status &&
            (status != LINK_READY || view->pair.foreground == color)) return true;
        Sleep(8);
    } while (GetTickCount64() < end);
    fprintf(stderr,"Expected app %d state %d %06x, got %d %d %06x\n",
        target,status,color,view->target,view->status,view->pair.foreground);
    return false;
}

static void test_worker(YokiPetCspTicket t) {
    blocked = CreateEventW(NULL,TRUE,FALSE,NULL);
    resume = CreateEventW(NULL,TRUE,TRUE,NULL);
    front = COLOR_PS;
    ps_color = 0x102030;
    ps_back = 0x405060;
    YokiPetColorSync *s = yokipet_sync_create_with((YokiPetPaintIO){fake_apps,mock_photoshop});
    YokiPetColorView v = {0};
    CHECK(s && !yokipet_sync_snapshot(s,&v));
    if (!s) return;
    yokipet_sync_select(s,COLOR_AUTO);
    CHECK(expect(s,&v,COLOR_PS,LINK_READY,0x102030));
    CHECK(ps_reads && !ps_writes && v.pair.background == 0x405060);
    InterlockedExchange(&ps_color,0x433221);
    CHECK(expect(s,&v,COLOR_PS,LINK_READY,0x433221));
    CHECK(!ps_writes && yokipet_sync_send(s,&v,&v.pair,false));
    /* Stall a real worker poll, then replace a pending color multiple times. */
    ResetEvent(resume);
    ResetEvent(blocked);
    CHECK(WaitForSingleObject(blocked,2000) == WAIT_OBJECT_0);
    for (unsigned i = 0; i < 64; ++i) {
        YokiPetColorPair p = colors(0x501000+i,v.pair.background);
        CHECK(yokipet_sync_send(s,&v,&p,false));
    }
    CHECK(!yokipet_sync_snapshot(s,&v));
    SetEvent(resume);
    CHECK(expect(s,&v,COLOR_PS,LINK_READY,0x50103f));
    CHECK(ps_writes == 1 && ps_back == 0x405060);
    YokiPetColorPair swap = colors(v.pair.background,v.pair.foreground);
    CHECK(yokipet_sync_send(s,&v,&swap,true));
    CHECK(expect(s,&v,COLOR_PS,LINK_READY,0x405060));
    CHECK(ps_writes == 2 && ps_back == 0x50103f);
    InterlockedExchange(&drawing,1);
    InterlockedExchange(&ps_color,0x654321);
    Sleep(420);
    CHECK(!yokipet_sync_snapshot(s,&v));
    InterlockedExchange(&drawing,0);
    CHECK(expect(s,&v,COLOR_PS,LINK_READY,0x654321));
    YokiPetColorView old = v;
    InterlockedExchange(&front,COLOR_CSP);
    CHECK(expect(s,&v,COLOR_CSP,LINK_NEEDS_QR,0));
    CHECK(!yokipet_sync_send(s,&old,&swap,true));
    Companion c;
    if (!launch(&c,&t,true,false)) { CHECK(false); return; }
    /* Ignore a listener owned by any other PID, even on localhost. */
    CHECK(!yokipet_csp_open(&t,GetCurrentProcessId()+1));
    yokipet_sync_accept(s,&t);
    CHECK(expect(s,&v,COLOR_CSP,LINK_REJECTED,0));
    CHECK(!v.paired && !c.reads && !c.writes);
    finish(&c);
    if (!launch(&c,&t,false,false)) { CHECK(false); return; }
    yokipet_sync_accept(s,&t);
    CHECK(expect(s,&v,COLOR_CSP,LINK_READY,0x00ff00));
    CHECK(!c.writes && c.reads && v.paired && v.pair.background == 0xffffff);
    InterlockedExchange(&c.slot,1);
    CHECK(expect(s,&v,COLOR_CSP,LINK_READY,0xffffff));
    CHECK(v.pair.sub && v.pair.background == 0x00ff00 && !c.writes);
    YokiPetColorPair pick = colors(0xc05a23,0x00ff00);
    pick.sub = true;
    CHECK(yokipet_sync_send(s,&v,&pick,false));
    CHECK(expect(s,&v,COLOR_CSP,LINK_READY,0xc05a23));
    CHECK(c.slot == 1 && c.writes == 1 && v.pair.background == 0x00ff00);
    swap = colors(v.pair.background,v.pair.foreground);
    swap.sub = true;
    CHECK(yokipet_sync_send(s,&v,&swap,true));
    CHECK(expect(s,&v,COLOR_CSP,LINK_READY,0x00ff00));
    CHECK(c.slot == 1 && c.writes == 3 && v.pair.background == 0xc05a23);
    old = v;
    InterlockedExchange(&front,COLOR_PS);
    CHECK(expect(s,&v,COLOR_PS,LINK_READY,0x654321));
    CHECK(!yokipet_sync_send(s,&old,&pick,false) && c.writes == 3 && ps_writes == 2);
    InterlockedExchange(&front,COLOR_CSP);
    CHECK(expect(s,&v,COLOR_CSP,LINK_READY,0x00ff00));
    CHECK(v.mode == COLOR_AUTO && c.writes == 3 && ps_writes == 2);
    old = v;
    InterlockedExchange(&c.disconnect,1);
    CHECK(expect(s,&v,COLOR_CSP,LINK_LOST,0));
    CHECK(!v.paired && !yokipet_sync_send(s,&old,&pick,false));
    finish(&c);
    if (!launch(&c,&t,false,true)) { CHECK(false); return; }
    yokipet_sync_accept(s,&t);
    CHECK(expect(s,&v,COLOR_CSP,LINK_READY,0x00ff00));
    CHECK(v.paired && !c.writes && !v.pair.sub && v.pair.background == 0xffffff);
    CHECK(!yokipet_sync_send(s,&old,&pick,false));
    yokipet_sync_select(s,COLOR_PS);
    CHECK(expect(s,&v,COLOR_PS,LINK_READY,0x654321));
    finish(&c);
    /* Late response cannot re-enable a disabled session. */
    InterlockedExchange(&front,COLOR_PS);
    ResetEvent(resume);
    ResetEvent(blocked);
    CHECK(WaitForSingleObject(blocked,2000) == WAIT_OBJECT_0);
    yokipet_sync_select(s,COLOR_OFF);
    SetEvent(resume);
    CHECK(expect(s,&v,COLOR_OFF,LINK_OFF,0));
    CHECK(!yokipet_sync_send(s,&v,&pick,false));
    yokipet_sync_destroy(s);
    CloseHandle(blocked);
    CloseHandle(resume);
}

int main(int argc, char **argv) {
    bool print = argc > 1 && !strcmp(argv[1],"--scripts");
    photoshop(print);
    if (print) return yokipet_test_failures ? 1 : 0;
    csp_formats();
    YokiPetCspTicket ticket = pairing();
    WSADATA data;
    if (WSAStartup(MAKEWORD(2,2),&data)) return 2;
    if (ticket.port) test_worker(ticket);
    WSACleanup();
    return yokipet_test_failures ? 1 : 0;
}
