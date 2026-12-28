/**
 * @file prk_windows_shim.c
 * @brief Pure helpers for Windows command shims (#151): classifying .cmd/.bat/.ps1 programs, listing the
 *        PATHEXT candidates of an extension-less name, and building the cmd.exe command line that runs a
 *        batch file with safely quoted arguments. No IO here; the file-system search is in
 *        prk_process_windows.c. Compiled on every host so the helpers are unit-tested everywhere.
 */
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "prk_process_internal.h"

/** @brief Returns the extension of the last path component, including its dot, or "" when there is none. */
static const char* find_extension(const char* path) {
    const char* extension = "";
    for (const char* cursor = path; *cursor != '\0'; ++cursor) {
        if (*cursor == '/' || *cursor == '\\' || *cursor == ':') {
            extension = "";
        } else if (*cursor == '.') {
            extension = cursor;
        }
    }
    return extension;
}

/** @brief Compares the first @p length characters ASCII case-insensitively; both must be at least that long. */
static int starts_with_ignoring_case(const char* left, const char* right, size_t length) {
    for (size_t index = 0; index < length; ++index) {
        if (tolower((unsigned char)left[index]) != tolower((unsigned char)right[index])) {
            return 0;
        }
    }
    return 1;
}

/** @brief Compares ASCII letters case-insensitively. */
static int equals_ignoring_case(const char* left, const char* right) {
    return strlen(left) == strlen(right) && starts_with_ignoring_case(left, right, strlen(left));
}

PrkWindowsShimKind prk_classify_windows_program(const char* path) {
    if (path == NULL) {
        return PRK_WINDOWS_SHIM_DIRECT;
    }
    const char* const extension = find_extension(path);
    if (equals_ignoring_case(extension, ".cmd") || equals_ignoring_case(extension, ".bat")) {
        return PRK_WINDOWS_SHIM_BATCH;
    }
    if (equals_ignoring_case(extension, ".ps1")) {
        return PRK_WINDOWS_SHIM_POWERSHELL;
    }
    return PRK_WINDOWS_SHIM_DIRECT;
}

int prk_windows_program_has_extension(const char* program) {
    return find_extension(program)[0] != '\0';
}

int prk_windows_program_is_path(const char* program) {
    return strpbrk(program, "/\\:") != NULL;
}

/** @brief Candidate list being built. */
typedef struct CandidateList {
    char** names;
    size_t count;
    size_t capacity;
    int is_out_of_memory;
} CandidateList;

/** @brief Appends a copy of @p program followed by @p extension. */
static void append_candidate(CandidateList* list, const char* program, const char* extension, size_t extension_length) {
    if (list->is_out_of_memory) {
        return;
    }
    if (list->count == list->capacity) {
        const size_t capacity = list->capacity == 0 ? 8 : list->capacity * 2;
        char** const grown = (char**)realloc(list->names, capacity * sizeof *grown);
        if (grown == NULL) {
            list->is_out_of_memory = 1;
            return;
        }
        list->names = grown;
        list->capacity = capacity;
    }
    const size_t program_length = strlen(program);
    char* const name = (char*)malloc(program_length + extension_length + 1);
    if (name == NULL) {
        list->is_out_of_memory = 1;
        return;
    }
    memcpy(name, program, program_length);
    memcpy(name + program_length, extension, extension_length);
    name[program_length + extension_length] = '\0';
    list->names[list->count++] = name;
}

/** @brief Reports whether @p extension (length @p length, with dot) is already in the list, ignoring case. */
static int has_extension_candidate(const CandidateList* list, const char* program, const char* extension,
                                   size_t length) {
    const size_t program_length = strlen(program);
    for (size_t index = 0; index < list->count; ++index) {
        const char* const suffix = list->names[index] + program_length;
        if (strlen(suffix) == length && starts_with_ignoring_case(suffix, extension, length)) {
            return 1;
        }
    }
    return 0;
}

void prk_free_windows_program_candidates(char** names, size_t count) {
    for (size_t index = 0; names != NULL && index < count; ++index) {
        free(names[index]);
    }
    free(names);
}

/** @brief Appends each non-empty ';'-separated extension of @p extensions to @p list. */
static void append_pathext_candidates(CandidateList* list, const char* program, const char* extensions) {
    for (const char* cursor = extensions;;) {
        const char* const end = cursor + strcspn(cursor, ";");
        const char* start = cursor;
        size_t length = (size_t)(end - start);
        while (length > 0 && (*start == ' ' || *start == '"')) {
            ++start;
            --length;
        }
        while (length > 0 && (start[length - 1] == ' ' || start[length - 1] == '"')) {
            --length;
        }
        if (length > 0 && start[0] == '.') {
            append_candidate(list, program, start, length);
        } else if (length > 0 && length + 1 < 16) {
            char dotted[16];
            dotted[0] = '.';
            memcpy(dotted + 1, start, length);
            append_candidate(list, program, dotted, length + 1);
        }
        if (*end == '\0') {
            break;
        }
        cursor = end + 1;
    }
}

PrkStatus prk_build_windows_program_candidates(const char* program, const char* pathext, char*** out_names,
                                               size_t* out_count) {
    if (program == NULL || program[0] == '\0' || out_names == NULL || out_count == NULL) {
        return PRK_STATUS_INVALID_ARGUMENT;
    }
    CandidateList list = {NULL, 0, 0, 0};
    if (prk_windows_program_has_extension(program)) {
        append_candidate(&list, program, "", 0);
    } else {
        const char* const extensions = pathext != NULL && pathext[0] != '\0' ? pathext : PRK_WINDOWS_DEFAULT_PATHEXT;
        append_pathext_candidates(&list, program, extensions);
        if (!list.is_out_of_memory && !has_extension_candidate(&list, program, ".ps1", 4)) {
            append_candidate(&list, program, ".ps1", 4);
        }
    }
    if (list.is_out_of_memory) {
        prk_free_windows_program_candidates(list.names, list.count);
        return PRK_STATUS_OUT_OF_MEMORY;
    }
    *out_names = list.names;
    *out_count = list.count;
    return PRK_STATUS_OK;
}

int prk_windows_batch_text_is_safe(const char* text) {
    return text != NULL && strpbrk(text, "\"\r\n") == NULL;
}

/** @brief Appends @p text quoted for cmd.exe; backslashes right before the closing quote are doubled. */
static size_t append_batch_quoted(char* out_text, size_t length, const char* text) {
    if (out_text != NULL) {
        out_text[length] = '"';
    }
    ++length;
    const size_t size = strlen(text);
    if (out_text != NULL) {
        memcpy(out_text + length, text, size);
    }
    length += size;
    size_t trailing = 0;
    while (trailing < size && text[size - 1 - trailing] == '\\') {
        ++trailing;
    }
    for (size_t index = 0; index < trailing; ++index) {
        if (out_text != NULL) {
            out_text[length] = '\\';
        }
        ++length;
    }
    if (out_text != NULL) {
        out_text[length] = '"';
    }
    return length + 1;
}

/** @brief Writes (or, with NULL @p out_text, measures) the batch command line. */
static size_t write_batch_command_line(char* out_text, const char* command_processor, const char* script,
                                       const char* const* arguments, size_t argument_count) {
    size_t length = append_batch_quoted(out_text, 0, command_processor);
    static const char switches[] = " /d /s /v:off /c \"";
    if (out_text != NULL) {
        memcpy(out_text + length, switches, sizeof switches - 1);
    }
    length += sizeof switches - 1;
    length = append_batch_quoted(out_text, length, script);
    for (size_t index = 0; index < argument_count; ++index) {
        if (out_text != NULL) {
            out_text[length] = ' ';
        }
        length = append_batch_quoted(out_text, length + 1, arguments[index]);
    }
    if (out_text != NULL) {
        out_text[length] = '"';
    }
    return length + 1;
}

PrkStatus prk_format_windows_batch_command_line(const char* command_processor, const char* script,
                                                const char* const* arguments, size_t argument_count,
                                                char** out_command_line) {
    if (out_command_line == NULL || !prk_windows_batch_text_is_safe(command_processor) ||
        !prk_windows_batch_text_is_safe(script) || (argument_count > 0 && arguments == NULL)) {
        return PRK_STATUS_INVALID_ARGUMENT;
    }
    for (size_t index = 0; index < argument_count; ++index) {
        if (!prk_windows_batch_text_is_safe(arguments[index])) {
            return PRK_STATUS_INVALID_ARGUMENT;
        }
    }
    const size_t length = write_batch_command_line(NULL, command_processor, script, arguments, argument_count);
    char* const text = (char*)malloc(length + 1);
    if (text == NULL) {
        return PRK_STATUS_OUT_OF_MEMORY;
    }
    (void)write_batch_command_line(text, command_processor, script, arguments, argument_count);
    text[length] = '\0';
    *out_command_line = text;
    return PRK_STATUS_OK;
}
