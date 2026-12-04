/** Byte comparisons shared by the Lua and JavaScript bindings. */
#ifndef PRK_SCRIPT_COMPARE_H
#define PRK_SCRIPT_COMPARE_H

#include <stdlib.h>
#include <string.h>
#include "proofrunkit/prk_script.h"

typedef struct PrkCompareBuffer {
    char* bytes;
    size_t size;
    size_t capacity;
    size_t limit;
    int failed;
} PrkCompareBuffer;

static void prk_compare_collect(void* sink, const char* bytes, size_t length) {
    PrkCompareBuffer* buffer = (PrkCompareBuffer*)sink;
    if (buffer->failed || length > buffer->limit - buffer->size) {
        buffer->failed = 1;
        return;
    }
    if (length == 0)
        return;
    const size_t needed = buffer->size + length;
    if (needed > buffer->capacity) {
        size_t capacity = buffer->capacity ? buffer->capacity : (buffer->limit < 16384 ? buffer->limit : 16384);
        while (capacity < needed)
            capacity = capacity > buffer->limit / 2 ? buffer->limit : capacity * 2;
        char* grown = (char*)realloc(buffer->bytes, capacity);
        if (grown == NULL) {
            buffer->failed = 1;
            return;
        }
        buffer->bytes = grown;
        buffer->capacity = capacity;
    }
    memcpy(buffer->bytes + buffer->size, bytes, length);
    buffer->size += length;
}

typedef struct PrkCompareState {
    const char* expected;
    size_t size;
    size_t offset;
    size_t line;
    size_t difference_offset;
    size_t difference_line;
    int differs;
} PrkCompareState;

static void prk_compare_receive(void* sink, const char* bytes, size_t length) {
    PrkCompareState* state = (PrkCompareState*)sink;
    for (size_t i = 0; i < length && !state->differs; ++i) {
        if (state->offset >= state->size || bytes[i] != state->expected[state->offset]) {
            state->differs = 1;
            state->difference_offset = state->offset;
            state->difference_line = state->line;
            break;
        }
        if (bytes[i] == '\n')
            ++state->line;
        ++state->offset;
    }
}

static PrkFileAccessStatus prk_compare_file(const PrkScriptHost* host, const char* path, const char* expected,
                                            size_t size, PrkCompareState* state) {
    *state = (PrkCompareState){expected, size, 0, 1, 0, 0, 0};
    PrkFileAccessStatus status = host->read_file(host->host_state, path, prk_compare_receive, state);
    if (status == PRK_FILE_ACCESS_OK && !state->differs && state->offset != size) {
        state->differs = 1;
        state->difference_offset = state->offset;
        state->difference_line = state->line;
    }
    return status;
}
#endif
