-- Self-tests for prk.list_files and prk.glob on real disk fixtures (#148).
local FIXTURE = "tests/fixtures/directory_glob"

prk.describe("directory_glob_lua", function()
    prk.add_test("lists_direct_files_in_sorted_order", function()
        prk.expect_deep_equal(prk.list_files(FIXTURE), {
            FIXTURE .. "/alpha.txt",
            FIXTURE .. "/zeta.js",
        })
    end)

    prk.add_test("includes_directories_when_requested", function()
        prk.expect_deep_equal(prk.list_files(FIXTURE, {include_directories = true}), {
            FIXTURE .. "/alpha.txt",
            FIXTURE .. "/nested",
            FIXTURE .. "/zeta.js",
        })
    end)

    prk.add_test("lists_recursively_with_basename_and_path_patterns", function()
        prk.expect_deep_equal(prk.list_files(FIXTURE, {recursive = true}), {
            FIXTURE .. "/alpha.txt",
            FIXTURE .. "/nested/beta.txt",
            FIXTURE .. "/nested/deep/delta.txt",
            FIXTURE .. "/nested/deep/gamma.tsx",
            FIXTURE .. "/zeta.js",
        })
        prk.expect_deep_equal(prk.list_files(FIXTURE, {recursive = true, pattern = "*.txt"}), {
            FIXTURE .. "/alpha.txt",
            FIXTURE .. "/nested/beta.txt",
            FIXTURE .. "/nested/deep/delta.txt",
        })
        prk.expect_deep_equal(prk.list_files(FIXTURE, {recursive = true, pattern = "nested/**/*.tsx"}), {
            FIXTURE .. "/nested/deep/gamma.tsx",
        })
    end)

    prk.add_test("glob_matches_and_returns_readable_paths", function()
        local matches = prk.glob(FIXTURE .. "/**/*.tsx")
        prk.expect_deep_equal(matches, {FIXTURE .. "/nested/deep/gamma.tsx"})
        prk.expect_equal(prk.read_text_file(matches[1]), "export const gamma = 1;\n")
        prk.expect_deep_equal(prk.glob(FIXTURE .. "/*.js"), {FIXTURE .. "/zeta.js"})
        prk.expect_deep_equal(prk.glob(FIXTURE .. "/**/*.rs"), {})
        prk.expect_deep_equal(prk.glob("tests/fixtures/does_not_exist/**/*.txt"), {})
    end)

    prk.add_test("rejects_missing_directory_disallowed_paths_and_bad_options", function()
        prk.expect_error(function() prk.list_files("tests/fixtures/does_not_exist") end, "not found")
        prk.expect_error(function() prk.list_files("../ProofRunKit") end, "access denied")
        prk.expect_error(function() prk.list_files("/abs/path") end, "access denied")
        prk.expect_error(function() prk.glob("../ProofRunKit/*") end, "access denied")
        prk.expect_error(function() prk.glob("") end, "access denied")
        prk.expect_error(function() prk.list_files(FIXTURE, {unknown_key = true}) end, "unknown option")
        prk.expect_error(function() prk.list_files(FIXTURE, {pattern = ""}) end, "must not be empty")
    end)
end)
