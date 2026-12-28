#define _POSIX_C_SOURCE 200809L
/**
 * @file prk_native_protocol.c
 * @brief Text protocol between ProofRunKit and its isolated native fixture runner (#136).
 *
 * Request (standard input of the runner), one field per line, text fields hex-encoded:
 *   PRKNF1
 *   library <hex path>
 *   export <hex name>
 *   signature <hex text>
 *   arg i32 <decimal>          (or u32, or f64 as a decimal)
 *   arg bytes <hex>            (or inout_bytes)
 *   arg out_bytes <capacity>
 *   end
 * Response (standard output of the runner); fixture output printed before it is ignored:
 *   PRKNF1
 *   status <name>
 *   return <i32|u32|f64> <value>     (only when status is ok and the return type is not void)
 *   output <hex>                     (only when there are buffer outputs)
 *   message <hex>
 *   end
 */
#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "prk_native_internal.h"

/** @brief Appends @p bytes as lowercase hex to @p out. */
static void prk_write_hex(FILE* out, const void* bytes, size_t length) {
    static const char digits[] = "0123456789abcdef";
    const unsigned char* const data = (const unsigned char*)bytes;
    for (size_t index = 0; index < length; ++index) {
        fputc(digits[data[index] >> 4], out);
        fputc(digits[data[index] & 0x0F], out);
    }
    if (length == 0) {
        fputs("-", out);
    }
}

/** @brief Value of one hex digit, or -1. */
static int prk_read_hex_digit(char character) {
    if (character >= '0' && character <= '9') {
        return character - '0';
    }
    if (character >= 'a' && character <= 'f') {
        return character - 'a' + 10;
    }
    return -1;
}

/** @brief Decodes hex text into a malloc'd, NUL-terminated buffer. "-" is empty. @return NULL on bad input or OOM. */
static unsigned char* prk_decode_hex(const char* text, size_t* out_length) {
    *out_length = 0;
    if (strcmp(text, "-") == 0) {
        unsigned char* const empty = (unsigned char*)calloc(1, 1);
        return empty;
    }
    const size_t length = strlen(text);
    if (length == 0 || length % 2 != 0) {
        return NULL;
    }
    unsigned char* const decoded = (unsigned char*)malloc(length / 2 + 1);
    if (decoded == NULL) {
        return NULL;
    }
    for (size_t index = 0; index < length; index += 2) {
        const int high = prk_read_hex_digit(text[index]);
        const int low = prk_read_hex_digit(text[index + 1]);
        if (high < 0 || low < 0) {
            free(decoded);
            return NULL;
        }
        decoded[index / 2] = (unsigned char)(high * 16 + low);
    }
    decoded[length / 2] = '\0';
    *out_length = length / 2;
    return decoded;
}

static void prk_write_hex_field(FILE* out, const char* key, const char* text) {
    fprintf(out, "%s ", key);
    prk_write_hex(out, text != NULL ? text : "", text != NULL ? strlen(text) : 0);
    fputc('\n', out);
}

/** @brief Growable text buffer for building a request in memory. */
typedef struct NativeTextBuffer {
    char* text;
    size_t length;
    size_t capacity;
    int failed;
} NativeTextBuffer;

/** @brief Appends @p length bytes to @p buffer. */
static void prk_append_native_text(NativeTextBuffer* buffer, const char* bytes, size_t length) {
    if (buffer->failed) {
        return;
    }
    if (buffer->length + length + 1 > buffer->capacity) {
        size_t capacity = buffer->capacity != 0 ? buffer->capacity : 256;
        while (capacity < buffer->length + length + 1) {
            capacity *= 2;
        }
        char* const grown = (char*)realloc(buffer->text, capacity);
        if (grown == NULL) {
            buffer->failed = 1;
            return;
        }
        buffer->text = grown;
        buffer->capacity = capacity;
    }
    memcpy(buffer->text + buffer->length, bytes, length);
    buffer->length += length;
    buffer->text[buffer->length] = '\0';
}

static void prk_append_native_line(NativeTextBuffer* buffer, const char* text) {
    prk_append_native_text(buffer, text, strlen(text));
}

/** @brief Appends @p bytes as lowercase hex, or "-" when empty. */
static void prk_append_native_hex(NativeTextBuffer* buffer, const void* bytes, size_t length) {
    static const char digits[] = "0123456789abcdef";
    const unsigned char* const data = (const unsigned char*)bytes;
    if (length == 0) {
        prk_append_native_text(buffer, "-", 1);
        return;
    }
    for (size_t index = 0; index < length; ++index) {
        const char pair[2] = {digits[data[index] >> 4], digits[data[index] & 0x0F]};
        prk_append_native_text(buffer, pair, 2);
    }
}

static void prk_append_hex_field(NativeTextBuffer* buffer, const char* key, const char* text) {
    prk_append_native_line(buffer, key);
    prk_append_native_text(buffer, " ", 1);
    prk_append_native_hex(buffer, text != NULL ? text : "", text != NULL ? strlen(text) : 0);
    prk_append_native_text(buffer, "\n", 1);
}

PrkStatus prk_build_native_request_text(const char* library, const char* export_name, const char* signature,
                                        const PrkNativeArgument* arguments, size_t argument_count, char** out_text,
                                        size_t* out_length) {
    NativeTextBuffer buffer = {NULL, 0, 0, 0};
    *out_text = NULL;
    *out_length = 0;
    prk_append_native_line(&buffer, PRK_NATIVE_PROTOCOL_HEADER "\n");
    prk_append_hex_field(&buffer, "library", library);
    prk_append_hex_field(&buffer, "export", export_name);
    prk_append_hex_field(&buffer, "signature", signature);
    for (size_t index = 0; index < argument_count; ++index) {
        const PrkNativeArgument* const argument = &arguments[index];
        char number[64];
        prk_append_native_line(&buffer, "arg ");
        prk_append_native_line(&buffer, prk_get_native_type_name(argument->type));
        prk_append_native_text(&buffer, " ", 1);
        switch (argument->type) {
            case PRK_NATIVE_I32:
            case PRK_NATIVE_U32:
            case PRK_NATIVE_OUT_BYTES:
                snprintf(number, sizeof number, "%lld", (long long)argument->integer);
                prk_append_native_line(&buffer, number);
                break;
            case PRK_NATIVE_F64:
                snprintf(number, sizeof number, "%.17g", argument->real);
                prk_append_native_line(&buffer, number);
                break;
            case PRK_NATIVE_BYTES:
            case PRK_NATIVE_INOUT_BYTES:
                prk_append_native_hex(&buffer, argument->bytes, argument->byte_count);
                break;
            case PRK_NATIVE_VOID:
                break;
        }
        prk_append_native_text(&buffer, "\n", 1);
    }
    prk_append_native_line(&buffer, "end\n");
    if (buffer.failed) {
        free(buffer.text);
        return PRK_STATUS_OUT_OF_MEMORY;
    }
    *out_text = buffer.text;
    *out_length = buffer.length;
    return PRK_STATUS_OK;
}

/** @brief Splits @p text into lines (modified in place). Returns the line count. */
static size_t prk_split_lines(char* text, char** lines, size_t capacity) {
    size_t count = 0;
    char* cursor = text;
    while (cursor != NULL && count < capacity) {
        lines[count++] = cursor;
        char* const newline = strchr(cursor, '\n');
        if (newline == NULL) {
            break;
        }
        *newline = '\0';
        cursor = newline + 1;
    }
    for (size_t index = 0; index < count; ++index) {
        const size_t length = strlen(lines[index]);
        if (length > 0 && lines[index][length - 1] == '\r') {
            lines[index][length - 1] = '\0';
        }
    }
    return count;
}

/** @brief Reads "key value" ; returns the value or NULL when the line does not start with key and a space. */
static const char* prk_find_line_value(const char* line, const char* key) {
    const size_t length = strlen(key);
    if (strncmp(line, key, length) != 0 || line[length] != ' ') {
        return NULL;
    }
    return line + length + 1;
}

static int prk_read_native_integer(const char* text, int64_t* out) {
    char* end = NULL;
    errno = 0;
    const long long value = strtoll(text, &end, 10);
    if (errno == ERANGE || end == text || *end != '\0') {
        return 0;
    }
    *out = (int64_t)value;
    return 1;
}

static int prk_read_native_real(const char* text, double* out) {
    char* end = NULL;
    const double value = strtod(text, &end);
    if (end == text || *end != '\0') {
        return 0;
    }
    *out = value;
    return 1;
}
static int prk_parse_native_argument_line(const char* value, PrkNativeRequest* request) {
    if (request->argument_count > PRK_NATIVE_MAX_PARAMETERS) {
        return 0;
    }
    const char* const space = strchr(value, ' ');
    if (space == NULL) {
        return 0;
    }
    PrkNativeType type = PRK_NATIVE_VOID;
    const char* const names[] = {"i32", "u32", "f64", "bytes", "out_bytes", "inout_bytes"};
    const PrkNativeType types[] = {PRK_NATIVE_I32,   PRK_NATIVE_U32,       PRK_NATIVE_F64,
                                   PRK_NATIVE_BYTES, PRK_NATIVE_OUT_BYTES, PRK_NATIVE_INOUT_BYTES};
    int found = 0;
    for (size_t index = 0; index < 6; ++index) {
        if (strlen(names[index]) == (size_t)(space - value) &&
            strncmp(names[index], value, (size_t)(space - value)) == 0) {
            type = types[index];
            found = 1;
        }
    }
    if (!found) {
        return 0;
    }
    const size_t slot = request->argument_count;
    PrkNativeArgument* const argument = &request->arguments[slot];
    memset(argument, 0, sizeof *argument);
    argument->type = type;
    const char* const payload = space + 1;
    if (type == PRK_NATIVE_F64) {
        if (!prk_read_native_real(payload, &argument->real)) return 0;
    } else if (type == PRK_NATIVE_BYTES || type == PRK_NATIVE_INOUT_BYTES) {
        size_t length = 0;
        unsigned char* const decoded = prk_decode_hex(payload, &length);
        if (decoded == NULL) {
            return 0;
        }
        request->argument_bytes[slot] = decoded;
        argument->bytes = decoded;
        argument->byte_count = length;
    } else {
        if (!prk_read_native_integer(payload, &argument->integer)) return 0;
    }
    request->argument_count = slot + 1;
    return 1;
}

int prk_parse_native_request(const char* text, PrkNativeRequest* out_request) {
    memset(out_request, 0, sizeof *out_request);
    char* const copy = strdup(text != NULL ? text : "");
    if (copy == NULL) {
        return 0;
    }
    char* lines[16];
    const size_t count = prk_split_lines(copy, lines, 16);
    int ok = count >= 1 && strcmp(lines[0], PRK_NATIVE_PROTOCOL_HEADER) == 0;
    int ended = 0;
    for (size_t index = 1; ok && index < count && !ended; ++index) {
        const char* value = NULL;
        if (strcmp(lines[index], "end") == 0) {
            ended = 1;
        } else if ((value = prk_find_line_value(lines[index], "library")) != NULL) {
            size_t length = 0;
            if (out_request->library != NULL) {
                ok = 0;
                break;
            }
            out_request->library = (char*)prk_decode_hex(value, &length);
            ok = out_request->library != NULL;
        } else if ((value = prk_find_line_value(lines[index], "export")) != NULL) {
            size_t length = 0;
            if (out_request->export_name != NULL) {
                ok = 0;
                break;
            }
            out_request->export_name = (char*)prk_decode_hex(value, &length);
            ok = out_request->export_name != NULL;
        } else if ((value = prk_find_line_value(lines[index], "signature")) != NULL) {
            size_t length = 0;
            if (out_request->signature != NULL) {
                ok = 0;
                break;
            }
            out_request->signature = (char*)prk_decode_hex(value, &length);
            ok = out_request->signature != NULL;
        } else if ((value = prk_find_line_value(lines[index], "arg")) != NULL) {
            ok = prk_parse_native_argument_line(value, out_request);
        } else {
            ok = 0;
        }
    }
    free(copy);
    ok = ok && ended && out_request->library != NULL && out_request->export_name != NULL &&
         out_request->signature != NULL;
    if (!ok) {
        prk_release_native_request(out_request);
    }
    return ok;
}

void prk_release_native_request(PrkNativeRequest* request) {
    free(request->library);
    free(request->export_name);
    free(request->signature);
    for (size_t index = 0; index < PRK_NATIVE_MAX_PARAMETERS + 1; ++index) {
        free(request->argument_bytes[index]);
    }
    memset(request, 0, sizeof *request);
}

void prk_write_native_response(FILE* out, const PrkNativeCallResult* result) {
    fprintf(out, "\n%s\nstatus %s\n", PRK_NATIVE_PROTOCOL_HEADER, prk_get_native_call_status_name(result->status));
    if (result->status == PRK_NATIVE_OK && result->return_type != PRK_NATIVE_VOID) {
        fprintf(out, "return %s ", prk_get_native_type_name(result->return_type));
        if (result->return_type == PRK_NATIVE_F64) {
            fprintf(out, "%.17g\n", result->real_return);
        } else {
            fprintf(out, "%lld\n", (long long)result->integer_return);
        }
    }
    if (result->status == PRK_NATIVE_OK && result->output != NULL) {
        fputs("output ", out);
        prk_write_hex(out, result->output, result->output_length);
        fputc('\n', out);
    }
    prk_write_hex_field(out, "message", result->message);
    fputs("end\n", out);
    fflush(out);
}

/** @brief Maps a status name back to its status. @return 1 when known. */
static int prk_find_native_status_by_name(const char* name, PrkNativeCallStatus* out_status) {
    for (int status = PRK_NATIVE_OK; status <= PRK_NATIVE_RUNNER_FAILED; ++status) {
        if (strcmp(prk_get_native_call_status_name((PrkNativeCallStatus)status), name) == 0) {
            *out_status = (PrkNativeCallStatus)status;
            return 1;
        }
    }
    return 0;
}

/**
 * @brief Finds the byte offset of the last standalone protocol header line in @p text.
 *
 * Fixture output printed before the runner's response can span any number of lines and may include
 * protocol-shaped text; scanning for the final exact header line skips arbitrary preceding output
 * without bounding total stdout lines.
 */
static int prk_find_last_native_header_offset(const char* text, size_t length, size_t* out_offset) {
    const size_t header_length = strlen(PRK_NATIVE_PROTOCOL_HEADER);
    int found = 0;
    size_t last_offset = 0;
    size_t line_start = 0;
    while (line_start < length) {
        const char* const newline = (const char*)memchr(text + line_start, '\n', length - line_start);
        const size_t line_end = newline != NULL ? (size_t)(newline - text) : length;
        size_t trimmed_end = line_end;
        if (trimmed_end > line_start && text[trimmed_end - 1] == '\r') {
            --trimmed_end;
        }
        if (trimmed_end - line_start == header_length &&
            memcmp(text + line_start, PRK_NATIVE_PROTOCOL_HEADER, header_length) == 0) {
            last_offset = line_start;
            found = 1;
        }
        if (newline == NULL) {
            break;
        }
        line_start = line_end + 1;
    }
    if (found) {
        *out_offset = last_offset;
    }
    return found;
}

int prk_parse_native_response(const char* text, size_t length, PrkNativeCallResult* out_result) {
    if (out_result == NULL || (text == NULL && length > 0)) {
        return 0;
    }
    /* Use the last header line: earlier ones could only come from fixture output. */
    size_t header_offset = 0;
    if (text == NULL || !prk_find_last_native_header_offset(text, length, &header_offset)) {
        return 0;
    }
    const size_t envelope_length = length - header_offset;
    char* const copy = (char*)malloc(envelope_length + 1);
    if (copy == NULL) {
        return 0;
    }
    memcpy(copy, text + header_offset, envelope_length);
    copy[envelope_length] = '\0';
    char* lines[16];
    const size_t count = prk_split_lines(copy, lines, 16);
    int ok = count >= 1 && strcmp(lines[0], PRK_NATIVE_PROTOCOL_HEADER) == 0;
    int ended = 0;
    int has_status = 0;
    int has_return = 0;
    int has_output = 0;
    int has_message = 0;
    for (size_t index = 1; ok && index < count && !ended; ++index) {
        const char* value = NULL;
        if (strcmp(lines[index], "end") == 0) {
            ended = 1;
        } else if ((value = prk_find_line_value(lines[index], "status")) != NULL) {
            has_status = !has_status && prk_find_native_status_by_name(value, &out_result->status);
            ok = has_status;
        } else if ((value = prk_find_line_value(lines[index], "return")) != NULL) {
            const char* const space = strchr(value, ' ');
            if (has_return || space == NULL || space - value != 3) {
                ok = 0;
            } else if (strncmp(value, "f64", 3) == 0) {
                out_result->return_type = PRK_NATIVE_F64;
                ok = prk_read_native_real(space + 1, &out_result->real_return);
            } else if (strncmp(value, "i32", 3) == 0 || strncmp(value, "u32", 3) == 0) {
                out_result->return_type = value[0] == 'u' ? PRK_NATIVE_U32 : PRK_NATIVE_I32;
                ok = prk_read_native_integer(space + 1, &out_result->integer_return);
                if (ok && out_result->return_type == PRK_NATIVE_I32) {
                    ok = out_result->integer_return >= INT32_MIN && out_result->integer_return <= INT32_MAX;
                } else if (ok) {
                    ok = out_result->integer_return >= 0 && out_result->integer_return <= UINT32_MAX;
                }
            } else {
                ok = 0;
            }
            has_return = 1;
        } else if ((value = prk_find_line_value(lines[index], "output")) != NULL) {
            if (has_output) {
                ok = 0;
                break;
            }
            has_output = 1;
            free(out_result->output);
            out_result->output = prk_decode_hex(value, &out_result->output_length);
            ok = out_result->output != NULL;
        } else if ((value = prk_find_line_value(lines[index], "message")) != NULL) {
            if (has_message) {
                ok = 0;
                break;
            }
            has_message = 1;
            size_t message_length = 0;
            char* const message = (char*)prk_decode_hex(value, &message_length);
            if (message == NULL) {
                ok = 0;
            } else {
                snprintf(out_result->message, sizeof out_result->message, "%s", message);
                free(message);
            }
        } else {
            ok = 0;
        }
    }
    free(copy);
    const int parsed = ok && ended && has_status && has_message &&
                       (out_result->status == PRK_NATIVE_OK || (!has_return && !has_output));
    if (!parsed) {
        free(out_result->output);
        out_result->output = NULL;
        out_result->output_length = 0;
    }
    return parsed;
}
