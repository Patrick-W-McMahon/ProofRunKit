/**
 * @file test_suite.hpp
 * @brief Runs a parsed `prk.tests.json` (#82): setup steps, then test entries, each as one child process
 *        through an injected PrkProcessRunner, collecting one combined list of results.
 */
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <ostream>
#include <string>
#include <vector>

#include "proofrunkit/prk.h"
#include "proofrunkit/prk_process.h"
#include "test_config.hpp"
#include "test_variables.hpp"

namespace prk {

/** @brief IO used by `prk test`; injected so self-tests use fakes. */
struct TestSuiteServices {
    PrkProcessRunner process_runner{};                                             ///< Starts entries.
    std::function<std::optional<std::string>(const std::string& path)> read_file;  ///< Whole file, or nullopt.
    std::function<std::string(const std::string& path, const std::string& text)> write_file;  ///< "" or why not;
                                                                                              ///< makes folders.
    std::function<std::string(const std::string& path)> make_directories;    ///< "" or why the folder cannot be made.
    std::function<std::string(const std::string& root, const std::string& path)> clean_directory; ///< Safe work-dir cleanup.
    std::function<std::string(const std::string& path)> remove_file;  ///< "" when removed or absent, else why not.
    PathExistsFunction path_exists;                                          ///< File or folder exists.
    std::function<std::string()> find_own_executable;                        ///< Absolute path of the running prk.
    std::function<std::string(const std::string& path)> make_absolute_path;  ///< Absolute, normalised path.
    char path_separator = '/';      ///< '/' (Windows accepts it, and scripts can embed it).
    std::string executable_suffix;  ///< ".exe" on Windows, else "".
    std::string os_name = "linux";  ///< "windows", "linux", or "macos".
};

/** @brief One result in the combined run. */
struct SuiteTestResult {
    std::string name;                         ///< "<entry>" or "<entry>/<test>".
    PrkOutcome outcome = PRK_OUTCOME_PASSED;  ///< Final outcome.
    std::string message;                      ///< Failure or skip reason; "" when passed.
    std::uint64_t elapsed_ms = 0;             ///< Wall-clock time (the whole entry for entry results).
    std::optional<std::uint64_t> assertion_count = std::nullopt;  ///< Only when the child report has a count.
};

/** @brief Resolved values a run needs. */
struct SuiteRunSettings {
    TestVariables variables;  ///< Resolved variables (built-ins, config, overrides).
    std::string config_dir;   ///< Absolute folder of the config; relative paths start here.
    std::string work_dir;     ///< Absolute folder for templates and child reports.
    std::string name_filter;  ///< Run only test entries whose name contains this; setup always runs.
    std::size_t jobs = 1;     ///< Most entries that run at the same time (`--jobs`); only `parallel` ones do.
};

/**
 * @brief Runs @p config: every setup step (stopping at the first failure), then every selected test entry.
 *
 * Entries run one at a time in file order. With settings.jobs above 1, neighbouring `parallel` entries run together
 * when they do not conflict (entry_claims.hpp). An entry without `parallel` waits for all entries before it and runs
 * alone. The results and the progress lines are in file order either way. A failure stops no other entry.
 *
 * @param config Parsed configuration. @param settings Resolved variables and folders.
 * @param services Process runner and file access. @param progress Receives one line per entry.
 *        With jobs above 1, the services are called from several threads at once and must allow that.
 * @return Combined results in order; each entry adds its own tests ("<entry>/<test>") and/or one entry result.
 */
[[nodiscard]] std::vector<SuiteTestResult> run_test_suite(const TestConfig& config, const SuiteRunSettings& settings,
                                                          const TestSuiteServices& services, std::ostream& progress);

/**
 * @brief Runs one entry and evaluates its exit code, output, and (when read) its JSON report.
 * @param entry Entry to run. @param config Its configuration (runner, defaults). @param settings Resolved values.
 * @param services Process runner and file access.
 * @return The entry's results: one entry result, and/or one result per test in its JSON report.
 */
[[nodiscard]] std::vector<SuiteTestResult> run_test_entry(const TestEntry& entry, const TestConfig& config,
                                                          const SuiteRunSettings& settings,
                                                          const TestSuiteServices& services);

/**
 * @brief Reads the JSON report a child wrote with `--json-file` and names its tests "<entry>/<test>".
 * @param entry_name Entry name used as the prefix. @param report_path Report file.
 * @param services File access. @param out_problem Receives why the report is missing or invalid, else "".
 * @return One result per test in the report (elapsed 0: report ticks are not milliseconds).
 */
[[nodiscard]] std::vector<SuiteTestResult> read_suite_entry_report(const std::string& entry_name,
                                                                   const std::string& report_path,
                                                                   const TestSuiteServices& services,
                                                                   std::string& out_problem);

/**
 * @brief Reads the JUnit XML report a child wrote (`"report": "junit"`, #130) and names its test cases
 *        "<entry>/<classname>.<name>"; repeated names get " #2", " #3", ... so every result stays unique.
 * @param entry_name Entry name used as the prefix. @param report_path Report file (already resolved).
 * @param services File access (read_file). @param out_problem Receives why the report is missing, malformed, or
 *        lists no test cases, else "".
 * @return One result per `<testcase>`, with its `time` in milliseconds. Side effects: reads @p report_path.
 */
[[nodiscard]] std::vector<SuiteTestResult> read_suite_entry_junit_report(const std::string& entry_name,
                                                                         const std::string& report_path,
                                                                         const TestSuiteServices& services,
                                                                         std::string& out_problem);

/**
 * @brief Joins @p path to @p base unless it is already absolute (`/x`, `\x`, or `C:...`). Pure function.
 * @param base Folder. @param path Relative or absolute path. @param separator Separator to insert.
 * @return The joined path, or @p path itself when absolute or @p base is empty.
 */
[[nodiscard]] std::string join_suite_path(const std::string& base, const std::string& path, char separator);

}  // namespace prk
