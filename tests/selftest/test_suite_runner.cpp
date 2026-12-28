/**
 * @file test_suite_runner.cpp
 * @brief Internal tests for running a prk.tests.json (#82) with a fake process runner and in-memory files:
 *        exit-code and output checks, timeouts, and failed starts.
 *        Cases that prk scripts cover are in prk.tests.json (docs/self-hosting.md, #96).
 */
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "cpp/command_line_app.hpp"
#include "cpp/suite/test_command.hpp"
#include "cpp/suite/test_suite.hpp"
#include "selftest_support.hpp"

namespace prk::selftest {

namespace {

/** @brief What a fake process does. */
struct FakeReply {
    int exit_code = 0;
    std::string output;
    std::string errors;
    PrkProcessOutcome outcome = PRK_PROCESS_EXITED;
};

/** @brief Fake processes and files shared by one test. */
struct FakeWorld {
    std::map<std::string, std::string> files;
    std::vector<std::vector<std::string>> command_lines;
    std::vector<std::string> directories;
    std::vector<std::vector<std::string>> environments;
    std::function<FakeReply(FakeWorld&, const std::vector<std::string>&)> reply;
};

char* copy_to_heap(const std::string& text) {
    char* const copy = static_cast<char*>(std::malloc(text.size() + 1));
    if (copy != nullptr) {
        std::memcpy(copy, text.c_str(), text.size() + 1);
    }
    return copy;
}

PrkStatus spawn_fake_process(void* state, const PrkProcessRequest* request, PrkProcessResult* out_result) {
    FakeWorld& world = *static_cast<FakeWorld*>(state);
    std::vector<std::string> command_line{request->executable};
    command_line.insert(command_line.end(), request->arguments, request->arguments + request->argument_count);
    world.command_lines.push_back(command_line);
    world.directories.emplace_back(request->working_directory);
    world.environments.emplace_back(request->environment, request->environment + request->environment_count);
    const FakeReply reply = world.reply ? world.reply(world, command_line) : FakeReply{};
    *out_result = PrkProcessResult{};
    out_result->outcome = reply.outcome;
    out_result->exit_code = reply.exit_code;
    out_result->standard_output = copy_to_heap(reply.output);
    out_result->standard_output_length = reply.output.size();
    out_result->standard_error = copy_to_heap(reply.errors);
    out_result->standard_error_length = reply.errors.size();
    out_result->elapsed_ms = 7;
    if (reply.outcome == PRK_PROCESS_FAILED_TO_START) {
        std::memcpy(out_result->error_message, "no such program", sizeof "no such program");
    }
    return PRK_STATUS_OK;
}

TestSuiteServices make_fake_services(FakeWorld& world) {
    TestSuiteServices services;
    services.process_runner = PrkProcessRunner{&spawn_fake_process, &world};
    services.read_file = [&world](const std::string& path) -> std::optional<std::string> {
        const auto found = world.files.find(path);
        return found == world.files.end() ? std::nullopt : std::optional<std::string>(found->second);
    };
    services.write_file = [&world](const std::string& path, const std::string& text) {
        world.files[path] = text;
        return std::string();
    };
    services.make_directories = [&world](const std::string& path) {
        world.files[path + "/"] = "";
        return path.starts_with("/ro") ? std::string("read-only") : std::string();
    };
    services.path_exists = [&world](const std::string& path) {
        return world.files.count(path) > 0 || path == "/b" || path == "/p/x";
    };
    services.find_own_executable = [] { return std::string("/p/prk"); };
    services.make_absolute_path = [](const std::string& path) {
        return path.starts_with("/") ? path : "/repo/" + path;
    };
    return services;
}

SuiteRunSettings make_settings() {
    SuiteRunSettings settings;
    settings.variables = {{"prk", "/p/prk"}, {"greeting", "hi"}, {"bin", "/b"}};
    settings.config_dir = "/repo";
    settings.work_dir = "/w";
    return settings;
}

void test_checks_exit_codes_and_output(PrkTestContext* context, void*) {
    FakeWorld world;
    world.reply = [](FakeWorld&, const std::vector<std::string>&) { return FakeReply{2, "", "prk: unknown option\n"}; };
    const TestSuiteServices services = make_fake_services(world);
    TestEntry entry;
    entry.name = "c";
    entry.command = {"${bin}/tool", "x"};
    std::vector<SuiteTestResult> results = run_test_entry(entry, TestConfig{}, make_settings(), services);
    PRK_EXPECT(world.command_lines.back() == (std::vector<std::string>{"/b/tool", "x"}));
    PRK_EXPECT(results.size() == 1 && results[0].outcome == PRK_OUTCOME_FAILED && results[0].elapsed_ms == 7);
    PRK_EXPECT(results[0].message == "exit code 2, expected 0 | prk: unknown option");
    entry.expected_exit_code = 2;
    entry.expected_output = "unknown \\w+";
    PRK_EXPECT(run_test_entry(entry, TestConfig{}, make_settings(), services)[0].outcome == PRK_OUTCOME_PASSED);
    entry.rejected_output = "option";
    PRK_EXPECT(run_test_entry(entry, TestConfig{}, make_settings(), services)[0].message.starts_with("output matches"));
    entry.rejected_output = "(";
    PRK_EXPECT(run_test_entry(entry, TestConfig{}, make_settings(), services)[0].message.starts_with("invalid"));
    entry.rejected_output.clear();
    entry.expected_output = "missing";
    PRK_EXPECT(run_test_entry(entry, TestConfig{}, make_settings(), services)[0].message.starts_with("output does"));
    entry.expected_output.clear();
    entry.expected_stderr = "unknown";
    entry.rejected_stdout = "unknown";
    PRK_EXPECT(run_test_entry(entry, TestConfig{}, make_settings(), services)[0].outcome == PRK_OUTCOME_PASSED);
    entry.expected_stdout = "unknown";
    PRK_EXPECT(run_test_entry(entry, TestConfig{}, make_settings(), services)[0].message.starts_with("expect_stdout"));
    entry.expected_stdout.clear();
    entry.rejected_stderr = "option";
    PRK_EXPECT(run_test_entry(entry, TestConfig{}, make_settings(), services)[0].message.starts_with("reject_stderr"));
    entry.rejected_stderr = "(";
    PRK_EXPECT(run_test_entry(entry, TestConfig{}, make_settings(), services)[0].message.starts_with("invalid"));
    world.reply = [](FakeWorld&, const std::vector<std::string>&) {
        return FakeReply{0, "", "", PRK_PROCESS_FAILED_TO_START};
    };
    entry.command = {"tool"};
    PRK_EXPECT(run_test_entry(entry, TestConfig{}, make_settings(), services)[0].message ==
               "failed to start: no such program");
    PRK_EXPECT(world.command_lines.back().front() == "tool");
    world.reply = [](FakeWorld&, const std::vector<std::string>&) {
        return FakeReply{0, "", "", PRK_PROCESS_TIMED_OUT};
    };
    PRK_EXPECT(run_test_entry(entry, TestConfig{}, make_settings(), services)[0].message == "timed out");
}

void test_script_failure_count_and_process_contract(PrkTestContext* context, void*) {
    FakeWorld world;
    TestSuiteServices services = make_fake_services(world);
    TestEntry entry;
    entry.name = "script";
    entry.scripts = {"test.lua"};
    const std::string report = R"({"tests":[{"name":"pass","outcome":"passed","message":""},{"name":"fail","outcome":"failed","message":"assertion"}]})";
    const std::string pass_report = R"({"tests":[{"name":"pass","outcome":"passed","message":""}]})";
    auto invoke = [&](int code, PrkProcessOutcome outcome, const std::string& json) {
        world.reply = [&, code, outcome, json](FakeWorld& w, const std::vector<std::string>& args) {
            if (!json.empty()) w.files[args.back()] = json;
            return FakeReply{code, "child stdout", "", outcome};
        };
        return run_test_entry(entry, TestConfig{}, make_settings(), services);
    };
    const auto leaf = invoke(1, PRK_PROCESS_EXITED, report);
    PRK_EXPECT(leaf.size() == 2 && leaf[0].name == "script/pass" && leaf[1].name == "script/fail");
    PRK_EXPECT(leaf[1].outcome == PRK_OUTCOME_FAILED && leaf[1].message == "assertion");
    const auto inconsistent = invoke(1, PRK_PROCESS_EXITED, pass_report);
    PRK_EXPECT(inconsistent.size() == 2 && inconsistent.back().name == "script" &&
               inconsistent.back().outcome == PRK_OUTCOME_FAILED);
    const auto crash = invoke(2, PRK_PROCESS_EXITED, report);
    PRK_EXPECT(crash.size() == 3 && crash.back().name == "script");
    const auto timeout = invoke(1, PRK_PROCESS_TIMED_OUT, report);
    PRK_EXPECT(timeout.size() == 3 && timeout.back().message == "timed out");
    const auto missing = invoke(1, PRK_PROCESS_EXITED, "");
    PRK_EXPECT(missing.size() == 1 && missing[0].outcome == PRK_OUTCOME_FAILED);
    const auto malformed = invoke(1, PRK_PROCESS_EXITED, R"({"tests":[{"name":"bad","outcome":"bogus"}]})");
    PRK_EXPECT(malformed.size() == 1 && malformed[0].name == "script" && malformed[0].outcome == PRK_OUTCOME_FAILED);
    entry.expected_stdout = "missing";
    const auto output = invoke(1, PRK_PROCESS_EXITED, report);
    PRK_EXPECT(output.size() == 3 && output.back().message.starts_with("expect_stdout"));
    entry.expected_stdout.clear();
    entry.expected_files.push_back(ExpectedFile{"/missing"});
    const auto file = invoke(1, PRK_PROCESS_EXITED, report);
    PRK_EXPECT(file.size() == 3 && file.back().outcome == PRK_OUTCOME_FAILED);
    entry.expected_files.clear();
    services.write_file = [](const std::string&, const std::string&) { return std::string("read-only"); };
    const auto stale = invoke(1, PRK_PROCESS_EXITED, report);
    PRK_EXPECT(stale.size() == 1 && stale[0].message.starts_with("cannot clear old report"));
}

void test_carries_reported_assertion_counts(PrkTestContext* context, void*) {
    FakeWorld world;
    const TestSuiteServices services = make_fake_services(world);
    const struct {
        const char* member;
        std::optional<std::uint64_t> count;
    } reports[] = {
        {"", std::nullopt},
        {R"(,"assertions":0)", 0},
        {R"(,"assertions":3)", 3},
        {R"(,"assertions":18446744073709551615)", UINT64_MAX},
        {R"(,"assertions":18446744073709551616)", std::nullopt},
        {R"(,"assertions":-1)", std::nullopt},
        {R"(,"assertions":1.5)", std::nullopt},
        {R"(,"assertions":1e3)", std::nullopt},
        {R"(,"assertions":"3")", std::nullopt},
        {R"(,"assertions":null)", std::nullopt},
    };
    for (const auto& report : reports) {
        world.files["/r"] =
            R"({"tests":[{"name":"a","outcome":"passed","message":"")" + std::string(report.member) + "}]}";
        std::string problem;
        const std::vector<SuiteTestResult> results = read_suite_entry_report("e", "/r", services, problem);
        PRK_EXPECT(problem.empty() && results.size() == 1 && results[0].outcome == PRK_OUTCOME_PASSED);
        PRK_EXPECT(results.size() == 1 && results[0].assertion_count == report.count);
    }
}

}  // namespace

PrkStatus register_suite_runner_tests(PrkRegistry& registry) {
    const PrkTestCase test_cases[] = {
        {"suite.checks_exit_codes_and_output", &test_checks_exit_codes_and_output, nullptr},
        {"suite.script_failure_count_and_process_contract", &test_script_failure_count_and_process_contract, nullptr},
        {"suite.carries_reported_assertion_counts", &test_carries_reported_assertion_counts, nullptr},
    };
    return register_test_cases(registry, test_cases);
}

}  // namespace prk::selftest
