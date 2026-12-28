/**
 * @file test_native_group.cpp
 * @brief Unit tests for grouped native cases: both ends of the protocol against each other, damaged receipts and
 *        requests, and how every end of the isolated call is reported. A fake runner stands in for the child process.
 */
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "proofrunkit/prk_group.h"
#include "proofrunkit/prk_native_group.h"
#include "lua_script_fixture.hpp"
#include "selftest_support.hpp"

/* Internal to src/native; declared here for the test, as in test_native_fixture.cpp. */
extern "C" const char* prk_read_native_group_receipt(const char* text, size_t length, const char* const* case_names,
                                                     size_t case_count, PrkNativeGroupCaseResult* out_cases,
                                                     size_t* out_listed_count);

namespace prk::selftest {

namespace {

int g_cases_run = 0;

PRK_GROUP_TEST(group_passes) {
    ++g_cases_run;
    PRK_GROUP_EXPECT(g_cases_run > 0);
    PRK_GROUP_EXPECT(g_cases_run > 0);
}
PRK_GROUP_TEST(group_fails) {
    ++g_cases_run;
    PRK_GROUP_EXPECT(g_cases_run < 0);
}
PRK_GROUP_TEST(group_skips) {
    ++g_cases_run;
    PRK_GROUP_SKIP("later");
}
PRK_GROUP_TEST(group_fails_with_long_text) {
    ++g_cases_run;
    /* 239 bytes, then a two-byte character over the limit of 240. */
    prk_group_fail(prk_group_context, (std::string(239, 'x') + "\xc3\xbc and more").c_str());
    prk_group_context->failure_count = UINT32_MAX;
    prk_group_context->assertion_count = UINT32_MAX;
}

const PrkGroupCase kCases[] = {
    PRK_GROUP_CASE("pass", group_passes),
    PRK_GROUP_CASE("fail", group_fails),
    PRK_GROUP_CASE("skip", group_skips),
};

/** @brief Runs the fixture side on @p request. @return The whole buffer. */
std::string run_group(const PrkGroupCase* cases, size_t case_count, const std::string& request, int32_t* out_code) {
    std::string buffer = request;
    buffer.resize(PRK_GROUP_BUFFER_BYTES, '\0');
    *out_code = prk_group_run(cases, case_count, reinterpret_cast<uint8_t*>(buffer.data()), PRK_GROUP_BUFFER_BYTES);
    return buffer;
}

/** @brief Returns why a receipt for pass, fail, skip is refused, or "" when it is accepted. */
std::string check_receipt(std::string receipt) {
    static const char* const names[] = {"pass", "fail", "skip"};
    PrkNativeGroupCaseResult results[3]{};
    size_t listed = 0;
    receipt.resize(PRK_GROUP_BUFFER_BYTES, '\0');
    const char* const problem =
        prk_read_native_group_receipt(receipt.data(), receipt.size(), names, 3, results, &listed);
    return problem != nullptr ? problem : "";
}

/** @brief Splits text into lines that keep their newline. */
std::vector<std::string> split_lines(const std::string& text) {
    std::vector<std::string> lines;
    for (size_t start = 0; start < text.size();) {
        const size_t end = text.find('\n', start) + 1;
        lines.push_back(text.substr(start, end - start));
        start = end;
    }
    return lines;
}

std::string join_lines(const std::vector<std::string>& lines) {
    std::string text;
    for (const std::string& line : lines) {
        text += line;
    }
    return text;
}

constexpr const char* kReceipt =
    "PRKGR1 3 3\ncase 0 P 2 0\npass\n\ncase 1 F 1 1\nfail\nbroken\ncase 2 S 0 0\nskip\nlater\nend 3\n";

void test_both_ends_agree(PrkTestContext* context, void*) {
    int32_t code = -1;
    const std::string receipt = run_group(kCases, 3, "PRKGQ1 3\nskip\npass\nfail\nend\n", &code);
    const char* const names[] = {"skip", "pass", "fail"};
    PrkNativeGroupCaseResult results[3]{};
    size_t listed = 0;
    PRK_EXPECT(code == PRK_GROUP_OK);
    PRK_EXPECT(prk_read_native_group_receipt(receipt.data(), receipt.size(), names, 3, results, &listed) == nullptr);
    PRK_EXPECT(listed == 3);
    PRK_EXPECT(results[0].outcome == PRK_NATIVE_GROUP_SKIPPED && std::strcmp(results[0].message, "later") == 0);
    PRK_EXPECT(results[1].outcome == PRK_NATIVE_GROUP_PASSED && results[1].assertion_count == 2);
    PRK_EXPECT(results[2].outcome == PRK_NATIVE_GROUP_FAILED && results[2].failure_count == 1);
    PRK_EXPECT(std::strstr(results[2].message, "test_native_group.cpp:") == results[2].message);
}

void test_largest_group_fits(PrkTestContext* context, void*) {
    std::vector<std::string> names;
    std::vector<const char*> name_pointers;
    std::vector<PrkGroupCase> cases;
    std::string request = "PRKGQ1 128\n";
    for (size_t index = 0; index < PRK_GROUP_MAX_CASES; ++index) {
        const std::string number = std::to_string(1000 + index);
        names.push_back(std::string(PRK_GROUP_MAX_NAME_BYTES - number.size(), 'n') + number);
        request += names.back() + "\n";
    }
    for (const std::string& name : names) {
        name_pointers.push_back(name.c_str());
        cases.push_back(PRK_GROUP_CASE(name.c_str(), group_fails_with_long_text));
    }
    int32_t code = -1;
    const std::string receipt = run_group(cases.data(), cases.size(), request + "end\n", &code);
    std::vector<PrkNativeGroupCaseResult> results(cases.size());
    size_t listed = 0;
    PRK_EXPECT(code == PRK_GROUP_OK);
    PRK_EXPECT(prk_find_native_group_name_problem(name_pointers.data(), names.size(), nullptr) == nullptr);
    PRK_EXPECT(prk_read_native_group_receipt(receipt.data(), receipt.size(), name_pointers.data(), names.size(),
                                             results.data(), &listed) == nullptr);
    PRK_EXPECT(results.back().failure_count == UINT32_MAX);
    PRK_EXPECT(std::string(results.back().message) == std::string(239, 'x')); /* The character is not cut in half. */
}

void test_refuses_every_damaged_receipt(PrkTestContext* context, void*) {
    const std::string receipt = kReceipt;
    PRK_EXPECT(check_receipt(receipt).empty());
    for (size_t length = 0; length < receipt.size(); ++length) {
        PRK_EXPECT(!check_receipt(receipt.substr(0, length)).empty()); /* Cut anywhere. */
    }
    const std::vector<std::string> lines = split_lines(receipt);
    for (size_t index = 0; index < lines.size(); ++index) {
        std::vector<std::string> missing = lines;
        missing.erase(missing.begin() + static_cast<std::ptrdiff_t>(index));
        PRK_EXPECT(!check_receipt(join_lines(missing)).empty());
        std::vector<std::string> repeated = lines;
        repeated.insert(repeated.begin() + static_cast<std::ptrdiff_t>(index), lines[index]);
        PRK_EXPECT(!check_receipt(join_lines(repeated)).empty());
    }
    const char* const wrong[][2] = {
        {"PRKGR1", "PRKGQ1"},         {"PRKGR1 3 3", "PRKGR1 2 3"}, {"PRKGR1 3 3", "PRKGR1 3 2"},
        {"PRKGR1 3 3", "PRKGR1 03 3"}, {"P 2 0", "P 0 0"},           {"P 2 0", "P 2 1"},
        {"P 2 0", "S 2 1"},           {"P 2 0", "F 2 0"},           {"P 2 0", "X 2 0"},
        {"P 2 0", "P -2 0"},          {"P 2 0", "P 4294967296 0"},  {"pass\n\n", "pass\nbut why\n"},
        {"F 1 1", "P 1 1"},           {"F 1 1", "P 1 0"},           {"F 1 1", "S 1 1"},
        {"broken", ""},               {"fail\n", "pass\n"},         {"case 1", "case 2"},
        {"end 3\n", "end 4\n"},       {"end 3\n", "end 3\nx"},      {"end 3\n", "end 3\r\n"},
        {"broken", "bro\tken"},
    };
    for (const auto& change : wrong) {
        std::string damaged = receipt;
        damaged.replace(damaged.find(change[0]), std::strlen(change[0]), change[1]);
        PRK_EXPECT(!check_receipt(damaged).empty());
    }
    std::string too_long = receipt;
    too_long.replace(too_long.find("broken"), 6, std::string(PRK_GROUP_MAX_MESSAGE_BYTES + 1, 'x'));
    PRK_EXPECT(!check_receipt(too_long).empty());
}

void test_fixture_refuses_bad_requests_before_running(PrkTestContext* context, void*) {
    const struct {
        const char* request;
        int32_t code;
    } bad[] = {
        {"", PRK_GROUP_BAD_REQUEST},
        {"PRKGR1 1\npass\nend\n", PRK_GROUP_BAD_REQUEST},
        {"PRKGQ1 0\nend\n", PRK_GROUP_BAD_REQUEST},
        {"PRKGQ1 129\npass\nend\n", PRK_GROUP_BAD_REQUEST},
        {"PRKGQ1 99999999999999999999\npass\nend\n", PRK_GROUP_BAD_REQUEST},
        {"PRKGQ1 01\npass\nend\n", PRK_GROUP_BAD_REQUEST},
        {"PRKGQ1 2\npass\nend\n", PRK_GROUP_BAD_REQUEST},
        {"PRKGQ1 1\npass\nfail\nend\n", PRK_GROUP_BAD_REQUEST},
        {"PRKGQ1 1\n\nend\n", PRK_GROUP_BAD_REQUEST},
        {"PRKGQ1 1\npass\nend\nmore", PRK_GROUP_BAD_REQUEST},
        {"PRKGQ1 1\npass\nend", PRK_GROUP_BAD_REQUEST},
        {"PRKGQ1 2\npass\nother\nend\n", PRK_GROUP_UNKNOWN_CASE + 1},
        {"PRKGQ1 3\npass\nfail\npass\nend\n", PRK_GROUP_DUPLICATE_CASE + 2},
        {"PRKGQ1 2\nother\npass\n", PRK_GROUP_BAD_REQUEST},
    };
    g_cases_run = 0;
    int32_t code = -1;
    for (const auto& entry : bad) {
        const std::string buffer = run_group(kCases, 3, entry.request, &code);
        PRK_EXPECT(code == entry.code);
        PRK_EXPECT(buffer.find_first_not_of('\0') == std::string::npos); /* Nothing that could pass for a receipt. */
    }
    const PrkGroupCase no_function[] = {PRK_GROUP_CASE("pass", nullptr)};
    const PrkGroupCase no_name[] = {PRK_GROUP_CASE(nullptr, group_passes)};
    const PrkGroupCase twins[] = {PRK_GROUP_CASE("pass", group_passes), PRK_GROUP_CASE("pass", group_passes)};
    const PrkGroupCase two_lines[] = {PRK_GROUP_CASE("pass\nfail", group_passes)};
    const char* const request = "PRKGQ1 1\npass\nend\n";
    (void)run_group(no_function, 1, request, &code);
    PRK_EXPECT(code == PRK_GROUP_BAD_CASE_LIST);
    (void)run_group(no_name, 1, request, &code);
    PRK_EXPECT(code == PRK_GROUP_BAD_CASE_LIST);
    (void)run_group(twins, 2, request, &code);
    PRK_EXPECT(code == PRK_GROUP_BAD_CASE_LIST);
    (void)run_group(two_lines, 1, request, &code);
    PRK_EXPECT(code == PRK_GROUP_BAD_CASE_LIST);
    uint8_t small[32] = "PRKGQ1 1\npass\nend\n";
    PRK_EXPECT(prk_group_run(kCases, 3, small, sizeof small) == PRK_GROUP_BAD_REQUEST);
    PRK_EXPECT(prk_group_run(kCases, 3, nullptr, PRK_GROUP_BUFFER_BYTES) == PRK_GROUP_BAD_REQUEST);
    PRK_EXPECT(g_cases_run == 0);
}

/** @brief What the fake child process does. */
struct FakeChild {
    PrkProcessOutcome outcome = PRK_PROCESS_EXITED;
    std::string output;
    PrkStatus status = PRK_STATUS_OK;
    int calls = 0;
    uint64_t timeout_ms = 0;
};

PrkStatus spawn_fake_child(void* runner_state, const PrkProcessRequest* request, PrkProcessResult* out_result) {
    FakeChild& child = *static_cast<FakeChild*>(runner_state);
    ++child.calls;
    child.timeout_ms = request->timeout_ms;
    if (child.status != PRK_STATUS_OK) {
        return child.status;
    }
    std::memset(out_result, 0, sizeof *out_result);
    out_result->outcome = child.outcome;
    out_result->elapsed_ms = 12;
    out_result->standard_output = static_cast<char*>(std::malloc(child.output.size() + 1));
    out_result->standard_error = static_cast<char*>(std::calloc(1, 1));
    std::memcpy(out_result->standard_output, child.output.c_str(), child.output.size() + 1);
    out_result->standard_output_length = child.output.size();
    return PRK_STATUS_OK;
}

/** @brief Runner response of a call that returned @p code and a buffer that starts with @p text. */
std::string make_response(const std::string& result_line, std::string text, size_t size = PRK_GROUP_BUFFER_BYTES) {
    static const char digits[] = "0123456789abcdef";
    std::string response = "\nPRKNF1\nstatus ok\n" + result_line + "\noutput ";
    text.resize(size, '\0');
    for (const char byte : text) {
        response += digits[static_cast<unsigned char>(byte) >> 4];
        response += digits[static_cast<unsigned char>(byte) & 15];
    }
    return response + "\nmessage -\nend\n";
}

void test_reports_every_end_of_the_call(PrkTestContext* context, void*) {
    static const char* const names[] = {"pass", "fail", "skip"};
    const struct {
        PrkProcessOutcome outcome;
        std::string output;
        const char* status;
    } ends[] = {
        {PRK_PROCESS_EXITED, make_response("return i32 0", kReceipt), "ok"},
        {PRK_PROCESS_TIMED_OUT, make_response("return i32 0", kReceipt), "timeout"},
        {PRK_PROCESS_SIGNALED, make_response("return i32 0", kReceipt), "crash"},
        {PRK_PROCESS_FAILED_TO_START, "", "runner_failed"},
        {PRK_PROCESS_EXITED, "", "crash"},
        {PRK_PROCESS_EXITED, make_response("return i32 0", kReceipt).substr(0, 5000), "crash"},
        {PRK_PROCESS_EXITED, make_response("return i32 0", ""), "invalid_receipt"},
        {PRK_PROCESS_EXITED, make_response("return i32 0", kReceipt, 1000), "invalid_receipt"},
        {PRK_PROCESS_EXITED, make_response("return u32 0", kReceipt), "invalid_receipt"},
        {PRK_PROCESS_EXITED, "PRKNF1\nstatus ok\nmessage -\nend\n", "invalid_receipt"},
        {PRK_PROCESS_EXITED, make_response("return i32 1", kReceipt), "fixture_rejected"},
        {PRK_PROCESS_EXITED, make_response("return i32 -5", kReceipt), "fixture_rejected"},
        {PRK_PROCESS_EXITED, make_response("return i32 1002", kReceipt), "unknown_case"},
        {PRK_PROCESS_EXITED, make_response("return i32 1003", kReceipt), "fixture_rejected"},
    };
    for (const auto& end : ends) {
        FakeChild child;
        child.outcome = end.outcome;
        child.output = end.output;
        PrkNativeGroupResult result{};
        PRK_EXPECT(prk_call_native_group({&spawn_fake_child, &child}, "prk", "./x", "cases", names, 3, 77, &result) ==
                   PRK_STATUS_OK);
        const bool is_ok = std::strcmp(end.status, "ok") == 0;
        PRK_EXPECT(std::strcmp(prk_get_native_group_status_name(&result), end.status) == 0);
        PRK_EXPECT((result.cases != nullptr) == is_ok && result.case_count == (is_ok ? 3u : 0u));
        PRK_EXPECT((result.message[0] == '\0') == is_ok);
        PRK_EXPECT(child.calls == 1 && child.timeout_ms == 77); /* One process, never a second try. */
        prk_release_native_group_result(&result);
        PRK_EXPECT(result.cases == nullptr);
    }
    FakeChild child;
    child.status = PRK_STATUS_OUT_OF_MEMORY;
    PrkNativeGroupResult result{};
    PRK_EXPECT(prk_call_native_group({&spawn_fake_child, &child}, "prk", "./x", "cases", names, 3, 0, &result) ==
               PRK_STATUS_OUT_OF_MEMORY);
    PRK_EXPECT(result.cases == nullptr);
}

void test_bad_names_start_no_process(PrkTestContext* context, void*) {
    const std::string longest(PRK_GROUP_MAX_NAME_BYTES, 'x');
    const std::string too_long = longest + "x";
    const std::vector<std::vector<const char*>> bad = {
        {},
        std::vector<const char*>(PRK_GROUP_MAX_CASES + 1, "a"),
        {"a", nullptr},
        {"a", ""},
        {"a", "a"},
        {too_long.c_str()},
        {"a\rb"},
        {"a\x7f"},
        {"\x80"},
        {"\xc0\xaf"},
        {"\xe0\x80\xaf"},
        {"\xed\xa0\x80"},
        {"\xf4\x90\x80\x80"},
        {"\xf5\x80\x80\x80"},
        {"cut \xc3"},
        {"cut \xe2\x82"},
    };
    FakeChild child;
    for (const std::vector<const char*>& names : bad) {
        PrkNativeGroupResult result{};
        PRK_EXPECT(prk_call_native_group({&spawn_fake_child, &child}, "prk", "./x", "cases", names.data(),
                                         names.size(), 0, &result) == PRK_STATUS_OK);
        PRK_EXPECT(result.status == PRK_NATIVE_GROUP_INVALID_REQUEST && result.cases == nullptr);
        PRK_EXPECT(std::strcmp(prk_get_native_group_status_name(&result), "invalid_request") == 0);
    }
    PRK_EXPECT(child.calls == 0);
    const char* const good[] = {longest.c_str(), "gr\xc3\xbc\xc3\x9f" "e \xe2\x82\xac \xf0\x9f\x98\x80", " a.b "};
    PRK_EXPECT(prk_find_native_group_name_problem(good, 3, nullptr) == nullptr);
}

/** @brief Runs a Lua script with one group of three cases against @p child. */
std::unique_ptr<LuaScriptRun> run_script_group(FakeChild& child, const char* options, std::uint64_t limit_ms,
                                               std::uint64_t clock_step_ms, const char* hook = "") {
    PrkScriptRunSettings settings{};
    settings.default_timeout_ms = limit_ms;
    LuaScriptRunSetup setup;
    setup.settings = &settings;
    setup.clock_step_ms = clock_step_ms;
    setup.process_runner = PrkProcessRunner{&spawn_fake_child, &child};
    return load_and_run_lua_script(std::string("prk.describe('g', function() ") + hook +
                                       " prk.add_native_group{library = './x', export = 'cases', "
                                       "cases = {'pass', 'fail', 'skip'}" + options + "} end)",
                                   std::move(setup));
}

void test_script_group_runs_once_and_keeps_its_result(PrkTestContext* context, void*) {
    FakeChild works;
    works.output = make_response("return i32 0", kReceipt);
    const auto good = run_script_group(works, "", 0, 0);
    PRK_EXPECT(good->load_error.empty() && good->results.size() == 3 && works.calls == 1);
    PRK_EXPECT(works.timeout_ms == PRK_NATIVE_DEFAULT_TIMEOUT_MS);
    if (good->results.size() == 3) {
        PRK_EXPECT(good->results[0].name == "g.pass" && good->results[0].outcome == PRK_OUTCOME_PASSED);
        PRK_EXPECT(good->results[0].assertion_count == 2u);
        PRK_EXPECT(good->results[1].outcome == PRK_OUTCOME_FAILED && good->results[1].assertion_count == 1u);
        PRK_EXPECT(good->results[2].outcome == PRK_OUTCOME_SKIPPED && good->results[2].assertion_count == 0u);
    }
    /* A lost group stays lost: one process, every case failed, and no count for work nobody can vouch for. */
    FakeChild lost;
    lost.outcome = PRK_PROCESS_TIMED_OUT;
    lost.output = works.output;
    const auto bad = run_script_group(lost, "", 0, 0);
    PRK_EXPECT(bad->results.size() == 3 && lost.calls == 1);
    for (const RecordedTestResult& result : bad->results) {
        PRK_EXPECT(result.outcome == PRK_OUTCOME_FAILED && !result.assertion_count);
    }
}

void test_script_group_obeys_the_test_deadline(PrkTestContext* context, void*) {
    FakeChild child;
    child.output = make_response("return i32 0", kReceipt);
    /* Every clock read takes 100 ms: one read starts the test, the next one is made before the call. */
    PRK_EXPECT(run_script_group(child, "", 500, 100)->results.size() == 3 && child.timeout_ms == 400);
    PRK_EXPECT(run_script_group(child, ", timeout_ms = 300", 500, 100)->results.size() == 3);
    PRK_EXPECT(child.timeout_ms == 200); /* The option is the limit of the test as well. */
    PRK_EXPECT(run_script_group(child, "", 60000, 100)->results.size() == 3);
    PRK_EXPECT(child.timeout_ms == PRK_NATIVE_DEFAULT_TIMEOUT_MS); /* A longer test limit does not extend it. */
    PRK_EXPECT(run_script_group(child, "", 50, 100)->results.size() == 3 && child.timeout_ms == 1); /* Already over. */
    PRK_EXPECT(child.calls == 4);
}

void test_script_group_does_not_start_without_a_ready_test(PrkTestContext* context, void*) {
    FakeChild child;
    child.output = make_response("return i32 0", kReceipt);
    const char* const hooks[] = {"prk.before_all(function() error('no setup') end)",
                                 "prk.before_each(function() error('no setup') end)",
                                 "prk.before_each(function() prk.skip_test('not here') end)"};
    for (const char* const hook : hooks) {
        const auto run = run_script_group(child, "", 0, 0, hook);
        PRK_EXPECT(run->results.size() == 3 && child.calls == 0);
        for (const RecordedTestResult& result : run->results) {
            PRK_EXPECT(result.outcome != PRK_OUTCOME_PASSED && !result.assertion_count);
        }
    }
}

}  // namespace

PrkStatus register_native_group_tests(PrkRegistry& registry) {
    const PrkTestCase cases[] = {
        {"native_group.both_ends_agree", &test_both_ends_agree, nullptr},
        {"native_group.largest_group_fits", &test_largest_group_fits, nullptr},
        {"native_group.refuses_every_damaged_receipt", &test_refuses_every_damaged_receipt, nullptr},
        {"native_group.fixture_refuses_bad_requests_before_running",
         &test_fixture_refuses_bad_requests_before_running, nullptr},
        {"native_group.reports_every_end_of_the_call", &test_reports_every_end_of_the_call, nullptr},
        {"native_group.bad_names_start_no_process", &test_bad_names_start_no_process, nullptr},
        {"native_group.script_group_runs_once_and_keeps_its_result",
         &test_script_group_runs_once_and_keeps_its_result, nullptr},
        {"native_group.script_group_obeys_the_test_deadline", &test_script_group_obeys_the_test_deadline, nullptr},
        {"native_group.script_group_does_not_start_without_a_ready_test",
         &test_script_group_does_not_start_without_a_ready_test, nullptr},
    };
    for (const PrkTestCase& test_case : cases) {
        const PrkStatus status = prk_register_test_case(&registry, &test_case);
        if (status != PRK_STATUS_OK) {
            return status;
        }
    }
    return PRK_STATUS_OK;
}

}  // namespace prk::selftest
