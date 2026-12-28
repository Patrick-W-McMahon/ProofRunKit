// Self-tests for prk.listFiles and prk.glob on real disk fixtures (#148).
const FIXTURE = "tests/fixtures/directory_glob";

prk.describe("directory_glob_js", () => {
    prk.addTest("lists_direct_files_in_sorted_order", () => {
        prk.expectDeepEqual(prk.listFiles(FIXTURE), [
            FIXTURE + "/alpha.txt",
            FIXTURE + "/zeta.js",
        ]);
    });

    prk.addTest("includes_directories_when_requested", () => {
        prk.expectDeepEqual(prk.listFiles(FIXTURE, {includeDirectories: true}), [
            FIXTURE + "/alpha.txt",
            FIXTURE + "/nested",
            FIXTURE + "/zeta.js",
        ]);
    });

    prk.addTest("lists_recursively_with_basename_and_path_patterns", () => {
        prk.expectDeepEqual(prk.listFiles(FIXTURE, {recursive: true}), [
            FIXTURE + "/alpha.txt",
            FIXTURE + "/nested/beta.txt",
            FIXTURE + "/nested/deep/delta.txt",
            FIXTURE + "/nested/deep/gamma.tsx",
            FIXTURE + "/zeta.js",
        ]);
        prk.expectDeepEqual(prk.listFiles(FIXTURE, {recursive: true, pattern: "*.txt"}), [
            FIXTURE + "/alpha.txt",
            FIXTURE + "/nested/beta.txt",
            FIXTURE + "/nested/deep/delta.txt",
        ]);
        prk.expectDeepEqual(prk.listFiles(FIXTURE, {recursive: true, pattern: "nested/**/*.tsx"}), [
            FIXTURE + "/nested/deep/gamma.tsx",
        ]);
    });

    prk.addTest("glob_matches_and_returns_readable_paths", () => {
        const matches = prk.glob(FIXTURE + "/**/*.tsx");
        prk.expectDeepEqual(matches, [FIXTURE + "/nested/deep/gamma.tsx"]);
        prk.expectEqual(prk.readTextFile(matches[0]), "export const gamma = 1;\n");
        prk.expectDeepEqual(prk.glob(FIXTURE + "/*.js"), [FIXTURE + "/zeta.js"]);
        prk.expectDeepEqual(prk.glob(FIXTURE + "/**/*.rs"), []);
        prk.expectDeepEqual(prk.glob("tests/fixtures/does_not_exist/**/*.txt"), []);
    });

    prk.addTest("rejects_missing_directory_disallowed_paths_and_bad_options", () => {
        prk.expectError(() => prk.listFiles("tests/fixtures/does_not_exist"), "not found");
        prk.expectError(() => prk.listFiles("../ProofRunKit"), "access denied");
        prk.expectError(() => prk.listFiles("/abs/path"), "access denied");
        prk.expectError(() => prk.glob("../ProofRunKit/*"), "access denied");
        prk.expectError(() => prk.glob(""), "access denied");
        prk.expectError(() => prk.listFiles(FIXTURE, {unknownKey: true}), "unknown option");
        prk.expectError(() => prk.listFiles(FIXTURE, {pattern: ""}), "must not be empty");
    });
});
