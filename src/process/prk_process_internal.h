/**
 * @file prk_process_internal.h
 * @brief Pieces shared by the Windows and POSIX spawn adapters (#13): bounded output capture, the
 *        environment merge, and Windows command-line quoting. Pure helpers, testable on every host.
 *        Not public API.
 */
#ifndef PROOFRUNKIT_SRC_PROCESS_PRK_PROCESS_INTERNAL_H
#define PROOFRUNKIT_SRC_PROCESS_PRK_PROCESS_INTERNAL_H

#include <stddef.h>

#include "proofrunkit/prk_process.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief A growing byte buffer that keeps at most @p limit bytes and records whether more arrived. */
typedef struct PrkOutputBuffer {
    char* bytes;          /**< malloc'd storage, or NULL while empty. */
    size_t length;        /**< Bytes kept. */
    size_t capacity;      /**< Bytes allocated. */
    size_t limit;         /**< Most bytes kept. */
    int is_truncated;     /**< 1 when bytes were dropped because of @p limit. */
    int is_out_of_memory; /**< 1 when growing failed (the kept bytes stay valid). */
} PrkOutputBuffer;

/**
 * @brief Appends bytes, keeping at most the buffer's limit.
 * @param buffer Buffer to grow (a documented mutator).
 * @param bytes Bytes to append. @param length Number of bytes.
 * @return Nothing. Allocation failure sets is_out_of_memory.
 */
void prk_append_process_output(PrkOutputBuffer* buffer, const char* bytes, size_t length);

/**
 * @brief Moves the buffer into a result field as a NUL-terminated malloc'd string.
 * @param buffer Buffer to empty (a documented mutator); its storage is transferred.
 * @param out_text Receives the text. @param out_length Receives its length. @param out_is_truncated Receives the flag.
 * @return PRK_STATUS_OK or PRK_STATUS_OUT_OF_MEMORY (then nothing is written and the buffer is freed).
 */
PrkStatus prk_take_process_output(PrkOutputBuffer* buffer, char** out_text, size_t* out_length, int* out_is_truncated);

/** @brief Frees a buffer's storage. @param buffer Buffer to free (a documented mutator). */
void prk_free_process_output(PrkOutputBuffer* buffer);

/**
 * @brief Merges the caller's environment with a request's entries. Entries are borrowed, not copied.
 * @param parent_entries "NAME=VALUE" strings of the caller (used only when the request inherits).
 * @param parent_count Entries in @p parent_entries.
 * @param request A valid request.
 * @param are_names_case_insensitive 1 on Windows, where PATH and Path are the same variable.
 * @param out_entries Receives a malloc'd array of borrowed pointers (free it with free()).
 * @param out_count Receives its length.
 * @return PRK_STATUS_OK or PRK_STATUS_OUT_OF_MEMORY. Request entries replace parent entries of the same name;
 *         among repeated request entries the last wins. Pure apart from the allocation.
 */
PrkStatus prk_merge_process_environment(const char* const* parent_entries, size_t parent_count,
                                        const PrkProcessRequest* request, int are_names_case_insensitive,
                                        const char*** out_entries, size_t* out_count);

/**
 * @brief Formats a Windows command line so CommandLineToArgvW and the MSVC C runtime parse it back into
 *        exactly @p executable followed by @p arguments.
 * @param executable Program name (quoted when it contains spaces; must not contain '"').
 * @param arguments Arguments. @param argument_count Number of arguments.
 * @param out_command_line Receives a malloc'd UTF-8 string.
 * @return PRK_STATUS_OK, PRK_STATUS_INVALID_ARGUMENT (a '"' in the executable), or PRK_STATUS_OUT_OF_MEMORY.
 *         Pure apart from the allocation.
 */
PrkStatus prk_format_windows_command_line(const char* executable, const char* const* arguments, size_t argument_count,
                                          char** out_command_line);

/**
 * @brief Clears @p out_result and sets it to "failed to start" with @p message.
 * @param message Reason, e.g. "executable not found: gcc". @param out_result Result to fill.
 * @return PRK_STATUS_OK, or PRK_STATUS_OUT_OF_MEMORY when the empty output strings cannot be allocated.
 */
PrkStatus prk_set_process_start_failure(const char* message, PrkProcessResult* out_result);

/* ------------------------------------------------------------------ Windows command shims (#151) */

/** @brief How a resolved Windows program has to be started. */
typedef enum PrkWindowsShimKind {
    PRK_WINDOWS_SHIM_DIRECT = 0,    /**< A program image (.exe, .com, ...) started as it is. */
    PRK_WINDOWS_SHIM_BATCH = 1,     /**< A .cmd or .bat file, started through cmd.exe. */
    PRK_WINDOWS_SHIM_POWERSHELL = 2 /**< A .ps1 script, started through pwsh.exe or powershell.exe -File. */
} PrkWindowsShimKind;

/** @brief PATHEXT used when the environment does not set it. */
#define PRK_WINDOWS_DEFAULT_PATHEXT ".COM;.EXE;.BAT;.CMD;.VBS;.VBE;.JS;.JSE;.WSF;.WSH;.MSC"

/**
 * @brief Classifies a program path by its extension (case-insensitive): .cmd and .bat are batch files,
 *        .ps1 is a PowerShell script, everything else is started directly.
 * @param path Program path or name; NULL is treated as direct.
 * @return The kind. Pure function.
 */
PrkWindowsShimKind prk_classify_windows_program(const char* path);

/**
 * @brief Reports whether the last component of @p program contains a dot, so no extension is appended.
 * @param program Program path or name; must not be NULL.
 * @return 1 when it has an extension (a trailing dot counts), else 0. Pure function.
 */
int prk_windows_program_has_extension(const char* program);

/**
 * @brief Reports whether @p program contains a path separator or a drive prefix, so it is not searched on PATH.
 * @param program Program path or name; must not be NULL.
 * @return 1 for a path, 0 for a bare name. Pure function.
 */
int prk_windows_program_is_path(const char* program);

/**
 * @brief Lists the file names to try for @p program, in order.
 *
 * With an extension the only candidate is @p program itself. Without one, each extension of @p pathext
 * (or PRK_WINDOWS_DEFAULT_PATHEXT when @p pathext is NULL or empty) is appended in order, then ".PS1" when
 * PATHEXT does not list it, so PowerShell-only shims are found too.
 * @param program Program path or name.
 * @param pathext PATHEXT value, or NULL.
 * @param out_names Receives a malloc'd array of malloc'd names; free with prk_free_windows_program_candidates().
 * @param out_count Receives the number of candidates.
 * @return PRK_STATUS_OK, PRK_STATUS_INVALID_ARGUMENT, or PRK_STATUS_OUT_OF_MEMORY. Pure apart from allocation.
 */
PrkStatus prk_build_windows_program_candidates(const char* program, const char* pathext, char*** out_names,
                                               size_t* out_count);

/**
 * @brief Frees the candidate list from prk_build_windows_program_candidates().
 * @param names Array, or NULL. @param count Its length.
 * @return Nothing. Side effects: frees memory.
 */
void prk_free_windows_program_candidates(char** names, size_t count);

/**
 * @brief Reports whether @p text can be passed to a batch file through cmd.exe without changing meaning.
 *        cmd.exe cannot escape a double quote, a carriage return, or a line feed inside its command line.
 * @param text Argument or script path; NULL is unsafe.
 * @return 1 when safe, else 0. Pure function.
 */
int prk_windows_batch_text_is_safe(const char* text);

/**
 * @brief Builds the cmd.exe command line that runs the batch file @p script with @p arguments.
 *
 * The result is <command_processor> /d /s /v:off /c ""<script>" "<arg1>" ...". Every argument is quoted, and
 * backslashes just before a closing quote are doubled, so spaces and cmd.exe metacharacters (& | < > ^ ( ))
 * stay literal. cmd.exe still expands %NAME% pairs, as it does for any batch invocation.
 * @param command_processor Path of cmd.exe.
 * @param script Path of the .cmd or .bat file.
 * @param arguments Arguments; may be NULL when count is 0. @param argument_count Number of arguments.
 * @param out_command_line Receives a malloc'd UTF-8 command line.
 * @return PRK_STATUS_OK, PRK_STATUS_INVALID_ARGUMENT (NULL input, or unsafe text), or PRK_STATUS_OUT_OF_MEMORY.
 *         Pure apart from allocation.
 */
PrkStatus prk_format_windows_batch_command_line(const char* command_processor, const char* script,
                                                const char* const* arguments, size_t argument_count,
                                                char** out_command_line);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* PROOFRUNKIT_SRC_PROCESS_PRK_PROCESS_INTERNAL_H */
