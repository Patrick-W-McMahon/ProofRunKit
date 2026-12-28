/**
 * @file test_reporting.cpp
 * @brief Internal tests for result totals, outcome/status names, and reported assertion counts.
 *        Cases that prk scripts cover are in prk.tests.json (docs/self-hosting.md, #96).
 */
#include <cstring>
#include <string>
#include <vector>

#include "cpp/junit_reporter.hpp"
#include "cpp/reporters.hpp"
#include "selftest_support.hpp"

namespace prk::selftest {

namespace {

void test_summary_adds_outcomes_without_mutating_input(PrkTestContext* context, void*) {
    const PrkRunSummary empty{0, 0, 0, 0};
    const PrkRunSummary one_pass = prk_add_outcome_to_summary(empty, PRK_OUTCOME_PASSED);
    const PrkRunSummary with_fail = prk_add_outcome_to_summary(one_pass, PRK_OUTCOME_FAILED);
    const PrkRunSummary with_skip = prk_add_outcome_to_summary(with_fail, PRK_OUTCOME_SKIPPED);
    PRK_EXPECT(empty.total == 0);
    PRK_EXPECT(one_pass.total == 1 && one_pass.passed == 1);
    PRK_EXPECT(with_skip.total == 3 && with_skip.passed == 1 && with_skip.failed == 1 && with_skip.skipped == 1);
    const PrkRunSummary unknown = prk_add_outcome_to_summary(empty, static_cast<PrkOutcome>(99));
    PRK_EXPECT(unknown.failed == 1 && unknown.passed == 0);
}

void test_outcome_and_status_names(PrkTestContext* context, void*) {
    PRK_EXPECT(std::strcmp(prk_get_outcome_name(PRK_OUTCOME_PASSED), "passed") == 0);
    PRK_EXPECT(std::strcmp(prk_get_outcome_name(PRK_OUTCOME_FAILED), "failed") == 0);
    PRK_EXPECT(std::strcmp(prk_get_outcome_name(PRK_OUTCOME_SKIPPED), "skipped") == 0);
    PRK_EXPECT(std::strcmp(prk_get_outcome_name(static_cast<PrkOutcome>(99)), "unknown") == 0);
    PRK_EXPECT(std::strcmp(prk_get_status_name(PRK_STATUS_OK), "ok") == 0);
    PRK_EXPECT(std::strcmp(prk_get_status_name(PRK_STATUS_DUPLICATE_NAME), "duplicate name") == 0);
    PRK_EXPECT(std::strcmp(prk_get_status_name(PRK_STATUS_SCRIPT_ERROR), "script error") == 0);
    PRK_EXPECT(std::strcmp(prk_get_status_name(static_cast<PrkStatus>(99)), "unknown status") == 0);
}

void test_assertion_count_only_when_reported(PrkTestContext* context, void*) {
    PrkRegistry* const registry = prk_create_registry();
    const PrkTestCase cases[] = {
        {"a.counts", [](PrkTestContext* inner, void*) { prk_set_test_assertion_count(inner, 2); }, nullptr},
        {"a.does_not", [](PrkTestContext*, void*) {}, nullptr},
        {"a.fails",
         [](PrkTestContext* inner, void*) {
             prk_set_test_assertion_count(inner, 1);
             prk_fail_test(inner, "no");
         },
         nullptr},
        {"a.skips",
         [](PrkTestContext* inner, void*) {
             prk_set_test_assertion_count(inner, 0);
             prk_skip_test(inner, "later");
         },
         nullptr},
    };
    for (const PrkTestCase& test_case : cases) {
        PRK_EXPECT(prk_register_test_case(registry, &test_case) == PRK_STATUS_OK);
    }
    std::vector<RecordedTestResult> results;
    const PrkReporter reporter{nullptr,
                               [](void* state, const PrkTestResult* result) {
                                   static_cast<std::vector<RecordedTestResult>*>(state)->push_back(
                                       record_test_result(*result));
                               },
                               nullptr, &results};
    PrkRunSummary summary{};
    PRK_EXPECT(prk_run_test_cases(registry, nullptr, &reporter, &summary) == PRK_STATUS_OK);
    prk_destroy_registry(registry);
    prk_set_test_assertion_count(nullptr, 1);  // Must not crash.
    PRK_EXPECT(results.size() == 4 && summary.passed == 2 && summary.failed == 1 && summary.skipped == 1);
    PRK_EXPECT(results[0].assertion_count == 2u && !results[1].assertion_count);  // Nothing carried over.
    PRK_EXPECT(format_test_result_line(results[0]) == "[ PASS ] a.counts (2 assertions, 0 ticks)");
    PRK_EXPECT(format_test_result_line(results[1]) == "[ PASS ] a.does_not (0 ticks)");
    PRK_EXPECT(format_test_result_line(results[2]) == "[ FAIL ] a.fails (1 assertion, 0 ticks): no");
    PRK_EXPECT(format_test_result_line(results[3]) == "[ SKIP ] a.skips (0 assertions, 0 ticks): later");
    const std::string json = format_json_report(results, summary);
    PRK_EXPECT(json.find("\"message\": \"\", \"assertions\": 2}") != std::string::npos);
    PRK_EXPECT(json.find("\"a.does_not\", \"outcome\": \"passed\", \"elapsed_ticks\": 0, \"message\": \"\"}") !=
               std::string::npos);
    const std::string xml = format_junit_report(results, {}, summary);
    PRK_EXPECT(xml.find("name=\"counts\" time=\"0.000\" assertions=\"2\"/>") != std::string::npos);
    PRK_EXPECT(xml.find("name=\"does_not\" time=\"0.000\"/>") != std::string::npos);
}

}  // namespace

PrkStatus register_reporting_tests(PrkRegistry& registry) {
    const PrkTestCase test_cases[] = {
        {"core.reporting.summary_adds_outcomes_without_mutating_input",
         &test_summary_adds_outcomes_without_mutating_input, nullptr},
        {"core.reporting.outcome_and_status_names", &test_outcome_and_status_names, nullptr},
        {"core.reporting.assertion_count_only_when_reported", &test_assertion_count_only_when_reported, nullptr},
    };
    return register_test_cases(registry, test_cases);
}

}  // namespace prk::selftest
