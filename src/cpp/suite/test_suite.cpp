/**
 * @file test_suite.cpp
 * @brief Runs the setup steps and test entries of a `prk.tests.json` (#82) and reads child JSON reports.
 */
#include "test_suite.hpp"

#include <algorithm>
#include <charconv>
#include <map>

#include "cpp/update/json_reader.hpp"
#include "entry_claims.hpp"
#include "junit_report.hpp"
#include "parallel_schedule.hpp"

namespace prk {

namespace {

/** @brief Maps a report outcome name to PrkOutcome; failed for anything unknown. */
PrkOutcome parse_outcome_name(const std::string& name) {
    if (name == "passed") {
        return PRK_OUTCOME_PASSED;
    }
    return name == "skipped" ? PRK_OUTCOME_SKIPPED : PRK_OUTCOME_FAILED;
}

/** @brief Reads the "assertions" member of a test. Anything but a plain whole number counts as not reported. */
std::optional<std::uint64_t> read_assertion_count(const JsonValue& test) {
    const JsonValue* const member = test.find_member("assertions");
    if (member == nullptr || member->kind != JsonValue::Kind::Number) {
        return std::nullopt;
    }
    std::uint64_t count = 0;
    const char* const end = member->text.data() + member->text.size();
    const auto [stop, error] = std::from_chars(member->text.data(), end, count);
    return error == std::errc() && stop == end ? std::optional(count) : std::nullopt;
}

/** @brief Counts results by outcome for the progress line. */
std::string summarize_entry_results(const std::vector<SuiteTestResult>& results) {
    std::size_t failed = 0;
    std::size_t skipped = 0;
    std::uint64_t elapsed_ms = 0;
    for (const SuiteTestResult& result : results) {
        failed += result.outcome == PRK_OUTCOME_FAILED ? 1 : 0;
        skipped += result.outcome == PRK_OUTCOME_SKIPPED ? 1 : 0;
        elapsed_ms += result.elapsed_ms;
    }
    const std::string status = failed > 0 ? "FAIL" : (skipped == results.size() ? "SKIP" : "PASS");
    std::string line = "[ " + status + " ] " + std::to_string(results.size()) + " result(s)";
    if (failed > 0 || skipped > 0) {
        line += ", " + std::to_string(failed) + " failed, " + std::to_string(skipped) + " skipped";
    }
    return line + (elapsed_ms > 0 ? ", " + std::to_string(elapsed_ms) + " ms" : std::string());
}

/** @brief Writes the first failure or skip message of @p results, indented, for the progress stream. */
void write_first_problem(const std::vector<SuiteTestResult>& results, std::ostream& progress) {
    for (const SuiteTestResult& result : results) {
        if (result.outcome != PRK_OUTCOME_PASSED) {
            progress << "         " << result.name << ": " << result.message << '\n';
            return;
        }
    }
}

/** @brief Ends an entry's progress line and adds its results to the run. */
void add_entry_results(const std::vector<SuiteTestResult>& results, std::ostream& progress,
                       std::vector<SuiteTestResult>& combined) {
    progress << summarize_entry_results(results) << '\n';
    write_first_problem(results, progress);
    combined.insert(combined.end(), results.begin(), results.end());
}

/** @brief Runs neighbouring `parallel` entries on up to settings.jobs threads; reports them in file order. */
void run_parallel_group(const std::vector<const TestEntry*>& entries, const TestConfig& config,
                        const SuiteRunSettings& settings, const TestSuiteServices& services, std::ostream& progress,
                        std::vector<SuiteTestResult>& combined) {
    std::vector<SuiteEntryClaims> claims;
    for (const TestEntry* entry : entries) {
        claims.push_back(collect_entry_claims(*entry, settings, services));
    }
    std::vector<std::vector<SuiteTestResult>> results(entries.size());
    ParallelBatch batch;
    batch.count = entries.size();
    batch.jobs = settings.jobs;
    batch.must_follow = [&](std::size_t earlier, std::size_t later) {
        return has_claim_conflict(claims[earlier], claims[later]);
    };
    batch.run = [&](std::size_t index) {
        results[index] = run_test_entry(*entries[index], config, settings, services);
    };
    batch.report = [&](std::size_t index) {
        progress << entries[index]->name << " ... ";
        add_entry_results(results[index], progress, combined);
        progress << std::flush;
    };
    run_parallel_batch(batch);
}

}  // namespace

std::vector<SuiteTestResult> read_suite_entry_report(const std::string& entry_name, const std::string& report_path,
                                                     const TestSuiteServices& services, std::string& out_problem) {
    out_problem.clear();
    const std::optional<std::string> text = services.read_file ? services.read_file(report_path) : std::nullopt;
    if (!text || text->empty()) {
        out_problem = "no JSON report at " + report_path;
        return {};
    }
    std::string json_error;
    const std::optional<JsonValue> report = parse_json_document(*text, json_error);
    const JsonValue* tests = report ? report->find_member("tests") : nullptr;
    if (tests == nullptr || tests->kind != JsonValue::Kind::Array) {
        out_problem = "invalid JSON report at " + report_path;
        return {};
    }
    std::vector<SuiteTestResult> results;
    for (const JsonValue& test : tests->items) {
        const std::string name = test.read_string_member("name");
        const std::string outcome = test.read_string_member("outcome");
        if (name.empty() || (outcome != "passed" && outcome != "failed" && outcome != "skipped")) {
            out_problem = "invalid JSON test result at " + report_path;
            return {};
        }
        results.push_back(SuiteTestResult{entry_name + "/" + name, parse_outcome_name(outcome),
                                          test.read_string_member("message"), 0, read_assertion_count(test)});
    }
    return results;
}

std::vector<SuiteTestResult> read_suite_entry_junit_report(const std::string& entry_name,
                                                           const std::string& report_path,
                                                           const TestSuiteServices& services,
                                                           std::string& out_problem) {
    out_problem.clear();
    const std::optional<std::string> text = services.read_file ? services.read_file(report_path) : std::nullopt;
    if (!text) {
        out_problem = "no JUnit XML report at " + report_path;
        return {};
    }
    JunitParseError parse_error;
    const std::optional<std::vector<JunitTestCase>> test_cases = parse_junit_report(*text, parse_error);
    if (!test_cases) {
        out_problem = "invalid JUnit XML report at " + report_path + ":" + std::to_string(parse_error.line) + ": " +
                      parse_error.reason;
        return {};
    }
    if (test_cases->empty()) {
        out_problem = "JUnit XML report at " + report_path + " lists no test cases";
        return {};
    }
    std::vector<SuiteTestResult> results;
    std::map<std::string, std::size_t> name_counts;
    for (const JunitTestCase& test_case : *test_cases) {
        const std::string name = entry_name + "/" + format_junit_test_case_name(test_case);
        const std::size_t count = ++name_counts[name];
        results.push_back(SuiteTestResult{count == 1 ? name : name + " #" + std::to_string(count), test_case.outcome,
                                          test_case.message, test_case.elapsed_ms});
    }
    return results;
}

std::vector<SuiteTestResult> run_test_suite(const TestConfig& config, const SuiteRunSettings& settings,
                                            const TestSuiteServices& services, std::ostream& progress) {
    std::vector<SuiteTestResult> combined;
    for (const TestEntry& step : config.setup) {
        progress << "setup " << step.name << " ... " << std::flush;
        std::vector<SuiteTestResult> results = run_test_entry(step, config, settings, services);
        progress << summarize_entry_results(results) << '\n';
        write_first_problem(results, progress);
        for (SuiteTestResult& result : results) {
            if (result.outcome == PRK_OUTCOME_FAILED) {
                combined.push_back(SuiteTestResult{"setup/" + step.name, PRK_OUTCOME_FAILED,
                                                   result.name + ": " + result.message, result.elapsed_ms});
                return combined;  // Later entries would only fail for the same reason.
            }
        }
    }
    std::vector<const TestEntry*> selected;
    for (const TestEntry& entry : config.tests) {
        if (settings.name_filter.empty() || entry.name.find(settings.name_filter) != std::string::npos) {
            selected.push_back(&entry);
        }
    }
    for (auto next = selected.begin(); next != selected.end();) {
        const auto is_serial = [](const TestEntry* entry) { return !entry->is_parallel; };
        const auto group_end = settings.jobs > 1 ? std::find_if(next, selected.end(), is_serial) : next;
        if (group_end - next > 1) {
            run_parallel_group({next, group_end}, config, settings, services, progress, combined);
            next = group_end;
            continue;
        }
        const TestEntry& entry = **next++;
        progress << entry.name << " ... " << std::flush;
        add_entry_results(run_test_entry(entry, config, settings, services), progress, combined);
    }
    return combined;
}

}  // namespace prk
