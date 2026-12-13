/**
 * @file junit_report.hpp
 * @brief Pure reader for JUnit XML reports written by other test frameworks (#130), used by `"report": "junit"`
 *        entries of `prk.tests.json`. It does no IO: the caller reads the file and passes its text.
 *
 * GoogleTest, Catch2, doctest, CTest, pytest, and most other frameworks can write JUnit XML. The reader accepts
 * `<testsuites>` or `<testsuite>` as the root, nested suites, the XML declaration, comments, CDATA, the five
 * predefined entities, and numeric character references. It never resolves external entities or DTDs.
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "proofrunkit/prk.h"

namespace prk {

/** @brief One `<testcase>` of a JUnit XML report. */
struct JunitTestCase {
    std::string class_name;                   ///< `classname`; "" when absent.
    std::string name;                         ///< `name` (required, non-empty).
    PrkOutcome outcome = PRK_OUTCOME_PASSED;  ///< failure / error = failed, skipped = skipped, else passed.
    std::string message;                      ///< Failure, error, or skip details; "" when passed.
    std::uint64_t elapsed_ms = 0;             ///< `time` (seconds) in milliseconds; 0 when absent or invalid.
};

/** @brief Why a JUnit XML report could not be read. */
struct JunitParseError {
    std::size_t line = 0;  ///< 1-based line of the problem.
    std::string reason;    ///< What is wrong, for example "expected </testcase>, found </testsuite>".
};

/**
 * @brief Parses the text of a JUnit XML report into its test cases, in document order. Pure function.
 * @param text Whole report text (UTF-8; a leading byte-order mark is ignored).
 * @param out_error Receives the line and reason when the text is not well-formed XML or not a JUnit report.
 * @return The test cases (possibly none), or std::nullopt (see @p out_error).
 */
[[nodiscard]] std::optional<std::vector<JunitTestCase>> parse_junit_report(std::string_view text,
                                                                           JunitParseError& out_error);

/**
 * @brief Names a test case for the combined results: "classname.name", or just "name" when the class name is empty
 *        or equal to the name (as CTest writes it). Pure function.
 * @param test_case Test case. @return Display name.
 */
[[nodiscard]] std::string format_junit_test_case_name(const JunitTestCase& test_case);

/**
 * @brief Converts a JUnit `time` attribute ("1.25" seconds) to whole milliseconds, rounded. Pure function.
 * @param seconds Decimal seconds: digits with an optional fraction. @return Milliseconds, or 0 when not a valid time.
 */
[[nodiscard]] std::uint64_t convert_junit_seconds_to_milliseconds(std::string_view seconds);

}  // namespace prk
