/*
 * Real Windows child process, deterministic monotonic clock. Inject only clock
 * and resume observation; all spawn, job, pipe, termination and wait calls are native.
 */
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <stdio.h>
#include <string.h>

static unsigned int tick_calls, expiration_call, resumed;
static ULONGLONG WINAPI injected_ticks(void) {
    return ++tick_calls < expiration_call ? 1000ULL : 1300ULL;
}
static DWORD WINAPI counted_resume(HANDLE thread) {
    ++resumed;
    return ResumeThread(thread);
}
#define GetTickCount64 injected_ticks
#define ResumeThread counted_resume
#include "../../src/process/prk_process_windows.c"
#undef ResumeThread
#undef GetTickCount64

static int check_expired(const char* child, unsigned int expire_call) {
    const char* args[] = {"exit", "0"};
    PrkProcessRequest req = {0};
    PrkProcessResult result = {0};
    req.executable = child;
    req.arguments = args;
    req.argument_count = 2;
    req.is_environment_inherited = 1;
    req.timeout_ms = 300;
    tick_calls = resumed = 0;
    expiration_call = expire_call;
    PrkStatus status = prk_spawn_system_process(NULL, &req, &result);
    const int pass = status == PRK_STATUS_OK && result.outcome == PRK_PROCESS_TIMED_OUT &&
        resumed == 0 && result.standard_output_length == 0 && result.standard_error_length == 0 &&
        result.elapsed_ms == 300 && result.suspended_startup_ms == 300;
    if (!pass) {
        (void)fprintf(stderr, "expiry call %u: status=%d outcome=%d resumes=%u elapsed=%llu\n",
            expire_call, (int)status, (int)result.outcome, resumed, (unsigned long long)result.elapsed_ms);
    }
    prk_release_process_result(&result);
    return pass;
}
int main(int argc, char** argv) {
    if (argc != 2) return 2;
    const int after_create = check_expired(argv[1], 2);
    const int after_pipes = check_expired(argv[1], 3);
    return after_create && after_pipes ? 0 : 1;
}
