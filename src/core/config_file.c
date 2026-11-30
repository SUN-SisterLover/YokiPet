#include "config_internal.h"
#include "yokipet/file.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include "windows_utf8.h"
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

static bool matches_format(yyjson_val *value, const char *expected) {
    if (yyjson_equals_str(value, expected)) return true;
    /* Older documents used the same schema with a different namespace. */
    static const char legacy_prefix[] = "bongo-cat/";
    const char *kind = strchr(expected, '/');
    const char *actual = yyjson_get_str(value);
    size_t prefix_length = sizeof(legacy_prefix) - 1;
    return kind && actual && yyjson_get_len(value) == prefix_length + strlen(kind + 1) &&
        memcmp(actual, legacy_prefix, prefix_length) == 0 &&
        strcmp(actual + prefix_length, kind + 1) == 0;
}

yyjson_doc *yokipet_config_read_document(const char *path,
    const char *format, YokiPetError *error) {
    yyjson_read_err json_error = {0};
    FILE *file = yokipet_file_open(path, "rb");
    yyjson_doc *document = file ? yyjson_read_fp(file, 0, NULL, &json_error) : NULL;
    if (file) fclose(file);
    if (!document) {
        yokipet_error_set(error, YOKIPET_ERROR_FORMAT,
            "Invalid configuration JSON: %s",
            json_error.msg ? json_error.msg : "cannot open file");
        return NULL;
    }
    yyjson_val *root = yyjson_doc_get_root(document);
    yyjson_val *format_value = yyjson_obj_get(root, "format");
    yyjson_val *version = yyjson_obj_get(root, "version");
    if (!yyjson_is_obj(root) || !matches_format(format_value, format) ||
        !yyjson_is_int(version) ||
        yyjson_get_sint(version) != YOKIPET_CONFIG_VERSION) {
        yyjson_doc_free(document);
        yokipet_error_set(error, YOKIPET_ERROR_FORMAT,
            "Unsupported configuration format; expected %s version %d",
            format, YOKIPET_CONFIG_VERSION);
        return NULL;
    }
    return document;
}

static bool sync_file(const char *path) {
#ifdef _WIN32
    wchar_t *wide = yokipet_windows_wide(path);
    HANDLE file = wide ? CreateFileW(wide, GENERIC_WRITE, FILE_SHARE_READ, NULL,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL) : INVALID_HANDLE_VALUE;
    free(wide);
    if (file == INVALID_HANDLE_VALUE) return false;
    bool result = FlushFileBuffers(file) != FALSE;
    CloseHandle(file);
    return result;
#else
    int file = open(path, O_RDONLY);
    if (file < 0) return false;
    bool result = fsync(file) == 0;
    close(file);
    return result;
#endif
}

#ifndef _WIN32
static bool sync_parent(const char *path) {
    char directory[YOKIPET_PATH_CAP];
    int length = snprintf(directory, sizeof(directory), "%s", path);
    if (length < 0 || (size_t)length >= sizeof(directory)) return false;
    char *slash = strrchr(directory, '/');
    if (!slash) snprintf(directory, sizeof(directory), ".");
    else if (slash == directory) slash[1] = '\0';
    else *slash = '\0';
    int handle = open(directory, O_RDONLY);
    if (handle < 0) return false;
    bool result = fsync(handle) == 0;
    close(handle);
    return result;
}
#endif

YokiPetResult yokipet_config_write_document(const char *path,
    yyjson_mut_doc *document, const char *description, YokiPetError *error) {
    char temporary[YOKIPET_PATH_CAP + 8];
    int length = snprintf(temporary, sizeof(temporary), "%s.tmp", path);
    if (length < 0 || (size_t)length >= sizeof(temporary))
        return YOKIPET_ERROR_ARGUMENT;
    yyjson_write_err json_error = {0};
    FILE *file = yokipet_file_open(temporary, "wb");
    bool written = file && yyjson_mut_write_fp(file, document,
        YYJSON_WRITE_PRETTY, NULL, &json_error);
    if (file && fclose(file) != 0) written = false;
    if (!written) {
        yokipet_error_set(error, YOKIPET_ERROR_IO, "Cannot write %s: %s",
            description, json_error.msg ? json_error.msg : "cannot open file");
        return YOKIPET_ERROR_IO;
    }
    if (!sync_file(temporary)) {
        yokipet_file_remove(temporary);
        yokipet_error_set(error, YOKIPET_ERROR_IO,
            "Cannot flush %s", description);
        return YOKIPET_ERROR_IO;
    }
    if (!yokipet_file_replace(temporary, path, true)) {
        yokipet_file_remove(temporary);
        yokipet_error_set(error, YOKIPET_ERROR_IO,
            "Cannot replace %s", description);
        return YOKIPET_ERROR_IO;
    }
#ifndef _WIN32
    if (!sync_parent(path)) {
        yokipet_error_set(error, YOKIPET_ERROR_IO,
            "Cannot flush configuration directory");
        return YOKIPET_ERROR_IO;
    }
#endif
    return YOKIPET_OK;
}
