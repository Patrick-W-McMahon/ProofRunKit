/**
 * @file prk_process_windows.c
 * @brief Windows adapter of the process-spawn layer (#13): CreateProcessW with only the three pipe
 *        handles inherited, the child placed in a kill-on-close job object (so a timeout kills the whole
 *        process tree), one thread per pipe so stdout and stderr cannot deadlock, and a monotonic deadline.
 *
 * This is an IO edge: everything decidable without the operating system lives in prk_process.c. It never
 * uses cmd.exe except to run .cmd and .bat shims (#151); arguments are quoted for CommandLineToArgvW by
 * prk_format_windows_command_line().
 *
 * Size: just over the 400-line review mark; the UTF-8/UTF-16 and environment-block conversions are kept
 * beside the CreateProcessW call that needs them rather than split into a one-caller file.
 */
#if defined(_WIN32)

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "prk_process_internal.h"

/** @brief One pipe drained by a reader thread. */
typedef struct PipeReader {
    HANDLE pipe;
    PrkOutputBuffer buffer;
} PipeReader;

/** @brief The child's stdin, fed by a writer thread. */
typedef struct PipeWriter {
    HANDLE pipe;
    const char* bytes;
    size_t length;
} PipeWriter;

/** @brief Handles of one spawn, released together. */
typedef struct WindowsSpawn {
    HANDLE child_input;  /**< Child's stdin read end (inherited). */
    HANDLE child_output; /**< Child's stdout write end (inherited). */
    HANDLE child_error;  /**< Child's stderr write end (inherited). */
    PipeWriter writer;
    PipeReader output;
    PipeReader error;
    HANDLE job;
    HANDLE threads[3]; /**< stdout reader, stderr reader, stdin writer. */
} WindowsSpawn;

static void close_handle(HANDLE* handle) {
    if (*handle != NULL && *handle != INVALID_HANDLE_VALUE) {
        (void)CloseHandle(*handle);
    }
    *handle = NULL;
}

static DWORD WINAPI read_pipe_until_closed(LPVOID parameter) {
    PipeReader* const reader = (PipeReader*)parameter;
    char chunk[8192];
    DWORD count = 0;
    while (ReadFile(reader->pipe, chunk, (DWORD)sizeof chunk, &count, NULL) && count > 0) {
        prk_append_process_output(&reader->buffer, chunk, count);
    }
    return 0;
}

static DWORD WINAPI write_pipe_then_close(LPVOID parameter) {
    PipeWriter* const writer = (PipeWriter*)parameter;
    size_t written = 0;
    while (written < writer->length) {
        const size_t remaining = writer->length - written;
        DWORD count = 0;
        if (!WriteFile(writer->pipe, writer->bytes + written, remaining > 65536 ? 65536u : (DWORD)remaining, &count,
                       NULL)) {
            break; /* The child exited or closed its stdin. */
        }
        written += count;
    }
    close_handle(&writer->pipe);
    return 0;
}

/** @brief Converts UTF-8 to a malloc'd UTF-16 string, or NULL. */
static wchar_t* convert_to_wide(const char* text) {
    const int length = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0);
    wchar_t* const wide = length > 0 ? (wchar_t*)malloc((size_t)length * sizeof *wide) : NULL;
    if (wide != NULL && MultiByteToWideChar(CP_UTF8, 0, text, -1, wide, length) != length) {
        free(wide);
        return NULL;
    }
    return wide;
}

/** @brief Converts UTF-16 to a malloc'd UTF-8 string, or NULL. */
static char* convert_to_utf8(const wchar_t* wide) {
    const int length = WideCharToMultiByte(CP_UTF8, 0, wide, -1, NULL, 0, NULL, NULL);
    char* const text = length > 0 ? (char*)malloc((size_t)length) : NULL;
    if (text != NULL && WideCharToMultiByte(CP_UTF8, 0, wide, -1, text, length, NULL, NULL) != length) {
        free(text);
        return NULL;
    }
    return text;
}

/** @brief Frees an array of malloc'd strings. */
static void free_strings(char** strings, size_t count) {
    for (size_t index = 0; strings != NULL && index < count; ++index) {
        free(strings[index]);
    }
    free(strings);
}

/** @brief Reads the caller's environment as UTF-8 strings. @return 1 on success. */
static int read_parent_environment(char*** out_entries, size_t* out_count) {
    wchar_t* const block = GetEnvironmentStringsW();
    if (block == NULL) {
        return 0;
    }
    size_t count = 0;
    for (const wchar_t* cursor = block; *cursor != L'\0'; cursor += wcslen(cursor) + 1) {
        ++count;
    }
    char** const entries = (char**)calloc(count + 1, sizeof *entries);
    size_t index = 0;
    int is_complete = entries != NULL;
    for (const wchar_t* cursor = block; is_complete && *cursor != L'\0'; cursor += wcslen(cursor) + 1) {
        entries[index] = convert_to_utf8(cursor);
        is_complete = entries[index++] != NULL;
    }
    (void)FreeEnvironmentStringsW(block);
    if (!is_complete) {
        free_strings(entries, index);
        return 0;
    }
    *out_entries = entries;
    *out_count = count;
    return 1;
}

/** @brief Joins entries into a CREATE_UNICODE_ENVIRONMENT block. @return malloc'd block, or NULL. */
static wchar_t* build_environment_block(const char* const* entries, size_t count) {
    size_t length = 1;
    wchar_t** const wide_entries = (wchar_t**)calloc(count + 1, sizeof *wide_entries);
    int is_complete = wide_entries != NULL;
    for (size_t index = 0; is_complete && index < count; ++index) {
        wide_entries[index] = convert_to_wide(entries[index]);
        is_complete = wide_entries[index] != NULL;
        length += is_complete ? wcslen(wide_entries[index]) + 1 : 0;
    }
    wchar_t* block = is_complete ? (wchar_t*)malloc((length + 1) * sizeof *block) : NULL;
    if (block != NULL) {
        size_t offset = 0;
        for (size_t index = 0; index < count; ++index) {
            const size_t size = wcslen(wide_entries[index]) + 1;
            memcpy(block + offset, wide_entries[index], size * sizeof *block);
            offset += size;
        }
        block[offset] = L'\0';
        block[offset + 1] = L'\0'; /* An empty environment still needs two terminators. */
    }
    for (size_t index = 0; wide_entries != NULL && index < count; ++index) {
        free(wide_entries[index]);
    }
    free(wide_entries);
    return block;
}

/** @brief Builds the environment block for a request; leaves *out_block NULL to inherit the caller's unchanged. */
static PrkStatus prepare_environment(const PrkProcessRequest* request, wchar_t** out_block) {
    *out_block = NULL;
    if (request->is_environment_inherited && request->environment_count == 0) {
        return PRK_STATUS_OK;
    }
    char** parent = NULL;
    size_t parent_count = 0;
    if (request->is_environment_inherited && !read_parent_environment(&parent, &parent_count)) {
        return PRK_STATUS_OUT_OF_MEMORY;
    }
    const char** merged = NULL;
    size_t merged_count = 0;
    PrkStatus status =
        prk_merge_process_environment((const char* const*)parent, parent_count, request, 1, &merged, &merged_count);
    if (status == PRK_STATUS_OK) {
        *out_block = build_environment_block(merged, merged_count);
        status = *out_block != NULL ? PRK_STATUS_OK : PRK_STATUS_OUT_OF_MEMORY;
    }
    free((void*)merged);
    free_strings(parent, parent_count);
    return status;
}

/** @brief Creates an inheritable pipe; the parent's end is made non-inheritable. @return 1 on success. */
static int open_pipe(HANDLE* out_child_end, HANDLE* out_parent_end, int is_child_reading) {
    SECURITY_ATTRIBUTES attributes = {sizeof attributes, NULL, TRUE};
    HANDLE read_end = NULL;
    HANDLE write_end = NULL;
    if (!CreatePipe(&read_end, &write_end, &attributes, 0)) {
        return 0;
    }
    *out_child_end = is_child_reading ? read_end : write_end;
    *out_parent_end = is_child_reading ? write_end : read_end;
    return SetHandleInformation(*out_parent_end, HANDLE_FLAG_INHERIT, 0) != 0;
}

/** @brief Creates the job object that kills the child and its descendants when closed or terminated. */
static HANDLE create_kill_on_close_job(void) {
    HANDLE job = CreateJobObjectW(NULL, NULL);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits;
    memset(&limits, 0, sizeof limits);
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (job != NULL && !SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof limits)) {
        close_handle(&job);
    }
    return job;
}

/** @brief Describes a CreateProcessW failure. */
static void describe_start_error(DWORD error, const PrkProcessRequest* request, char* out_text, size_t capacity) {
    if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) {
        (void)snprintf(out_text, capacity, "executable not found: %s", request->executable);
    } else if (error == ERROR_DIRECTORY) {
        (void)snprintf(out_text, capacity, "cannot change to working directory '%s': not a directory",
                       request->working_directory != NULL ? request->working_directory : "");
    } else if (error == ERROR_ACCESS_DENIED) {
        (void)snprintf(out_text, capacity, "cannot start '%s': access denied", request->executable);
    } else if (error == ERROR_BAD_EXE_FORMAT) {
        (void)snprintf(out_text, capacity, "cannot start '%s': not a valid Windows program", request->executable);
    } else {
        (void)snprintf(out_text, capacity, "cannot start '%s': Windows error %lu", request->executable,
                       (unsigned long)error);
    }
}

/** @brief Calls CreateProcessW inheriting only the three pipe handles. @return 0 on success or the error. */
static DWORD create_child_process(WindowsSpawn* spawn, wchar_t* command_line, const wchar_t* directory,
                                  wchar_t* environment, PROCESS_INFORMATION* out_process) {
    HANDLE inherited[3] = {spawn->child_input, spawn->child_output, spawn->child_error};
    SIZE_T attribute_size = 0;
    (void)InitializeProcThreadAttributeList(NULL, 1, 0, &attribute_size);
    LPPROC_THREAD_ATTRIBUTE_LIST attributes = (LPPROC_THREAD_ATTRIBUTE_LIST)malloc(attribute_size);
    if (attributes == NULL || !InitializeProcThreadAttributeList(attributes, 1, 0, &attribute_size)) {
        free(attributes);
        return ERROR_NOT_ENOUGH_MEMORY;
    }
    DWORD error = 0;
    if (!UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherited, sizeof inherited, NULL,
                                   NULL)) {
        error = GetLastError();
    } else {
        STARTUPINFOEXW startup;
        memset(&startup, 0, sizeof startup);
        startup.StartupInfo.cb = sizeof startup;
        startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
        startup.StartupInfo.hStdInput = spawn->child_input;
        startup.StartupInfo.hStdOutput = spawn->child_output;
        startup.StartupInfo.hStdError = spawn->child_error;
        startup.lpAttributeList = attributes;
        const DWORD flags =
            CREATE_SUSPENDED | CREATE_UNICODE_ENVIRONMENT | CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT;
        if (!CreateProcessW(NULL, command_line, NULL, NULL, TRUE, flags, environment, directory, &startup.StartupInfo,
                            out_process)) {
            error = GetLastError();
        }
    }
    DeleteProcThreadAttributeList(attributes);
    free(attributes);
    return error;
}

/** @brief Waits for the process, then for the pipe threads; kills the job at the deadline. */
static int wait_for_child(WindowsSpawn* spawn, HANDLE process, ULONGLONG deadline_ms, int expired_before_resume) {
    int is_killed = expired_before_resume;
    ULONGLONG now = GetTickCount64();
    if (WaitForSingleObject(process, expired_before_resume ? 0 : now < deadline_ms ? (DWORD)(deadline_ms - now) : 0)
        != WAIT_OBJECT_0) {
        if (spawn->job == NULL || !TerminateJobObject(spawn->job, 1)) {
            (void)TerminateProcess(process, 1);
        }
        (void)WaitForSingleObject(process, INFINITE);
        is_killed = 1;
    }
    /* Descendants may still hold the pipes open after the child exits: give them until the deadline. */
    now = GetTickCount64();
    if (WaitForMultipleObjects(3, spawn->threads, TRUE, now < deadline_ms ? (DWORD)(deadline_ms - now) : 0) !=
        WAIT_OBJECT_0) {
        if (spawn->job != NULL) {
            (void)TerminateJobObject(spawn->job, 1);
        }
        if (WaitForMultipleObjects(3, spawn->threads, TRUE, 2000) != WAIT_OBJECT_0) {
            for (int index = 0; index < 3; ++index) {
                (void)CancelSynchronousIo(spawn->threads[index]);
            }
            (void)WaitForMultipleObjects(3, spawn->threads, TRUE, INFINITE);
        }
    }
    return is_killed;
}

/** @brief Starts the pipe threads. @return 1 on success. */
static int start_pipe_threads(WindowsSpawn* spawn) {
    spawn->threads[0] = CreateThread(NULL, 64 * 1024, &read_pipe_until_closed, &spawn->output, 0, NULL);
    spawn->threads[1] = CreateThread(NULL, 64 * 1024, &read_pipe_until_closed, &spawn->error, 0, NULL);
    spawn->threads[2] = CreateThread(NULL, 64 * 1024, &write_pipe_then_close, &spawn->writer, 0, NULL);
    return spawn->threads[0] != NULL && spawn->threads[1] != NULL && spawn->threads[2] != NULL;
}

/** @brief Fills the result from a finished spawn. */
static PrkStatus finish_result(WindowsSpawn* spawn, HANDLE process, int is_killed, ULONGLONG started_ms,
                               PrkProcessResult* out_result) {
    memset(out_result, 0, sizeof *out_result);
    DWORD exit_code = 0;
    (void)GetExitCodeProcess(process, &exit_code);
    out_result->outcome = is_killed ? PRK_PROCESS_TIMED_OUT : PRK_PROCESS_EXITED;
    out_result->exit_code = is_killed ? 0 : (int)exit_code;
    out_result->elapsed_ms = (uint64_t)(GetTickCount64() - started_ms);
    if (prk_take_process_output(&spawn->output.buffer, &out_result->standard_output,
                                &out_result->standard_output_length,
                                &out_result->is_standard_output_truncated) != PRK_STATUS_OK) {
        return PRK_STATUS_OUT_OF_MEMORY;
    }
    if (prk_take_process_output(&spawn->error.buffer, &out_result->standard_error, &out_result->standard_error_length,
                                &out_result->is_standard_error_truncated) != PRK_STATUS_OK) {
        prk_release_process_result(out_result);
        return PRK_STATUS_OUT_OF_MEMORY;
    }
    return PRK_STATUS_OK;
}

/** @brief Starts the child with prepared strings and pipes, waits, and fills the result. */
static PrkStatus spawn_prepared(WindowsSpawn* spawn, const PrkProcessRequest* request, wchar_t* command_line,
                                const wchar_t* directory, wchar_t* environment, PrkProcessResult* out_result) {
    PROCESS_INFORMATION process;
    memset(&process, 0, sizeof process);
    const ULONGLONG started_ms = GetTickCount64();
    const ULONGLONG deadline_ms = started_ms + prk_get_effective_process_timeout_ms(request);
    const DWORD error = create_child_process(spawn, command_line, directory, environment, &process);
    close_handle(&spawn->child_input);
    close_handle(&spawn->child_output);
    close_handle(&spawn->child_error);
    if (error != 0) {
        char message[PRK_PROCESS_ERROR_CAPACITY];
        describe_start_error(error, request, message, sizeof message);
        return prk_set_process_start_failure(message, out_result);
    }
    spawn->job = create_kill_on_close_job();
    if (spawn->job != NULL && !AssignProcessToJobObject(spawn->job, process.hProcess)) {
        close_handle(&spawn->job); /* Fall back to killing only the child on timeout. */
    }
    PrkStatus status = PRK_STATUS_OUT_OF_MEMORY;
    /* CreateProcessW is synchronous. Do not run a child whose deadline expired during creation or setup.
       Before starting pipe threads, an expired suspended child has no user code or descendants to drain. */
    ULONGLONG ready_ms = GetTickCount64();
    if (ready_ms >= deadline_ms) {
        if ((spawn->job != NULL && TerminateJobObject(spawn->job, 1)) ||
            TerminateProcess(process.hProcess, 1) || WaitForSingleObject(process.hProcess, 0) == WAIT_OBJECT_0) {
            if (WaitForSingleObject(process.hProcess, 2000) == WAIT_OBJECT_0) {
                status = finish_result(spawn, process.hProcess, 1, started_ms, out_result);
            } else {
                status = prk_set_process_start_failure("cannot confirm expired suspended process terminated", out_result);
            }
        } else {
            status = prk_set_process_start_failure("cannot terminate expired suspended process", out_result);
        }
    } else if (start_pipe_threads(spawn)) {
        ready_ms = GetTickCount64();
        const int expired = ready_ms >= deadline_ms;
        if (expired || ResumeThread(process.hThread) == (DWORD)-1) {
            /* Never resume after expiry, even if creation/setup used the entire deadline.
               Use the existing job-and-pipe cleanup, and retain a forced timeout outcome. */
            (void)wait_for_child(spawn, process.hProcess, GetTickCount64(), 1);
            status = expired ? finish_result(spawn, process.hProcess, 1, started_ms, out_result)
                             : prk_set_process_start_failure("cannot resume suspended process", out_result);
        } else {
            const int is_killed = wait_for_child(spawn, process.hProcess, deadline_ms, 0);
            status = finish_result(spawn, process.hProcess, is_killed, started_ms, out_result);
        }
    } else {
        /* A partially initialized spawn must never run user code. */
        (void)TerminateProcess(process.hProcess, 1);
    }
    if (status == PRK_STATUS_OK && out_result->outcome != PRK_PROCESS_FAILED_TO_START) {
        out_result->suspended_startup_ms = ready_ms - started_ms;
    }
    close_handle(&process.hThread);
    close_handle(&process.hProcess);
    return status;
}

/** @brief Releases every handle and buffer of a spawn. */
static void release_spawn(WindowsSpawn* spawn) {
    close_handle(&spawn->child_input);
    close_handle(&spawn->child_output);
    close_handle(&spawn->child_error);
    for (int index = 0; index < 3; ++index) {
        if (spawn->threads[index] != NULL) {
            (void)WaitForSingleObject(spawn->threads[index], INFINITE);
            close_handle(&spawn->threads[index]);
        }
    }
    close_handle(&spawn->writer.pipe);
    close_handle(&spawn->output.pipe);
    close_handle(&spawn->error.pipe);
    close_handle(&spawn->job);
    prk_free_process_output(&spawn->output.buffer);
    prk_free_process_output(&spawn->error.buffer);
}

/* ------------------------------------------------------------------ Windows command shims (#151) */

/** @brief The command line to start, after resolving Windows shims. */
typedef struct WindowsLaunch {
    char* command_line_utf8; /**< malloc'd command line for CreateProcessW. */
    const char* failure;     /**< Static start-failure message, or NULL to start command_line_utf8. */
} WindowsLaunch;

/** @brief Converts UTF-16 to a malloc'd UTF-8 string, or NULL. (Defined above.) */

/** @brief Returns 1 when @p path names an existing file (not a directory). */
static int is_existing_file(const wchar_t* path) {
    const DWORD attributes = GetFileAttributesW(path);
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

/** @brief Returns the value of @p name in merged "NAME=VALUE" entries, or NULL. Names compare case-insensitively. */
static const char* find_environment_value(const char* const* entries, size_t count, const char* name) {
    const size_t length = strlen(name);
    for (size_t index = 0; index < count; ++index) {
        if (_strnicmp(entries[index], name, length) == 0 && entries[index][length] == '=') {
            return entries[index] + length + 1;
        }
    }
    return NULL;
}

/** @brief Builds the environment the child will see, as UTF-8 entries. @return PRK_STATUS_OK or OUT_OF_MEMORY. */
static PrkStatus build_effective_environment(const PrkProcessRequest* request, const char*** out_entries,
                                             size_t* out_count, char*** out_parent, size_t* out_parent_count) {
    char** parent = NULL;
    size_t parent_count = 0;
    *out_parent = NULL;
    if (request->is_environment_inherited && !read_parent_environment(&parent, &parent_count)) {
        return PRK_STATUS_OUT_OF_MEMORY;
    }
    *out_parent = parent;
    *out_parent_count = parent_count;
    return prk_merge_process_environment((const char* const*)parent, parent_count, request, 1, out_entries, out_count);
}

/** @brief Joins a directory and a file name with a backslash. @return malloc'd UTF-8 path, or NULL. */
static char* join_directory_and_name(const char* directory, const char* name) {
    const size_t directory_length = strlen(directory);
    const size_t name_length = strlen(name);
    const int needs_separator =
        directory_length > 0 && directory[directory_length - 1] != '\\' && directory[directory_length - 1] != '/';
    char* const joined = (char*)malloc(directory_length + (size_t)needs_separator + name_length + 1);
    if (joined == NULL) {
        return NULL;
    }
    memcpy(joined, directory, directory_length);
    if (needs_separator) {
        joined[directory_length] = '\\';
    }
    memcpy(joined + directory_length + (size_t)needs_separator, name, name_length + 1);
    return joined;
}

/** @brief Makes @p path absolute against the caller's current directory. @return malloc'd UTF-8 path, or NULL. */
static char* make_absolute_path(const char* path) {
    wchar_t* const wide = convert_to_wide(path);
    if (wide == NULL) {
        return NULL;
    }
    const DWORD needed = GetFullPathNameW(wide, 0, NULL, NULL);
    wchar_t* const full = needed > 0 ? (wchar_t*)malloc((size_t)needed * sizeof *full) : NULL;
    char* result = NULL;
    if (full != NULL && GetFullPathNameW(wide, needed, full, NULL) != 0) {
        result = convert_to_utf8(full);
    }
    free(full);
    free(wide);
    return result;
}

/** @brief Checks whether UTF-8 @p path is an existing file. */
static int is_existing_utf8_file(const char* path) {
    wchar_t* const wide = convert_to_wide(path);
    const int exists = wide != NULL && is_existing_file(wide);
    free(wide);
    return exists;
}

/**
 * @brief Looks for any candidate in @p directory.
 * @return malloc'd absolute path of the first existing candidate, NULL when none exists or on allocation failure
 *         (then *out_of_memory is set).
 */
static char* find_candidate_in_directory(const char* directory, char* const* candidates, size_t candidate_count,
                                         int* out_of_memory) {
    if (directory == NULL || directory[0] == '\0') {
        return NULL;
    }
    for (size_t index = 0; index < candidate_count; ++index) {
        char* const joined = join_directory_and_name(directory, candidates[index]);
        if (joined == NULL) {
            *out_of_memory = 1;
            return NULL;
        }
        if (is_existing_utf8_file(joined)) {
            char* const absolute = make_absolute_path(joined);
            free(joined);
            *out_of_memory = absolute == NULL;
            return absolute;
        }
        free(joined);
    }
    return NULL;
}

/** @brief Returns a system folder as malloc'd UTF-8: 0 = system directory, 1 = Windows directory. */
static char* read_system_folder(int windows_directory) {
    wchar_t buffer[MAX_PATH + 1];
    const UINT length =
        windows_directory ? GetWindowsDirectoryW(buffer, MAX_PATH) : GetSystemDirectoryW(buffer, MAX_PATH);
    if (length == 0 || length > MAX_PATH) {
        return NULL;
    }
    return convert_to_utf8(buffer);
}

/** @brief Returns the folder of the running executable as malloc'd UTF-8, or NULL. */
static char* read_application_folder(void) {
    wchar_t buffer[32768];
    const DWORD length = GetModuleFileNameW(NULL, buffer, (DWORD)(sizeof buffer / sizeof buffer[0]));
    if (length == 0 || length >= sizeof buffer / sizeof buffer[0]) {
        return NULL;
    }
    DWORD end = length;
    while (end > 0 && buffer[end - 1] != L'\\' && buffer[end - 1] != L'/') {
        --end;
    }
    buffer[end > 0 ? end - 1 : 0] = L'\0';
    return convert_to_utf8(buffer);
}

/** @brief Returns the caller's current directory as malloc'd UTF-8, or NULL. */
static char* read_current_folder(void) {
    const DWORD needed = GetCurrentDirectoryW(0, NULL);
    wchar_t* const buffer = needed > 0 ? (wchar_t*)malloc((size_t)needed * sizeof *buffer) : NULL;
    char* result = NULL;
    if (buffer != NULL && GetCurrentDirectoryW(needed, buffer) != 0) {
        result = convert_to_utf8(buffer);
    }
    free(buffer);
    return result;
}

/** @brief Searches one PATH string (';'-separated, entries may be quoted) for the candidates. */
static char* find_candidate_on_path(const char* path_value, char* const* candidates, size_t candidate_count,
                                    int* out_of_memory) {
    if (path_value == NULL) {
        return NULL;
    }
    for (const char* cursor = path_value; !*out_of_memory;) {
        const char* end = cursor;
        if (*cursor == '"') {
            ++cursor;
            end = cursor + strcspn(cursor, "\"");
        } else {
            end = cursor + strcspn(cursor, ";");
        }
        const size_t length = (size_t)(end - cursor);
        if (length > 0) {
            char* const directory = (char*)malloc(length + 1);
            if (directory == NULL) {
                *out_of_memory = 1;
                return NULL;
            }
            memcpy(directory, cursor, length);
            directory[length] = '\0';
            char* const found = find_candidate_in_directory(directory, candidates, candidate_count, out_of_memory);
            free(directory);
            if (found != NULL) {
                return found;
            }
        }
        const char* next = end;
        if (*next == '"') {
            ++next;
        }
        if (*next == '\0') {
            break;
        }
        cursor = next + 1;
    }
    return NULL;
}

/** @brief Searches the CreateProcessW locations for a bare name: application folder, current folder, system
 *         folders, Windows folder, then PATH. @return malloc'd absolute path, or NULL. */
static char* find_bare_program(const char* program, const char* const* environment, size_t environment_count,
                               int* out_of_memory) {
    char** candidates = NULL;
    size_t candidate_count = 0;
    if (prk_build_windows_program_candidates(program, find_environment_value(environment, environment_count, "PATHEXT"),
                                             &candidates, &candidate_count) != PRK_STATUS_OK) {
        *out_of_memory = 1;
        return NULL;
    }
    char* application = read_application_folder();
    char* current = read_current_folder();
    char* system = read_system_folder(0);
    char* windows = read_system_folder(1);
    char* system16 = windows != NULL ? join_directory_and_name(windows, "System") : NULL;
    const int searches_current =
        find_environment_value(environment, environment_count, "NoDefaultCurrentDirectoryInExePath") == NULL;
    const char* const folders[] = {application, searches_current ? current : NULL, system, system16, windows};
    char* found = NULL;
    for (size_t index = 0; found == NULL && !*out_of_memory && index < sizeof folders / sizeof folders[0]; ++index) {
        found = find_candidate_in_directory(folders[index], candidates, candidate_count, out_of_memory);
    }
    if (found == NULL && !*out_of_memory) {
        found = find_candidate_on_path(find_environment_value(environment, environment_count, "PATH"), candidates,
                                       candidate_count, out_of_memory);
    }
    free(application);
    free(current);
    free(system);
    free(windows);
    free(system16);
    prk_free_windows_program_candidates(candidates, candidate_count);
    return found;
}

/** @brief Resolves a program given as a path (relative paths start at the caller's current folder). */
static char* find_program_by_path(const char* program, const char* const* environment, size_t environment_count,
                                  int* out_of_memory) {
    char** candidates = NULL;
    size_t candidate_count = 0;
    if (prk_build_windows_program_candidates(program, find_environment_value(environment, environment_count, "PATHEXT"),
                                             &candidates, &candidate_count) != PRK_STATUS_OK) {
        *out_of_memory = 1;
        return NULL;
    }
    char* found = NULL;
    for (size_t index = 0; found == NULL && index < candidate_count; ++index) {
        if (is_existing_utf8_file(candidates[index])) {
            found = make_absolute_path(candidates[index]);
            *out_of_memory = found == NULL;
        }
    }
    prk_free_windows_program_candidates(candidates, candidate_count);
    return found;
}

/** @brief Finds pwsh.exe on the search locations, else Windows PowerShell in the system folder. @return malloc'd. */
static char* find_powershell_host(const char* const* environment, size_t environment_count, int* out_of_memory) {
    char* const pwsh = find_bare_program("pwsh.exe", environment, environment_count, out_of_memory);
    if (pwsh != NULL || *out_of_memory) {
        return pwsh;
    }
    char* const system = read_system_folder(0);
    char* const powershell =
        system != NULL ? join_directory_and_name(system, "WindowsPowerShell\\v1.0\\powershell.exe") : NULL;
    free(system);
    if (powershell != NULL && is_existing_utf8_file(powershell)) {
        return powershell;
    }
    free(powershell);
    return NULL;
}

/** @brief Builds the powershell command line: host -NoProfile -NonInteractive -ExecutionPolicy Bypass -File script
 * args. */
static PrkStatus format_powershell_command_line(const char* host, const char* script, const PrkProcessRequest* request,
                                                char** out_command_line) {
    const size_t count = request->argument_count + 6;
    const char** const arguments = (const char**)malloc(count * sizeof *arguments);
    if (arguments == NULL) {
        return PRK_STATUS_OUT_OF_MEMORY;
    }
    const char* const prefix[] = {"-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-File", script};
    memcpy(arguments, prefix, sizeof prefix);
    for (size_t index = 0; index < request->argument_count; ++index) {
        arguments[6 + index] = request->arguments[index];
    }
    const PrkStatus status = prk_format_windows_command_line(host, arguments, count, out_command_line);
    free(arguments);
    return status;
}

/**
 * @brief Resolves Windows command shims for @p request and builds the command line to start.
 *
 * Direct programs (.exe and the like) keep the command line built from the request unchanged. A .cmd or .bat
 * file runs through cmd.exe /d /s /v:off /c, and a .ps1 script through pwsh.exe or powershell.exe -File.
 * When nothing is found the original command line is kept, so CreateProcessW reports the usual
 * "executable not found" diagnostic.
 */
static PrkStatus prepare_windows_launch(const PrkProcessRequest* request, WindowsLaunch* out_launch) {
    out_launch->command_line_utf8 = NULL;
    out_launch->failure = NULL;
    PrkStatus status = prk_format_windows_command_line(request->executable, request->arguments, request->argument_count,
                                                       &out_launch->command_line_utf8);
    if (status != PRK_STATUS_OK) {
        return status;
    }
    const char** environment = NULL;
    size_t environment_count = 0;
    char** parent = NULL;
    size_t parent_count = 0;
    status = build_effective_environment(request, &environment, &environment_count, &parent, &parent_count);
    char* resolved = NULL;
    int out_of_memory = 0;
    if (status == PRK_STATUS_OK) {
        resolved = prk_windows_program_is_path(request->executable)
                       ? find_program_by_path(request->executable, environment, environment_count, &out_of_memory)
                       : find_bare_program(request->executable, environment, environment_count, &out_of_memory);
    }
    const PrkWindowsShimKind kind = resolved != NULL ? prk_classify_windows_program(resolved) : PRK_WINDOWS_SHIM_DIRECT;
    if (status == PRK_STATUS_OK && kind == PRK_WINDOWS_SHIM_BATCH) {
        char* const system = read_system_folder(0);
        char* const processor = system != NULL ? join_directory_and_name(system, "cmd.exe") : NULL;
        free(system);
        char* batch_line = NULL;
        if (processor == NULL) {
            out_of_memory = 1;
        } else if (prk_format_windows_batch_command_line(processor, resolved, request->arguments,
                                                         request->argument_count,
                                                         &batch_line) == PRK_STATUS_INVALID_ARGUMENT) {
            out_launch->failure = "cannot start a batch file with an argument containing a double quote or newline";
        } else if (batch_line == NULL) {
            out_of_memory = 1;
        } else {
            free(out_launch->command_line_utf8);
            out_launch->command_line_utf8 = batch_line;
        }
        free(processor);
    } else if (status == PRK_STATUS_OK && kind == PRK_WINDOWS_SHIM_POWERSHELL) {
        char* const host = find_powershell_host(environment, environment_count, &out_of_memory);
        char* powershell_line = NULL;
        if (host == NULL && !out_of_memory) {
            out_launch->failure = "cannot start a PowerShell script: neither pwsh.exe nor powershell.exe was found";
        } else if (host != NULL) {
            status = format_powershell_command_line(host, resolved, request, &powershell_line);
            if (status == PRK_STATUS_OK) {
                free(out_launch->command_line_utf8);
                out_launch->command_line_utf8 = powershell_line;
            }
        }
        free(host);
    }
    free(resolved);
    free((void*)environment);
    free_strings(parent, parent_count);
    if (out_of_memory && status == PRK_STATUS_OK) {
        status = PRK_STATUS_OUT_OF_MEMORY;
    }
    return status;
}

PrkStatus prk_spawn_system_process(void* runner_state, const PrkProcessRequest* request, PrkProcessResult* out_result) {
    (void)runner_state;
    if (out_result == NULL || prk_check_process_request(request) != PRK_STATUS_OK) {
        return PRK_STATUS_INVALID_ARGUMENT;
    }
    WindowsLaunch launch;
    PrkStatus status = prepare_windows_launch(request, &launch);
    char* const command_line_utf8 = launch.command_line_utf8;
    if (status == PRK_STATUS_OK && launch.failure != NULL) {
        status = prk_set_process_start_failure(launch.failure, out_result);
        free(command_line_utf8);
        return status;
    }
    wchar_t* const command_line = status == PRK_STATUS_OK ? convert_to_wide(command_line_utf8) : NULL;
    const int has_directory = request->working_directory != NULL && request->working_directory[0] != '\0';
    wchar_t* const directory = has_directory ? convert_to_wide(request->working_directory) : NULL;
    wchar_t* environment = NULL;
    if (status == PRK_STATUS_OK) {
        status = command_line == NULL || (has_directory && directory == NULL)
                     ? PRK_STATUS_OUT_OF_MEMORY
                     : prepare_environment(request, &environment);
    }
    WindowsSpawn spawn;
    memset(&spawn, 0, sizeof spawn);
    const size_t limit =
        request->output_limit_bytes != 0 ? request->output_limit_bytes : PRK_PROCESS_DEFAULT_OUTPUT_LIMIT_BYTES;
    spawn.output.buffer.limit = spawn.error.buffer.limit = limit;
    spawn.writer.bytes = request->standard_input;
    spawn.writer.length = request->standard_input_length;
    if (status == PRK_STATUS_OK) {
        if (!open_pipe(&spawn.child_input, &spawn.writer.pipe, 1) ||
            !open_pipe(&spawn.child_output, &spawn.output.pipe, 0) ||
            !open_pipe(&spawn.child_error, &spawn.error.pipe, 0)) {
            status = prk_set_process_start_failure("cannot start a process: no pipes available", out_result);
        } else {
            status = spawn_prepared(&spawn, request, command_line, directory, environment, out_result);
        }
    }
    release_spawn(&spawn);
    free(environment);
    free(directory);
    free(command_line);
    free(command_line_utf8);
    return status;
}

#endif /* _WIN32 */
