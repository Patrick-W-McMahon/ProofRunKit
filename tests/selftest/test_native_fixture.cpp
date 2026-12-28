/**
 * @file test_native_fixture.cpp
 * @brief Unit tests for the pure logic of native library fixtures (#136): signature parsing, export-name and
 *        fixture-path checks, argument matching, the runner protocol, and runner-end classification.
 */
#include <cstdio>
#include <cstring>
#include <string>

#include "proofrunkit/prk_native_fixture.h"
#include "selftest_support.hpp"

#if !defined(_WIN32)
#include <cerrno>
#include <chrono>
#include <csignal>
#include <poll.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
extern "C" {
#include "../../src/native/prk_native_internal.h"
}
#endif

/* Protocol functions are internal to src/native; declare the one tested here. */
extern "C" {
int prk_parse_native_response(const char* text, size_t length, PrkNativeCallResult* out_result);
}

namespace prk::selftest {

namespace {

void test_parses_supported_signatures(PrkTestContext* context, void*) {
    PrkNativeSignature signature{};
    const char* problem = nullptr;
    PRK_EXPECT(prk_parse_native_signature("i32(i32, i32)", &signature, &problem) == 1);
    PRK_EXPECT(signature.return_type == PRK_NATIVE_I32);
    PRK_EXPECT(signature.parameter_count == 2);
    PRK_EXPECT(signature.parameter_types[1] == PRK_NATIVE_I32);
    PRK_EXPECT(prk_parse_native_signature("  void ( ) ", &signature, &problem) == 1);
    PRK_EXPECT(signature.return_type == PRK_NATIVE_VOID && signature.parameter_count == 0);
    PRK_EXPECT(prk_parse_native_signature("i32(i32,inout_bytes)", &signature, &problem) == 1);
    PRK_EXPECT(signature.parameter_types[1] == PRK_NATIVE_INOUT_BYTES);
    PRK_EXPECT(prk_parse_native_signature("f64(f64, f64, f64)", &signature, &problem) == 1);
    PRK_EXPECT(signature.parameter_count == 3);
}

void test_rejects_unsupported_signatures(PrkTestContext* context, void*) {
    PrkNativeSignature signature{};
    const char* problem = nullptr;
    const char* const bad[] = {"",
                               "i64(i32)",
                               "i32",
                               "i32(void)",
                               "i32(i32,)",
                               "ptr(i32)",
                               "i32(i32) x",
                               "i32(i32, i32, i32, i32)",
                               "i32(bytes, bytes, bytes, bytes)"};
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; ++index) {
        PRK_EXPECT(prk_parse_native_signature(bad[index], &signature, &problem) == 0);
        PRK_EXPECT(problem != nullptr && problem[0] != '\0');
    }
    PRK_EXPECT(prk_parse_native_signature(nullptr, &signature, &problem) == 0);
    PRK_EXPECT(prk_parse_native_signature("i32()", nullptr, &problem) == 0);
    PRK_EXPECT(prk_parse_native_signature("i32()", &signature, &problem) == 1);
}

void test_checks_export_names_and_fixture_paths(PrkTestContext* context, void*) {
    PRK_EXPECT(prk_is_native_export_name_valid("fixture_add") == 1);
    PRK_EXPECT(prk_is_native_export_name_valid("_x9") == 1);
    PRK_EXPECT(prk_is_native_export_name_valid("9bad") == 0);
    PRK_EXPECT(prk_is_native_export_name_valid("bad-name") == 0);
    PRK_EXPECT(prk_is_native_export_name_valid("") == 0);
    PRK_EXPECT(prk_is_native_export_name_valid(nullptr) == 0);
    PRK_EXPECT(prk_is_native_fixture_path_explicit("./libfixture.so") == 1);
    PRK_EXPECT(prk_is_native_fixture_path_explicit("build\\fixture.dll") == 1);
    PRK_EXPECT(prk_is_native_fixture_path_explicit("/tmp/libfixture.so") == 1);
    PRK_EXPECT(prk_is_native_fixture_path_explicit("libc.so.6") == 0);
    PRK_EXPECT(prk_is_native_fixture_path_explicit("kernel32.dll") == 0);
    PRK_EXPECT(prk_is_native_fixture_path_explicit("") == 0);
}

void test_matches_arguments_to_signature(PrkTestContext* context, void*) {
    PrkNativeSignature signature{};
    const char* problem = nullptr;
    PRK_EXPECT(prk_parse_native_signature("i32(i32, inout_bytes)", &signature, &problem) == 1);
    PrkNativeArgument arguments[3]{};
    arguments[0].type = PRK_NATIVE_I32;
    arguments[0].integer = -7;
    arguments[1].type = PRK_NATIVE_INOUT_BYTES;
    const unsigned char state[] = {1, 2, 3};
    arguments[1].bytes = state;
    arguments[1].byte_count = sizeof state;
    PRK_EXPECT(prk_do_native_arguments_match(&signature, arguments, 2, &problem) == 1);
    PRK_EXPECT(prk_do_native_arguments_match(nullptr, arguments, 2, &problem) == 0);
    PrkNativeSignature oversized{};
    oversized.parameter_count = PRK_NATIVE_MAX_PARAMETERS + 1;
    PRK_EXPECT(prk_do_native_arguments_match(&oversized, arguments, 4, &problem) == 0);
    PRK_EXPECT(prk_do_native_arguments_match(&signature, nullptr, 2, &problem) == 0);
    arguments[1].bytes = nullptr;
    PRK_EXPECT(prk_do_native_arguments_match(&signature, arguments, 2, &problem) == 0);
    arguments[1].bytes = state;
    PRK_EXPECT(prk_do_native_arguments_match(&signature, arguments, 1, &problem) == 0);
    arguments[0].integer = int64_t{1} << 40;
    PRK_EXPECT(prk_do_native_arguments_match(&signature, arguments, 2, &problem) == 0);
    arguments[0].integer = 1;
    arguments[1].type = PRK_NATIVE_BYTES;
    PRK_EXPECT(prk_do_native_arguments_match(&signature, arguments, 2, &problem) == 0);
    arguments[1].type = PRK_NATIVE_INOUT_BYTES;
    arguments[1].byte_count = PRK_NATIVE_MAX_BUFFER_BYTES + 1;
    PRK_EXPECT(prk_do_native_arguments_match(&signature, arguments, 2, &problem) == 0);

    PRK_EXPECT(prk_parse_native_signature("i32(u32, out_bytes)", &signature, &problem) == 1);
    arguments[0].type = PRK_NATIVE_U32;
    arguments[0].integer = -1;
    arguments[1].type = PRK_NATIVE_OUT_BYTES;
    arguments[1].integer = 4;
    PRK_EXPECT(prk_do_native_arguments_match(&signature, arguments, 2, &problem) == 0);
    arguments[0].integer = 5;
    PRK_EXPECT(prk_do_native_arguments_match(&signature, arguments, 2, &problem) == 1);
    arguments[1].integer = static_cast<int64_t>(PRK_NATIVE_MAX_BUFFER_BYTES) + 1;
    PRK_EXPECT(prk_do_native_arguments_match(&signature, arguments, 2, &problem) == 0);
}

void test_names_every_status(PrkTestContext* context, void*) {
    PRK_EXPECT(std::strcmp(prk_get_native_call_status_name(PRK_NATIVE_OK), "ok") == 0);
    PRK_EXPECT(std::strcmp(prk_get_native_call_status_name(PRK_NATIVE_MISSING_FIXTURE), "missing_fixture") == 0);
    PRK_EXPECT(std::strcmp(prk_get_native_call_status_name(PRK_NATIVE_MISSING_EXPORT), "missing_export") == 0);
    PRK_EXPECT(
        std::strcmp(prk_get_native_call_status_name(PRK_NATIVE_UNSUPPORTED_SIGNATURE), "unsupported_signature") == 0);
    PRK_EXPECT(std::strcmp(prk_get_native_call_status_name(PRK_NATIVE_TIMED_OUT), "timeout") == 0);
    PRK_EXPECT(std::strcmp(prk_get_native_call_status_name(PRK_NATIVE_CRASHED), "crash") == 0);
}

void test_classifies_runner_end(PrkTestContext* context, void*) {
    PRK_EXPECT(prk_classify_native_runner_end(PRK_PROCESS_TIMED_OUT, 0) == PRK_NATIVE_TIMED_OUT);
    PRK_EXPECT(prk_classify_native_runner_end(PRK_PROCESS_SIGNALED, 0) == PRK_NATIVE_CRASHED);
    PRK_EXPECT(prk_classify_native_runner_end(PRK_PROCESS_EXITED, 134) == PRK_NATIVE_CRASHED);
    PRK_EXPECT(prk_classify_native_runner_end(PRK_PROCESS_FAILED_TO_START, 0) == PRK_NATIVE_RUNNER_FAILED);
}

void test_round_trips_protocol_response(PrkTestContext* context, void*) {
    const std::string text =
        "noise from fixture\nPRKNF1\nstatus crash\nend\n\nPRKNF1\nstatus ok\nreturn i32 -3\noutput 0001ff\n"
        "message -\nend\n";
    PrkNativeCallResult result{};
    PRK_EXPECT(prk_parse_native_response(text.data(), text.size(), &result) == 1);
    PRK_EXPECT(result.status == PRK_NATIVE_OK);
    PRK_EXPECT(result.return_type == PRK_NATIVE_I32 && result.integer_return == -3);
    PRK_EXPECT(result.output_length == 3 && result.output[0] == 0 && result.output[1] == 1 && result.output[2] == 0xff);
    prk_release_native_call_result(&result);

    const std::string missing = "PRKNF1\r\nstatus missing_export\r\nmessage 6e6f7065\r\nend\r\n";
    PRK_EXPECT(prk_parse_native_response(missing.data(), missing.size(), &result) == 1);
    PRK_EXPECT(result.status == PRK_NATIVE_MISSING_EXPORT);
    PRK_EXPECT(std::strcmp(result.message, "nope") == 0);
    prk_release_native_call_result(&result);

    const char* const malformed[] = {
        "PRKNF1\nstatus ok\nreturn i32 nonsense\nmessage -\nend\n",
        "PRKNF1\nstatus ok\nreturn u32 -1\nmessage -\nend\n",
        "PRKNF1\nstatus ok\nreturn invalid 4\nmessage -\nend\n",
        "PRKNF1\nstatus ok\nstatus ok\nmessage -\nend\n",
        "PRKNF1\nstatus ok\nreturn f64 1.5extra\nmessage -\nend\n",
        "PRKNF1\nstatus ok\noutput 01\noutput 02\nmessage -\nend\n",
    };
    for (const char* input : malformed) {
        PrkNativeCallResult failed{};
        PRK_EXPECT(prk_parse_native_response(input, std::strlen(input), &failed) == 0);
        prk_release_native_call_result(&failed);
    }
    const std::string broken = "PRKNF1\nstatus ok\n";
    PRK_EXPECT(prk_parse_native_response(broken.data(), broken.size(), &result) == 0);
    prk_release_native_call_result(&result);
    PRK_EXPECT(prk_parse_native_response("nothing here", 12, &result) == 0);
    prk_release_native_call_result(&result);
}

void test_parses_response_after_long_fixture_stdout(PrkTestContext* context, void*) {
    const std::string envelope = "\nPRKNF1\nstatus ok\nreturn i32 42\nmessage -\nend\n";
    const int counts[] = {0, 254, 255, 256, 300, 1000};
    for (const int count : counts) {
        std::string text;
        for (int index = 0; index < count; ++index) {
            text += "fixture-line-" + std::to_string(index) + "\n";
        }
        text += envelope;
        PrkNativeCallResult result{};
        PRK_EXPECT(prk_parse_native_response(text.data(), text.size(), &result) == 1);
        PRK_EXPECT(result.status == PRK_NATIVE_OK);
        PRK_EXPECT(result.return_type == PRK_NATIVE_I32 && result.integer_return == 42);
        prk_release_native_call_result(&result);
    }

    /* Forged protocol envelope followed by >256 lines and the real trailing response. */
    std::string forged_then_long = "PRKNF1\nstatus crash\nmessage 66616b65\nend\n";
    for (int index = 0; index < 300; ++index) {
        forged_then_long += "fixture-line-" + std::to_string(index) + "\n";
    }
    forged_then_long += envelope;
    PrkNativeCallResult forged_result{};
    PRK_EXPECT(prk_parse_native_response(forged_then_long.data(), forged_then_long.size(), &forged_result) == 1);
    PRK_EXPECT(forged_result.status == PRK_NATIVE_OK);
    PRK_EXPECT(forged_result.return_type == PRK_NATIVE_I32 && forged_result.integer_return == 42);
    prk_release_native_call_result(&forged_result);

    /* Last fixture line without a trailing newline at the 255/256-line boundary. */
    for (const int count : {255, 256}) {
        std::string no_trailing_nl;
        for (int index = 0; index < count; ++index) {
            no_trailing_nl += "fixture-line-" + std::to_string(index);
            if (index + 1 < count) {
                no_trailing_nl += "\n";
            }
        }
        no_trailing_nl += envelope;
        PrkNativeCallResult boundary_result{};
        PRK_EXPECT(prk_parse_native_response(no_trailing_nl.data(), no_trailing_nl.size(), &boundary_result) == 1);
        PRK_EXPECT(boundary_result.status == PRK_NATIVE_OK);
        PRK_EXPECT(boundary_result.return_type == PRK_NATIVE_I32 && boundary_result.integer_return == 42);
        prk_release_native_call_result(&boundary_result);
    }

    PrkNativeCallResult empty_result{};
    PRK_EXPECT(prk_parse_native_response(nullptr, 0, &empty_result) == 0);
    PRK_EXPECT(prk_parse_native_response(nullptr, 4, &empty_result) == 0);
    PRK_EXPECT(prk_parse_native_response(envelope.data(), envelope.size(), nullptr) == 0);
    prk_release_native_call_result(&empty_result);
}


#if !defined(_WIN32)
// Synthetic observations only: neither helper performs IO or signals any process.
void test_parent_watch_policy(PrkTestContext* context, void*) {
    PRK_EXPECT(prk_native_watch_observation(0, 0, 1) == PRK_NATIVE_WATCH_ALIVE);
    PRK_EXPECT(prk_native_watch_observation(0, 0, 0) == PRK_NATIVE_WATCH_GONE);
    PRK_EXPECT(prk_native_watch_observation(1, POLLERR, 1) == PRK_NATIVE_WATCH_GONE);
    PRK_EXPECT(prk_native_watch_observation(1, POLLHUP, 1) == PRK_NATIVE_WATCH_GONE);
    PRK_EXPECT(prk_native_watch_observation(1, POLLNVAL, 1) == PRK_NATIVE_WATCH_UNAVAILABLE);
    PRK_EXPECT(prk_native_watch_observation(-1, 0, 1) == PRK_NATIVE_WATCH_UNAVAILABLE);
    PRK_EXPECT(prk_native_watch_observation(1, POLLOUT, 1) == PRK_NATIVE_WATCH_UNAVAILABLE);
    PRK_EXPECT(prk_native_own_group_target(42, 42) == -42);
    PRK_EXPECT(prk_native_own_group_target(42, 17) == 0);
    PRK_EXPECT(prk_native_own_group_target(1, 1) == 0);
    PRK_EXPECT(prk_native_own_group_target(0, 0) == 0);
}

// The only cleanup signal in this harness is to a direct child we created and have not reaped.
// It never enumerates processes or signals a group. Children have their own alarm as a final bound.
bool wait_for_owned_child(pid_t child, int& status, int seconds = 3) {
    if (child <= 0) return false;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
    do {
        const pid_t result = waitpid(child, &status, WNOHANG);
        if (result == child) return true;
        if (result < 0 && errno != EINTR) return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    } while (std::chrono::steady_clock::now() < deadline);
    // Recheck that the direct child remains unreaped immediately before signalling.
    pid_t result;
    do { result = waitpid(child, &status, WNOHANG); } while (result < 0 && errno == EINTR);
    if (result == 0) {
        (void)kill(child, SIGKILL);
        do { result = waitpid(child, &status, 0); } while (result < 0 && errno == EINTR);
    }
    return false;
}

bool was_stopped_by_watch(int status) {
    return (WIFSIGNALED(status) && WTERMSIG(status) == SIGKILL) ||
           (WIFEXITED(status) && WEXITSTATUS(status) == 125);
}

void test_parent_watch_refuses_unavailable_or_gone(PrkTestContext* context, void*) {
    // Real isolated child with no stdout: startup must refuse before a fixture could execute.
    pid_t child = fork();
    if (child == 0) {
        alarm(5);
        if (setpgid(0, 0) != 0) _exit(2);
        (void)close(STDOUT_FILENO);
        _exit(prk_start_native_parent_watch() == 0 ? 0 : 3);
    }
    int status = 0;
    PRK_EXPECT(wait_for_owned_child(child, status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);

    // The response pipe has no reader before fork. Startup must terminate, not return into fixture code.
    int output[2];
    if (pipe(output) != 0) {
        prk_fail_test(context, "could not create owned startup test pipe");
        return;
    }
    (void)close(output[0]);
    child = fork();
    if (child == 0) {
        alarm(5);
        if (setpgid(0, 0) != 0 || dup2(output[1], STDOUT_FILENO) < 0) _exit(2);
        if (output[1] != STDOUT_FILENO) (void)close(output[1]);
        (void)prk_start_native_parent_watch();
        _exit(3);
    }
    (void)close(output[1]);
    status = 0;
    PRK_EXPECT(wait_for_owned_child(child, status) && was_stopped_by_watch(status));
}

// A live response pipe has an exact owner. A forked descendant retains the ready pipe until the
// original runner group ends; EOF is a bounded process-owned proof, not a system process scan.
bool run_live_watch_probe(bool own_group) {
    int output[2];
    int ready[2];
    if (pipe(output) != 0) return false;
    if (pipe(ready) != 0) {
        (void)close(output[0]); (void)close(output[1]);
        return false;
    }
    const pid_t child = fork();
    if (child == 0) {
        alarm(5);
        if (own_group && setpgid(0, 0) != 0) _exit(2);
        (void)close(output[0]); (void)close(ready[0]);
        if (dup2(output[1], STDOUT_FILENO) < 0) _exit(2);
        if (output[1] != STDOUT_FILENO) (void)close(output[1]);
        if (own_group) {
            // Fork before starting the watcher thread. Descendant performs no fixture code and
            // has its own five-second lifetime bound if an intentionally broken watcher leaves it.
            const pid_t descendant = fork();
            if (descendant < 0) _exit(2);
            if (descendant == 0) {
                alarm(5);
                (void)close(STDOUT_FILENO);
                for (;;) pause();
            }
        }
        if (!prk_start_native_parent_watch()) _exit(3);
        // Deliberately close stdout; the private duplicate must supervise the same response pipe.
        (void)close(STDOUT_FILENO);
        const char token = 'R';
        if (write(ready[1], &token, 1) != 1) _exit(4);
        (void)close(ready[1]);
        for (;;) pause();
    }
    (void)close(output[1]); (void)close(ready[1]);
    if (child <= 0) {
        (void)close(output[0]); (void)close(ready[0]);
        return false;
    }
    struct pollfd ready_poll{ready[0], POLLIN, 0};
    char token = 0;
    const bool started = poll(&ready_poll, 1, 1500) > 0 && read(ready[0], &token, 1) == 1 && token == 'R';
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    int status = 0;
    pid_t alive;
    do { alive = waitpid(child, &status, WNOHANG); } while (alive < 0 && errno == EINTR);
    // Reader remains live until this point; closing it simulates loss of direct supervision.
    (void)close(output[0]);
    const bool stopped = alive == 0 && wait_for_owned_child(child, status, 2) && was_stopped_by_watch(status);
    ready_poll.revents = 0;
    const bool all_writers_gone = poll(&ready_poll, 1, 500) > 0 && read(ready[0], &token, 1) == 0;
    (void)close(ready[0]);
    return started && stopped && all_writers_gone;
}

void test_parent_watch_owned_scope(PrkTestContext* context, void*) {
    PRK_EXPECT(run_live_watch_probe(true));
    // A dedicated synthetic supervisor group keeps this check isolated even if a regression
    // accidentally signals the inherited group. The watched child must not kill its supervisor.
    const pid_t supervisor = fork();
    if (supervisor == 0) {
        alarm(6);
        if (setpgid(0, 0) != 0) _exit(2);
        _exit(run_live_watch_probe(false) ? 0 : 3);
    }
    int status = 0;
    PRK_EXPECT(wait_for_owned_child(supervisor, status, 7) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
}
#endif

}  // namespace

PrkStatus register_native_fixture_tests(PrkRegistry& registry) {
    const PrkTestCase test_cases[] = {
        {"native_fixture.parses_supported_signatures", &test_parses_supported_signatures, nullptr},
        {"native_fixture.rejects_unsupported_signatures", &test_rejects_unsupported_signatures, nullptr},
        {"native_fixture.checks_export_names_and_fixture_paths", &test_checks_export_names_and_fixture_paths, nullptr},
        {"native_fixture.matches_arguments_to_signature", &test_matches_arguments_to_signature, nullptr},
        {"native_fixture.names_every_status", &test_names_every_status, nullptr},
        {"native_fixture.classifies_runner_end", &test_classifies_runner_end, nullptr},
        {"native_fixture.round_trips_protocol_response", &test_round_trips_protocol_response, nullptr},
        {"native_fixture.parses_response_after_long_fixture_stdout", &test_parses_response_after_long_fixture_stdout,
         nullptr},
#if !defined(_WIN32)
        {"native_fixture.parent_watch_policy", &test_parent_watch_policy, nullptr},
        {"native_fixture.parent_watch_refuses_unavailable_or_gone", &test_parent_watch_refuses_unavailable_or_gone, nullptr},
        {"native_fixture.parent_watch_owned_scope", &test_parent_watch_owned_scope, nullptr},
#endif
    };
    return register_test_cases(registry, test_cases);
}

}  // namespace prk::selftest
