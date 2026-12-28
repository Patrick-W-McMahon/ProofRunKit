/**
 * @file prk_js_files.c
 * @brief prk.listFiles and prk.glob for JavaScript test scripts (#148).
 *
 *   const files = prk.listFiles("src", {recursive: true, pattern: "*.c", includeDirectories: false});
 *   const matches = prk.glob("src/sub/*.c", {includeDirectories: false});
 *
 * Directory enumeration goes strictly through PrkScriptHost.list_directory. QuickJS reports memory
 * exhaustion via JS_EXCEPTION without longjmp, so entries can be appended directly to the result Array.
 */
#include <string.h>

#include "prk_js_internal.h"

/** @brief Maximum length of a static directory prefix buffer for prk.glob. */
#define PRK_GLOB_DIRECTORY_CAPACITY 4096

/** @brief Sink collecting matching paths into a QuickJS Array. */
typedef struct PrkJsPathSink {
    JSContext* context;
    JSValue array;
    uint32_t count;
    const char* root_directory;
    const char* pattern;
    int has_exception;
} PrkJsPathSink;

static JSValue prk_throw_js_dir_error(JSContext* context, const char* function_name, const char* path,
                                      PrkFileAccessStatus status) {
    if (status == PRK_FILE_ACCESS_DENIED) {
        return JS_ThrowTypeError(context,
                                 "%s: access denied for '%s' (only relative paths inside the working directory)",
                                 function_name, path);
    }
    return JS_ThrowTypeError(context, "%s: '%s': %s", function_name, path, prk_get_file_access_status_name(status));
}

static int prk_read_js_bool_option(JSContext* context, JSValueConst options, const char* key, const char* api_name,
                                   int* out_value) {
    JSValue value = JS_GetPropertyStr(context, options, key);
    if (JS_IsException(value)) {
        return -1;
    }
    int status = 0;
    if (JS_IsBool(value)) {
        *out_value = JS_ToBool(context, value) > 0;
    } else if (!JS_IsUndefined(value)) {
        JS_ThrowTypeError(context, "%s: %s must be a boolean", api_name, key);
        status = -1;
    }
    JS_FreeValue(context, value);
    return status;
}

static int prk_read_js_pattern_option(JSContext* context, JSValueConst options, const char* api_name,
                                      const char** out_pattern) {
    JSValue value = JS_GetPropertyStr(context, options, "pattern");
    if (JS_IsException(value)) {
        return -1;
    }
    int status = 0;
    if (JS_IsString(value)) {
        size_t length = 0;
        const char* const text = JS_ToCStringLen(context, &length, value);
        if (text == NULL) {
            status = -1;
        } else if (memchr(text, '\0', length) != NULL) {
            JS_FreeCString(context, text);
            JS_ThrowTypeError(context, "%s: pattern contains NUL", api_name);
            status = -1;
        } else if (length == 0) {
            JS_FreeCString(context, text);
            JS_ThrowTypeError(context, "%s: pattern must not be empty", api_name);
            status = -1;
        } else {
            *out_pattern = text;
        }
    } else if (!JS_IsUndefined(value)) {
        JS_ThrowTypeError(context, "%s: pattern must be a string", api_name);
        status = -1;
    }
    JS_FreeValue(context, value);
    return status;
}

static int prk_receive_js_dir_entry(void* sink_pointer, const char* path, size_t length) {
    PrkJsPathSink* const sink = (PrkJsPathSink*)sink_pointer;
    if (sink->has_exception || path == NULL || length == 0) {
        return 0;
    }
    if (!prk_match_directory_entry(sink->root_directory, sink->pattern, path)) {
        return 1;
    }
    JSValue item = JS_NewStringLen(sink->context, path, length);
    if (JS_IsException(item) || JS_DefinePropertyValueUint32(sink->context, sink->array, sink->count, item,
                                                             JS_PROP_C_W_E) < 0) {
        sink->has_exception = 1;
        return 0;
    }
    ++sink->count;
    return 1;
}

static JSValue prk_run_js_directory_list(JSContext* context, const char* api_name, const char* directory,
                                         const char* pattern, const PrkDirectoryListOptions* options,
                                         int allow_missing_root) {
    const PrkJsScript* const script = prk_find_js_script(context);
    if (script->host.list_directory == NULL) {
        return JS_ThrowTypeError(context, "%s: file access is not available in this host", api_name);
    }

    JSValue array = JS_NewArray(context);
    if (JS_IsException(array)) {
        return JS_EXCEPTION;
    }
    PrkJsPathSink sink = {context, array, 0, directory, pattern, 0};
    const PrkFileAccessStatus status =
        script->host.list_directory(script->host.host_state, directory, options, &prk_receive_js_dir_entry, &sink);
    if (sink.has_exception) {
        JS_FreeValue(context, array);
        return JS_EXCEPTION;
    }
    if (status == PRK_FILE_ACCESS_NOT_FOUND && allow_missing_root) {
        return array;
    }
    if (status != PRK_FILE_ACCESS_OK) {
        JS_FreeValue(context, array);
        return prk_throw_js_dir_error(context, api_name, directory, status);
    }
    return array;
}

/** @brief prk.listFiles(path [, options]) -> string[]. */
static JSValue prk_js_list_files(JSContext* context, JSValueConst this_value, int argc, JSValueConst* argv) {
    (void)this_value;
    if (argc < 1 || !JS_IsString(argv[0])) {
        return JS_ThrowTypeError(context, "prk.listFiles(path, options) needs a path string");
    }
    size_t path_length = 0;
    const char* const path = JS_ToCStringLen(context, &path_length, argv[0]);
    if (path == NULL) {
        return JS_EXCEPTION;
    }
    if (memchr(path, '\0', path_length) != NULL) {
        JS_FreeCString(context, path);
        return JS_ThrowTypeError(context, "prk.listFiles: path contains NUL");
    }

    PrkDirectoryListOptions options = {0, 0};
    const char* pattern = NULL;
    int parse_status = 0;
    if (argc >= 2 && !JS_IsUndefined(argv[1]) && !JS_IsNull(argv[1])) {
        if (!JS_IsObject(argv[1]) || JS_IsArray(argv[1])) {
            JS_FreeCString(context, path);
            return JS_ThrowTypeError(context, "prk.listFiles: options must be an object");
        }
        static const char* const known[] = {"recursive", "pattern", "includeDirectories", NULL};
        parse_status = prk_check_js_option_keys(context, argv[1], known, "prk.listFiles");
        if (parse_status == 0) {
            parse_status =
                prk_read_js_bool_option(context, argv[1], "recursive", "prk.listFiles", &options.is_recursive);
        }
        if (parse_status == 0) {
            parse_status = prk_read_js_bool_option(context, argv[1], "includeDirectories", "prk.listFiles",
                                                   &options.include_directories);
        }
        if (parse_status == 0) {
            parse_status = prk_read_js_pattern_option(context, argv[1], "prk.listFiles", &pattern);
        }
    }

    JSValue result = parse_status == 0
                         ? prk_run_js_directory_list(context, "prk.listFiles", path, pattern, &options, 0)
                         : JS_EXCEPTION;
    if (pattern != NULL) {
        JS_FreeCString(context, pattern);
    }
    JS_FreeCString(context, path);
    return result;
}

/** @brief prk.glob(pattern [, options]) -> string[]. */
static JSValue prk_js_glob(JSContext* context, JSValueConst this_value, int argc, JSValueConst* argv) {
    (void)this_value;
    if (argc < 1 || !JS_IsString(argv[0])) {
        return JS_ThrowTypeError(context, "prk.glob(pattern, options) needs a pattern string");
    }
    size_t pattern_length = 0;
    const char* const pattern = JS_ToCStringLen(context, &pattern_length, argv[0]);
    if (pattern == NULL) {
        return JS_EXCEPTION;
    }
    if (memchr(pattern, '\0', pattern_length) != NULL) {
        JS_FreeCString(context, pattern);
        return JS_ThrowTypeError(context, "prk.glob: pattern contains NUL");
    }

    PrkDirectoryListOptions options = {0, 0};
    int parse_status = 0;
    if (argc >= 2 && !JS_IsUndefined(argv[1]) && !JS_IsNull(argv[1])) {
        if (!JS_IsObject(argv[1]) || JS_IsArray(argv[1])) {
            JS_FreeCString(context, pattern);
            return JS_ThrowTypeError(context, "prk.glob: options must be an object");
        }
        static const char* const known[] = {"includeDirectories", NULL};
        parse_status = prk_check_js_option_keys(context, argv[1], known, "prk.glob");
        if (parse_status == 0) {
            parse_status = prk_read_js_bool_option(context, argv[1], "includeDirectories", "prk.glob",
                                                   &options.include_directories);
        }
    }

    JSValue result = JS_EXCEPTION;
    if (parse_status == 0) {
        char directory[PRK_GLOB_DIRECTORY_CAPACITY];
        const char* relative_pattern = NULL;
        int is_recursive = 0;
        if (!prk_split_glob_pattern(pattern, directory, sizeof directory, &relative_pattern, &is_recursive)) {
            result = prk_throw_js_dir_error(context, "prk.glob", pattern, PRK_FILE_ACCESS_DENIED);
        } else {
            options.is_recursive = is_recursive;
            result = prk_run_js_directory_list(context, "prk.glob", directory, relative_pattern, &options, 1);
        }
    }
    JS_FreeCString(context, pattern);
    return result;
}

int prk_add_js_files_api(JSContext* context, JSValueConst prk) {
    static const JSCFunctionListEntry functions[] = {
        JS_CFUNC_DEF("listFiles", 2, prk_js_list_files),
        JS_CFUNC_DEF("glob", 2, prk_js_glob),
    };
    return JS_SetPropertyFunctionList(context, prk, functions, (int)(sizeof functions / sizeof functions[0]));
}
