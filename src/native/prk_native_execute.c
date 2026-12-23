/**
 * @file prk_native_execute.c
 * @brief Loads a fixture library inside the isolated runner and calls one declared export (#136).
 *
 * POSIX uses dlopen/dlsym; Windows uses LoadLibraryExW/GetProcAddress. The fixture path must be explicit
 * (contain a path separator), so the system library search never selects an unrelated library.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <dlfcn.h>
#endif

#include "prk_native_internal.h"

/** @brief A loaded library, closed by prk_close_native_library. */
typedef struct NativeLibrary {
#if defined(_WIN32)
    HMODULE handle;
#else
    void* handle;
#endif
} NativeLibrary;

/** @brief Reports whether the file at @p path exists and is readable. */
static int prk_does_native_fixture_file_exist(const char* path) {
    FILE* const file = fopen(path, "rb");
    if (file == NULL) {
        return 0;
    }
    fclose(file);
    return 1;
}

#if defined(_WIN32)
/** @brief Converts UTF-8 to a malloc'd UTF-16 string. @return NULL on failure. */
static wchar_t* prk_convert_utf8_to_utf16(const char* text) {
    const int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, NULL, 0);
    if (length <= 0) {
        return NULL;
    }
    wchar_t* const wide = (wchar_t*)malloc((size_t)length * sizeof *wide);
    if (wide != NULL && MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, wide, length) <= 0) {
        free(wide);
        return NULL;
    }
    return wide;
}
#endif

/** @brief Loads @p path. @return 1 on success. */
static int prk_open_native_library(const char* path, NativeLibrary* out_library) {
#if defined(_WIN32)
    wchar_t* const wide = prk_convert_utf8_to_utf16(path);
    if (wide == NULL) {
        return 0;
    }
    /* Resolve an absolute path so LOAD_WITH_ALTERED_SEARCH_PATH finds the fixture's own dependencies beside it. */
    wchar_t absolute[4096];
    const DWORD length = GetFullPathNameW(wide, (DWORD)(sizeof absolute / sizeof absolute[0]), absolute, NULL);
    const wchar_t* const load_path = length > 0 && length < sizeof absolute / sizeof absolute[0] ? absolute : wide;
    out_library->handle = LoadLibraryExW(load_path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    free(wide);
    return out_library->handle != NULL;
#else
    out_library->handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    return out_library->handle != NULL;
#endif
}

/** @brief Finds export @p name. On Windows x86, cdecl exports may be decorated with a leading underscore. */
static void* prk_find_native_export(const NativeLibrary* library, const char* name) {
#if defined(_WIN32)
    FARPROC address = GetProcAddress(library->handle, name);
#if defined(_M_IX86)
    if (address == NULL) {
        char decorated[132];
        snprintf(decorated, sizeof decorated, "_%s", name);
        address = GetProcAddress(library->handle, decorated);
    }
#endif
    void* symbol = NULL;
    memcpy(&symbol, &address, sizeof symbol < sizeof address ? sizeof symbol : sizeof address);
    return symbol;
#else
    return dlsym(library->handle, name);
#endif
}

static void prk_close_native_library(NativeLibrary* library) {
    if (library->handle != NULL) {
#if defined(_WIN32)
        FreeLibrary(library->handle);
#else
        dlclose(library->handle);
#endif
        library->handle = NULL;
    }
}

/** @brief Sets a failure status and message. */
static void prk_set_native_failure(PrkNativeCallResult* result, PrkNativeCallStatus status, const char* message,
                                   const char* detail) {
    result->status = status;
    snprintf(result->message, sizeof result->message, "%s%s%s", message, detail != NULL ? ": " : "",
             detail != NULL ? detail : "");
}

void prk_execute_native_fixture_call(const char* library, const char* export_name, const char* signature,
                                     const PrkNativeArgument* arguments, size_t argument_count,
                                     PrkNativeCallResult* out_result) {
    memset(out_result, 0, sizeof *out_result);
    PrkNativeSignature parsed;
    const char* problem = NULL;
    if (!prk_is_native_export_name_valid(export_name)) {
        prk_set_native_failure(out_result, PRK_NATIVE_UNSUPPORTED_SIGNATURE, "export must be a plain C identifier",
                               NULL);
        return;
    }
    if (!prk_parse_native_signature(signature, &parsed, &problem)) {
        prk_set_native_failure(out_result, PRK_NATIVE_UNSUPPORTED_SIGNATURE, "unsupported signature", problem);
        return;
    }
    if (!prk_do_native_arguments_match(&parsed, arguments, argument_count, &problem)) {
        prk_set_native_failure(out_result, PRK_NATIVE_ARGUMENT_MISMATCH, "arguments do not match signature", problem);
        return;
    }
    if (!prk_is_native_fixture_path_explicit(library)) {
        prk_set_native_failure(out_result, PRK_NATIVE_INVALID_FIXTURE_PATH,
                               "fixture path must be an explicit file path containing '/' or '\\'", library);
        return;
    }
    if (!prk_does_native_fixture_file_exist(library)) {
        prk_set_native_failure(out_result, PRK_NATIVE_MISSING_FIXTURE, "fixture not found", library);
        return;
    }
    NativeLibrary loaded = {NULL};
    if (!prk_open_native_library(library, &loaded)) {
        prk_set_native_failure(out_result, PRK_NATIVE_FIXTURE_LOAD_FAILED, "fixture could not be loaded", library);
        return;
    }
    void* const symbol = prk_find_native_export(&loaded, export_name);
    if (symbol == NULL) {
        prk_set_native_failure(out_result, PRK_NATIVE_MISSING_EXPORT, "export not found", export_name);
        prk_close_native_library(&loaded);
        return;
    }
    fflush(stdout);
    if (prk_invoke_native_function(symbol, &parsed, arguments, out_result) != 0) {
        prk_set_native_failure(out_result, PRK_NATIVE_UNSUPPORTED_SIGNATURE, "unsupported signature form", signature);
    } else {
        out_result->status = PRK_NATIVE_OK;
    }
    fflush(stdout);
    prk_close_native_library(&loaded);
}
