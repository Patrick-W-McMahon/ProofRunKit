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
    };
    return register_test_cases(registry, test_cases);
}

}  // namespace prk::selftest
