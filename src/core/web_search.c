#include "yokipet/web_search.h"
#include "yokipet/utf8.h"

#include <stdio.h>
#include <string.h>

typedef struct SiteRoute {
    const char *home, *prefix, *suffix;
} SiteRoute;

static const SiteRoute sites[WEB_SITES] = {
    [WEB_HUABAN] = {"https://huaban.com/", "https://huaban.com/search?q=", ""},
    [WEB_REDBOOK] = {"https://www.xiaohongshu.com/", "https://www.xiaohongshu.com/search_result?keyword=", ""},
    [WEB_ZCOOL] = {"https://www.zcool.com.cn/", "https://www.zcool.com.cn/search/work?word=", ""},
    [WEB_PIXIV] = {"https://www.pixiv.net/", "https://www.pixiv.net/tags/", "/artworks"},
    [WEB_PINTEREST] = {"https://www.pinterest.com/", "https://www.pinterest.com/search/pins/?q=", ""},
    [WEB_ARTSTATION] = {"https://www.artstation.com/", "https://www.artstation.com/search?sort_by=relevance&query=", ""},
    [WEB_BEHANCE] = {"https://www.behance.net/", "https://www.behance.net/search/projects/", ""},
    [WEB_UNSPLASH] = {"https://unsplash.com/", "https://unsplash.com/s/photos/", ""},
    [WEB_BILIBILI] = {"https://www.bilibili.com/", "https://search.bilibili.com/all?keyword=", ""},
    [WEB_YOUTUBE] = {"https://www.youtube.com/", "https://www.youtube.com/results?search_query=", ""},
    [WEB_PEXELS] = {"https://www.pexels.com/", "https://www.pexels.com/search/", "/"},
    [WEB_VIMEO] = {"https://vimeo.com/", "https://vimeo.com/search?q=", ""},
    [WEB_LENS] = {"https://www.google.com/imghp", "https://lens.google.com/uploadbyurl?url=", ""},
    [WEB_YANDEX] = {"https://yandex.com/images/", "https://yandex.com/images/search?rpt=imageview&url=", ""},
    [WEB_SAUCENAO] = {"https://saucenao.com/", "https://saucenao.com/search.php?url=", ""}
};

/* Keep standard web results separate from the camera's reverse image search. */
static const char *const engines[WEB_ENGINES] = {
    [WEB_BING] = "https://www.bing.com/search?q=",
    [WEB_BAIDU] = "https://www.baidu.com/s?wd=",
    [WEB_GOOGLE] = "https://www.google.com/search?q="
};

static bool trim(const char *s, char *out, size_t cap) {
    if (!s || !yokipet_utf8_valid(s)) return false;
    s += strspn(s," \r\n\t");
    size_t len = strlen(s);
    while (len && strchr(" \r\n\t",s[len-1])) --len;
    if (len >= cap) return false;
    memcpy(out,s,len);
    out[len] = 0;
    return true;
}

static char lower(char c) { return c>='A' && c<='Z' ? (char)(c+'a'-'A') : c; }
static bool alpha(char c) { return lower(c)>='a' && lower(c)<='z'; }
static bool digit(char c) { return c>='0' && c<='9'; }

/* Accept web addresses only. No scheme handlers, credentials, network paths,
   whitespace in the host or command-line switches from imported bookmarks. */
bool yokipet_web_address(const char *input, char *url, size_t cap) {
    char s[WEB_INPUT_CAP];
    if (!url || !cap || !trim(input,s,sizeof(s)) || !s[0]) return false;
    char *start = strstr(s,"://");
    char *host = s;
    const char *scheme = "https://";
    if (start && start==strpbrk(s,":/?#")) {
        for (char *p=s; p<start; ++p) *p=lower(*p);
        *start = 0;
        if (!strcmp(s,"http")) scheme = "http://";
        else if (strcmp(s,"https")) return false;
        host=start+3;
    }
    char *end = host+strcspn(host,"/?#");
    if (end==host || end-host>260) return false;
    char *label = host;
    char *p = host;
    while (p<end && *p!=':') {
        if (*p=='.') {
            if (p==label || p[-1]=='-') return false;
            label=p+1;
        } else if ((unsigned char)*p<128) {
            if (!alpha(*p) && !digit(*p) && (*p!='-' || label==p)) return false;
            *p=lower(*p);
        }
        ++p;
    }
    if (label==p || p[-1]=='-' || (label==host && host==s)) return false;
    /* A decimal or a filename-like short suffix is a keyword, not a bare domain. */
    if (host==s && (p-label<2 || digit(*label))) return false;
    if (p<end) {
        int port=0;
        if (++p==end || end-p>5) return false;
        while (p<end) {
            if (!digit(*p)) return false;
            port=10*port+(*p++-'0');
        }
        if (!port || port>65535) return false;
    }
    for (p=end; *p; ++p)
        if ((unsigned char)*p<32 || *p==127 || strchr("\\\"<>",*p)) return false;
    size_t length=strlen(scheme);
    if (length>=cap) return false;
    memcpy(url,scheme,length);
    for (p=host; *p; ++p) {
        if (*p==' ') {
            if (length+3>=cap) return false;
            memcpy(url+length,"%20",3);
            length+=3;
        } else {
            if (length+1>=cap) return false;
            url[length++]=*p;
        }
    }
    url[length]=0;
    return true;
}

/* UTF-8 byte escaping also protects literal +, &, # and / in artist names. */
static bool build(const char *prefix, const char *query, const char *suffix, char *out, size_t cap) {
    static const char hex[] = "0123456789ABCDEF";
    size_t pos=strlen(prefix), tail=strlen(suffix);
    if (!out || !*query || pos+tail>=cap) return false;
    memcpy(out,prefix,pos);
    for (const char *p=query; *p; ++p) {
        unsigned char c=(unsigned char)*p;
        if (alpha(*p) || digit(*p) || c=='-' || c=='_' || c=='.' || c=='~') {
            if (pos+1+tail>=cap) return false;
            out[pos++]=*p;
        } else {
            if (pos+3+tail>=cap) return false;
            out[pos++]='%';
            out[pos++]=hex[c>>4];
            out[pos++]=hex[c&15];
        }
    }
    memcpy(out+pos,suffix,tail+1);
    return true;
}

bool yokipet_web_query(const char *input, WebEngine engine, WebSite site, char *url, size_t cap) {
    if (site!=WEB_DEFAULT) return (unsigned)site<WEB_LENS && yokipet_web_site(input,site,url,cap);
    char s[WEB_INPUT_CAP];
    if ((unsigned)engine>=WEB_ENGINES || !trim(input,s,sizeof(s))) return false;
    if (yokipet_web_address(s,url,cap)) return true;
    return build(engines[engine],s,"",url,cap);
}

bool yokipet_web_site(const char *input, WebSite site, char *url, size_t cap) {
    char s[WEB_INPUT_CAP];
    if (!url || (unsigned)site>=WEB_SITES || !trim(input,s,sizeof(s))) return false;
    const SiteRoute *route=&sites[site];
    if (!s[0]) {
        if (strlen(route->home)>=cap) return false;
        memcpy(url,route->home,strlen(route->home)+1);
        return true;
    }
    if (site>=WEB_LENS && !yokipet_web_address(input,s,sizeof(s))) return false;
    return build(route->prefix,s,route->suffix,url,cap);
}

/* Browsers treat a bare host and its root path as the same bookmark.
   Path case, queries and fragments still matter for an artist's links. */
static bool same_bookmark(const char *a, const char *b) {
    const char *pa=strstr(a,"://"), *pb=strstr(b,"://");
    if (!pa || !pb) return false;
    pa+=3;
    pb+=3;
    pa+=strcspn(pa,"/?#");
    pb+=strcspn(pb,"/?#");
    if (pa-a!=pb-b || strncmp(a,b,(size_t)(pa-a))) return false;
    if (*pa=='/') ++pa;
    if (*pb=='/') ++pb;
    return !strcmp(pa,pb);
}

WebResult yokipet_web_bookmark(YokiPetWebBook *b, int index, const char *name, const char *url) {
    WebBookmark item={0};
    if (!b || index < -1 || index >= b->count || !yokipet_web_address(url,item.url,sizeof(item.url)))
        return WEB_INVALID_URL;
    if (!trim(name,item.title,sizeof(item.title)) || strpbrk(item.title,"\r\n\t")) return WEB_INVALID_NAME;
    if (!item.title[0]) {
        const char *host = strstr(item.url,"://")+3;
        size_t n = strcspn(host,"/?#");
        if (n >= sizeof(item.title)) return WEB_INVALID_NAME;
        memcpy(item.title,host,n);
        item.title[n]=0;
    }
    for (int i=0; i<b->count; ++i)
        if (i!=index && same_bookmark(item.url,b->items[i].url)) return WEB_DUPLICATE;
    if (index<0) {
        if (b->count>=WEB_BOOKMARK_CAP) return WEB_FULL;
        index=b->count++;
    }
    b->items[index]=item;
    return WEB_OK;
}

bool yokipet_web_remove(YokiPetWebBook *b, int index) {
    if (!b || index<0 || index>=b->count) return false;
    --b->count;
    memmove(b->items+index,b->items+index+1,(size_t)(b->count-index)*sizeof(*b->items));
    b->items[b->count]=(WebBookmark){0};
    return true;
}
