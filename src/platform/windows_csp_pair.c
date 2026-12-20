/* Companion client interoperability. Adapted from clipremote's public
   DecodeConfig and token serialization (MIT, see THIRD_PARTY_NOTICES.md).
   A fresh, user-selected QR is required for each new connection. */
#include "windows_color_sync.h"
#include <SDL3/SDL.h>
#include <windows.h>
#include <bcrypt.h>
#include <quirc.h>
#include <string.h>
#include <stdio.h>

static int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c-'0';
    if (c >= 'A' && c <= 'F') return c-'A'+10;
    if (c >= 'a' && c <= 'f') return c-'a'+10;
    return -1;
}

static void token(const char *input, char *output) {
    static const uint8_t wire[] = {0xb6,0xd5,0x92,0xc4,0xa7,0x83,0xe1};
    static const char hex[] = "0123456789abcdef";
    for (size_t i = 0; input[i]; ++i) {
        uint8_t v = (uint8_t)input[i] ^ wire[i % sizeof(wire)];
        *output++ = hex[v >> 4];
        *output++ = hex[v & 15];
    }
    *output = 0;
}

bool yokipet_csp_auth_detail(const YokiPetCspTicket *ticket, char *detail, size_t capacity) {
    static const char alphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    unsigned char random[8];
    if (BCryptGenRandom(NULL,random,sizeof(random),BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0)
        return false;
    char next[9] = {0}, encoded[17];
    for (int i = 0; i < 8; ++i) next[i] = alphabet[random[i] & 63];
    token(next,encoded);
    int n = snprintf(detail,capacity,"[\"%s\",\"%s\",\"%s\"]",
        ticket->generation,ticket->credential,encoded);
    SecureZeroMemory(random,sizeof(random));
    SecureZeroMemory(next,sizeof(next));
    SecureZeroMemory(encoded,sizeof(encoded));
    return n > 0 && (size_t)n < capacity;
}

static bool ticket_fields(char *fields, YokiPetCspTicket *ticket) {
    /* Never dial an address from the QR. The socket code finds a listener
       owned by the local CLIPStudioPaint.exe process on the specified port. */
    char *port = strchr(fields,'\t');
    if (!port || port == fields) return false;
    *port++ = 0;
    unsigned number = 0;
    while (*port >= '0' && *port <= '9') {
        number = number * 10 + (unsigned)(*port++ - '0');
        if (number > 65535) return false;
    }
    if (!number || *port != '\t') return false;
    char *password = port+1;
    char *generation = strchr(password,'\t');
    if (!generation || generation == password || generation-password > 64) return false;
    *generation++ = 0;
    if (strncmp(generation,"G#",2) || strlen(generation) >= sizeof(ticket->generation) ||
        strspn(generation,"G#0123456789.:-") != strlen(generation)) return false;
    ticket->port = (uint16_t)number;
    memcpy(ticket->generation,generation,strlen(generation)+1);
    token(password,ticket->credential);
    return true;
}

static bool pairing_url(const char *url, size_t length, YokiPetCspTicket *ticket) {
    static const char base[] = "https://companion.clip-studio.com/rc/";
    static const uint8_t wire[] = {0x74,0xb2,0x92,0x5b,0x4a,0x21,0xda};
    if (length != strlen(url) || strncmp(url,base,sizeof(base)-1)) return false;
    const char *param = strstr(url,"?s=");
    if (!param) return false;
    param += 3;
    char fields[1024] = {0};
    size_t n = strcspn(param,"&");
    if (!n || n % 2 || n/2 >= sizeof(fields)) return false;
    bool ok = true;
    for (size_t i = 0; i < n/2; ++i) {
        int a = hex_digit(param[2*i]), b = hex_digit(param[2*i+1]);
        if (a < 0 || b < 0) { ok = false; break; }
        fields[i] = (char)((a*16+b) ^ wire[i % sizeof(wire)]);
        if (fields[i] != '\t' && (fields[i] < 32 || fields[i] > 126)) { ok = false; break; }
    }
    ok = ok && ticket_fields(fields,ticket);
    SecureZeroMemory(fields,sizeof(fields));
    return ok;
}

bool yokipet_csp_scan(SDL_Surface *surface, YokiPetCspTicket *ticket) {
    if (!surface || !ticket || surface->w < 32 || surface->h < 32 ||
        surface->format != SDL_PIXELFORMAT_RGBA32) return false;
    int step = 1 + (SDL_max(surface->w,surface->h)-1) / 1600;
    int w = surface->w/step, h = surface->h/step;
    struct quirc *qr = quirc_new();
    if (!qr || quirc_resize(qr,w+24,h+24) < 0) {
        if (qr) quirc_destroy(qr);
        return false;
    }
    /* Add a quiet zone even for very tightly cropped codes. */
    uint8_t *gray = quirc_begin(qr,NULL,NULL);
    memset(gray,255,(size_t)(w+24)*(h+24));
    for (int y = 0; y < h; ++y) {
        const uint8_t *row = (const uint8_t *)surface->pixels + (size_t)y*step*surface->pitch;
        uint8_t *dest = gray+(y+12)*(w+24)+12;
        for (int x = 0; x < w; ++x) {
            const uint8_t *p = row+(size_t)x*step*4;
            dest[x] = (uint8_t)((p[0]*77+p[1]*150+p[2]*29) >> 8);
        }
    }
    quirc_end(qr);
    bool ok = false;
    for (int i = 0; i < quirc_count(qr) && i < 8 && !ok; ++i) {
        struct quirc_code code;
        struct quirc_data data;
        quirc_extract(qr,i,&code);
        if (quirc_decode(&code,&data) == QUIRC_SUCCESS && data.payload_len > 0 &&
            (size_t)data.payload_len < sizeof(data.payload)) {
            data.payload[data.payload_len] = 0;
            ok = pairing_url((const char *)data.payload,(size_t)data.payload_len,ticket);
        }
        SecureZeroMemory(&data,sizeof(data));
        SecureZeroMemory(&code,sizeof(code));
    }
    SecureZeroMemory(gray,(size_t)(w+24)*(h+24));
    quirc_destroy(qr);
    return ok;
}
