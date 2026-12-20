#include "test.h"
#include "web_search_internal.h"
#ifdef _WIN32
#include <windows.h>
#endif
#include "yokipet/file.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

int yokipet_test_failures;
int test_web_view(void);

static void addresses(void) {
    char url[WEB_URL_CAP];
    CHECK(yokipet_web_address("   HTTPS://WWW.PIXIV.NET/a b?c=d#F \n",url,sizeof(url)));
    CHECK(!strcmp(url,"https://www.pixiv.net/a%20b?c=d#F"));
    CHECK(yokipet_web_address("example.net:8080/人物",url,sizeof(url)));
    CHECK(!strcmp(url,"https://example.net:8080/人物"));
    CHECK(yokipet_web_address("http://localhost:8080/img",url,sizeof(url)));
    CHECK(!strcmp(url,"http://localhost:8080/img"));
    const char *invalid[]={NULL,"","  ","file:///C:/a.png","javascript:alert(1)","data:image/png,a",
        "https://","https://:80","https://a..net","foo .com","//localhost","\\server\\share",
        "user@host.com","--admin","a.b:0","a.com:99999","example.com:3-","abc.com/\txyz",
        "a.com/\"","a.com/\\","-a.example","a-.com","3.14","a.","\xff"};
    for (size_t i=0;i<SDL_arraysize(invalid);++i)
        CHECK(!yokipet_web_address(invalid[i],url,sizeof(url)));
    CHECK(!yokipet_web_address("a.com",url,6));
    CHECK(!yokipet_web_query("",WEB_BING,WEB_DEFAULT,url,sizeof(url)));
    CHECK(!yokipet_web_query("a",WEB_ENGINES,WEB_DEFAULT,url,sizeof(url)));
    CHECK(!yokipet_web_query("a",WEB_BING,WEB_SITES,url,sizeof(url)));
    CHECK(yokipet_web_query("  光 C++ & a/b?# ",WEB_BING,WEB_DEFAULT,url,sizeof(url)));
    CHECK(!strcmp(url,"https://www.bing.com/search?q=%E5%85%89%20C%2B%2B%20%26%20a%2Fb%3F%23"));
    static const char *const results[WEB_ENGINES]={
        [WEB_BING]="https://www.bing.com/search?q=%E6%98%AF",
        [WEB_BAIDU]="https://www.baidu.com/s?wd=%E6%98%AF",
        [WEB_GOOGLE]="https://www.google.com/search?q=%E6%98%AF"
    };
    for (int e=0;e<WEB_ENGINES;++e) {
        CHECK(yokipet_web_query("是",(WebEngine)e,WEB_DEFAULT,url,sizeof(url)));
        CHECK(!strcmp(url,results[e]));
        CHECK(yokipet_web_query("artstation.com",(WebEngine)e,WEB_DEFAULT,url,sizeof(url)));
        CHECK(!strcmp(url,"https://artstation.com"));
    }
    CHECK(!yokipet_web_query("a",WEB_BING,WEB_LENS,url,sizeof(url)));
    CHECK(!yokipet_web_site("a",WEB_DEFAULT,url,sizeof(url)));
    for (int i=0;i<WEB_SITES;++i) {
        CHECK(yokipet_web_site(" ",(WebSite)i,url,sizeof(url)) && !strncmp(url,"https://",8));
        CHECK(!yokipet_web_site("",(WebSite)i,url,3));
        if (i<WEB_LENS) {
            char picked[WEB_URL_CAP];
            CHECK(yokipet_web_query("",WEB_BAIDU,(WebSite)i,picked,sizeof(picked)));
            CHECK(!strcmp(picked,url));
            CHECK(yokipet_web_query("猫 +",WEB_GOOGLE,(WebSite)i,picked,sizeof(picked)));
            CHECK(yokipet_web_site("猫 +",(WebSite)i,url,sizeof(url)));
            CHECK(!strcmp(picked,url) && strstr(url,"%E7%8C%AB%20%2B"));
        } else {
            CHECK(!yokipet_web_site("a b",(WebSite)i,url,sizeof(url)));
            CHECK(!yokipet_web_site("file://image.png",(WebSite)i,url,sizeof(url)));
            CHECK(yokipet_web_site("example.net/水.png?a=1&b=2",(WebSite)i,url,sizeof(url)));
            CHECK(strstr(url,"https%3A%2F%2Fexample.net%2F%E6%B0%B4.png%3Fa%3D1%26b%3D2"));
        }
    }
    CHECK(yokipet_web_site("sky/cloud",WEB_PIXIV,url,sizeof(url)));
    CHECK(!strcmp(url,"https://www.pixiv.net/tags/sky%2Fcloud/artworks"));
    CHECK(!yokipet_web_site("a",WEB_SITES,url,sizeof(url)));
    char large[WEB_INPUT_CAP+1];
    memset(large,'+',sizeof(large));
    large[WEB_INPUT_CAP]=0;
    CHECK(!yokipet_web_query(large,WEB_BING,WEB_DEFAULT,url,sizeof(url)));
    large[WEB_INPUT_CAP-1]=0;
    CHECK(yokipet_web_query(large,WEB_BING,WEB_DEFAULT,url,sizeof(url)));
    CHECK(!yokipet_web_query(large,WEB_BING,WEB_DEFAULT,url,strlen(url)));
}

static void placement(void) {
    SDL_Rect bounds={-1920,-300,1920,1080};
    for (int step=4;step<=9;++step) {
        float scale=step*.25f;
        int offset=0;
        int y=bounds.y+bounds.h-(int)ceilf(WEB_CLOSED_HEIGHT*scale);
        SDL_Point anchor={-1200,y};
        SDL_Rect open=web_fit_window(bounds,anchor,scale,238,&offset);
        CHECK(open.x==anchor.x && open.y<y && offset==238-WEB_CLOSED_HEIGHT);
        CHECK(open.y+(int)roundf(offset*scale)==y && open.y+open.h<=bounds.y+bounds.h);
        SDL_Rect bar=web_fit_window(bounds,anchor,scale,WEB_CLOSED_HEIGHT,&offset);
        CHECK(bar.x==anchor.x && bar.y==y && !offset);
        anchor.y=bounds.y+10;
        anchor.x=-5;
        open=web_fit_window(bounds,anchor,scale,WEB_MAX_HEIGHT,&offset);
        CHECK(open.x+open.w==bounds.x+bounds.w && open.y==anchor.y && !offset);
    }
}

static void bookmarks(void) {
    YokiPetWebBook *a=calloc(1,sizeof(*a)),*b=calloc(1,sizeof(*b));
    CHECK(a && b);
    if (!a || !b) {free(a);free(b);return;}
    char path[96];
    SDL_snprintf(path,sizeof(path),"search-%llu.json",(unsigned long long)SDL_GetPerformanceCounter());
    CHECK(yokipet_web_bookmark(a,-1,"","www.pixiv.net")==WEB_OK);
    CHECK(!strcmp(a->items[0].title,"www.pixiv.net"));
    CHECK(yokipet_web_bookmark(a,-1,"new","HTTPS://www.PIXIV.net/")==WEB_DUPLICATE);
    CHECK(yokipet_web_bookmark(a,-1,"tag","www.pixiv.net/tags")==WEB_OK);
    CHECK(yokipet_web_bookmark(a,1,"tag","www.pixiv.net/")==WEB_DUPLICATE);
    CHECK(yokipet_web_bookmark(a,1,"  花瓣  ","huaban.com")==WEB_OK);
    CHECK(yokipet_web_bookmark(a,-1,"a\nb","a.com")==WEB_INVALID_NAME);
    CHECK(yokipet_web_bookmark(a,-1,"test","data:x")==WEB_INVALID_URL);
    CHECK(!yokipet_web_remove(a,2) && !yokipet_web_remove(a,-1) && a->count==2);
    CHECK(yokipet_web_remove(a,0) && a->count==1 && !strcmp(a->items[0].title,"花瓣"));
    for (int i=1;i<WEB_BOOKMARK_CAP;++i) {
        char address[84];
        SDL_snprintf(address,sizeof(address),"https://example.net/gallery?id=%d&color=red",i);
        CHECK(yokipet_web_bookmark(a,-1,"图库",address)==WEB_OK);
    }
    CHECK(yokipet_web_bookmark(a,-1,"","example.net/more")==WEB_FULL);
    a->engine=WEB_BAIDU;
    a->pinned=true;
    SDL_strlcpy(a->browser,"firefox",sizeof(a->browser));
    CHECK(yokipet_web_save(a,path) && yokipet_web_load(b,path));
    CHECK(b->count==WEB_BOOKMARK_CAP && !strcmp(a->items[0].title,b->items[0].title));
    CHECK(!strcmp(a->items[127].url,b->items[127].url));
    CHECK(b->engine==WEB_BAIDU && b->pinned && !strcmp(b->browser,"firefox"));
    FILE *file=yokipet_file_open(path,"wb");
    CHECK(file);
    if (file) {
        fputs("{\"format\":\"yokipet/web-search\",\"version\":2,\"mode\":1,\"engine\":2,"
            "\"pinned\":true,\"browser\":\"\",\"bookmarks\":[{\"url\":\"file:///x\",\"title\":\"x\"}]}",file);
        fclose(file);
        CHECK(!yokipet_web_load(b,path) && b->count==WEB_BOOKMARK_CAP && b->engine==WEB_BAIDU);
    }
    /* Former Web/Video tab choices must not prevent older bookmarks loading. */
    file=yokipet_file_open(path,"wb");
    CHECK(file);
    if (file) {
        fputs("{\"format\":\"yokipet/web-search\",\"version\":2,\"mode\":2,\"engine\":2,"
            "\"pinned\":true,\"browser\":\"edge\",\"bookmarks\":[{\"url\":\"https://example.net/a\",\"title\":\"旧收藏\"}]}",file);
        fclose(file);
        CHECK(yokipet_web_load(b,path) && b->count==1 && b->engine==WEB_GOOGLE && b->pinned);
        CHECK(!strcmp(b->browser,"edge") && !strcmp(b->items[0].title,"旧收藏"));
    }
    CHECK(yokipet_file_remove(path));
    free(a);free(b);
}

#ifdef _WIN32
static void clipboard_bitmap(void) {
    Uint8 src[2][12]={{255,0,0,255, 22,33,44,0, 66,66,66,66},
                      {0,0,255,255, 0,255,0,128, 77,77,77,77}};
    SDL_Surface *surface=SDL_CreateSurfaceFrom(2,2,SDL_PIXELFORMAT_RGBA32,src,sizeof(src[0]));
    CHECK(surface);
    if (!surface) return;
    Uint8 expected[]={255,0,0, 127,255,127, 0,0, 0,0,255, 255,255,255, 0,0};
    Uint8 buf[sizeof(BITMAPINFOHEADER)+sizeof(expected)];
    memset(buf,0xcc,sizeof(buf));
    CHECK(web_image_dib(surface,NULL,0)==sizeof(buf));
    CHECK(!web_image_dib(surface,buf,sizeof(buf)-1) && buf[0]==0xcc);
    CHECK(web_image_dib(surface,buf,sizeof(buf))==sizeof(buf));
    BITMAPINFOHEADER header;
    memcpy(&header,buf,sizeof(header));
    CHECK(header.biSize==sizeof(header) && header.biWidth==2 && header.biHeight==2);
    CHECK(header.biPlanes==1 && header.biBitCount==24 && header.biCompression==BI_RGB);
    CHECK(!memcmp(buf+sizeof(header),expected,sizeof(expected)));
    SDL_DestroySurface(surface);
}
#endif

int main(int argc, char **argv) {
#ifdef _WIN32
    clipboard_bitmap();
#endif
    addresses();
    placement();
    bookmarks();
    WebBrowser browsers[16];
    int n=yokipet_web_browsers(browsers,SDL_arraysize(browsers));
    CHECK(n>=0 && n<=(int)SDL_arraysize(browsers));
    for (int i=0;i<n;++i) {
        CHECK(browsers[i].id && browsers[i].name);
        for (int j=0;j<i;++j) CHECK(strcmp(browsers[i].id,browsers[j].id));
        printf("Detected: %s\n",browsers[i].name);
    }
    if (argc==2 && !strcmp(argv[1],"--preview")) return test_web_view();
    return yokipet_test_failures ? 1 : 0;
}
