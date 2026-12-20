#define COBJMACROS
#include "web_tools.h"
#include <windows.h>
#include <sapi.h>

/* A short-lived in-process SAPI session. The microphone is acquired only
   after an explicit click, never while creating or reopening the bar. */
struct WebVoice {
    SDL_Thread *thread;
    SDL_AtomicInt status, cancel;
    char text[WEB_INPUT_CAP];
};

static ISpObjectToken *default_input(void) {
    ISpObjectTokenCategory *category=NULL;
    ISpObjectToken *token=NULL;
    wchar_t *id=NULL;
    if (SUCCEEDED(CoCreateInstance(&CLSID_SpObjectTokenCategory,NULL,CLSCTX_INPROC_SERVER,
            &IID_ISpObjectTokenCategory,(void **)&category))) {
        if (SUCCEEDED(ISpObjectTokenCategory_SetId(category,SPCAT_AUDIOIN,FALSE)) &&
            SUCCEEDED(ISpObjectTokenCategory_GetDefaultTokenId(category,&id)) &&
            SUCCEEDED(CoCreateInstance(&CLSID_SpObjectToken,NULL,CLSCTX_INPROC_SERVER,
                &IID_ISpObjectToken,(void **)&token)) &&
            FAILED(ISpObjectToken_SetId(token,NULL,id,FALSE))) {
            ISpObjectToken_Release(token);
            token=NULL;
        }
        CoTaskMemFree(id);
        ISpObjectTokenCategory_Release(category);
    }
    return token;
}

static WebSpeech listen_once(WebVoice *v, IUnknown *input) {
    WebSpeech result=SPEECH_UNAVAILABLE;
    ISpRecognizer *recognizer=NULL;
    ISpRecoContext *ctx=NULL;
    ISpRecoGrammar *grammar=NULL;
    ULONGLONG mask=SPFEI(SPEI_RECOGNITION)|SPFEI(SPEI_FALSE_RECOGNITION)|SPFEI(SPEI_END_SR_STREAM);
    if (!input || SDL_GetAtomicInt(&v->cancel) ||
        FAILED(CoCreateInstance(&CLSID_SpInprocRecognizer,NULL,CLSCTX_INPROC_SERVER,
            &IID_ISpRecognizer,(void **)&recognizer)) ||
        FAILED(ISpRecognizer_SetInput(recognizer,input,TRUE)) ||
        FAILED(ISpRecognizer_CreateRecoContext(recognizer,&ctx)) ||
        FAILED(ISpRecoContext_SetNotifyWin32Event(ctx)) ||
        FAILED(ISpRecoContext_SetInterest(ctx,mask,mask)) ||
        FAILED(ISpRecoContext_CreateGrammar(ctx,1,&grammar)) ||
        FAILED(ISpRecoGrammar_LoadDictation(grammar,NULL,SPLO_STATIC)) ||
        SDL_GetAtomicInt(&v->cancel) ||
        FAILED(ISpRecoGrammar_SetDictationState(grammar,SPRS_ACTIVE)) ||
        FAILED(ISpRecognizer_SetRecoState(recognizer,SPRST_ACTIVE))) goto done;

    SDL_SetAtomicInt(&v->status,SPEECH_LISTENING);
    result=SPEECH_EMPTY;
    Uint64 until=SDL_GetTicks()+12000;
    while (!SDL_GetAtomicInt(&v->cancel) && SDL_GetTicks()<until) {
        HRESULT hr=ISpRecoContext_WaitForNotifyEvent(ctx,50);
        if (FAILED(hr)) {result=SPEECH_UNAVAILABLE;break;}
        if (hr!=S_OK) continue;
        SPEVENT ev={0};
        ULONG n=0;
        while (ISpRecoContext_GetEvents(ctx,1,&ev,&n)==S_OK && n) {
            if (ev.eEventId==SPEI_RECOGNITION && ev.lParam) {
                ISpRecoResult *phrase=(ISpRecoResult *)ev.lParam;
                wchar_t *words=NULL;
                if (SUCCEEDED(ISpRecoResult_GetText(phrase,(ULONG)SP_GETWHOLEPHRASE,(ULONG)SP_GETWHOLEPHRASE,
                        TRUE,&words,NULL)) && words &&
                    WideCharToMultiByte(CP_UTF8,0,words,-1,v->text,sizeof(v->text),NULL,NULL)>1)
                    result=SPEECH_READY;
                CoTaskMemFree(words);
            }
            if (ev.lParam && (ev.elParamType==SPET_LPARAM_IS_OBJECT || ev.elParamType==SPET_LPARAM_IS_TOKEN))
                IUnknown_Release((IUnknown *)ev.lParam);
            else if (ev.lParam && (ev.elParamType==SPET_LPARAM_IS_POINTER || ev.elParamType==SPET_LPARAM_IS_STRING))
                CoTaskMemFree((void *)ev.lParam);
            if (ev.eEventId==SPEI_END_SR_STREAM || result==SPEECH_READY) goto done;
        }
    }
done:
    if (grammar) {
        ISpRecoGrammar_SetDictationState(grammar,SPRS_INACTIVE);
        ISpRecoGrammar_Release(grammar);
    }
    if (ctx) ISpRecoContext_Release(ctx);
    if (recognizer) {
        ISpRecognizer_SetRecoState(recognizer,SPRST_INACTIVE);
        ISpRecognizer_Release(recognizer);
    }
    return result;
}

static int SDLCALL voice_worker(void *data) {
    WebVoice *v=data;
    WebSpeech result=SPEECH_UNAVAILABLE;
    if (SUCCEEDED(CoInitializeEx(NULL,COINIT_MULTITHREADED))) {
        IUnknown *input=(IUnknown *)default_input();
        if (!input)
            CoCreateInstance(&CLSID_SpMMAudioIn,NULL,CLSCTX_INPROC_SERVER,&IID_ISpAudio,(void **)&input);
        result=listen_once(v,input);
        if (input) IUnknown_Release(input);
        CoUninitialize();
    }
    SDL_SetAtomicInt(&v->status,SDL_GetAtomicInt(&v->cancel) ? SPEECH_CANCELED : result);
    return 0;
}

WebVoice *yokipet_web_listen(void) {
    WebVoice *v=SDL_calloc(1,sizeof(*v));
    if (!v) return NULL;
    v->thread=SDL_CreateThread(voice_worker,"Web dictation",v);
    if (v->thread) return v;
    SDL_free(v);
    return NULL;
}

WebSpeech yokipet_web_transcript(WebVoice *v, char *out, size_t cap) {
    WebSpeech state=(WebSpeech)SDL_GetAtomicInt(&v->status);
    if (state==SPEECH_READY) SDL_strlcpy(out,v->text,cap);
    return state;
}

void yokipet_web_stop_voice(WebVoice *v) {
    if (v) SDL_SetAtomicInt(&v->cancel,1);
}

void yokipet_web_free_voice(WebVoice *v) {
    if (!v) return;
    yokipet_web_stop_voice(v);
    SDL_WaitThread(v->thread,NULL);
    SDL_free(v);
}
