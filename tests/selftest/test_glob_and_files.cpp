/**
 * @file test_glob_and_files.cpp
 * @brief Unit tests for pure glob matching, pattern splitting, directory prefix normalization,
 *        ScriptHost::list_directory policy, and Lua/JavaScript directory & glob APIs (#148).
 */
#include <array>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "cpp/script_host.hpp"
#include "lua_script_fixture.hpp"
#include "proofrunkit/prk_js.h"
#include "proofrunkit/prk_script.h"

namespace prk::selftest {

namespace {

int collect_entry(void* sink, const char* path, std::size_t length) {
    static_cast<std::vector<std::string>*>(sink)->emplace_back(path, length);
    return 1;
}

void test_glob_matches_wildcards(PrkTestContext* context, void*) {
    // Exact matches and non-matches
    PRK_EXPECT(prk_match_glob("alpha.txt", "alpha.txt") != 0);
    PRK_EXPECT(prk_match_glob("alpha.txt", "beta.txt") == 0);
    PRK_EXPECT(prk_match_glob("src/a.c", "src/a.c") != 0);
    PRK_EXPECT(prk_match_glob("", "a.txt") == 0);
    PRK_EXPECT(prk_match_glob("*.txt", "") == 0);
    PRK_EXPECT(prk_match_glob(nullptr, "a.txt") == 0);
    PRK_EXPECT(prk_match_glob("*.txt", nullptr) == 0);

    // Single-segment * and ? do not cross '/'
    PRK_EXPECT(prk_match_glob("*.tsx", "App.tsx") != 0);
    PRK_EXPECT(prk_match_glob("*.tsx", "src/App.tsx") == 0);
    PRK_EXPECT(prk_match_glob("src/*.c", "src/main.c") != 0);
    PRK_EXPECT(prk_match_glob("src/*.c", "src/sub/main.c") == 0);
    PRK_EXPECT(prk_match_glob("file_?.lua", "file_1.lua") != 0);
    PRK_EXPECT(prk_match_glob("file_?.lua", "file_12.lua") == 0);
    PRK_EXPECT(prk_match_glob("file_?.lua", "file_/.lua") == 0);

    // Recursive ** segment matches zero, one, or many segments
    PRK_EXPECT(prk_match_glob("**/*.tsx", "App.tsx") != 0);
    PRK_EXPECT(prk_match_glob("**/*.tsx", "src/App.tsx") != 0);
    PRK_EXPECT(prk_match_glob("**/*.tsx", "src/a/b/c/App.tsx") != 0);
    PRK_EXPECT(prk_match_glob("**/*.tsx", "src/a/b/c/App.ts") == 0);
    PRK_EXPECT(prk_match_glob("src/**/test_*.c", "src/test_a.c") != 0);
    PRK_EXPECT(prk_match_glob("src/**/test_*.c", "src/x/y/test_b.c") != 0);
    PRK_EXPECT(prk_match_glob("src/**", "src") != 0);
    PRK_EXPECT(prk_match_glob("src/**", "src/a/b/c") != 0);
    PRK_EXPECT(prk_match_glob("a/**/b/**/c", "a/x/b/y/b/z/c") != 0);
    PRK_EXPECT(prk_match_glob("a/**/b/**/c", "a/b/c") != 0);
    PRK_EXPECT(prk_match_glob("a/**/b/**/c", "a/b/d") == 0);

    // Backslash separators in pattern normalize cleanly
    PRK_EXPECT(prk_match_glob("src\\**\\*.c", "src/sub/main.c") != 0);

    // Pathological backtracking input finishes immediately in polynomial time
    PRK_EXPECT(prk_match_glob("**/**/**/**/**/**/x", "a/b/c/d/e/f/g/h/i/j/y") == 0);
    PRK_EXPECT(prk_match_glob("*a*a*a*a*a*a*b", "aaaaaaaaaaaaaaaaaaaaaaaaaac") == 0);
}

void test_split_glob_pattern(PrkTestContext* context, void*) {
    char dir[256];
    const char* rel = nullptr;
    int recursive = 0;

    PRK_EXPECT(prk_split_glob_pattern("*.txt", dir, sizeof dir, &rel, &recursive) != 0);
    PRK_EXPECT(std::string_view(dir) == ".");
    PRK_EXPECT(std::string_view(rel) == "*.txt");
    PRK_EXPECT(recursive == 0);

    PRK_EXPECT(prk_split_glob_pattern("**/*.tsx", dir, sizeof dir, &rel, &recursive) != 0);
    PRK_EXPECT(std::string_view(dir) == ".");
    PRK_EXPECT(std::string_view(rel) == "**/*.tsx");
    PRK_EXPECT(recursive == 1);

    PRK_EXPECT(prk_split_glob_pattern("src/sub/*.c", dir, sizeof dir, &rel, &recursive) != 0);
    PRK_EXPECT(std::string_view(dir) == "src/sub");
    PRK_EXPECT(std::string_view(rel) == "*.c");
    PRK_EXPECT(recursive == 0);

    PRK_EXPECT(prk_split_glob_pattern("./src\\renderer/**/*.tsx", dir, sizeof dir, &rel, &recursive) != 0);
    PRK_EXPECT(std::string_view(dir) == "src/renderer");
    PRK_EXPECT(std::string_view(rel) == "**/*.tsx");
    PRK_EXPECT(recursive == 1);

    PRK_EXPECT(prk_split_glob_pattern("src/a*/b/*.c", dir, sizeof dir, &rel, &recursive) != 0);
    PRK_EXPECT(std::string_view(dir) == "src");
    PRK_EXPECT(std::string_view(rel) == "a*/b/*.c");
    PRK_EXPECT(recursive == 1);

    // Invalid / disallowed patterns
    PRK_EXPECT(prk_split_glob_pattern("", dir, sizeof dir, &rel, &recursive) == 0);
    PRK_EXPECT(prk_split_glob_pattern("/etc/*", dir, sizeof dir, &rel, &recursive) == 0);
    PRK_EXPECT(prk_split_glob_pattern("../secret/*", dir, sizeof dir, &rel, &recursive) == 0);
    PRK_EXPECT(prk_split_glob_pattern("src/../secret/*", dir, sizeof dir, &rel, &recursive) == 0);
    PRK_EXPECT(prk_split_glob_pattern("C:/*.txt", dir, sizeof dir, &rel, &recursive) == 0);
    PRK_EXPECT(prk_split_glob_pattern("src/", dir, sizeof dir, &rel, &recursive) == 0);
}

void test_directory_entry_matching_and_prefix_normalization(PrkTestContext* context, void*) {
    PRK_EXPECT(normalize_script_directory_prefix(".") == "");
    PRK_EXPECT(normalize_script_directory_prefix("./") == "");
    PRK_EXPECT(normalize_script_directory_prefix("./src\\sub/") == "src/sub");
    PRK_EXPECT(normalize_script_directory_prefix("a/./b") == "a/b");

    // Pattern without separator matches basename; pattern with separator matches relative path
    PRK_EXPECT(prk_match_directory_entry("src", "*.tsx", "src/components/Button.tsx") != 0);
    PRK_EXPECT(prk_match_directory_entry("src", "*.ts", "src/components/Button.tsx") == 0);
    PRK_EXPECT(prk_match_directory_entry("src", "components/*.tsx", "src/components/Button.tsx") != 0);
    PRK_EXPECT(prk_match_directory_entry("src", "components/*.tsx", "src/other/Button.tsx") == 0);
    PRK_EXPECT(prk_match_directory_entry("src", "**/*.tsx", "src/App.tsx") != 0);
    PRK_EXPECT(prk_match_directory_entry(".", nullptr, "alpha.txt") != 0);
}

void test_script_host_directory_policy_and_disk_empty_dir(PrkTestContext* context, void*) {
    ScriptHostServices services;
    services.list_directory = [](const std::string& path, const PrkDirectoryListOptions&,
                                 PrkReceiveDirectoryEntry receive, void* sink) {
        if (path == "throws") {
            throw std::runtime_error("boom");
        }
        const std::string sample = path + "/item.txt";
        receive(sink, sample.data(), sample.size());
        return PRK_FILE_ACCESS_OK;
    };
    std::ostringstream printed;
    ScriptHost host(services, printed);
    const PrkScriptHost c_host = host.make_c_host();
    const PrkDirectoryListOptions opts{0, 0};
    std::vector<std::string> out;

    PRK_EXPECT(c_host.list_directory(c_host.host_state, "../escape", &opts, &collect_entry, &out) ==
               PRK_FILE_ACCESS_DENIED);
    PRK_EXPECT(c_host.list_directory(c_host.host_state, "/abs", &opts, &collect_entry, &out) ==
               PRK_FILE_ACCESS_DENIED);
    PRK_EXPECT(c_host.list_directory(c_host.host_state, "C:/win", &opts, &collect_entry, &out) ==
               PRK_FILE_ACCESS_DENIED);
    PRK_EXPECT(c_host.list_directory(c_host.host_state, "", &opts, &collect_entry, &out) == PRK_FILE_ACCESS_DENIED);
    PRK_EXPECT(c_host.list_directory(c_host.host_state, "throws", &opts, &collect_entry, &out) ==
               PRK_FILE_ACCESS_READ_ERROR);
    PRK_EXPECT(c_host.list_directory(c_host.host_state, "ok", &opts, &collect_entry, &out) == PRK_FILE_ACCESS_OK);
    PRK_EXPECT(out.size() == 1 && out[0] == "ok/item.txt");

    // Disk host on a real temporary empty directory relative to cwd
    const std::filesystem::path rel_temp = "prk_selftest_empty_dir_148";
    std::error_code ec;
    std::filesystem::remove_all(rel_temp, ec);
    std::filesystem::create_directory(rel_temp, ec);
    if (!ec) {
        ScriptHost disk_host(make_disk_script_host_services(), printed);
        const PrkScriptHost disk_c = disk_host.make_c_host();
        std::vector<std::string> empty_entries;
        const PrkFileAccessStatus status =
            disk_c.list_directory(disk_c.host_state, rel_temp.string().c_str(), &opts, &collect_entry, &empty_entries);
        std::filesystem::remove_all(rel_temp, ec);
        PRK_EXPECT(status == PRK_FILE_ACCESS_OK);
        PRK_EXPECT(empty_entries.empty());
    }
}

void test_lua_and_js_directory_glob_over_fake_host(PrkTestContext* context, void*) {
    LuaScriptRunSetup setup;
    setup.files = {
        {"root.txt", "r"},
        {"src/a.tsx", "a"},
        {"src/b.ts", "b"},
        {"src/sub/c.tsx", "c"},
        {"secret/hidden.txt", "no"},
    };

    const auto lua_run = load_and_run_lua_script(
        R"(
        prk.add_test("lua_dir_glob", function()
            prk.expect_deep_equal(prk.list_files("."), {"root.txt"})
            prk.expect_deep_equal(prk.list_files(".", {include_directories = true}), {"root.txt", "src"})
            prk.expect_deep_equal(prk.list_files("src", {recursive = true, pattern = "*.tsx"}),
                                  {"src/a.tsx", "src/sub/c.tsx"})
            prk.expect_deep_equal(prk.glob("src/**/*.tsx"), {"src/a.tsx", "src/sub/c.tsx"})
            prk.expect_deep_equal(prk.glob("missing/**/*.tsx"), {})
            prk.expect_error(function() prk.list_files("../escape") end, "access denied")
            prk.expect_error(function() prk.glob("../escape/*") end, "access denied")
            prk.expect_error(function() prk.list_files(".", {bogus = true}) end, "unknown option")
        end)
        )",
        setup);
    PRK_EXPECT(lua_run->load_status == PRK_STATUS_OK);
    PRK_EXPECT(lua_run->results.size() == 1);
    PRK_EXPECT(lua_run->results[0].outcome == PRK_OUTCOME_PASSED);

    // JavaScript twin over the same fake host
    auto js_state = std::make_unique<FakeScriptHostState>();
    js_state->files = setup.files;
    const PrkScriptHost host = fixture_detail::make_fake_host(*js_state);
    RegistryPointer registry(prk_create_registry(), &prk_destroy_registry);
    std::unique_ptr<PrkJsScript, decltype(&prk_destroy_js_script)> js_script(
        prk_create_js_script(nullptr, &host, nullptr), &prk_destroy_js_script);
    const std::string_view js_source = R"(
        prk.addTest("js_dir_glob", () => {
            prk.expectDeepEqual(prk.listFiles("."), ["root.txt"]);
            prk.expectDeepEqual(prk.listFiles(".", {includeDirectories: true}), ["root.txt", "src"]);
            prk.expectDeepEqual(prk.listFiles("src", {recursive: true, pattern: "*.tsx"}),
                                ["src/a.tsx", "src/sub/c.tsx"]);
            prk.expectDeepEqual(prk.glob("src/**/*.tsx"), ["src/a.tsx", "src/sub/c.tsx"]);
            prk.expectDeepEqual(prk.glob("missing/**/*.tsx"), []);
            prk.expectError(() => prk.listFiles("../escape"), "access denied");
            prk.expectError(() => prk.glob("../escape/*"), "access denied");
            prk.expectError(() => prk.listFiles(".", {bogus: true}), "unknown option");
        });
    )";
    std::array<char, PRK_SCRIPT_ERROR_CAPACITY> error{};
    const PrkStatus load = prk_load_js_test_script(js_script.get(), registry.get(), "sample.js", js_source.data(),
                                                   js_source.size(), error.data(), error.size());
    PRK_EXPECT(load == PRK_STATUS_OK);
    std::vector<RecordedTestResult> js_results;
    const PrkReporter reporter{nullptr, &fixture_detail::record_test_finished, nullptr, &js_results};
    (void)prk_run_test_cases(registry.get(), nullptr, &reporter, nullptr);
    PRK_EXPECT(js_results.size() == 1);
    PRK_EXPECT(js_results[0].outcome == PRK_OUTCOME_PASSED);
}

void test_missing_host_rejected(PrkTestContext* context, void*) {
    LuaScriptRunSetup no_host;
    no_host.grants_host = false;
    const auto run = load_and_run_lua_script(
        R"(
        prk.add_test("no_host", function()
            prk.expect_error(function() prk.list_files(".") end, "file access is not available")
            prk.expect_error(function() prk.glob("*.txt") end, "file access is not available")
        end)
        )",
        no_host);
    PRK_EXPECT(run->load_status == PRK_STATUS_OK);
    PRK_EXPECT(run->results.size() == 1);
    PRK_EXPECT(run->results[0].outcome == PRK_OUTCOME_PASSED);
}

}  // namespace

PrkStatus register_glob_and_files_tests(PrkRegistry& registry) {
    const PrkTestCase cases[] = {
        {"glob.matches_wildcards", &test_glob_matches_wildcards, nullptr},
        {"glob.splits_pattern_prefix", &test_split_glob_pattern, nullptr},
        {"glob.matches_directory_entries_and_normalizes_prefix", &test_directory_entry_matching_and_prefix_normalization,
         nullptr},
        {"glob.enforces_script_host_policy_and_empty_dir", &test_script_host_directory_policy_and_disk_empty_dir,
         nullptr},
        {"glob.runs_lua_and_js_directory_api", &test_lua_and_js_directory_glob_over_fake_host, nullptr},
        {"glob.rejects_missing_host", &test_missing_host_rejected, nullptr},
    };
    return register_test_cases(registry, cases);
}

}  // namespace prk::selftest
