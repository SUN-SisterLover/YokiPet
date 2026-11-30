#ifndef YOKIPET_JSON_H
#define YOKIPET_JSON_H

#include "yokipet/common.h"
#include <yyjson.h>

#ifdef __cplusplus
extern "C" {
#endif

yyjson_doc *yokipet_json_read_file(const char *path,
    yyjson_read_flag flags, yyjson_read_err *error);
bool yokipet_json_write_file(const char *path,
    const yyjson_mut_doc *document, yyjson_write_flag flags,
    yyjson_write_err *error);

#ifdef __cplusplus
}
#endif

#endif
