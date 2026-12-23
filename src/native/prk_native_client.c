#define _POSIX_C_SOURCE 200809L
/**
 * @file prk_native_client.c
 * @brief Parent side of isolated native fixture calls (#136): starts this executable again as the fixture runner,
 *        sends the request, and turns the runner's end and response into a PrkNativeCallResult. Also finds the
 *        running executable's path.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#else
#include <unistd.h>
#endif

#include "prk_native_internal.h"

void prk_release_native_call_result(PrkNativeCallResult* result) {
    if (result != NULL) {
        free(result->output);
        result->output = NULL;
        result->output_length = 0;
    }
}

int prk_find_running_executable_path(char* out_path, size_t capacity) {
    if (out_path == NULL || capacity == 0) {
        return 0;
    }
    out_path[0] = '\0';
#if defined(_WIN32)
    wchar_t wide[4096];
    const DWORD length = GetModuleFileNameW(NULL, wide, (DWORD)(sizeof wide / sizeof wide[0]));
    if (length == 0 || length >= sizeof wide / sizeof wide[0]) {
        return 0;
    }
    const int written = WideCharToMultiByte(CP_UTF8, 0, wide, -1, out_path, (int)capacity, NULL, NULL);
    return written > 0;
#elif defined(__APPLE__)
    char buffer[4096];
    uint32_t size = sizeof buffer;
    if (_NSGetExecutablePath(buffer, &size) != 0 || strlen(buffer) >= capacity) {
        return 0;
    }
    snprintf(out_path, capacity, "%s", buffer);
    return 1;
#else
    const ssize_t length = readlink("/proc/self/exe", out_path, capacity - 1);
    if (length <= 0 || (size_t)length >= capacity - 1) {
        out_path[0] = '\0';
        return 0;
    }
    out_path[length] = '\0';
    return 1;
#endif
}

/** @brief Validates the request before any process starts. @return OK status, or the failure to report. */
static PrkNativeCallStatus prk_check_native_call_request(const char* library, const char* export_name,
                                                         const char* signature, const PrkNativeArgument* arguments,
                                                         size_t argument_count, char* message, size_t capacity) {
    PrkNativeSignature parsed;
    const char* problem = NULL;
    if (!prk_is_native_export_name_valid(export_name)) {
        snprintf(message, capacity, "export must be a plain C identifier");
        return PRK_NATIVE_UNSUPPORTED_SIGNATURE;
    }
    if (!prk_parse_native_signature(signature, &parsed, &problem)) {
        snprintf(message, capacity, "unsupported signature: %s", problem);
        return PRK_NATIVE_UNSUPPORTED_SIGNATURE;
    }
    if (!prk_do_native_arguments_match(&parsed, arguments, argument_count, &problem)) {
        snprintf(message, capacity, "arguments do not match signature: %s", problem);
        return PRK_NATIVE_ARGUMENT_MISMATCH;
    }
    if (!prk_is_native_fixture_path_explicit(library)) {
        snprintf(message, capacity, "fixture path must be an explicit file path containing '/' or '\\': %s",
                 library != NULL ? library : "");
        return PRK_NATIVE_INVALID_FIXTURE_PATH;
    }
    return PRK_NATIVE_OK;
}

PrkStatus prk_call_native_fixture(PrkProcessRunner runner, const char* runner_executable, const char* library,
                                  const char* export_name, const char* signature, const PrkNativeArgument* arguments,
                                  size_t argument_count, uint64_t timeout_ms, PrkNativeCallResult* out_result) {
    if (out_result == NULL || runner.spawn_process == NULL || runner_executable == NULL) {
        return PRK_STATUS_INVALID_ARGUMENT;
    }
    memset(out_result, 0, sizeof *out_result);
    out_result->status = prk_check_native_call_request(library, export_name, signature, arguments, argument_count,
                                                       out_result->message, sizeof out_result->message);
    if (out_result->status != PRK_NATIVE_OK) {
        return PRK_STATUS_OK;
    }
    char* request_text = NULL;
    size_t request_length = 0;
    const PrkStatus build_status = prk_build_native_request_text(library, export_name, signature, arguments,
                                                                 argument_count, &request_text, &request_length);
    if (build_status != PRK_STATUS_OK) {
        return build_status;
    }

    const char* const runner_arguments[] = {PRK_NATIVE_FIXTURE_RUNNER_ARGUMENT};
    PrkProcessRequest process_request;
    memset(&process_request, 0, sizeof process_request);
    process_request.executable = runner_executable;
    process_request.arguments = runner_arguments;
    process_request.argument_count = 1;
    process_request.is_environment_inherited = 1;
    process_request.standard_input = request_text;
    process_request.standard_input_length = request_length;
    process_request.timeout_ms = timeout_ms != 0 ? timeout_ms : PRK_NATIVE_DEFAULT_TIMEOUT_MS;
    PrkProcessResult process_result;
    memset(&process_result, 0, sizeof process_result);
    const PrkStatus status = runner.spawn_process(runner.runner_state, &process_request, &process_result);
    free(request_text);
    if (status != PRK_STATUS_OK) {
        return status;
    }
    out_result->elapsed_ms = process_result.elapsed_ms;
    const int has_response =
        process_result.outcome == PRK_PROCESS_EXITED && process_result.exit_code == 0 &&
        process_result.standard_output != NULL &&
        prk_parse_native_response(process_result.standard_output, process_result.standard_output_length, out_result);
    if (!has_response) {
        free(out_result->output);
        out_result->output = NULL;
        out_result->output_length = 0;
        out_result->status = prk_classify_native_runner_end(process_result.outcome, process_result.exit_code);
        if (out_result->status == PRK_NATIVE_TIMED_OUT) {
            snprintf(out_result->message, sizeof out_result->message, "native fixture call timed out after %llu ms",
                     (unsigned long long)process_request.timeout_ms);
        } else if (out_result->status == PRK_NATIVE_RUNNER_FAILED) {
            snprintf(out_result->message, sizeof out_result->message, "isolated fixture runner failed to start: %s",
                     process_result.error_message);
        } else if (process_result.outcome == PRK_PROCESS_EXITED) {
            snprintf(out_result->message, sizeof out_result->message,
                     "native fixture runner ended with exit code %d and no response (fixture crash)",
                     process_result.exit_code);
        } else {
            snprintf(out_result->message, sizeof out_result->message,
                     "native fixture runner was killed by signal %d (fixture crash)",
                     process_result.termination_signal);
        }
    }
    prk_release_process_result(&process_result);
    return PRK_STATUS_OK;
}
