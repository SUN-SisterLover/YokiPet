#ifndef YOKIPET_WEB_TOOLS_H
#define YOKIPET_WEB_TOOLS_H
#include "yokipet/web_search.h"
#include <SDL3/SDL.h>

typedef struct WebBrowser {
    const char *id, *name;
} WebBrowser;

typedef struct WebVoice WebVoice;
typedef enum WebSpeech {
    SPEECH_PREPARING, SPEECH_LISTENING, SPEECH_READY, SPEECH_EMPTY, SPEECH_UNAVAILABLE, SPEECH_CANCELED
} WebSpeech;

#ifdef _WIN32
int yokipet_web_browsers(WebBrowser *out, int cap);
bool yokipet_web_launch(const char *browser, const char *url);
WebVoice *yokipet_web_listen(void);
WebSpeech yokipet_web_transcript(WebVoice *voice, char *out, size_t cap);
void yokipet_web_stop_voice(WebVoice *voice);
void yokipet_web_free_voice(WebVoice *voice);
#else
static inline int yokipet_web_browsers(WebBrowser *out, int cap) {
    (void)out; (void)cap; return 0;
}
static inline bool yokipet_web_launch(const char *browser, const char *url) {
    (void)browser; return SDL_OpenURL(url);
}
static inline WebVoice *yokipet_web_listen(void) { return NULL; }
static inline WebSpeech yokipet_web_transcript(WebVoice *voice, char *out, size_t cap) {
    (void)voice; (void)out; (void)cap; return SPEECH_UNAVAILABLE;
}
static inline void yokipet_web_stop_voice(WebVoice *voice) { (void)voice; }
static inline void yokipet_web_free_voice(WebVoice *voice) { (void)voice; }
#endif

#endif
