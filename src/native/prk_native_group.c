/**
 * @file prk_native_group.c
 * @brief Parent side of grouped native cases: builds the request, makes one isolated call, and checks the receipt.
 *
 * The receipt comes from another process that may have gone wrong, so every line must be exactly what the request
 * calls for. Case results are handed out only after the last byte has been checked.
 */
#include "proofrunkit/prk_native_group.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PRK_GROUP_PROTOCOL_ONLY
#include "prk_native_internal.h"
#include "proofrunkit/prk_group.h"

/* ------------------------------------------------------------------ names */

/** @brief Length of the UTF-8 character at @p text, or 0 when it is not well-formed. NUL ends every check. */
static size_t prk_measure_utf8_character(const unsigned char* text) {
    const unsigned char lead = text[0];
    if (lead < 0x80) {
        return 1;
    }
    const size_t length = lead >= 0xc2 && lead <= 0xdf   ? 2
                          : lead >= 0xe0 && lead <= 0xef ? 3
                          : lead >= 0xf0 && lead <= 0xf4 ? 4
                                                         : 0;
    for (size_t index = 1; index < length; ++index) {
        if ((text[index] & 0xc0u) != 0x80u) {
            return 0;
        }
    }
    if ((lead == 0xe0 && text[1] < 0xa0) || (lead == 0xed && text[1] > 0x9f) || (lead == 0xf0 && text[1] < 0x90) ||
        (lead == 0xf4 && text[1] > 0x8f)) {
        return 0; /* Overlong, surrogate, or past U+10FFFF. */
    }
    return length;
}

/** @brief Returns why @p name cannot be a case name, or NULL. */
static const char* prk_find_name_problem(const char* name) {
    if (name == NULL || name[0] == '\0') {
        return "a case name must not be empty";
    }
    size_t length = 0;
    while (name[length] != '\0') {
        const size_t character = prk_measure_utf8_character((const unsigned char*)name + length);
        if (character == 0 || (unsigned char)name[length] < 0x20 || name[length] == 0x7f) {
            return "a case name must be UTF-8 text without control characters";
        }
        length += character;
        if (length > PRK_GROUP_MAX_NAME_BYTES) {
            return "a case name must not be longer than 200 bytes";
        }
    }
    return NULL;
}

const char* prk_find_native_group_name_problem(const char* const* case_names, size_t case_count, size_t* out_index) {
    size_t unused = 0;
    size_t* const bad_index = out_index != NULL ? out_index : &unused;
    *bad_index = 0;
    if (case_names == NULL || case_count == 0) {
        return "a group needs at least one case";
    }
    if (case_count > PRK_GROUP_MAX_CASES) {
        *bad_index = PRK_GROUP_MAX_CASES;
        return "a group can have at most 128 cases";
    }
    for (size_t index = 0; index < case_count; ++index) {
        *bad_index = index;
        const char* const problem = prk_find_name_problem(case_names[index]);
        if (problem != NULL) {
            return problem;
        }
        for (size_t earlier = 0; earlier < index; ++earlier) {
            if (strcmp(case_names[earlier], case_names[index]) == 0) {
                return "a case name is listed twice";
            }
        }
    }
    *bad_index = 0;
    return NULL;
}

/* ------------------------------------------------------------------ receipt */

/** @brief Unread part of a receipt. */
typedef struct PrkReceiptReader {
    const char* cursor;
    const char* end;
} PrkReceiptReader;

/** @brief Consumes @p text. @return 1 when the receipt goes on with exactly that. */
static int prk_take_text(PrkReceiptReader* reader, const char* text) {
    const size_t length = strlen(text);
    if ((size_t)(reader->end - reader->cursor) < length || memcmp(reader->cursor, text, length) != 0) {
        return 0;
    }
    reader->cursor += length;
    return 1;
}

/** @brief Consumes a decimal number without sign or leading zeros, and the @p delimiter after it. @return 1 or 0. */
static int prk_take_number(PrkReceiptReader* reader, char delimiter, uint32_t* out_number) {
    const char* const first = reader->cursor;
    uint64_t number = 0;
    while (reader->cursor < reader->end && *reader->cursor >= '0' && *reader->cursor <= '9') {
        number = number * 10 + (uint64_t)(*reader->cursor++ - '0');
        if (number > UINT32_MAX) {
            return 0;
        }
    }
    const size_t length = (size_t)(reader->cursor - first);
    if (length == 0 || (length > 1 && *first == '0') || reader->cursor == reader->end ||
        *reader->cursor != delimiter) {
        return 0;
    }
    ++reader->cursor;
    *out_number = (uint32_t)number;
    return 1;
}

/** @brief Consumes the message line. Bytes that are no UTF-8 become '?', so that reports stay valid. @return 1 or 0. */
static int prk_take_message(PrkReceiptReader* reader, char* out_message) {
    const char* const newline =
        (const char*)memchr(reader->cursor, '\n', (size_t)(reader->end - reader->cursor));
    if (newline == NULL || (size_t)(newline - reader->cursor) > PRK_GROUP_MAX_MESSAGE_BYTES) {
        return 0;
    }
    const size_t length = (size_t)(newline - reader->cursor);
    memcpy(out_message, reader->cursor, length);
    out_message[length] = '\0';
    for (size_t index = 0; index < length;) {
        const size_t character = prk_measure_utf8_character((const unsigned char*)out_message + index);
        if ((unsigned char)out_message[index] < 0x20 || out_message[index] == 0x7f) {
            return 0;
        }
        if (character == 0) {
            out_message[index] = '?';
        }
        index += character != 0 ? character : 1;
    }
    reader->cursor = newline + 1;
    return 1;
}

/** @brief Checks that the outcome letter agrees with the counts and the message. @return 1 or 0. */
static int prk_read_outcome(char letter, PrkNativeGroupCaseResult* result) {
    const int has_message = result->message[0] != '\0';
    if (letter == 'P') {
        result->outcome = PRK_NATIVE_GROUP_PASSED;
        return result->assertion_count != 0 && result->failure_count == 0 && !has_message;
    }
    if (letter == 'S') {
        result->outcome = PRK_NATIVE_GROUP_SKIPPED;
        return result->failure_count == 0;
    }
    result->outcome = PRK_NATIVE_GROUP_FAILED;
    return letter == 'F' && has_message && (result->failure_count != 0 || result->assertion_count == 0);
}

const char* prk_read_native_group_receipt(const char* text, size_t length, const char* const* case_names,
                                          size_t case_count, PrkNativeGroupCaseResult* out_cases,
                                          size_t* out_listed_count) {
    PrkReceiptReader reader = {text, text + length};
    uint32_t count = 0;
    uint32_t listed = 0;
    if (!prk_take_text(&reader, PRK_GROUP_RECEIPT_HEADER " ")) {
        return "the export returned without writing a receipt";
    }
    if (!prk_take_number(&reader, ' ', &count) || !prk_take_number(&reader, '\n', &listed) || count != case_count ||
        listed < count || listed > PRK_GROUP_MAX_LISTED_CASES) {
        return "the receipt has the wrong number of cases";
    }
    for (size_t index = 0; index < case_count; ++index) {
        PrkNativeGroupCaseResult* const result = &out_cases[index];
        uint32_t number = 0;
        if (!prk_take_text(&reader, "case ") || !prk_take_number(&reader, ' ', &number) || number != index ||
            reader.end - reader.cursor < 2 || reader.cursor[1] != ' ') {
            return "the receipt is incomplete or out of order";
        }
        const char letter = reader.cursor[0];
        reader.cursor += 2;
        if (!prk_take_number(&reader, ' ', &result->assertion_count) ||
            !prk_take_number(&reader, '\n', &result->failure_count)) {
            return "the receipt has a bad count";
        }
        if (!prk_take_text(&reader, case_names[index]) || !prk_take_text(&reader, "\n")) {
            return "the receipt names another case than requested";
        }
        if (!prk_take_message(&reader, result->message)) {
            return "the receipt has a bad message";
        }
        if (!prk_read_outcome(letter, result)) {
            return "the receipt has an outcome that does not fit its counts";
        }
    }
    if (!prk_take_text(&reader, "end ") || !prk_take_number(&reader, '\n', &count) || count != case_count) {
        return "the receipt has no end";
    }
    for (; reader.cursor < reader.end; ++reader.cursor) {
        if (*reader.cursor != '\0') {
            return "the receipt goes on after its end";
        }
    }
    *out_listed_count = listed;
    return NULL;
}

/* ------------------------------------------------------------------ call */

/** @brief Fills the zeroed @p buffer with the request. The checked names always fit. */
static void prk_write_native_group_request(char* buffer, const char* const* case_names, size_t case_count) {
    size_t used = (size_t)snprintf(buffer, PRK_GROUP_BUFFER_BYTES, PRK_GROUP_REQUEST_HEADER " %zu\n", case_count);
    for (size_t index = 0; index < case_count; ++index) {
        used += (size_t)snprintf(buffer + used, PRK_GROUP_BUFFER_BYTES - used, "%s\n", case_names[index]);
    }
    (void)snprintf(buffer + used, PRK_GROUP_BUFFER_BYTES - used, "end\n");
}

/** @brief Describes a return value other than PRK_GROUP_OK. */
static void prk_describe_group_refusal(int64_t code, const char* const* case_names, size_t case_count,
                                       PrkNativeGroupResult* result) {
    const int64_t unknown = code - PRK_GROUP_UNKNOWN_CASE;
    result->status = PRK_NATIVE_GROUP_FIXTURE_REJECTED;
    if (unknown >= 0 && unknown < (int64_t)case_count) {
        result->status = PRK_NATIVE_GROUP_UNKNOWN_CASE;
        (void)snprintf(result->message, sizeof result->message, "the fixture has no case named '%s'; no case ran",
                       case_names[unknown]);
    } else if (code == PRK_GROUP_BAD_CASE_LIST) {
        (void)snprintf(result->message, sizeof result->message,
                       "the fixture's case list is empty, too long, or has a bad or repeated name; no case ran");
    } else {
        (void)snprintf(result->message, sizeof result->message, "the fixture refused the request (code %lld)",
                       (long long)code);
    }
}

/** @brief Turns a finished isolated call into case results or a failed group. */
static PrkStatus prk_read_native_group_call(const PrkNativeCallResult* call, const char* const* case_names,
                                            size_t case_count, PrkNativeGroupResult* result) {
    result->call_status = call->status;
    result->elapsed_ms = call->elapsed_ms;
    if (call->status != PRK_NATIVE_OK) {
        result->status = PRK_NATIVE_GROUP_CALL_FAILED;
        (void)snprintf(result->message, sizeof result->message, "%s", call->message);
        return PRK_STATUS_OK;
    }
    if (call->return_type == PRK_NATIVE_I32 && call->integer_return != PRK_GROUP_OK) {
        prk_describe_group_refusal(call->integer_return, case_names, case_count, result);
        return PRK_STATUS_OK;
    }
    PrkNativeGroupCaseResult* const cases = (PrkNativeGroupCaseResult*)calloc(case_count, sizeof *cases);
    if (cases == NULL) {
        return PRK_STATUS_OUT_OF_MEMORY;
    }
    const char* const problem =
        call->return_type != PRK_NATIVE_I32 || call->output == NULL || call->output_length != PRK_GROUP_BUFFER_BYTES
            ? "the isolated call returned no complete buffer"
            : prk_read_native_group_receipt((const char*)call->output, call->output_length, case_names, case_count,
                                            cases, &result->listed_case_count);
    if (problem != NULL) {
        free(cases);
        result->status = PRK_NATIVE_GROUP_INVALID_RECEIPT;
        (void)snprintf(result->message, sizeof result->message, "%s", problem);
        return PRK_STATUS_OK;
    }
    result->cases = cases;
    result->case_count = case_count;
    return PRK_STATUS_OK;
}

PrkStatus prk_call_native_group(PrkProcessRunner runner, const char* runner_executable, const char* library,
                                const char* export_name, const char* const* case_names, size_t case_count,
                                uint64_t timeout_ms, PrkNativeGroupResult* out_result) {
    if (out_result == NULL) {
        return PRK_STATUS_INVALID_ARGUMENT;
    }
    memset(out_result, 0, sizeof *out_result);
    size_t bad_index = 0;
    const char* const problem = prk_find_native_group_name_problem(case_names, case_count, &bad_index);
    if (problem != NULL) {
        out_result->status = PRK_NATIVE_GROUP_INVALID_REQUEST;
        (void)snprintf(out_result->message, sizeof out_result->message, "%s (case %zu)", problem, bad_index + 1);
        return PRK_STATUS_OK;
    }
    char* const buffer = (char*)calloc(1, PRK_GROUP_BUFFER_BYTES);
    if (buffer == NULL) {
        return PRK_STATUS_OUT_OF_MEMORY;
    }
    prk_write_native_group_request(buffer, case_names, case_count);
    PrkNativeArgument argument;
    memset(&argument, 0, sizeof argument);
    argument.type = PRK_NATIVE_INOUT_BYTES;
    argument.bytes = (const unsigned char*)buffer;
    argument.byte_count = PRK_GROUP_BUFFER_BYTES;
    PrkNativeCallResult call;
    memset(&call, 0, sizeof call);
    PrkStatus status = prk_call_native_fixture(runner, runner_executable, library, export_name, "i32(inout_bytes)",
                                               &argument, 1, timeout_ms, &call);
    free(buffer);
    if (status == PRK_STATUS_OK) {
        status = prk_read_native_group_call(&call, case_names, case_count, out_result);
    }
    prk_release_native_call_result(&call);
    return status;
}

void prk_release_native_group_result(PrkNativeGroupResult* result) {
    if (result != NULL) {
        free(result->cases);
        memset(result, 0, sizeof *result);
    }
}

const char* prk_get_native_group_status_name(const PrkNativeGroupResult* result) {
    switch (result->status) {
        case PRK_NATIVE_GROUP_OK:
            return "ok";
        case PRK_NATIVE_GROUP_CALL_FAILED:
            return prk_get_native_call_status_name(result->call_status);
        case PRK_NATIVE_GROUP_INVALID_REQUEST:
            return "invalid_request";
        case PRK_NATIVE_GROUP_UNKNOWN_CASE:
            return "unknown_case";
        case PRK_NATIVE_GROUP_FIXTURE_REJECTED:
            return "fixture_rejected";
        case PRK_NATIVE_GROUP_INVALID_RECEIPT:
            return "invalid_receipt";
    }
    return "unknown";
}

const char* prk_get_native_group_outcome_name(PrkNativeGroupOutcome outcome) {
    return outcome == PRK_NATIVE_GROUP_PASSED ? "passed" : outcome == PRK_NATIVE_GROUP_SKIPPED ? "skipped" : "failed";
}
