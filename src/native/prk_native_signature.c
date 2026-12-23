/**
 * @file prk_native_signature.c
 * @brief Pure parsing and validation for native fixture calls (#136): signatures, export names, fixture paths,
 *        argument matching, and status names.
 */
#include <stdio.h>
#include <string.h>

#include "prk_native_internal.h"

const char* prk_get_native_type_name(PrkNativeType type) {
    switch (type) {
        case PRK_NATIVE_VOID:
            return "void";
        case PRK_NATIVE_I32:
            return "i32";
        case PRK_NATIVE_U32:
            return "u32";
        case PRK_NATIVE_F64:
            return "f64";
        case PRK_NATIVE_BYTES:
            return "bytes";
        case PRK_NATIVE_OUT_BYTES:
            return "out_bytes";
        case PRK_NATIVE_INOUT_BYTES:
            return "inout_bytes";
    }
    return "unknown";
}

const char* prk_get_native_call_status_name(PrkNativeCallStatus status) {
    switch (status) {
        case PRK_NATIVE_OK:
            return "ok";
        case PRK_NATIVE_MISSING_FIXTURE:
            return "missing_fixture";
        case PRK_NATIVE_FIXTURE_LOAD_FAILED:
            return "fixture_load_failed";
        case PRK_NATIVE_MISSING_EXPORT:
            return "missing_export";
        case PRK_NATIVE_UNSUPPORTED_SIGNATURE:
            return "unsupported_signature";
        case PRK_NATIVE_ARGUMENT_MISMATCH:
            return "argument_mismatch";
        case PRK_NATIVE_INVALID_FIXTURE_PATH:
            return "invalid_fixture_path";
        case PRK_NATIVE_TIMED_OUT:
            return "timeout";
        case PRK_NATIVE_CRASHED:
            return "crash";
        case PRK_NATIVE_RUNNER_FAILED:
            return "runner_failed";
    }
    return "runner_failed";
}

/** @brief Maps a type word to its type. @return 1 when known. */
static int prk_find_native_type_by_name(const char* word, size_t length, PrkNativeType* out_type) {
    static const PrkNativeType types[] = {PRK_NATIVE_VOID,  PRK_NATIVE_I32,       PRK_NATIVE_U32,        PRK_NATIVE_F64,
                                          PRK_NATIVE_BYTES, PRK_NATIVE_OUT_BYTES, PRK_NATIVE_INOUT_BYTES};
    for (size_t index = 0; index < sizeof types / sizeof types[0]; ++index) {
        const char* const name = prk_get_native_type_name(types[index]);
        if (strlen(name) == length && strncmp(name, word, length) == 0) {
            *out_type = types[index];
            return 1;
        }
    }
    return 0;
}

/** @brief Reads one type word at @p position (after spaces) into @p out_type. @return New position or SIZE_MAX. */
static size_t prk_read_signature_type(const char* compact, size_t position, PrkNativeType* out_type) {
    const size_t start = position;
    while ((compact[position] >= 'a' && compact[position] <= 'z') ||
           (compact[position] >= '0' && compact[position] <= '9') || compact[position] == '_') {
        ++position;
    }
    if (position == start || !prk_find_native_type_by_name(compact + start, position - start, out_type)) {
        return SIZE_MAX;
    }
    return position;
}

/** @brief Removes spaces and tabs. @return 1, or 0 when @p text does not fit. */
static int prk_copy_without_spaces(const char* text, char* out_compact, size_t capacity) {
    size_t written = 0;
    for (size_t index = 0; text[index] != '\0'; ++index) {
        if (text[index] == ' ' || text[index] == '\t') {
            continue;
        }
        if (written + 1 >= capacity) {
            return 0;
        }
        out_compact[written++] = text[index];
    }
    out_compact[written] = '\0';
    return 1;
}

int prk_parse_native_signature(const char* text, PrkNativeSignature* out_signature, const char** out_problem) {
    const char* problem = NULL;
    char compact[256];
    if (out_signature == NULL) {
        if (out_problem != NULL) *out_problem = "signature output is null";
        return 0;
    }
    memset(out_signature, 0, sizeof *out_signature);
    if (text == NULL || text[0] == '\0') {
        problem = "signature is empty";
    } else if (!prk_copy_without_spaces(text, compact, sizeof compact)) {
        problem = "signature is too long";
    }
    size_t position = 0;
    if (problem == NULL) {
        position = prk_read_signature_type(compact, 0, &out_signature->return_type);
        if (position == SIZE_MAX || out_signature->return_type > PRK_NATIVE_F64) {
            problem = "return type must be void, i32, u32, or f64";
        } else if (compact[position] != '(') {
            problem = "expected '(' after the return type";
        } else {
            ++position;
        }
    }
    if (problem == NULL && compact[position] == ')') {
        ++position;
    } else if (problem == NULL) {
        for (;;) {
            PrkNativeType parameter = PRK_NATIVE_VOID;
            const size_t next = prk_read_signature_type(compact, position, &parameter);
            if (next == SIZE_MAX || parameter == PRK_NATIVE_VOID) {
                problem = "parameter type must be i32, u32, f64, bytes, out_bytes, or inout_bytes";
                break;
            }
            if (out_signature->parameter_count == PRK_NATIVE_MAX_PARAMETERS) {
                problem = "at most 3 parameters are supported";
                break;
            }
            out_signature->parameter_types[out_signature->parameter_count++] = parameter;
            position = next;
            if (compact[position] == ',') {
                ++position;
                continue;
            }
            if (compact[position] == ')') {
                ++position;
                break;
            }
            problem = "expected ',' or ')' after a parameter type";
            break;
        }
    }
    if (problem == NULL && compact[position] != '\0') {
        problem = "unexpected text after ')'";
    }
    if (out_problem != NULL) {
        *out_problem = problem != NULL ? problem : "";
    }
    return problem == NULL;
}

int prk_is_native_export_name_valid(const char* name) {
    if (name == NULL || name[0] == '\0') {
        return 0;
    }
    const char first = name[0];
    const int first_ok = (first >= 'A' && first <= 'Z') || (first >= 'a' && first <= 'z') || first == '_';
    if (!first_ok) {
        return 0;
    }
    size_t length = 1;
    for (size_t index = 1; name[index] != '\0'; ++index, ++length) {
        const char character = name[index];
        const int ok = (character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z') ||
                       (character >= '0' && character <= '9') || character == '_';
        if (!ok) {
            return 0;
        }
    }
    return length <= 128;
}

int prk_is_native_fixture_path_explicit(const char* path) {
    if (path == NULL || path[0] == '\0' || strlen(path) >= 4096) {
        return 0;
    }
    return strchr(path, '/') != NULL || strchr(path, '\\') != NULL;
}

/** @brief Checks one argument against its declared type. @return NULL when it matches, else the reason. */
static const char* prk_find_native_argument_problem(PrkNativeType declared, const PrkNativeArgument* argument) {
    if (argument->type != declared) {
        return "argument type does not match the declared parameter";
    }
    switch (declared) {
        case PRK_NATIVE_I32:
            return argument->integer < INT32_MIN || argument->integer > INT32_MAX ? "i32 argument out of range" : NULL;
        case PRK_NATIVE_U32:
            return argument->integer < 0 || argument->integer > (int64_t)UINT32_MAX ? "u32 argument out of range"
                                                                                    : NULL;
        case PRK_NATIVE_OUT_BYTES:
            return argument->integer < 0 || (uint64_t)argument->integer > PRK_NATIVE_MAX_BUFFER_BYTES
                       ? "out_bytes capacity must be between 0 and 65536"
                       : NULL;
        case PRK_NATIVE_BYTES:
        case PRK_NATIVE_INOUT_BYTES:
            if (argument->byte_count != 0 && argument->bytes == NULL) return "buffer data is null";
            return argument->byte_count > PRK_NATIVE_MAX_BUFFER_BYTES ? "buffer argument is larger than 65536 bytes"
                                                                      : NULL;
        case PRK_NATIVE_F64:
        case PRK_NATIVE_VOID:
            return NULL;
    }
    return "unknown argument type";
}

int prk_do_native_arguments_match(const PrkNativeSignature* signature, const PrkNativeArgument* arguments,
                                  size_t argument_count, const char** out_problem) {
    const char* problem = NULL;
    if (signature == NULL || signature->parameter_count > PRK_NATIVE_MAX_PARAMETERS ||
        (argument_count != 0 && arguments == NULL)) {
        problem = "invalid signature or arguments";
    } else if (argument_count != signature->parameter_count) {
        problem = "argument count does not match the declared signature";
    }
    for (size_t index = 0; problem == NULL && index < argument_count; ++index) {
        problem = prk_find_native_argument_problem(signature->parameter_types[index], &arguments[index]);
    }
    if (out_problem != NULL) {
        *out_problem = problem != NULL ? problem : "";
    }
    return problem == NULL;
}

PrkNativeCallStatus prk_classify_native_runner_end(PrkProcessOutcome process_outcome, int exit_code) {
    (void)exit_code;
    if (process_outcome == PRK_PROCESS_TIMED_OUT) {
        return PRK_NATIVE_TIMED_OUT;
    }
    if (process_outcome == PRK_PROCESS_FAILED_TO_START) {
        return PRK_NATIVE_RUNNER_FAILED;
    }
    /* Signaled, or exited without writing a response: the fixture (or its loader) crashed the runner. */
    return PRK_NATIVE_CRASHED;
}
