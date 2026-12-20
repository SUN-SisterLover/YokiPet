#include "web_search_internal.h"
#include "yokipet/utf8.h"
#include <string.h>

static int between(const char *str, int pos, int step) {
    if ((step<0 && !pos) || (step>0 && !str[pos])) return pos;
    do pos+=step;
    while (pos && ((unsigned char)str[pos]&0xc0)==0x80);
    return pos;
}

static void blink(YokiPetWebSearch *s) {
    s->caret=true;
    s->caret_at=SDL_GetTicks()+530;
    s->dirty=true;
}

void web_focus(YokiPetWebSearch *s, WebField field, bool select_all) {
    s->field=field;
    s->composition[0]=0;
    WebInput *line=s->fields+field;
    if (select_all) {
        line->anchor=0;
        line->cursor=(int)strlen(line->text);
    }
    if (s->visible && !s->preview && !s->snip) {
        if (!SDL_TextInputActive(s->window)) SDL_StartTextInput(s->window);
    }
    blink(s);
}

void web_set_text(YokiPetWebSearch *s, WebField field, const char *text) {
    WebInput *line=s->fields+field;
    SDL_utf8strlcpy(line->text,text,field==WF_TITLE ? WEB_TITLE_CAP : WEB_INPUT_CAP);
    line->anchor=line->cursor=(int)strlen(line->text);
    line->scroll=0;
    blink(s);
}

static void replace_selection(YokiPetWebSearch *s, const char *input) {
    if (s->photo || !input || !yokipet_utf8_valid(input)) return;
    web_cancel_voice(s);
    s->composition[0]=0;
    WebInput *line=s->fields+s->field;
    int left=SDL_min(line->anchor,line->cursor), right=SDL_max(line->anchor,line->cursor);
    size_t n=strlen(input), tail=strlen(line->text+right);
    if (left+n+tail>=(s->field==WF_TITLE ? WEB_TITLE_CAP : WEB_INPUT_CAP)) {
        web_notice(s,"tooLong");
        return;
    }
    memmove(line->text+left+n,line->text+right,tail+1);
    for (size_t i=0; i<n; ++i)
        line->text[left+i]=(unsigned char)input[i]<32 || input[i]==127 ? ' ' : input[i];
    line->cursor=line->anchor=left+(int)n;
    s->toast_until=0;
    s->confirming=-1;
    if (s->field==WF_FILTER) s->page=0;
    if (s->panel==WP_SITES || s->panel==WP_OPTIONS) web_panel(s,WP_BAR);
    blink(s);
}

static void escape(YokiPetWebSearch *s) {
    if (s->voice && !s->canceled) web_cancel_voice(s);
    else if (s->confirming>=0 || s->panel==WP_EDITOR) web_activate(s,WA_CANCEL,0);
    else if (s->panel==WP_OPTIONS) web_panel(s,WP_SITES);
    else if (s->panel!=WP_BAR) web_panel(s,WP_BAR);
    else web_hide(s);
}

static void keypress(YokiPetWebSearch *s, const SDL_KeyboardEvent *e) {
    if (s->composition[0] || (s->photo && e->key!=SDLK_ESCAPE)) return;
    SDL_Keycode key=e->key;
    bool ctrl=(e->mod&(SDL_KMOD_CTRL|SDL_KMOD_GUI))!=0;
    bool shift=(e->mod&SDL_KMOD_SHIFT)!=0;
    WebInput *line=s->fields+s->field;
    int left=SDL_min(line->anchor,line->cursor),right=SDL_max(line->anchor,line->cursor);
    if (key==SDLK_ESCAPE) {if (!e->repeat) escape(s);return;}
    if (key==SDLK_RETURN || key==SDLK_KP_ENTER) {
        if (!e->repeat && !(s->voice && !s->canceled)) web_activate(s,WA_GO,0);
        return;
    }
    if (key==SDLK_TAB) {
        if (s->panel==WP_EDITOR) web_focus(s,s->field==WF_TITLE ? WF_URL : WF_TITLE,true);
        return;
    }
    if (ctrl && key==SDLK_D && s->panel!=WP_EDITOR) {web_activate(s,WA_ADD,0);return;}
    if (ctrl && (key==SDLK_A || key==SDLK_L)) {web_focus(s,s->field,true);return;}
    if (ctrl && key==SDLK_V) {
        if (!s->preview) {
            char *clip=SDL_GetClipboardText();
            if (clip && *clip) replace_selection(s,clip);
            SDL_free(clip);
        }
        return;
    }
    if (ctrl && (key==SDLK_C || key==SDLK_X)) {
        if (left<right && !s->preview) {
            char copy[WEB_INPUT_CAP];
            memcpy(copy,line->text+left,(size_t)(right-left));
            copy[right-left]=0;
            if (SDL_SetClipboardText(copy) && key==SDLK_X) replace_selection(s,"");
        }
        return;
    }
    if (key==SDLK_BACKSPACE || key==SDLK_DELETE) {
        if (left==right) line->anchor=between(line->text,line->cursor,key==SDLK_BACKSPACE ? -1 : 1);
        replace_selection(s,"");
        return;
    }
    if (key==SDLK_HOME || (ctrl && key==SDLK_LEFT)) line->cursor=0;
    else if (key==SDLK_END || (ctrl && key==SDLK_RIGHT)) line->cursor=(int)strlen(line->text);
    else if (key==SDLK_LEFT || key==SDLK_RIGHT) {
        if (!shift && left!=right) line->cursor=key==SDLK_LEFT ? left : right;
        else line->cursor=between(line->text,line->cursor,key==SDLK_LEFT ? -1 : 1);
    } else if (s->panel==WP_LINKS && (key==SDLK_PAGEUP || key==SDLK_PAGEDOWN)) {
        web_activate(s,WA_PAGE,key==SDLK_PAGEUP ? -1 : 1);
        return;
    } else return;
    if (!shift) line->anchor=line->cursor;
    blink(s);
}

static WebHit hit_at(YokiPetWebSearch *s) {
    for (int i=s->count-1;i>=0;--i) {
        struct nk_rect r=s->hits[i].rect;
        if (s->mx>=r.x && s->my>=r.y && s->mx<r.x+r.w && s->my<r.y+r.h)
            return s->hits[i];
    }
    return (WebHit){0};
}

static int nearest(const WebInput *line, float x) {
    int i=0;
    while (line->text[i]) {
        int next=between(line->text,i,1);
        if (x+line->scroll < (line->position[i]+line->position[next])*.5f) break;
        i=next;
    }
    return i;
}

static void press_text(YokiPetWebSearch *s, WebHit down, bool all) {
    web_cancel_voice(s);
    if (s->panel==WP_SITES || s->panel==WP_OPTIONS) web_panel(s,WP_BAR);
    web_focus(s,(WebField)down.index,all);
    if (!all) {
        WebInput *line=s->fields+s->field;
        line->cursor=line->anchor=nearest(line,s->mx-down.rect.x);
    }
}

void web_input(YokiPetWebSearch *s, const SDL_Event *e) {
    float scale=s->ui.layout_scale;
    switch (e->type) {
    case SDL_EVENT_KEY_DOWN: keypress(s,&e->key);break;
    case SDL_EVENT_TEXT_INPUT: replace_selection(s,e->text.text);break;
    case SDL_EVENT_TEXT_EDITING:
        SDL_utf8strlcpy(s->composition,e->edit.text ? e->edit.text : "",sizeof(s->composition));
        blink(s);
        break;
    case SDL_EVENT_DROP_TEXT: {
        const char *text=e->drop.data;
        if (text && *text) {
            char url[WEB_INPUT_CAP];
            if (s->panel!=WP_VISUAL && s->panel!=WP_EDITOR &&
                yokipet_web_address(text,url,sizeof(url))) {
                web_activate(s,WA_ADD,0);
                web_set_text(s,WF_URL,url);
                web_set_text(s,WF_TITLE,"");
                web_focus(s,WF_TITLE,false);
            } else replace_selection(s,text);
        }
        break;
    }
    case SDL_EVENT_MOUSE_MOTION:
        s->mx=e->motion.x/scale;
        s->my=e->motion.y/scale;
        if (s->down.action==WA_TEXT) {
            WebInput *line=s->fields+s->field;
            line->cursor=nearest(line,s->mx-s->down.rect.x);
            blink(s);
        }
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (e->button.button!=SDL_BUTTON_LEFT) return;
        s->mx=e->button.x/scale;
        s->my=e->button.y/scale;
        s->toast_until=0;
        s->down=hit_at(s);
        if (s->down.action==WA_TEXT) press_text(s,s->down,e->button.clicks>=2);
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP: {
        if (e->button.button!=SDL_BUTTON_LEFT) return;
        s->mx=e->button.x/scale;
        s->my=e->button.y/scale;
        WebHit target=hit_at(s),down=s->down;
        s->down=(WebHit){0};
        if (down.action==target.action && down.index==target.index)
            web_activate(s,down.action,down.index);
        break;
    }
    case SDL_EVENT_MOUSE_WHEEL:
        if (s->panel==WP_LINKS && e->wheel.y) web_activate(s,WA_PAGE,e->wheel.y>0 ? -1 : 1);
        break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        s->composition[0]=0;
        s->focused=false;
        s->down=(WebHit){0};
        if (s->panel==WP_SITES || s->panel==WP_OPTIONS) web_panel(s,WP_BAR);
        web_cancel_voice(s);
        break;
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
        s->focused=true;
        blink(s);
        break;
    case SDL_EVENT_WINDOW_MOUSE_LEAVE: s->mx=s->my=-1;break;
    case SDL_EVENT_WINDOW_EXPOSED:
    case SDL_EVENT_WINDOW_SHOWN:break;
    default:return;
    }
    s->dirty=true;
}
