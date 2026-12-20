#include "config_internal.h"
#include "yokipet/path.h"
#include "yokipet/web_search.h"
#include <stdlib.h>
#include <string.h>

#define WEB_FORMAT "yokipet/web-search"

static const char *string_field(yyjson_val *parent, const char *key) {
    yyjson_val *value=yyjson_obj_get(parent,key);
    const char *s=yyjson_get_str(value);
    return s && strlen(s)==yyjson_get_len(value) ? s : NULL;
}

static bool read_settings(YokiPetWebBook *b, yyjson_val *root) {
    yyjson_val *list=yyjson_obj_get(root,"bookmarks");
    yyjson_val *engine=yyjson_obj_get(root,"engine");
    yyjson_val *pin=yyjson_obj_get(root,"pinned");
    const char *browser=string_field(root,"browser");
    if (!yyjson_is_uint(engine) || yyjson_get_uint(engine)>=WEB_ENGINES ||
        !yyjson_is_arr(list) || yyjson_arr_size(list)>WEB_BOOKMARK_CAP ||
        !yyjson_is_bool(pin) || !browser || strlen(browser)>=sizeof(b->browser)) return false;
    b->engine=(WebEngine)yyjson_get_uint(engine);
    b->pinned=yyjson_get_bool(pin);
    memcpy(b->browser,browser,strlen(browser)+1);
    size_t i,n;
    yyjson_val *item;
    yyjson_arr_foreach(list,i,n,item) {
        if (yokipet_web_bookmark(b,-1,string_field(item,"title"),string_field(item,"url"))!=WEB_OK)
            return false;
    }
    return true;
}

bool yokipet_web_load(YokiPetWebBook *book, const char *path) {
    uint64_t bytes=0;
    if (!book || !path || !yokipet_path_file_size(path,&bytes) || bytes>1024*1024) return false;
    YokiPetError error={0};
    yyjson_doc *doc=yokipet_config_read_document(path,WEB_FORMAT,&error);
    if (!doc) return false;
    YokiPetWebBook *next=calloc(1,sizeof(*next));
    bool ok=next && read_settings(next,yyjson_doc_get_root(doc));
    if (ok) *book=*next;
    free(next);
    yyjson_doc_free(doc);
    return ok;
}

static bool write_settings(const YokiPetWebBook *b, yyjson_mut_doc *doc) {
    yyjson_mut_val *root=yyjson_mut_obj(doc);
    yyjson_mut_doc_set_root(doc,root);
    if (!root || !yyjson_mut_obj_add_str(doc,root,"format",WEB_FORMAT) ||
        !yyjson_mut_obj_add_int(doc,root,"version",YOKIPET_CONFIG_VERSION) ||
        !yyjson_mut_obj_add_uint(doc,root,"engine",b->engine) ||
        /* Older builds require the mode field. Zero selects web results. */
        !yyjson_mut_obj_add_uint(doc,root,"mode",0) ||
        !yyjson_mut_obj_add_bool(doc,root,"pinned",b->pinned) ||
        !yyjson_mut_obj_add_str(doc,root,"browser",b->browser)) return false;
    yyjson_mut_val *list=yyjson_mut_obj_add_arr(doc,root,"bookmarks");
    if (!list) return false;
    for (int i=0; i<b->count; ++i) {
        yyjson_mut_val *item=yyjson_mut_arr_add_obj(doc,list);
        if (!item || !yyjson_mut_obj_add_str(doc,item,"title",b->items[i].title) ||
            !yyjson_mut_obj_add_str(doc,item,"url",b->items[i].url)) return false;
    }
    return true;
}

bool yokipet_web_save(const YokiPetWebBook *book, const char *path) {
    if (!book || !path || (unsigned)book->count>WEB_BOOKMARK_CAP ||
        (unsigned)book->engine>=WEB_ENGINES) return false;
    yyjson_mut_doc *doc=yyjson_mut_doc_new(NULL);
    if (!doc) return false;
    YokiPetError error={0};
    bool ok=write_settings(book,doc) && yokipet_config_write_document(path,doc,"web search",&error)==YOKIPET_OK;
    yyjson_mut_doc_free(doc);
    return ok;
}
