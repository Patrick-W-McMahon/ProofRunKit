/**
 * @file test_junit_report.cpp
 * @brief Internal tests for the pure JUnit XML report reader (#130) and its `prk test` wiring: roots, nested suites,
 *        outcomes, entities and CDATA, malformed XML, the `report_file` config rules, and the runner with fake
 *        processes and files. End-to-end checks with real framework-shaped reports are in prk.tests.json (junit.*).
 */
#include <map>
#include <string>
#include <vector>

#include "cpp/suite/junit_report.hpp"
#include "cpp/suite/test_config.hpp"
#include "cpp/suite/test_suite.hpp"
#include "selftest_support.hpp"

namespace prk::selftest {

namespace {

/** @brief Parses @p text and returns its test cases; empty on a parse error (see the error in @p out_error). */
std::vector<JunitTestCase> parse_cases(std::string_view text, JunitParseError& out_error) {
    const std::optional<std::vector<JunitTestCase>> cases = parse_junit_report(text, out_error);
    return cases ? *cases : std::vector<JunitTestCase>{};
}

/** @brief Returns "line: reason" of the parse error for @p text, or "" when it parses. */
std::string describe_parse_error(std::string_view text) {
    JunitParseError error;
    return parse_junit_report(text, error) ? std::string() : std::to_string(error.line) + ": " + error.reason;
}

void test_reads_both_roots_and_nested_suites(PrkTestContext* context, void*) {
    JunitParseError error;
    const std::vector<JunitTestCase> single = parse_cases(
        "<?xml version=\"1.0\"?>\n<testsuite name=\"s\"><testcase classname=\"c\" name=\"a\" "
        "time=\"0.5\"/></testsuite>",
        error);
    PRK_EXPECT(error.reason.empty() && single.size() == 1);
    PRK_EXPECT(single[0].class_name == "c" && single[0].name == "a" && single[0].elapsed_ms == 500);
    PRK_EXPECT(single[0].outcome == PRK_OUTCOME_PASSED && single[0].message.empty());
    const std::vector<JunitTestCase> nested = parse_cases(R"(<testsuites>
  <testsuite name="outer"><properties><property name="p" value="1"/></properties>
    <testcase name="first"/>
    <testsuite name="inner"><testcase name="second"><system-out>log</system-out></testcase></testsuite>
  </testsuite>
  <testsuite name="other"><testcase name="third" classname="third"/></testsuite>
</testsuites>)",
                                                          error);
    PRK_EXPECT(nested.size() == 3 && nested[0].name == "first" && nested[1].name == "second");
    PRK_EXPECT(format_junit_test_case_name(nested[0]) == "first");
    PRK_EXPECT(format_junit_test_case_name(nested[2]) == "third");  // CTest repeats the name as classname.
    PRK_EXPECT(format_junit_test_case_name(single[0]) == "c.a");
    PRK_EXPECT(parse_junit_report("<testsuites/>", error).has_value() && error.reason.empty());
}

void test_maps_failure_error_and_skipped(PrkTestContext* context, void*) {
    JunitParseError error;
    const std::vector<JunitTestCase> cases = parse_cases(R"(<testsuite>
  <testcase name="fails"><failure message="expected 1">at a.cpp:3</failure></testcase>
  <testcase name="errors"><error message="boom"/></testcase>
  <testcase name="both"><failure message="one"/><failure>two</failure></testcase>
  <testcase name="skips"><skipped/></testcase>
  <testcase name="skips_why"><skipped message="needs GPU"/></testcase>
  <testcase name="fail_beats_skip"><skipped/><failure/></testcase>
  <testcase name="not_run" status="notrun" result="suppressed"/>
  <testcase name="gtest_skip" result="skipped"/>
  <testcase name="same_text"><failure message="x">x</failure></testcase>
</testsuite>)",
                                                         error);
    PRK_EXPECT(error.reason.empty() && cases.size() == 9);
    PRK_EXPECT(cases[0].outcome == PRK_OUTCOME_FAILED && cases[0].message == "expected 1\nat a.cpp:3");
    PRK_EXPECT(cases[1].outcome == PRK_OUTCOME_FAILED && cases[1].message == "error: boom");
    PRK_EXPECT(cases[2].message == "one\ntwo");
    PRK_EXPECT(cases[3].outcome == PRK_OUTCOME_SKIPPED && cases[3].message == "skipped");
    PRK_EXPECT(cases[4].outcome == PRK_OUTCOME_SKIPPED && cases[4].message == "needs GPU");
    PRK_EXPECT(cases[5].outcome == PRK_OUTCOME_FAILED && cases[5].message == "failed");
    PRK_EXPECT(cases[6].outcome == PRK_OUTCOME_SKIPPED && cases[6].message == "not run");
    PRK_EXPECT(cases[7].outcome == PRK_OUTCOME_SKIPPED);
    PRK_EXPECT(cases[8].message == "x");
}

void test_decodes_entities_cdata_and_comments(PrkTestContext* context, void*) {
    JunitParseError error;
    const std::vector<JunitTestCase> cases = parse_cases(
        "\xEF\xBB\xBF<?xml version='1.0' encoding='UTF-8'?>\n<!DOCTYPE testsuites>\n<!-- generated -->\n"
        "<testsuites><testsuite>\n"
        "<testcase name='a &amp; b &lt;c&gt; &quot;d&quot; &apos;e&apos;' classname=\"x&#46;y\">"
        "<!-- note --><failure message=\"&#x41;&#66;&#xe9;&#x1F600;\"><![CDATA[raw <xml> & ]]>tail</failure>"
        "</testcase></testsuite></testsuites>\n<!-- end -->\n",
        error);
    PRK_EXPECT(error.reason.empty() && cases.size() == 1);
    PRK_EXPECT(cases[0].name == "a & b <c> \"d\" 'e'" && cases[0].class_name == "x.y");
    PRK_EXPECT(cases[0].message == "AB\xC3\xA9\xF0\x9F\x98\x80\nraw <xml> & tail");
}

void test_normalizes_crlf_and_cr_line_ends(PrkTestContext* context, void*) {
    JunitParseError error;
    const std::vector<JunitTestCase> cases = parse_cases(
        "<testsuite>\r\n<testcase name='a'>\r\n<failure message='m'>one\r\ntwo\rthree&#13;four</failure>\r\n"
        "</testcase>\r\n</testsuite>\r\n",
        error);
    PRK_EXPECT(error.reason.empty() && cases.size() == 1);
    PRK_EXPECT(cases[0].message == "m\none\ntwo\nthree\rfour");
    PRK_EXPECT(describe_parse_error("<testsuite>\r\n<testcase name='a'>\r\n</testsuite>").rfind("3:", 0) == 0);
}

void test_rejects_malformed_xml(PrkTestContext* context, void*) {
    PRK_EXPECT(describe_parse_error("") == "1: expected the root element");
    PRK_EXPECT(describe_parse_error("just text") == "1: expected the root element");
    PRK_EXPECT(describe_parse_error("<testsuite>\n<testcase name=\"a\">\n</testsuite>") ==
               "3: expected </testcase>, found </testsuite>");
    PRK_EXPECT(
        describe_parse_error("<testsuite>\n<testcase name=\"a\"/>").starts_with("2: element <testsuite> (line 1)"));
    PRK_EXPECT(describe_parse_error("<testsuite><testcase name=\"a\" name=\"b\"/></testsuite>") ==
               "1: duplicate attribute 'name'");
    PRK_EXPECT(describe_parse_error("<testsuite><testcase name=a/></testsuite>").find("quoted value") !=
               std::string::npos);
    PRK_EXPECT(describe_parse_error("<testsuite><testcase name=\"&bogus;\"/></testsuite>") ==
               "1: unknown entity '&bogus;'");
    PRK_EXPECT(describe_parse_error("<testsuite><testcase name=\"&#0;\"/></testsuite>") == "1: unknown entity '&#0;'");
    PRK_EXPECT(describe_parse_error("<testsuite>a & b</testsuite>").find("'&' must start an entity") !=
               std::string::npos);
    PRK_EXPECT(describe_parse_error("<testsuite><![CDATA[open</testsuite>") == "1: unterminated CDATA section");
    PRK_EXPECT(describe_parse_error("<testsuite><!-- open</testsuite>") == "1: unterminated comment");
    PRK_EXPECT(describe_parse_error("<testsuite/><testsuite/>") == "1: unexpected content after the root element");
    PRK_EXPECT(describe_parse_error("<!DOCTYPE x [<!ENTITY e \"boom\">]><testsuite/>").find("internal subset") !=
               std::string::npos);
    PRK_EXPECT(describe_parse_error("<html><body/></html>") ==
               "1: expected <testsuites> or <testsuite> as the root, found <html>");
    PRK_EXPECT(describe_parse_error("<testsuite>\n<testcase classname=\"c\"/></testsuite>") ==
               "2: <testcase> needs a non-empty name attribute");
    std::string deep;
    for (int level = 0; level < 300; ++level)
        deep += "<testsuite>";
    PRK_EXPECT(describe_parse_error(deep).find("nested more than 256") != std::string::npos);
}

void test_converts_seconds_to_milliseconds(PrkTestContext* context, void*) {
    PRK_EXPECT(convert_junit_seconds_to_milliseconds("1") == 1000);
    PRK_EXPECT(convert_junit_seconds_to_milliseconds("0.25") == 250);
    PRK_EXPECT(convert_junit_seconds_to_milliseconds("2.0005") == 2001);
    PRK_EXPECT(convert_junit_seconds_to_milliseconds("0.0004") == 0);
    PRK_EXPECT(convert_junit_seconds_to_milliseconds(".5") == 500);
    PRK_EXPECT(convert_junit_seconds_to_milliseconds("") == 0);
    PRK_EXPECT(convert_junit_seconds_to_milliseconds("-1") == 0);
    PRK_EXPECT(convert_junit_seconds_to_milliseconds("1e3") == 0);
    PRK_EXPECT(convert_junit_seconds_to_milliseconds("1,5") == 0);
}

void test_requires_report_file_with_junit(PrkTestContext* context, void*) {
    std::string error;
    const std::optional<TestConfig> config = parse_test_config(
        R"({"schema_version": 1, "tests": [{"name": "g", "command": "t", "report": "junit",
             "report_file": "${work_dir}/g.xml"}]})",
        error);
    PRK_EXPECT(config && error.empty());
    PRK_EXPECT(config->tests[0].junit_report_file == "${work_dir}/g.xml" && config->tests[0].is_report_read == false);
    const auto parse_error_of = [](const std::string& text) {
        std::string message;
        return parse_test_config(text, message) ? std::string() : message;
    };
    PRK_EXPECT(
        parse_error_of(R"({"schema_version": 1, "tests": [{"name": "g", "command": "t", "report": "junit"}]})") ==
        "tests[0] (g).report_file: \"report\": \"junit\" needs a non-empty report_file string");
    PRK_EXPECT(parse_error_of(R"({"schema_version": 1, "tests": [{"name": "g", "command": "t", "report": "junit",
                                  "report_file": ""}]})")
                   .find("needs a non-empty report_file") != std::string::npos);
    PRK_EXPECT(parse_error_of(R"({"schema_version": 1, "tests": [{"name": "g", "command": "t", "report": "junit",
                                  "report_file": 3}]})")
                   .find("needs a non-empty report_file") != std::string::npos);
    PRK_EXPECT(
        parse_error_of(R"({"schema_version": 1, "tests": [{"name": "g", "command": "t", "report_file": "a"}]})") ==
        "tests[0] (g).report_file: needs \"report\": \"junit\"");
    PRK_EXPECT(parse_error_of(R"({"schema_version": 1, "tests": [{"name": "g", "command": "t", "report": "none",
                                  "report_file": "a"}]})") == "tests[0] (g).report_file: needs \"report\": \"junit\"");
    PRK_EXPECT(parse_error_of(R"({"schema_version": 1, "tests": [{"name": "g", "command": "t", "report": "xml"}]})") ==
               "tests[0] (g).report: expected \"json\", \"junit\", or \"none\"");
}

/** @brief In-memory files and a fake process that writes @p report to @p report_path, then exits. */
struct FakeJunitWorld {
    std::map<std::string, std::string> files;
    std::vector<std::string> removed;
    std::vector<std::string> command_line;
    std::string report_path;
    std::string report;
    int exit_code = 0;
    std::string removal_problem;
};

PrkStatus spawn_fake_junit_process(void* state, const PrkProcessRequest* request, PrkProcessResult* out_result) {
    FakeJunitWorld& world = *static_cast<FakeJunitWorld*>(state);
    world.command_line = {request->executable};
    world.command_line.insert(world.command_line.end(), request->arguments,
                              request->arguments + request->argument_count);
    if (!world.report_path.empty()) {
        world.files[world.report_path] = world.report;
    }
    *out_result = PrkProcessResult{};
    out_result->outcome = PRK_PROCESS_EXITED;
    out_result->exit_code = world.exit_code;
    out_result->elapsed_ms = 9;
    return PRK_STATUS_OK;
}

TestSuiteServices make_fake_junit_services(FakeJunitWorld& world) {
    TestSuiteServices services;
    services.process_runner = PrkProcessRunner{&spawn_fake_junit_process, &world};
    services.read_file = [&world](const std::string& path) -> std::optional<std::string> {
        const auto found = world.files.find(path);
        return found == world.files.end() ? std::nullopt : std::optional<std::string>(found->second);
    };
    services.write_file = [&world](const std::string& path, const std::string& text) {
        world.files[path] = text;
        return std::string();
    };
    services.remove_file = [&world](const std::string& path) {
        world.removed.push_back(path);
        world.files.erase(path);
        return world.removal_problem;
    };
    services.path_exists = [](const std::string&) { return false; };
    return services;
}

SuiteRunSettings make_junit_settings() {
    SuiteRunSettings settings;
    settings.variables = {{"work_dir", "/w"}};
    settings.config_dir = "/repo";
    settings.work_dir = "/w";
    return settings;
}

void test_runner_reads_junit_reports(PrkTestContext* context, void*) {
    FakeJunitWorld world;
    world.report_path = "/repo/out/r.xml";
    world.report = R"(<testsuite><testcase classname="c" name="a" time="0.002"/><testcase classname="c" name="a"/>
                      <testcase name="b"><failure message="bad"/></testcase></testsuite>)";
    world.files[world.report_path] = "stale";
    const TestSuiteServices services = make_fake_junit_services(world);
    TestEntry entry;
    entry.name = "g";
    entry.command = {"tool", "--xml"};
    entry.is_report_read = false;
    entry.junit_report_file = "out/r.xml";
    entry.expected_exit_code = 1;
    world.exit_code = 1;
    std::vector<SuiteTestResult> results = run_test_entry(entry, TestConfig{}, make_junit_settings(), services);
    PRK_EXPECT(world.removed == std::vector<std::string>{"/repo/out/r.xml"});
    PRK_EXPECT(world.command_line == (std::vector<std::string>{"tool", "--xml"}));  // Nothing appended.
    PRK_EXPECT(results.size() == 3 && results[0].name == "g/c.a" && results[0].elapsed_ms == 2);
    PRK_EXPECT(results[1].name == "g/c.a #2" && results[2].name == "g/b");
    PRK_EXPECT(results[2].outcome == PRK_OUTCOME_FAILED && results[2].message == "bad");
    world.exit_code = 3;  // Wrong exit code: the cases are still listed, plus a failed entry result.
    results = run_test_entry(entry, TestConfig{}, make_junit_settings(), services);
    PRK_EXPECT(results.size() == 4 && results[3].name == "g" && results[3].outcome == PRK_OUTCOME_FAILED);
    PRK_EXPECT(results[3].message.starts_with("exit code 3, expected 1"));
    entry.working_directory = "${work_dir}/sub";  // Relative to cwd; variables expand.
    world.exit_code = 1;
    world.report_path = "/w/sub/out/r.xml";
    PRK_EXPECT(run_test_entry(entry, TestConfig{}, make_junit_settings(), services).size() == 3);
    entry.junit_report_file = "${work_dir}/abs.xml";
    world.report_path.clear();
    results = run_test_entry(entry, TestConfig{}, make_junit_settings(), services);
    PRK_EXPECT(results.size() == 1 && results[0].message == "no JUnit XML report at /w/abs.xml");
    world.report_path = "/w/abs.xml";
    world.report = "<testsuite>\n<testcase name=\"x\">";
    results = run_test_entry(entry, TestConfig{}, make_junit_settings(), services);
    PRK_EXPECT(results.size() == 1 &&
               results[0].message ==
                   "invalid JUnit XML report at /w/abs.xml:2: element <testcase> (line 2) is not closed");
    world.report = "<testsuites/>";
    PRK_EXPECT(run_test_entry(entry, TestConfig{}, make_junit_settings(), services)[0].message ==
               "JUnit XML report at /w/abs.xml lists no test cases");
    world.removal_problem = "not a regular file";
    results = run_test_entry(entry, TestConfig{}, make_junit_settings(), services);
    PRK_EXPECT(results.size() == 1 && results[0].message == "cannot remove old report /w/abs.xml: not a regular file");
    entry.junit_report_file = "${missing}/r.xml";
    results = run_test_entry(entry, TestConfig{}, make_junit_settings(), services);
    PRK_EXPECT(results.size() == 1 && results[0].outcome == PRK_OUTCOME_SKIPPED &&
               results[0].message == "needs ${missing}");
}

}  // namespace

PrkStatus register_junit_report_tests(PrkRegistry& registry) {
    const PrkTestCase test_cases[] = {
        {"junit.reads_both_roots_and_nested_suites", &test_reads_both_roots_and_nested_suites, nullptr},
        {"junit.maps_failure_error_and_skipped", &test_maps_failure_error_and_skipped, nullptr},
        {"junit.decodes_entities_cdata_and_comments", &test_decodes_entities_cdata_and_comments, nullptr},
        {"junit.normalizes_crlf_and_cr_line_ends", &test_normalizes_crlf_and_cr_line_ends, nullptr},
        {"junit.rejects_malformed_xml", &test_rejects_malformed_xml, nullptr},
        {"junit.converts_seconds_to_milliseconds", &test_converts_seconds_to_milliseconds, nullptr},
        {"junit.requires_report_file_with_junit", &test_requires_report_file_with_junit, nullptr},
        {"junit.runner_reads_junit_reports", &test_runner_reads_junit_reports, nullptr},
    };
    return register_test_cases(registry, test_cases);
}

}  // namespace prk::selftest
