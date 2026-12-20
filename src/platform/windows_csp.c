/* CLIP STUDIO PAINT Companion Mode. This worker uses only the local
   application's own authenticated color commands. No HTTP client, network
   discovery, synthetic input or on-disk session file. */
#include "windows_color_sync.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <iphlpapi.h>
#include <yyjson.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct YokiPetCspClient {
    SOCKET socket;
    unsigned serial;
    uint64_t pulse;
    bool active, failed;
    size_t used;
    char buffer[65536];
};

/* Some CSP builds listen on the dual-stack wildcard address. Resolve
   only a local listener of the expected process, never the QR's hosts. */
static bool endpoint(uint32_t pid, uint16_t port, int family, SOCKADDR_INET *out) {
    DWORD size = 0;
    if (!pid || !port || GetExtendedTcpTable(NULL,&size,FALSE,(ULONG)family,
        TCP_TABLE_OWNER_PID_LISTENER,0) != ERROR_INSUFFICIENT_BUFFER) return false;
    void *table = malloc(size);
    if (!table) return false;
    DWORD code = GetExtendedTcpTable(table,&size,FALSE,(ULONG)family,
        TCP_TABLE_OWNER_PID_LISTENER,0);
    if (code == NO_ERROR && family == AF_INET) {
        const MIB_TCPTABLE_OWNER_PID *v4 = table;
        for (DWORD i = 0; i < v4->dwNumEntries; ++i) {
            const MIB_TCPROW_OWNER_PID *row = &v4->table[i];
            if (row->dwOwningPid != pid || (uint16_t)row->dwLocalPort != htons(port)) continue;
            out->Ipv4.sin_family = AF_INET;
            out->Ipv4.sin_port = htons(port);
            out->Ipv4.sin_addr.s_addr = row->dwLocalAddr ? row->dwLocalAddr : htonl(INADDR_LOOPBACK);
            break;
        }
    } else if (code == NO_ERROR && family == AF_INET6) {
        const MIB_TCP6TABLE_OWNER_PID *v6 = table;
        for (DWORD i = 0; i < v6->dwNumEntries; ++i) {
            const MIB_TCP6ROW_OWNER_PID *row = &v6->table[i];
            if (row->dwOwningPid != pid || (uint16_t)row->dwLocalPort != htons(port)) continue;
            out->Ipv6.sin6_family = AF_INET6;
            out->Ipv6.sin6_port = htons(port);
            out->Ipv6.sin6_scope_id = row->dwLocalScopeId;
            memcpy(&out->Ipv6.sin6_addr,row->ucLocalAddr,sizeof(out->Ipv6.sin6_addr));
            if (IN6_IS_ADDR_UNSPECIFIED(&out->Ipv6.sin6_addr)) out->Ipv6.sin6_addr = in6addr_loopback;
            break;
        }
    }
    free(table);
    return out->si_family == family;
}

static bool available(SOCKET socket, bool writing, uint64_t deadline) {
    uint64_t now = GetTickCount64();
    if (now >= deadline) return false;
    long ms = (long)(deadline-now);
    struct timeval wait = {ms/1000,(ms%1000)*1000};
    fd_set set, error;
    FD_ZERO(&set);
    FD_SET(socket,&set);
    error = set;
    return select(0,writing ? NULL : &set,writing ? &set : NULL,&error,&wait) > 0 &&
        !FD_ISSET(socket,&error);
}

static SOCKET connect_local(uint32_t pid, uint16_t port) {
    SOCKADDR_INET address = {0}, check = {0};
    if (!endpoint(pid,port,AF_INET,&address) && !endpoint(pid,port,AF_INET6,&address))
        return INVALID_SOCKET;
    int family = address.si_family;
    int length = family == AF_INET ? sizeof(SOCKADDR_IN) : sizeof(SOCKADDR_IN6);
    SOCKET sock = socket(family,SOCK_STREAM,IPPROTO_TCP);
    if (sock == INVALID_SOCKET) return INVALID_SOCKET;
    u_long nonblocking = 1;
    int error = 0, size = sizeof(error);
    if (!ioctlsocket(sock,FIONBIO,&nonblocking) &&
        (!connect(sock,(const struct sockaddr *)&address,length) ||
         (WSAGetLastError() == WSAEWOULDBLOCK && available(sock,true,GetTickCount64()+700))) &&
        !getsockopt(sock,SOL_SOCKET,SO_ERROR,(char *)&error,&size) && !error &&
        endpoint(pid,port,family,&check) && !memcmp(&address,&check,(size_t)length)) return sock;
    closesocket(sock);
    return INVALID_SOCKET;
}

static bool send_command(YokiPetCspClient *c, const char *name, const char *detail) {
    char frame[1024];
    int length = snprintf(frame,sizeof(frame),
        "\x01$tcp_remote_command_protocol_version=1.0\x1e$command=%s\x1e$serial=%u"
        "\x1e$detail=%s\x1e",name,++c->serial,detail);
    bool ok = !c->failed && length > 0 && (size_t)length < sizeof(frame);
    uint64_t deadline = GetTickCount64()+300;
    for (int offset = 0; ok && offset <= length; ) {
        int n = send(c->socket,frame+offset,length+1-offset,0);
        if (n > 0) offset += n;
        else ok = n < 0 && WSAGetLastError() == WSAEWOULDBLOCK &&
            available(c->socket,true,deadline);
    }
    SecureZeroMemory(frame,sizeof(frame));
    c->failed = !ok;
    return ok;
}

/* TCP reads can split a frame or contain several ACKs and a color report. */
static char *next_frame(YokiPetCspClient *c, uint64_t deadline, size_t *size) {
    for (;;) {
        char *end = memchr(c->buffer,0,c->used);
        if (end) {
            *size = (size_t)(end-c->buffer)+1;
            return c->buffer;
        }
        if (c->used == sizeof(c->buffer)) break;
        if (!available(c->socket,false,deadline)) return NULL;
        int n = recv(c->socket,c->buffer+c->used,(int)(sizeof(c->buffer)-c->used),0);
        if (n > 0) c->used += (size_t)n;
        else if (n == 0 || WSAGetLastError() != WSAEWOULDBLOCK) break;
    }
    c->failed = true;
    return NULL;
}

static bool authenticated(const char *detail) {
    yyjson_doc *doc = yyjson_read(detail,strlen(detail),0);
    if (!doc) return false;
    yyjson_val *root = yyjson_doc_get_root(doc);
    yyjson_val *error = yyjson_obj_get(root,"AuthErrorReason");
    bool ok = yyjson_is_true(yyjson_arr_get_first(root)) ||
        yyjson_equals_str(error,"Unknown") || yyjson_equals_str(error,"");
    yyjson_doc_free(doc);
    return ok;
}

static bool receive_reply(YokiPetCspClient *c, const char *expected, YokiPetColorPair *pair) {
    uint64_t deadline = GetTickCount64() + (pair ? 600 : 1800);
    while (!c->failed && GetTickCount64() < deadline) {
        size_t size;
        char *frame = next_frame(c,deadline,&size);
        if (!frame) return false;
        const char *name = "", *detail = "";
        unsigned serial = 0;
        for (char *p = frame+1; p < frame+size-1; ) {
            char *end = strchr(p,0x1e);
            if (end) *end = 0;
            if (!strncmp(p,"$command=",9)) name = p+9;
            if (!strncmp(p,"$detail=",8)) detail = p+8;
            if (!strncmp(p,"$serial=",8)) serial = (unsigned)strtoul(p+8,NULL,10);
            if (!end) break;
            p = end+1;
        }
        bool match = !strcmp(name,expected) && (!serial || serial == c->serial);
        bool success = match && frame[0] == 6 &&
            (pair ? yokipet_csp_color(detail,pair) : authenticated(detail));
        if (!strcmp(name,"PreNotifyOfServerShutdown") ||
            (frame[0] == 0x15 && (!strcmp(name,"SetCurrentColor") || match))) c->failed = true;
        c->used -= size;
        memmove(c->buffer,c->buffer+size,c->used);
        if (match) return success;
    }
    return false;
}

bool yokipet_csp_heartbeat(YokiPetCspClient *c, bool active) {
    if (!c || c->failed) return false;
    uint64_t now = GetTickCount64();
    if (now < c->pulse && active == c->active) return true;
    /* While the palette is following Photoshop there are no outstanding
       CSP reads. Consume idle acknowledgments so a long session cannot
       fill the socket or feed an old update to the next foreground poll. */
    if (!active || !c->active) {
        c->used = 0;
        for (int i = 0; i < 4; ++i) {
            int n = recv(c->socket,c->buffer,(int)sizeof(c->buffer),0);
            if (n > 0) continue;
            if (n == SOCKET_ERROR && WSAGetLastError() == WSAEWOULDBLOCK) break;
            c->failed = true;
            return false;
        }
    }
    c->pulse = now + 2500;
    c->active = active;
    return send_command(c,"TellHeartbeat",active ?
        "{\"IdleTimerResetRequested\":true}" : "{\"IdleTimerResetRequested\":false}");
}

void yokipet_csp_close(YokiPetCspClient *c) {
    if (!c) return;
    if (c->socket != INVALID_SOCKET) closesocket(c->socket);
    SecureZeroMemory(c,sizeof(*c));
    free(c);
    WSACleanup();
}

YokiPetCspClient *yokipet_csp_open(const YokiPetCspTicket *ticket, uint32_t pid) {
    WSADATA data;
    if (!ticket || !pid || WSAStartup(MAKEWORD(2,2),&data)) return NULL;
    YokiPetCspClient *c = calloc(1,sizeof(*c));
    if (!c) { WSACleanup(); return NULL; }
    c->socket = connect_local(pid,ticket->port);
    char auth[256] = {0};
    bool ok = c->socket != INVALID_SOCKET && yokipet_csp_auth_detail(ticket,auth,sizeof(auth)) && send_command(c,"Authenticate",auth);
    SecureZeroMemory(auth,sizeof(auth));
    if (!ok || !receive_reply(c,"Authenticate",NULL) || !yokipet_csp_heartbeat(c,true) ||
        !send_command(c,"GetModifyKeyString",
            "{\"CtrlPushed\":false,\"AltPushed\":false,\"ShiftPushed\":false}") ||
        !send_command(c,"GetServerSelectedTabKind","{}") ||
        !send_command(c,"SetServerSelectedTabKind","{}")) {
        yokipet_csp_close(c);
        return NULL;
    }
    c->pulse = 0;
    return c;
}

bool yokipet_csp_exchange(YokiPetCspClient *c, const YokiPetColorPair *write,
        bool both, YokiPetColorPair *result) {
    if (!yokipet_csp_heartbeat(c,true)) return false;
    if (write) {
        /* Write the other slot first so the drawing slot stays selected. */
        for (int other = both ? 1 : 0; other >= 0; --other) {
            char detail[192];
            if (!yokipet_csp_set_detail(detail,sizeof(detail),write,other != 0) ||
                !send_command(c,"SetCurrentColor",detail)) return false;
        }
    }
    return send_command(c,"SyncColorCircleUIState",
        "{\"IsManipulating\":false,\"HSVColorMainH\":0,\"HSVColorMainS\":0,"
        "\"HSVColorMainV\":0,\"CurrentColorIndex\":0,\"ColorSelectionModel\":\"HSV\"}") &&
        receive_reply(c,"SyncColorCircleUIState",result);
}
