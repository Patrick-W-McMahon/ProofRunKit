/**
 * @file test_suite_parallel.cpp
 * @brief Internal tests for `prk test --jobs`: which entries may overlap, the order of starts and reports, and what
 *        failures and exceptions do. Processes are fakes that wait for each other instead of sleeping, so a passing
 *        run does not depend on timing. End to end: tests/js/self/parallel_jobs_test.js.in.
 */
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "cpp/command_line.hpp"
#include "cpp/suite/entry_claims.hpp"
#include "cpp/suite/parallel_schedule.hpp"
#include "cpp/suite/test_suite.hpp"
#include "selftest_support.hpp"

namespace prk::selftest {

namespace {

/** @brief Only reached when a test fails: how long a fake waits for a partner that does not come. */
constexpr std::chrono::seconds kPartnerLimit{10};

/** @brief Fake processes that record when they run. The first command argument names the entry. */
struct ParallelWorld {
    std::mutex mutex;
    std::condition_variable changed;
    std::vector<std::string> events;                          ///< "+name" at the start, "-name" at the end.
    std::vector<std::thread::id> threads;                     ///< Thread of every start.
    std::map<std::string, std::vector<std::string>> waits;    ///< Entry -> events that must have happened first.
    std::map<std::string, std::string> unwanted;              ///< Entry -> event it gives a short chance to happen.
    std::map<std::string, PrkProcessOutcome> outcomes;        ///< Entry -> outcome other than "exited".
    std::map<std::string, int> exit_codes;                    ///< Entry -> exit code other than 0.
    std::map<std::string, std::uint64_t> timeouts;            ///< Entry -> limit it was started with.
    std::size_t running = 0;
    std::size_t most_running = 0;
    bool is_partner_missing = false;

    [[nodiscard]] std::size_t find_event(const std::string& event) const {
        return static_cast<std::size_t>(std::find(events.begin(), events.end(), event) - events.begin());
    }
    /** @brief True when @p first ended before @p second started. */
    [[nodiscard]] bool is_before(const std::string& first, const std::string& second) const {
        return find_event("-" + first) < find_event("+" + second) && find_event("+" + second) < events.size();
    }
};

char* copy_text(const std::string& text) {
    char* const copy = static_cast<char*>(std::malloc(text.size() + 1));
    if (copy != nullptr) {
        std::memcpy(copy, text.c_str(), text.size() + 1);
    }
    return copy;
}

PrkStatus spawn_waiting_process(void* state, const PrkProcessRequest* request, PrkProcessResult* out_result) {
    ParallelWorld& world = *static_cast<ParallelWorld*>(state);
    const std::string name = request->arguments[0];
    std::unique_lock lock(world.mutex);
    world.events.push_back("+" + name);
    world.threads.push_back(std::this_thread::get_id());
    world.timeouts[name] = request->timeout_ms;
    world.most_running = std::max(world.most_running, ++world.running);
    world.changed.notify_all();
    for (const std::string& event : world.waits[name]) {
        if (!world.changed.wait_for(lock, kPartnerLimit,
                                    [&] { return world.find_event(event) < world.events.size(); })) {
            world.is_partner_missing = true;
        }
    }
    if (const auto unwanted = world.unwanted.find(name); unwanted != world.unwanted.end()) {
        (void)world.changed.wait_for(lock, std::chrono::milliseconds(50),
                                     [&] { return world.find_event(unwanted->second) < world.events.size(); });
    }
    --world.running;
    world.events.push_back("-" + name);
    world.changed.notify_all();
    *out_result = PrkProcessResult{};
    out_result->outcome = world.outcomes.count(name) != 0 ? world.outcomes[name] : PRK_PROCESS_EXITED;
    out_result->exit_code = world.exit_codes[name];
    out_result->standard_output = copy_text("");
    out_result->standard_error = copy_text("");
    out_result->elapsed_ms = 7;
    return PRK_STATUS_OK;
}

TestSuiteServices make_parallel_services(ParallelWorld& world) {
    TestSuiteServices services;
    services.process_runner = PrkProcessRunner{&spawn_waiting_process, &world};
    services.clean_directory = [](const std::string&, const std::string&) { return std::string(); };
    services.make_directories = [](const std::string&) { return std::string(); };
    services.remove_file = [](const std::string&) { return std::string(); };
    services.path_exists = [](const std::string&) { return false; };
    services.make_absolute_path = [](const std::string& path) { return path; };
    return services;
}

/** @brief A parallel entry with its own working folder. */
TestEntry make_parallel_entry(const std::string& name) {
    TestEntry entry;
    entry.name = name;
    entry.command = {"tool", name};
    entry.working_directory = "/w/" + name;
    entry.is_parallel = true;
    return entry;
}

SuiteRunSettings make_parallel_settings(std::size_t jobs) {
    SuiteRunSettings settings;
    settings.config_dir = "/repo";
    settings.work_dir = "/w";
    settings.jobs = jobs;
    return settings;
}

std::vector<SuiteTestResult> run_entries(ParallelWorld& world, const std::vector<TestEntry>& entries,
                                         std::size_t jobs, std::string* out_progress = nullptr) {
    TestConfig config;
    config.tests = entries;
    std::ostringstream progress;
    std::vector<SuiteTestResult> results =
        run_test_suite(config, make_parallel_settings(jobs), make_parallel_services(world), progress);
    if (out_progress != nullptr) {
        *out_progress = progress.str();
    }
    return results;
}

void test_runs_one_at_a_time_by_default(PrkTestContext* context, void*) {
    PRK_EXPECT(SuiteRunSettings{}.jobs == 1 && CommandLineOptions{}.suite_jobs == 1 && !TestEntry{}.is_parallel);
    std::vector<TestEntry> entries{make_parallel_entry("a"), make_parallel_entry("b"), make_parallel_entry("c")};
    ParallelWorld world;  // Marked entries, but no --jobs.
    PRK_EXPECT(run_entries(world, entries, 1).size() == 3 && world.most_running == 1);
    PRK_EXPECT(world.events == std::vector<std::string>({"+a", "-a", "+b", "-b", "+c", "-c"}));
    PRK_EXPECT(world.threads == std::vector<std::thread::id>(3, std::this_thread::get_id()));
    for (TestEntry& entry : entries) {
        entry.is_parallel = false;
    }
    ParallelWorld unmarked;  // --jobs, but no marked entries.
    PRK_EXPECT(run_entries(unmarked, entries, 8).size() == 3 && unmarked.events == world.events);
    PRK_EXPECT(unmarked.threads == world.threads);
}

void test_overlaps_up_to_the_job_count(PrkTestContext* context, void*) {
    std::vector<TestEntry> entries;
    ParallelWorld world;
    for (const char* const name : {"a", "b", "c", "d", "e", "f", "g"}) {
        entries.push_back(make_parallel_entry(name));
    }
    world.waits["a"] = {"+b", "+c"};  // The first three can only end while all three run.
    world.waits["b"] = {"+a", "+c"};
    world.waits["c"] = {"+a", "+b"};
    world.unwanted = {{"a", "+d"}, {"b", "+d"}, {"c", "+d"}};  // A fourth has time to start if nothing stops it.
    PRK_EXPECT(run_entries(world, entries, 3).size() == 7);
    PRK_EXPECT(!world.is_partner_missing && world.most_running == 3 && world.events.size() == 14);
    PRK_EXPECT(world.find_event("+a") < 3 && world.find_event("+b") < 3 && world.find_event("+c") < 3);
    PRK_EXPECT(world.events[3][0] == '-');  // The fourth start needs an end first.
}

void test_reports_in_file_order(PrkTestContext* context, void*) {
    std::vector<TestEntry> entries;
    for (const char* const name : {"a", "b", "c", "d", "e"}) {
        entries.push_back(make_parallel_entry(name));
    }
    entries[3].command = {"${unset}"};  // Skipped.
    const auto prepare = [](ParallelWorld& world) {
        world.exit_codes["b"] = 3;
        world.outcomes["c"] = PRK_PROCESS_TIMED_OUT;
    };
    ParallelWorld serial;
    prepare(serial);
    std::string serial_progress;
    const std::vector<SuiteTestResult> expected = run_entries(serial, entries, 1, &serial_progress);
    ParallelWorld world;
    prepare(world);
    world.waits["a"] = {"-e"};  // The first entry ends last.
    std::string progress;
    const std::vector<SuiteTestResult> results = run_entries(world, entries, 2, &progress);
    PRK_EXPECT(!world.is_partner_missing && world.events.back() == "-a" && progress == serial_progress);
    PRK_EXPECT(results.size() == 5 && expected.size() == 5);
    for (std::size_t index = 0; index < results.size(); ++index) {
        PRK_EXPECT(results[index].name == expected[index].name && results[index].outcome == expected[index].outcome);
        PRK_EXPECT(results[index].message == expected[index].message);
        PRK_EXPECT(results[index].elapsed_ms == expected[index].elapsed_ms);
    }
    // A failure and a timeout stop nothing, as without --jobs.
    PRK_EXPECT(results[1].outcome == PRK_OUTCOME_FAILED && results[2].message == "timed out");
    PRK_EXPECT(results[3].outcome == PRK_OUTCOME_SKIPPED && results[4].outcome == PRK_OUTCOME_PASSED);
}

void test_unmarked_entry_runs_alone(PrkTestContext* context, void*) {
    std::vector<TestEntry> entries{make_parallel_entry("a"), make_parallel_entry("b"), make_parallel_entry("alone"),
                                   make_parallel_entry("c"), make_parallel_entry("d")};
    entries[2].is_parallel = false;
    ParallelWorld world;
    world.waits["a"] = {"+b"};
    world.waits["c"] = {"+d"};
    PRK_EXPECT(run_entries(world, entries, 4).size() == 5 && !world.is_partner_missing && world.most_running == 2);
    for (const char* const name : {"a", "b"}) {
        PRK_EXPECT(world.is_before(name, "alone"));
    }
    for (const char* const name : {"c", "d"}) {
        PRK_EXPECT(world.is_before("alone", name));
    }
}

void test_resource_group_runs_in_order(PrkTestContext* context, void*) {
    std::vector<TestEntry> entries{make_parallel_entry("db1"), make_parallel_entry("db2"), make_parallel_entry("db3"),
                                   make_parallel_entry("free")};
    entries[0].resources = {"db"};
    entries[1].resources = {"port", "db"};
    entries[2].resources = {"db"};
    entries[0].timeout_ms = 1234;
    ParallelWorld world;
    world.waits["db1"] = {"-free"};  // A waiting group does not hold back an independent entry.
    world.exit_codes["db1"] = 1;     // Nor does a failure end the group.
    PRK_EXPECT(run_entries(world, entries, 4).size() == 4 && !world.is_partner_missing);
    PRK_EXPECT(world.is_before("db1", "db2") && world.is_before("db2", "db3") && world.is_before("free", "db2"));
    PRK_EXPECT(world.timeouts["db1"] == 1234 && world.timeouts["db2"] == TestConfig{}.default_timeout_ms);
}

void test_finds_folder_conflicts(PrkTestContext* context, void*) {
    ParallelWorld world;
    const TestSuiteServices services = make_parallel_services(world);
    const auto conflicts = [&services](const TestEntry& left, const TestEntry& right) {
        const SuiteEntryClaims first = collect_entry_claims(left, make_parallel_settings(2), services);
        const SuiteEntryClaims second = collect_entry_claims(right, make_parallel_settings(2), services);
        const bool is_conflict = has_claim_conflict(first, second);
        return is_conflict == has_claim_conflict(second, first) && is_conflict;
    };
    const TestEntry plain = make_parallel_entry("plain");
    const TestEntry other = make_parallel_entry("other");
    PRK_EXPECT(!conflicts(plain, other));
    PRK_EXPECT(conflicts(plain, make_parallel_entry("PLAIN")));  // One report file on Windows.
    TestEntry same_cwd = other;
    same_cwd.working_directory = "/W\\Plain";
    PRK_EXPECT(conflicts(plain, same_cwd));
    same_cwd.is_cwd_shared = true;
    PRK_EXPECT(conflicts(plain, same_cwd));  // Both must agree.
    TestEntry sharing = plain;
    sharing.is_cwd_shared = true;
    PRK_EXPECT(!conflicts(sharing, same_cwd));
    TestEntry default_cwd = plain;
    TestEntry default_cwd_too = other;
    default_cwd.working_directory.clear();
    default_cwd_too.working_directory.clear();
    PRK_EXPECT(conflicts(default_cwd, default_cwd_too) && !conflicts(default_cwd_too, plain));
    TestEntry cleaning = other;
    for (const char* const folder : {"/w/plain", "/w", "/w/results", "/w/templates/plain/x"}) {
        cleaning.clean_dirs = {folder};
        PRK_EXPECT(conflicts(plain, cleaning));
    }
    for (const char* const folder : {"/w/plain2", "/w/plain/inner", "/w/other"}) {
        cleaning.clean_dirs = {folder};
        PRK_EXPECT(!conflicts(plain, cleaning));
    }
    TestEntry making = plain;
    making.make_dirs = {"/w/reports/a"};
    cleaning.clean_dirs = {"/w/reports"};
    PRK_EXPECT(conflicts(making, cleaning));
    TestEntry making_too = other;
    making_too.make_dirs = {"/w/reports/a"};
    PRK_EXPECT(!conflicts(making, making_too));
    TestEntry junit = plain;
    TestEntry junit_too = other;
    junit.junit_report_file = "/w/out.xml";
    junit_too.junit_report_file = "/w/out.xml";
    PRK_EXPECT(conflicts(junit, junit_too));
    junit_too.junit_report_file = "out.xml";  // In its own cwd.
    PRK_EXPECT(!conflicts(junit, junit_too));
}

void test_exception_ends_the_batch(PrkTestContext* context, void*) {
    std::mutex mutex;
    std::vector<std::size_t> started;
    std::vector<std::size_t> reported;
    ParallelBatch batch;
    batch.count = 50;
    batch.jobs = 2;
    batch.must_follow = [](std::size_t earlier, std::size_t later) { return earlier == 1 && later > 1; };
    batch.run = [&](std::size_t index) {
        const std::lock_guard lock(mutex);
        started.push_back(index);
        if (index == 1) {
            throw std::runtime_error("broken");
        }
    };
    batch.report = [&](std::size_t index) { reported.push_back(index); };
    std::string message;
    try {
        run_parallel_batch(batch);
    } catch (const std::runtime_error& error) {
        message = error.what();
    }
    PRK_EXPECT(message == "broken" && started.size() == 2 && reported == std::vector<std::size_t>({0}));
    batch.count = 0;
    run_parallel_batch(batch);  // Nothing to do.
    PRK_EXPECT(started.size() == 2);
}

void test_parses_parallel_settings(PrkTestContext* context, void*) {
    std::string error;
    const auto parse_entry = [&error](const std::string& members, const char* list = "tests") {
        error.clear();
        return parse_test_config(R"({"schema_version": 1, ")" + std::string(list) + R"(": [{"name": "a", "run": "x")" +
                                     members + "}]}",
                                 error);
    };
    const std::optional<TestConfig> config =
        parse_entry(R"(, "parallel": true, "shares_cwd": true, "resources": ["db", "port-1"])");
    PRK_EXPECT(config && config->tests[0].is_parallel && config->tests[0].is_cwd_shared);
    PRK_EXPECT(config && config->tests[0].resources == std::vector<std::string>({"db", "port-1"}));
    PRK_EXPECT(!parse_entry(R"(, "parallel": 1)") && error == "tests[0] (a).parallel: expected true or false");
    PRK_EXPECT(!parse_entry(R"(, "resources": "db")") && error == "tests[0] (a).resources: needs \"parallel\": true");
    PRK_EXPECT(!parse_entry(R"(, "shares_cwd": true)") &&
               error == "tests[0] (a).shares_cwd: needs \"parallel\": true");
    PRK_EXPECT(!parse_entry(R"(, "parallel": true, "resources": "a b")") && error.find("expected names") < error.size());
    PRK_EXPECT(!parse_entry(R"(, "parallel": true)", "setup") &&
               error == "setup[0] (a).parallel: setup steps always run one at a time");
    PRK_EXPECT(parse_entry(R"(, "parallel": false)", "setup"));
    const auto parse_jobs = [](std::string_view value) {
        const std::string_view arguments[] = {"test", "--jobs", value};
        return parse_command_line(arguments);
    };
    PRK_EXPECT(parse_jobs("4").options.suite_jobs == 4 && parse_jobs("64").error_message.empty());
    for (const char* const value : {"0", "65", "-1", "+2", "4x", " 4", "99999999999999999999", ""}) {
        PRK_EXPECT(parse_jobs(value).error_message.starts_with("--jobs needs a"));
    }
}

}  // namespace

PrkStatus register_suite_parallel_tests(PrkRegistry& registry) {
    const PrkTestCase test_cases[] = {
        {"suite.parallel.runs_one_at_a_time_by_default", &test_runs_one_at_a_time_by_default, nullptr},
        {"suite.parallel.overlaps_up_to_the_job_count", &test_overlaps_up_to_the_job_count, nullptr},
        {"suite.parallel.reports_in_file_order", &test_reports_in_file_order, nullptr},
        {"suite.parallel.unmarked_entry_runs_alone", &test_unmarked_entry_runs_alone, nullptr},
        {"suite.parallel.resource_group_runs_in_order", &test_resource_group_runs_in_order, nullptr},
        {"suite.parallel.finds_folder_conflicts", &test_finds_folder_conflicts, nullptr},
        {"suite.parallel.exception_ends_the_batch", &test_exception_ends_the_batch, nullptr},
        {"suite.parallel.parses_settings", &test_parses_parallel_settings, nullptr},
    };
    return register_test_cases(registry, test_cases);
}

}  // namespace prk::selftest
