/**
 * @file prk_native_runner.c
 * @brief The isolated fixture runner (#136): "proofrunkit --internal-native-fixture" reads one request from
 *        standard input, loads the fixture in this separate process, calls the declared export, and writes one
 *        response to standard output.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#endif

#include "prk_native_internal.h"

/** @brief Largest request read from standard input. */
#define PRK_NATIVE_MAX_REQUEST_BYTES ((size_t)(3 * PRK_NATIVE_MAX_BUFFER_BYTES * 2 + 65536))

/** @brief Reads all of standard input into a malloc'd, NUL-terminated buffer. */
static char* prk_read_native_standard_input(void) {
    size_t capacity = 4096;
    size_t length = 0;
    char* buffer = (char*)malloc(capacity);
    if (buffer == NULL) {
        return NULL;
    }
    for (;;) {
        if (length + 1 >= capacity) {
            if (capacity >= PRK_NATIVE_MAX_REQUEST_BYTES) {
                break;
            }
            capacity *= 2;
            char* const grown = (char*)realloc(buffer, capacity);
            if (grown == NULL) {
                free(buffer);
                return NULL;
            }
            buffer = grown;
        }
        const size_t count = fread(buffer + length, 1, capacity - length - 1, stdin);
        length += count;
        if (count == 0) {
            break;
        }
    }
    buffer[length] = '\0';
    return buffer;
}

#if !defined(_WIN32)
/** @brief Reports that no fixture was started: without the watch, a hanging one could outlive its parent. */
static int prk_refuse_unwatched_fixture(void) {
    PrkNativeCallResult result;
    memset(&result, 0, sizeof result);
    result.status = PRK_NATIVE_RUNNER_FAILED;
    snprintf(result.message, sizeof result.message, "isolated fixture runner could not watch its parent process");
    prk_write_native_response(stdout, &result);
    return 0;
}
#endif

int prk_run_native_fixture_runner(void) {
#if defined(_WIN32)
    /* No crash dialogs: a crashing fixture must end the runner promptly so the parent can report it. */
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#else
    if (!prk_start_native_parent_watch()) {
        return prk_refuse_unwatched_fixture();
    }
#endif
    char* const text = prk_read_native_standard_input();
    PrkNativeCallResult result;
    memset(&result, 0, sizeof result);
    PrkNativeRequest request;
    if (text == NULL || !prk_parse_native_request(text, &request)) {
        result.status = PRK_NATIVE_RUNNER_FAILED;
        snprintf(result.message, sizeof result.message, "isolated fixture runner received a malformed request");
        prk_write_native_response(stdout, &result);
        free(text);
        return 0;
    }
    free(text);
    prk_execute_native_fixture_call(request.library, request.export_name, request.signature, request.arguments,
                                    request.argument_count, &result);
    prk_write_native_response(stdout, &result);
    prk_release_native_call_result(&result);
    prk_release_native_request(&request);
    return 0;
}
