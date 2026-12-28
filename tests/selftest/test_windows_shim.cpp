/**
 * @file test_windows_shim.cpp
 * @brief Tests for Windows command shims (#151): the pure classification, PATHEXT candidate, and batch
 *        command-line helpers on every host, plus real Windows spawns of .cmd, .bat, and .ps1 shims through
 *        explicit paths and through PATH.
 */
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include "process/prk_process_internal.h"
#include "proofrunkit/prk_process.h"
#include "selftest_support.hpp"

namespace prk::selftest {

namespace {

std::vector<std::string> list_candidates(const char* program, const char* pathext) {
    char** names = nullptr;
    size_t count = 0;
    std::vector<std::string> result;
    if (prk_build_windows_program_candidates(program, pathext, &names, &count) != PRK_STATUS_OK) {
        return {"(error)"};
    }
    for (size_t index = 0; index < count; ++index) {
        result.emplace_back(names[index]);
    }
    prk_free_windows_program_candidates(names, count);
    return result;
}

std::string format_batch_line(const char* processor, const char* script, const std::vector<const char*>& arguments) {
    char* text = nullptr;
    const PrkStatus status =
        prk_format_windows_batch_command_line(processor, script, arguments.data(), arguments.size(), &text);
    if (status != PRK_STATUS_OK) {
        return status == PRK_STATUS_INVALID_ARGUMENT ? "(invalid)" : "(error)";
    }
    std::string result(text);
    free(text);
    return result;
}

void test_classifies_windows_programs(PrkTestContext* context, void*) {
    PRK_EXPECT(prk_classify_windows_program("npm.cmd") == PRK_WINDOWS_SHIM_BATCH);
    PRK_EXPECT(prk_classify_windows_program("C:\\Tools\\Build.BAT") == PRK_WINDOWS_SHIM_BATCH);
    PRK_EXPECT(prk_classify_windows_program("folder.cmd/npm.Ps1") == PRK_WINDOWS_SHIM_POWERSHELL);
    PRK_EXPECT(prk_classify_windows_program("tool.EXE") == PRK_WINDOWS_SHIM_DIRECT);
    PRK_EXPECT(prk_classify_windows_program("tool") == PRK_WINDOWS_SHIM_DIRECT);
    PRK_EXPECT(prk_classify_windows_program("cmd.exe") == PRK_WINDOWS_SHIM_DIRECT);
    PRK_EXPECT(prk_classify_windows_program(nullptr) == PRK_WINDOWS_SHIM_DIRECT);
    PRK_EXPECT(prk_windows_program_has_extension("npm.cmd") == 1);
    PRK_EXPECT(prk_windows_program_has_extension("npm") == 0);
    PRK_EXPECT(prk_windows_program_has_extension("v1.2/npm") == 0);
    PRK_EXPECT(prk_windows_program_is_path("npm") == 0);
    PRK_EXPECT(prk_windows_program_is_path(".\\npm") == 1);
    PRK_EXPECT(prk_windows_program_is_path("tools/npm") == 1);
    PRK_EXPECT(prk_windows_program_is_path("C:npm") == 1);
}

void test_lists_pathext_candidates(PrkTestContext* context, void*) {
    const std::vector<std::string> defaults = list_candidates("npm", nullptr);
    PRK_EXPECT(defaults.size() == 12);
    PRK_EXPECT(defaults.front() == "npm.COM");
    PRK_EXPECT(defaults[1] == "npm.EXE");
    PRK_EXPECT(defaults[2] == "npm.BAT");
    PRK_EXPECT(defaults[3] == "npm.CMD");
    PRK_EXPECT(defaults.back() == "npm.ps1");
    const std::vector<std::string> custom = list_candidates("tool", ".EXE;.PS1;CMD");
    PRK_EXPECT((custom == std::vector<std::string>{"tool.EXE", "tool.PS1", "tool.CMD"}));
    const std::vector<std::string> exact = list_candidates("tool.cmd", ".EXE");
    PRK_EXPECT((exact == std::vector<std::string>{"tool.cmd"}));
    const std::vector<std::string> empty_pathext = list_candidates("tool", "");
    PRK_EXPECT(empty_pathext.front() == "tool.COM" && empty_pathext.back() == "tool.ps1");
    char** names = nullptr;
    size_t count = 0;
    PRK_EXPECT(prk_build_windows_program_candidates("", nullptr, &names, &count) == PRK_STATUS_INVALID_ARGUMENT);
    PRK_EXPECT(prk_build_windows_program_candidates(nullptr, nullptr, &names, &count) == PRK_STATUS_INVALID_ARGUMENT);
    prk_free_windows_program_candidates(nullptr, 0);
}

void test_quotes_batch_command_lines(PrkTestContext* context, void*) {
    PRK_EXPECT(format_batch_line("C:\\Windows\\System32\\cmd.exe", "C:\\shims\\a b.cmd", {"x y", "p&q"}) ==
               "\"C:\\Windows\\System32\\cmd.exe\" /d /s /v:off /c \"\"C:\\shims\\a b.cmd\" \"x y\" \"p&q\"\"");
    PRK_EXPECT(format_batch_line("cmd.exe", "t.bat", {}) == "\"cmd.exe\" /d /s /v:off /c \"\"t.bat\"\"");
    PRK_EXPECT(format_batch_line("cmd.exe", "t.bat", {"trail\\\\", ""}) ==
               "\"cmd.exe\" /d /s /v:off /c \"\"t.bat\" \"trail\\\\\\\\\" \"\"\"");
    PRK_EXPECT(format_batch_line("cmd.exe", "t.bat", {"a\"b"}) == "(invalid)");
    PRK_EXPECT(format_batch_line("cmd.exe", "t.bat", {"line\nbreak"}) == "(invalid)");
    PRK_EXPECT(format_batch_line("cmd.exe", "bad\"path.bat", {}) == "(invalid)");
    PRK_EXPECT(prk_windows_batch_text_is_safe("plain & safe") == 1);
    PRK_EXPECT(prk_windows_batch_text_is_safe(nullptr) == 0);
}

#if defined(_WIN32)

/** @brief Creates a folder for shim fixtures under the temporary folder; returns "" on failure. */
std::string create_shim_folder(const std::string& name) {
    char temporary[MAX_PATH];
    if (GetTempPathA(MAX_PATH, temporary) == 0) {
        return "";
    }
    const std::string folder = std::string(temporary) + "prk151 " + name;
    (void)CreateDirectoryA(folder.c_str(), nullptr);
    return GetFileAttributesA(folder.c_str()) != INVALID_FILE_ATTRIBUTES ? folder : std::string();
}

bool write_text_file(const std::string& path, const std::string& text) {
    HANDLE file = CreateFileA(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }
    DWORD written = 0;
    const bool ok = WriteFile(file, text.data(), (DWORD)text.size(), &written, nullptr) != 0 && written == text.size();
    (void)CloseHandle(file);
    return ok;
}

const char* const kBatchScript = "@echo off\r\necho arg1=%1\r\necho arg2=%2\r\necho arg3=%3\r\nexit /b 7\r\n";
const char* const kPowerShellScript =
    "$index = 0\r\nforeach ($argument in $args) {\r\n    $index++\r\n    Write-Output (\"arg\" + $index + \"=[\" + "
    "$argument + \"]\")\r\n}\r\nWrite-Output (\"argc=\" + $index)\r\nexit 7\r\n";

struct SpawnOutcome {
    PrkProcessOutcome outcome;
    int exit_code;
    std::string output;
    std::string error;
};

SpawnOutcome spawn_program(const char* program, const std::vector<const char*>& arguments,
                           const std::vector<const char*>& environment) {
    PrkProcessRequest request{};
    request.executable = program;
    request.arguments = arguments.data();
    request.argument_count = arguments.size();
    request.environment = environment.data();
    request.environment_count = environment.size();
    request.is_environment_inherited = 1;
    request.timeout_ms = 60000;
    PrkProcessResult result{};
    SpawnOutcome outcome{PRK_PROCESS_FAILED_TO_START, -1, "", ""};
    if (prk_spawn_system_process(nullptr, &request, &result) == PRK_STATUS_OK) {
        outcome = {result.outcome, result.exit_code, result.standard_output, result.error_message};
        prk_release_process_result(&result);
    }
    return outcome;
}

bool has_expected_arguments(const SpawnOutcome& outcome, bool powershell) {
    const std::string first = powershell ? "arg1=[a b]" : "arg1=\"a b\"";
    const std::string second = powershell ? "arg2=[x&y]" : "arg2=\"x&y\"";
    const std::string third = powershell ? "arg3=[trail\\]" : "arg3=\"trail\\";
    return outcome.outcome == PRK_PROCESS_EXITED && outcome.exit_code == 7 &&
           outcome.output.find(first) != std::string::npos && outcome.output.find(second) != std::string::npos &&
           outcome.output.find(third) != std::string::npos;
}

void test_runs_windows_shims(PrkTestContext* context, void*) {
    const std::string folder = create_shim_folder("spawn");
    PRK_EXPECT(!folder.empty());
    PRK_EXPECT(write_text_file(folder + "\\prk151 cmd tool.cmd", kBatchScript));
    PRK_EXPECT(write_text_file(folder + "\\prk151_bat_tool.bat", kBatchScript));
    PRK_EXPECT(write_text_file(folder + "\\prk151_ps_tool.ps1", kPowerShellScript));
    const std::vector<const char*> arguments = {"a b", "x&y", "trail\\"};
    const std::string spaced_cmd = folder + "\\prk151 cmd tool.cmd";
    const std::string bat = folder + "\\prk151_bat_tool.bat";
    const std::string ps = folder + "\\prk151_ps_tool.ps1";
    PRK_EXPECT(has_expected_arguments(spawn_program(spaced_cmd.c_str(), arguments, {}), false));
    PRK_EXPECT(has_expected_arguments(spawn_program(bat.c_str(), arguments, {}), false));
    PRK_EXPECT(has_expected_arguments(spawn_program(ps.c_str(), arguments, {}), true));

    const std::string path_setting = "PATH=" + folder;
    const std::vector<const char*> environment = {path_setting.c_str()};
    PRK_EXPECT(has_expected_arguments(spawn_program("prk151 cmd tool", arguments, environment), false));
    PRK_EXPECT(has_expected_arguments(spawn_program("prk151_bat_tool", arguments, environment), false));
    PRK_EXPECT(has_expected_arguments(spawn_program("prk151_ps_tool", arguments, environment), true));
    PRK_EXPECT(has_expected_arguments(spawn_program("prk151_bat_tool.bat", arguments, environment), false));

    const SpawnOutcome missing = spawn_program("prk151_no_such_shim", arguments, environment);
    PRK_EXPECT(missing.outcome == PRK_PROCESS_FAILED_TO_START);
    PRK_EXPECT(missing.error == "executable not found: prk151_no_such_shim");
    const std::string missing_script = folder + "\\prk151_missing.ps1";
    const SpawnOutcome missing_path = spawn_program(missing_script.c_str(), arguments, {});
    PRK_EXPECT(missing_path.outcome == PRK_PROCESS_FAILED_TO_START);
    PRK_EXPECT(missing_path.error == "executable not found: " + missing_script);

    const SpawnOutcome unsafe = spawn_program(bat.c_str(), {"a\"b"}, {});
    PRK_EXPECT(unsafe.outcome == PRK_PROCESS_FAILED_TO_START);
    PRK_EXPECT(unsafe.error.find("double quote") != std::string::npos);

    for (const std::string& file : {spaced_cmd, bat, ps}) {
        (void)DeleteFileA(file.c_str());
    }
    (void)RemoveDirectoryA(folder.c_str());
}

#endif

}  // namespace

PrkStatus register_windows_shim_tests(PrkRegistry& registry) {
    const PrkTestCase common_cases[] = {
        {"process.classifies_windows_programs", &test_classifies_windows_programs, nullptr},
        {"process.lists_pathext_candidates", &test_lists_pathext_candidates, nullptr},
        {"process.quotes_batch_command_lines", &test_quotes_batch_command_lines, nullptr},
    };
    const PrkStatus status = register_test_cases(registry, common_cases);
    if (status != PRK_STATUS_OK) {
        return status;
    }
#if defined(_WIN32)
    const PrkTestCase windows_cases[] = {
        {"process.runs_windows_shims", &test_runs_windows_shims, nullptr},
    };
    return register_test_cases(registry, windows_cases);
#else
    return PRK_STATUS_OK;
#endif
}

}  // namespace prk::selftest
