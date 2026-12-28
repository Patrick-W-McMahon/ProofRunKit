# Self-hosted testing: coverage map

Status: script coverage continues to expand ([#55](https://github.com/Patrick-W-McMahon/ProofRunKit/issues/55),
[#84](https://github.com/Patrick-W-McMahon/ProofRunKit/issues/84),
[#96](https://github.com/Patrick-W-McMahon/ProofRunKit/issues/96)). ProofRunKit tests itself with its own Lua and
JavaScript test scripts, listed in [`prk.tests.json`](../prk.tests.json) and run by `prk test`
([test-config.md](test-config.md)). The C++ self-test `proofrunkit_selftest` remains in place and runs through `prk test`.

## Running everything through prk

```powershell
prk test --build-dir build\windows-msvc-x64-debug   # from the repository root: the whole suite, one summary
prk test                                           # no build: tests the installed prk, skips build-only entries
```

To run the full suite with an installed Windows x64 executable while using build-only helpers from a build tree,
override both the tool folder and runner. `--build-dir` alone normally selects that build's executable:

```powershell
& 'C:\Program Files\ProofRunKit\proofrunkit.exe' test --build-dir build\codex-selfhost-x64 `
  --var 'tool_dir=C:/Program Files/ProofRunKit' `
  --var 'prk_under_test=C:/Program Files/ProofRunKit/proofrunkit.exe'
```

Replace the build directory and installation path if yours differ. The installed executable must support the
schema and APIs used by the checked-in tests; the build tree supplies the native self-test and other helpers.

CTest runs the same thing once (`prk_test_suite`). Since #96, `proofrunkit_selftest` has no CTest entry of its own;
it runs once, as the `cpp.selftest` entry of `prk.tests.json`.

## Internal-only cases: approach (#84)

Some cases test pure C/C++ internals: NULL-argument checks on the C ABI, injected clocks, fake process runners for
MSVC discovery and compiler diagnostics, quoting and environment merging, SHA-256 and JSON helpers, and `prk -update`
over fake HTTP. Scripts cannot reach them. There were two options:

- **(a)** A hidden test-only builtin in the shipped `prk`, behind a debug flag.
- **(b)** A small C++ unit binary that `prk test` runs as a `command` entry with `"report": "json"`.

**Chosen: (b).** The `cpp.selftest` entry of `prk.tests.json` runs `proofrunkit_selftest --json-file ...`, so every
internal case appears one by one in prk's combined summary, and `prk test` is the single entry point.
- Option (a) would ship test-only code and fake services in the release binary. That goes against the stable,
  minimal binary (#22, antivirus reputation), adds attack surface, and makes a debug flag part of the public
  interface.
- With (b), the C++ binary holds only the internal cases (#96).

## What is left

1. The 41 **Partly** cases stay in `proofrunkit_selftest` until scripts check their C++-only part too. Most of the
   remainder needs fakes (timeouts, failed starts, custom memory/instruction limits).
2. The 64 **Internal only** cases remain in `proofrunkit_selftest`; they need the C ABI or injected services.
3. A new public function gets a prk script in `prk.tests.json` when scripts or the command line can reach it, and a
   C++ case only for the internals (CODE_STANDARDS.md).

## Summary

| Status | Cases | Where it runs now |
| --- | ---: | --- |
| Self-hosted | 89 | A prk script, or a `prk.tests.json` entry, checks the same behaviour. The C++ case was removed from `proofrunkit_selftest` (#96); the row below records what replaced it. |
| Partly | 41 | Still a C++ case in `proofrunkit_selftest`. The observable behaviour is also checked through prk; part of the case (limits, fakes, exact internals) is C++ only. |
| Internal only | 64 | Still a C++ case in `proofrunkit_selftest`: pure internals, NULL checks, fakes, or injected services. |
| **In `proofrunkit_selftest` now** | **105** | Partly + Internal only: every case in `proofrunkit_selftest --list`, run by `prk test` as `cpp.selftest`. |
| **Mapped in total** | **194** | Every case the C++ self-test had before #96, plus the cases added since (such as `junit.*`, #130). |

## Case by case

Rows marked **Self-hosted** are former C++ cases, removed in #96; the reason column names the script that checks
the behaviour now.

| C++ self-test case | Status | Self-hosted equivalent or reason |
| --- | --- | --- |
| `core.registry.new_registry_is_empty` | Internal only | C API of the registry (NULL arguments, capacity growth); scripts only see a working registry. |
| `core.registry.registers_in_order_and_copies_names` | Partly | `self.registration` checks from Lua and JavaScript that tests run in registration order and that a computed name is reported as registered. Index lookups and changing the caller's buffer stay native. |
| `core.registry.rejects_duplicate_names` | Self-hosted | tests/js/self/cli_test.js.in `runner.script_problems_exit_4_or_2`; `self.registration` (caught duplicates in Lua and JavaScript) |
| `core.registry.rejects_invalid_arguments` | Partly | `self.registration` checks from Lua and JavaScript that an empty or missing name and a missing or non-function body are rejected, never run, and do not reserve the name. NULL registry and test-case pointers stay native. |
| `core.registry.grows_past_initial_capacity` | Partly | `self.registry_runner` registers 100 cases and verifies list and execution order. The native test still calls the C API directly. |
| `core.registry.destroy_accepts_null` | Internal only | C API of the registry (NULL arguments, capacity growth); scripts only see a working registry. |
| `core.runner.runs_in_order_and_counts_outcomes` | Self-hosted | tests/js/self/cli_test.js.in `runner.runs_in_order_and_counts_outcomes`; tests/lua/self/reports_test.lua |
| `core.runner.filter_selects_matching_names` | Self-hosted | tests/js/self/cli_test.js.in `runner.filter_selects_matching_names`; tests/lua/self/tags_test.lua |
| `core.runner.uses_injected_clock_for_elapsed_ticks` | Internal only | Injected clock, user state, NULL checks, and the fixed message buffer of the C runner. |
| `core.runner.first_failure_message_is_kept` | Self-hosted | tests/js/self/cli_test.js.in `runner.keeps_the_first_failure_message` |
| `core.runner.long_messages_are_truncated` | Partly | `self.registry_runner` verifies the 511-byte ASCII limit, UTF-8 boundaries in JSON, JUnit and load errors, and that the next case runs. The native test still verifies the buffer through a reporter callback. |
| `core.runner.passes_user_state_and_runs_silently` | Internal only | Injected clock, user state, NULL checks, and the fixed message buffer of the C runner. |
| `core.runner.rejects_null_registry` | Internal only | Injected clock, user state, NULL checks, and the fixed message buffer of the C runner. |
| `core.runner.name_selection_rules` | Self-hosted | tests/js/self/cli_test.js.in `runner.filter_selects_matching_names`; tests/lua/self/tags_test.lua |
| `core.reporting.summary_adds_outcomes_without_mutating_input` | Partly | tests/js/self/cli_test.js.in (summary totals); immutability is a C API property. |
| `core.reporting.outcome_and_status_names` | Partly | Outcome names are checked in every JSON report test; status names are C API only. |
| `core.reporting.assertion_count_only_when_reported` | Partly | `js.native_group` checks all three formats with real groups; replacing and clearing a count between tests stays native. |
| `cli.reporting.console_lines` | Self-hosted | tests/js/self/reporting_cli_test.js.in `reporting.console_lines` |
| `cli.reporting.json_escaping` | Self-hosted | tests/js/self/cli_test.js.in `runner.json_escapes_round_trip`; tests/lua/self/reports_test.lua `messages_are_escaped` |
| `cli.reporting.json_report_document` | Self-hosted | tests/lua/self/reports_test.lua `json.*`; tests/js/self/cli_test.js.in (JSON.parse of the whole document) |
| `cli.reporting.console_reporter_writes_through_core` | Self-hosted | tests/js/self/reporting_cli_test.js.in `reporting.console_lines` |
| `cli.reporting.json_reporter_writes_one_document` | Self-hosted | tests/lua/self/reports_test.lua `json.*`; tests/js/self/cli_test.js.in (JSON.parse of the whole document) |
| `cli.parse.defaults_with_no_arguments` | Self-hosted | tests/js/self/cli_test.js.in `cli.no_arguments_runs_the_builtin_checks` |
| `cli.parse.parses_flags_values_and_scripts` | Self-hosted | tests/js/self/reporting_cli_test.js.in `reporting.flag_form_options`; tests/js/self/cli_test.js.in |
| `cli.parse.reports_usage_errors` | Self-hosted | tests/js/self/cli_test.js.in `cli.usage_errors_exit_2_with_usage_text` |
| `cli.parse.usage_text_names_program_and_options` | Self-hosted | tests/js/self/cli_test.js.in `cli.help_texts` |
| `cli.parse.run_subcommand` | Self-hosted | Every `run` entry of prk.tests.json; tests/js/self/cli_test.js.in |
| `cli.parse.list_version_and_help_subcommands` | Self-hosted | tests/js/self/cli_test.js.in `cli.help_texts`, `cli.version_line_in_every_spelling`, `runner.print_stays_off_json_and_list_output` |
| `cli.parse.reports_subcommand_usage_errors` | Self-hosted | tests/js/self/cli_test.js.in `cli.usage_errors_exit_2_with_usage_text` |
| `cli.parse.flag_form_accepts_json_and_reporter` | Self-hosted | tests/js/self/reporting_cli_test.js.in `reporting.flag_form_options`, `reporting.junit_on_stdout` |
| `cli.parse.tags_and_timeout` | Self-hosted | prk.tests.json `self.tags`, `lua.timeout_option`, `js.timeout_option`; tests/js/self/reporting_cli_test.js.in `reporting.flag_form_options` |
| `cli.parse.report_options` | Self-hosted | tests/lua/self/reports_test.lua (setup steps write --json-file / --junit-file); tests/js/self/reporting_cli_test.js.in |
| `cli.help.command_help_text` | Self-hosted | tests/js/self/cli_test.js.in `cli.help_texts` |
| `cli.name.command_name_is_always_prk` | Self-hosted | tests/js/self/cli_test.js.in `cli.messages_always_name_the_prk_command`; prk.tests.json smoke.prk_cmd_shim_*; Windows CTest prk_cmd_shim |
| `cli.app.exit_codes` | Self-hosted | tests/js/self/cli_test.js.in (exit codes 0, 1, 2, 4, 5, 6; JSON on stdout, errors on stderr) |
| `cli.app.help_version_and_list` | Self-hosted | tests/js/self/cli_test.js.in `cli.help_texts`, `cli.version_line_in_every_spelling`, `runner.print_stays_off_json_and_list_output` |
| `cli.app.writes_errors_and_json` | Self-hosted | tests/js/self/cli_test.js.in (exit codes 0, 1, 2, 4, 5, 6; JSON on stdout, errors on stderr) |
| `cli.app.runs_subcommands` | Self-hosted | tests/js/self/cli_test.js.in (exit codes 0, 1, 2, 4, 5, 6; JSON on stdout, errors on stderr) |
| `cli.app.prints_command_help_and_errors` | Self-hosted | tests/js/self/cli_test.js.in `cli.help_texts` |
| `hotpath.cycle_counter.reads_are_nonzero` | Internal only | Calls the Assembly hot path and its C fallback directly; scripts only see elapsed times (timing_and_files_test.lua `timing.*` covers the clock). |
| `hotpath.cycle_counter.reads_are_monotonic` | Internal only | Calls the Assembly hot path and its C fallback directly; scripts only see elapsed times (timing_and_files_test.lua `timing.*` covers the clock). |
| `hotpath.cycle_counter.assembly_and_fallback_advance_together` | Internal only | Calls the Assembly hot path and its C fallback directly; scripts only see elapsed times (timing_and_files_test.lua `timing.*` covers the clock). |
| `hotpath.cycle_counter.implementation_name_matches_selection` | Self-hosted | tests/js/self/cli_test.js.in `cli.version_line_in_every_spelling` (implementation name in the version line) |
| `hotpath.cycle_counter.assembly_is_in_use` | Internal only | Calls the Assembly hot path and its C fallback directly; scripts only see elapsed times (timing_and_files_test.lua `timing.*` covers the clock). |
| `lua.engine.registers_and_runs_tests` | Self-hosted | Every Lua script in tests/lua |
| `lua.engine.lua_errors_fail_with_traceback` | Partly | `self.lua_error_contract` checks error and assertion locations, traceback, and table errors through the JSON report; the native fallback checks the engine C API. |
| `lua.engine.reports_syntax_and_load_errors` | Self-hosted | prk.tests.json `lua.sample_syntax_error`, `lua.sample_missing_file` |
| `lua.sandbox.rejects_precompiled_bytecode` | Self-hosted | tests/lua/self/sandbox_test.lua `loads_text_but_not_bytecode` |
| `lua.sandbox.hides_ambient_access` | Self-hosted | tests/lua/self/sandbox_test.lua `hides_ambient_access`; tests/lua/prk_lua_api_test.lua |
| `lua.sandbox.enforces_instruction_limit` | Partly | `self.budget_recovery` covers a custom budget, protected calls and a passing next test; `lua.lower_instruction_limit_coroutine` and `lua.lower_instruction_limit_during_load` cover coroutine paths. The native fallback still checks the C API. |
| `lua.sandbox.enforces_memory_limit` | Self-hosted | tests/lua/self/sandbox_test.lua `memory_limit_is_a_catchable_failure`; tests/js/self/cli_test.js.in `runner.lua_memory_limit_fails_only_that_test` |
| `lua.sandbox.print_goes_to_output_callback` | Self-hosted | tests/js/self/cli_test.js.in `runner.print_stays_off_json_and_list_output` |
| `lua.api.add_test_only_while_loading` | Self-hosted | tests/lua/self/sandbox_test.lua `add_test_only_while_loading` |
| `lua.engine.rejects_invalid_arguments` | Internal only | NULL arguments to the C loading API. |
| `lua.engine.reports_versions` | Self-hosted | tests/lua/self/sandbox_test.lua `reports_versions`; tests/lua/prk_lua_api_test.lua |
| `scripts.detects_script_language` | Self-hosted | tests/js/self/cli_test.js.in `runner.script_problems_exit_4_or_2` (.txt is a usage error); prk.tests.json `mixed.lua_and_js_list` |
| `scripts.loads_scripts_into_one_registry` | Self-hosted | prk.tests.json `mixed.lua_and_js_list`; prk.tests.json `self.sandbox` (one Lua and one JS script in one run) |
| `scripts.runs_lua_scripts_from_command_line` | Self-hosted | Every `run` entry of prk.tests.json |
| `scripts.runs_js_scripts_from_command_line` | Self-hosted | Every `run` entry of prk.tests.json |
| `scripts.json_and_list_keep_print_off_output` | Self-hosted | tests/js/self/cli_test.js.in `runner.print_stays_off_json_and_list_output` |
| `scripts.reports_script_problems_with_exit_codes` | Self-hosted | tests/js/self/cli_test.js.in `runner.script_problems_exit_4_or_2`; prk.tests.json `lua.sample_syntax_error`, `lua.sample_missing_file` |
| `scripts.reads_script_files_from_disk` | Self-hosted | Every `run` entry of prk.tests.json |
| `scripts.tags_and_timeout_from_command_line` | Self-hosted | tests/lua/self/tags_test.lua; prk.tests.json `lua.timeout_option`, `js.timeout_option` |
| `scripts.host.data_path_policy` | Partly | tests/lua/self/timing_and_files_test.lua `files.refuses_paths_outside_the_working_directory`; exception containment is internal. |
| `scripts.host.applies_policy_and_contains_exceptions` | Partly | tests/lua/self/timing_and_files_test.lua `files.refuses_paths_outside_the_working_directory`; exception containment is internal. |
| `scripts.host.disk_services` | Self-hosted | tests/lua/self/timing_and_files_test.lua `files.*` |
| `lua.api.assertions_pass_on_good_values` | Self-hosted | tests/lua/self/assertions_test.lua |
| `lua.api.assertions_report_clear_failures` | Self-hosted | tests/lua/self/assertions_test.lua |
| `lua.api.failures_are_catchable_error_objects` | Self-hosted | tests/lua/self/assertions_test.lua |
| `lua.api.suites_name_tests_and_order_hooks` | Self-hosted | tests/lua/self/suites_and_hooks_test.lua |
| `lua.api.hook_failures_fail_the_right_tests` | Self-hosted | tests/lua/self/suites_and_hooks_test.lua |
| `lua.api.tags_and_name_filter_select_tests` | Self-hosted | tests/lua/self/tags_test.lua |
| `lua.api.skip_option_and_registration_errors` | Self-hosted | tests/lua/self/tags_test.lua |
| `lua.api.timeouts_stop_slow_tests` | Self-hosted | prk.tests.json `lua.timeout_option`, `lua.sample_infinite_loop` |
| `lua.api.clock_and_timing` | Self-hosted | tests/lua/self/timing_and_files_test.lua `timing.*` |
| `lua.api.file_checks_use_the_host` | Self-hosted | tests/lua/self/timing_and_files_test.lua `files.*` |
| `lua.api.file_reads_respect_memory_limit` | Partly | `self.budget_recovery` checks an oversized file fails under a 1 MiB limit and the next test passes; `self.hash` also checks the catchable error. The native fallback uses a fake host and a 512 KiB limit. |
| `cli.reporting.xml_escaping` | Self-hosted | tests/lua/self/reports_test.lua `junit.*` |
| `cli.reporting.junit_splits_test_names` | Self-hosted | tests/lua/self/reports_test.lua `junit.*` |
| `cli.reporting.junit_document` | Self-hosted | tests/lua/self/reports_test.lua `junit.*` |
| `cli.reporting.junit_reporter_times_tests_and_fans_out` | Self-hosted | tests/lua/self/reports_test.lua `junit.*` |
| `cli.reporting.command_line_writes_report_files` | Self-hosted | tests/lua/self/reports_test.lua (fixture runs with --json-file / --junit-file) |
| `cli.reporting.report_exit_codes` | Self-hosted | tests/js/self/cli_test.js.in `runner.report_file_errors_win_over_failures`; CTest `prk_reports_and_exit_codes` |
| `js.reports_engine_version` | Self-hosted | tests/js/self/sandbox_test.js `reports_versions`; tests/js/prk_js_api_test.js |
| `js.sandbox_has_no_ambient_access` | Self-hosted | tests/js/self/sandbox_test.js |
| `js.budget_cannot_be_caught` | Partly | `self.budget_recovery` checks that the interrupt is not swallowed, the next test gets a fresh budget, and a load-time loop fails. The native fallback still checks the C API. |
| `js.timeout_and_memory_limits` | Partly | `self.budget_recovery` checks 4 MiB exhaustion, the next test running, and the stack limit; `js.timeout_option` checks CLI timeouts. The native fallback uses an injected clock. |
| `js.assertions_and_locations` | Self-hosted | tests/js/prk_js_api_test.js; prk.tests.json `js.sample_failure` |
| `js.async_tests` | Self-hosted | tests/js/prk_js_api_test.js; prk.tests.json `js.sample_failure` |
| `js.suites_hooks_and_tags` | Self-hosted | tests/js/prk_js_api_test.js; prk.tests.json `js.sample_failure` |
| `js.rejects_bad_registration` | Self-hosted | tests/js/self/cli_test.js.in `runner.script_problems_exit_4_or_2` (duplicate name) |
| `js.reads_only_granted_files` | Self-hosted | tests/js/self/sandbox_test.js `reads_only_granted_files` |
| `process.validates_requests` | Internal only | Pure C functions of the spawn layer. |
| `process.merges_environment` | Internal only | Pure C functions of the spawn layer. |
| `process.quotes_windows_arguments` | Internal only | Pure C functions of the spawn layer. |
| `process.bounds_captured_output` | Internal only | Pure C functions of the spawn layer. |
| `process.spawns_and_captures_output` | Self-hosted | tests/lua/self/process_test.lua, tests/js/process_test.js |
| `process.sets_environment_and_directory` | Self-hosted | tests/lua/self/process_options_test.lua |
| `process.feeds_standard_input` | Self-hosted | tests/lua/self/process_options_test.lua |
| `process.kills_process_on_timeout` | Self-hosted | tests/lua/self/process_options_test.lua |
| `process.reports_missing_executable` | Self-hosted | tests/lua/self/process_test.lua, tests/js/process_test.js |
| `process.limits_captured_output` | Self-hosted | tests/lua/self/process_options_test.lua |
| `process.reads_environment_variable` | Internal only | C helper of the spawn layer. |
| `script_process.caps_timeout_to_the_test` | Internal only | Needs a fake runner to observe the request. |
| `script_process.lua_passes_request` | Self-hosted | tests/lua/self/process_options_test.lua (env, inherit_env, cwd, stdin, timeout, output limit reach the spawn layer) |
| `script_process.lua_failures_are_clear` | Partly | `self.process_reporting` checks the exit-code failure text with its location, an unknown option, a missing program option, and a result that is not from a process; tests/lua/self/process_test.lua checks a missing program. A host without a process runner stays native. |
| `script_process.js_passes_request` | Self-hosted | tests/js/self/process_options_test.js |
| `script_process.js_timeout_is_capped_by_test` | Internal only | Needs a fake runner to observe the request. |
| `script_process.failures_show_tool_output` | Partly | `self.process_reporting` checks from Lua and JavaScript, with the real `prk_spawn_child`, that a failed `expect_exit_code` shows stdout then stderr, leaves out empty streams, cuts each to 2000 characters, and names a timeout. The text as received by a reporter callback stays native. |
| `script_process.scripts_spawn_real_processes` | Self-hosted | tests/lua/self/process_test.lua, tests/js/process_test.js, tests/js/self/cli_test.js.in |
| `c_driver.parses_gcc_diagnostics` | Partly | compile_test (real warnings and errors from the compiler on PATH); other formats are fake-runner only. |
| `c_driver.parses_msvc_diagnostics` | Partly | compile_test (real warnings and errors from the compiler on PATH); other formats are fake-runner only. |
| `c_driver.builds_compiler_arguments` | Internal only | Command lines, parsers, and the MSVC fallback through a fake runner. |
| `c_driver.formats_output_path` | Internal only | Command lines, parsers, and the MSVC fallback through a fake runner. |
| `c_driver.names_families_and_programs` | Internal only | Command lines, parsers, and the MSVC fallback through a fake runner. |
| `c_driver.compiles_through_runner` | Internal only | Command lines, parsers, and the MSVC fallback through a fake runner. |
| `c_driver.auto_falls_back_when_compiler_missing` | Internal only | Command lines, parsers, and the MSVC fallback through a fake runner. |
| `c_driver.rejects_invalid_requests` | Internal only | Command lines, parsers, and the MSVC fallback through a fake runner. |
| `c_driver.lua_compile_binding` | Self-hosted | tests/lua/self/compile_test.lua.in, tests/js/compile_test.js.in |
| `c_driver.js_compile_binding` | Self-hosted | tests/lua/self/compile_test.lua.in, tests/js/compile_test.js.in |
| `c_driver.compiles_real_program` | Self-hosted | tests/lua/self/compile_test.lua.in, tests/js/compile_test.js.in |
| `c_driver.builds_object_and_library_arguments` | Internal only | Command lines, parsers, and the MSVC fallback through a fake runner. |
| `c_driver.builds_link_arguments` | Internal only | Command lines, parsers, and the MSVC fallback through a fake runner. |
| `c_driver.builds_separate_link_flags` | Partly | `self.compile_link_flags` links with `link_flags` and libraries together, also with the linker options in `flags`; on MSVC it checks for one `/link`. The exact command lines for every compiler stay native. |
| `c_driver.names_output_kinds_and_paths` | Internal only | Command lines, parsers, and the MSVC fallback through a fake runner. |
| `c_driver.parses_msvc_discovery_output` | Internal only | Command lines, parsers, and the MSVC fallback through a fake runner. |
| `c_driver.discovers_msvc_through_runner` | Internal only | Command lines, parsers, and the MSVC fallback through a fake runner. |
| `c_driver.msvc_falls_back_to_discovery` | Internal only | Command lines, parsers, and the MSVC fallback through a fake runner. |
| `c_driver.explicit_architecture_ignores_path` | Internal only | Command lines, parsers, and the MSVC fallback through a fake runner. |
| `c_driver.explicit_architecture_reports_failed_discovery` | Internal only | Command lines, parsers, and the MSVC fallback through a fake runner. |
| `c_driver.missing_msvc_is_a_result` | Internal only | Command lines, parsers, and the MSVC fallback through a fake runner. |
| `c_driver.lua_compile_library_options` | Self-hosted | tests/lua/self/compile_test.lua.in, tests/js/compile_test.js.in |
| `c_driver.discovers_real_msvc` | Partly | compile_test on Windows without a Developer Prompt uses discovery; the direct check is C++ only. |
| `c_driver.builds_vcvars_arguments` | Internal only | Command lines, parsers, and the MSVC fallback through a fake runner. |
| `c_driver.decodes_utf16le_output` | Internal only | Command lines, parsers, and the MSVC fallback through a fake runner. |
| `asm_driver.builds_assembler_arguments` | Internal only | Command lines, parsers, and the MSVC fallback through a fake runner. |
| `asm_driver.chooses_family_by_extension` | Internal only | Command lines, parsers, and the MSVC fallback through a fake runner. |
| `asm_driver.parses_assembler_diagnostics` | Partly | tests/lua/self/assemble_test.lua.in, tests/js/assemble_test.js.in (real GAS / MASM / NASM output) |
| `asm_driver.assembles_through_runner` | Internal only | Command lines, parsers, and the MSVC fallback through a fake runner. |
| `asm_driver.masm_falls_back_to_discovery` | Internal only | Command lines, parsers, and the MSVC fallback through a fake runner. |
| `asm_driver.masm_tries_path_without_an_architecture` | Internal only | Command lines, parsers, and the MSVC fallback through a fake runner. |
| `asm_driver.explicit_architecture_ignores_path` | Internal only | Command lines, parsers, and the MSVC fallback through a fake runner. |
| `asm_driver.lua_and_js_assemble` | Partly | tests/lua/self/assemble_test.lua.in, tests/js/assemble_test.js.in (real GAS / MASM / NASM output) |
| `asm_driver.assembles_links_and_runs` | Partly | `js.assemble_link` assembles, links and runs real MASM fixtures for Windows x64 and x86; the native test still covers its other toolchain path. |
| `update.hashes_sha256_vectors` | Internal only | Pure helpers and the command through fake HTTP; a real run needs the network, which tests never use. |
| `update.reads_json` | Internal only | Pure helpers and the command through fake HTTP; a real run needs the network, which tests never use. |
| `update.compares_release_versions` | Internal only | Pure helpers and the command through fake HTTP; a real run needs the network, which tests never use. |
| `update.reads_release_and_chooses_assets` | Internal only | Pure helpers and the command through fake HTTP; a real run needs the network, which tests never use. |
| `update.parses_sha256_files` | Internal only | Pure helpers and the command through fake HTTP; a real run needs the network, which tests never use. |
| `update.parses_update_and_version` | Self-hosted | tests/js/self/cli_test.js.in `cli.usage_errors_exit_2_with_usage_text`, `cli.help_texts`, `cli.version_line_in_every_spelling`, `cli.update_without_network_exits_6` |
| `update.reports_and_checks` | Internal only | Pure helpers and the command through fake HTTP; a real run needs the network, which tests never use. |
| `update.installs_verified_update` | Internal only | Pure helpers and the command through fake HTTP; a real run needs the network, which tests never use. |
| `update.refuses_unverified_update` | Internal only | Pure helpers and the command through fake HTTP; a real run needs the network, which tests never use. |
| `update.reports_lookup_failures` | Internal only | Pure helpers and the command through fake HTTP; a real run needs the network, which tests never use. |
| `update.version_reports_release` | Partly | tests/js/self/cli_test.js.in `cli.version_line_in_every_spelling` (offline line); the release line needs fake HTTP. |
| `suite.parallel.runs_one_at_a_time_by_default` | Partly | `self.parallel_jobs` checks that marked entries do not overlap without `--jobs`. Threads and exact starts stay native. |
| `suite.parallel.overlaps_up_to_the_job_count` | Partly | `self.parallel_jobs`: a Lua and a JavaScript entry pass only while both run. The upper limit needs fakes. |
| `suite.parallel.reports_in_file_order` | Partly | `self.parallel_jobs` checks names, order, and counts with a failure and a skip. The late first entry and the timeout need fakes. |
| `suite.parallel.unmarked_entry_runs_alone` | Internal only | Needs to see when each process starts and ends. |
| `suite.parallel.resource_group_runs_in_order` | Partly | `self.parallel_jobs`: each entry of a group checks what the ones before it left behind. |
| `suite.parallel.finds_folder_conflicts` | Internal only | Pure rules on paths. |
| `suite.parallel.exception_ends_the_batch` | Internal only | Needs an item that throws. |
| `suite.parallel.parses_settings` | Partly | `self.parallel_jobs` checks a bad `--jobs` value; the other messages stay native. |
| `suite.parses_full_config` | Partly | The main suite and the nested `self.full_config` fixture exercise the schema: explicit runner, build-relative work directory, expected nonzero setup, default and overridden environment, working-directory creation, and one filtered report from two templated scripts. Direct field decoding remains native. |
| `suite.rejects_invalid_configs` | Partly | tests/js/self/reporting_cli_test.js.in `suite.config_and_usage_errors` (unknown key, exit 4); `self.config_contract` also verifies parser diagnostics for malformed JSON, invalid roots and schema versions, missing or empty commands, duplicate or invalid names, unknown keys, out-of-range exits, and wrong field types. Direct C++ parser and name-helper checks remain. |
| `suite.expands_variables` | Partly | Every `${...}` in prk.tests.json and the template fixture; `self.config_contract` checks literal dollar escapes and diagnostics for a malformed expression. |
| `suite.resolves_variables` | Partly | prk.tests.json path lists (bin_dir, selftest_dir, tool_dir) and tests/js/self/reporting_cli_test.js.in (unset → skipped); `self.config_contract` also checks cycles, fallback paths, nested resolution and CLI overrides. |
| `suite.joins_paths` | Internal only | Pure path helper. |
| `suite.parses_test_command` | Self-hosted | tests/js/self/reporting_cli_test.js.in `suite.json_report_and_list`, `suite.config_and_usage_errors`; prk.tests.json `smoke.prk_help_test` |
| `suite.runs_script_entries` | Self-hosted | tests/js/self/reporting_cli_test.js.in `suite.runs_a_config_with_one_combined_summary`; every `run` entry of prk.tests.json |
| `suite.checks_exit_codes_and_output` | Partly | tests/js/self/reporting_cli_test.js.in checks real CLI exit-code mismatches, stdout/stderr assertions, bad regexes, and a failed process start in the suite JSON report. `self.timeout_contract` exercises a real command timeout and verifies that the following command still runs. The native test still checks exact injected timing and simulated timeout handling. |
| `suite.carries_reported_assertion_counts` | Partly | `js.native_group.suite_reports_keep_the_counts` checks real nested runs; malformed numbers stay native. |
| `suite.skips_and_templates` | Self-hosted | tests/js/self/reporting_cli_test.js.in (needs_build skip, template fixture); prk.tests.json template entries |
| `suite.reads_child_reports` | Self-hosted | Every `run` entry with exit 0 is read from its child JSON report. |
| `suite.runs_setup_then_selected_tests` | Self-hosted | tests/js/self/reporting_cli_test.js.in `suite.setup_failure_stops_the_run`, `suite.json_report_and_list` |
| `suite.runs_test_command` | Self-hosted | tests/js/self/reporting_cli_test.js.in `suite.*`; CTest `prk_test_suite` |
| `suite.system_services` | Self-hosted | Every `prk test` run (CTest `prk_test_suite`, the nested runs in tests/js/self/reporting_cli_test.js.in). |
| `junit.reads_both_roots_and_nested_suites` | Partly | prk.tests.json `junit.googletest` (`<testsuites>` root, two suites), `junit.ctest` (`<testsuite>` root), and `junit.catch2` / `junit.pytest` read real-shaped reports. Nested suites and name formatting edge cases stay native. |
| `junit.maps_failure_error_and_skipped` | Partly | `junit.failure_contract` checks failure, error, and skipped outcomes and messages in the nested run's combined JSON report; `status="notrun"` / `result="suppressed"` is covered by `junit.googletest`. Combinations (several failures, failure plus skip) stay native. |
| `junit.decodes_entities_cdata_and_comments` | Partly | The GoogleTest, Catch2, and pytest fixtures use entities, numeric references, CDATA, comments, and the XML declaration; the byte-order mark, DOCTYPE, and non-ASCII references stay native. |
| `junit.normalizes_crlf_and_cr_line_ends` | Internal only | Direct parser check of CRLF, lone CR, and `&#13;`; no prk script checks line-end handling. |
| `junit.rejects_malformed_xml` | Partly | `junit.failure_contract` checks a malformed report (line and reason) and an empty report end to end; the full list of malformed inputs stays native. |
| `junit.converts_seconds_to_milliseconds` | Internal only | Pure helper; real times only show up as entry timings. |
| `junit.requires_report_file_with_junit` | Partly | `junit.config_needs_report_file` and `junit.config_rejects_stray_report_file` check both config errors (exit 4); the other invalid values stay native. |
| `junit.runner_reads_junit_reports` | Partly | `junit.failure_contract` runs missing, malformed, and empty reports, a wrong exit code, and an unset variable through a real `prk test`; stale-report removal failures and duplicate names need fakes. |
| `native_group.both_ends_agree` | Internal only | The fixture side of `prk_group.h` against the parent side. |
| `native_group.largest_group_fits` | Internal only | 128 cases with the longest names, messages, and counts fit into the buffer. |
| `native_group.refuses_every_damaged_receipt` | Internal only | A receipt cut at any byte, with a missing or repeated line, or with inconsistent fields. |
| `native_group.fixture_refuses_bad_requests_before_running` | Internal only | Malformed requests and case lists; no case runs. |
| `native_group.reports_every_end_of_the_call` | Internal only | Fake runner: timeout, crash, failed start, short or wrong responses, and refusals. |
| `native_group.bad_names_start_no_process` | Internal only | Bad, repeated, and too many names, including malformed UTF-8. |
| `native_group.script_group_runs_once_and_keeps_its_result` | Internal only | Fake runner: one process, also after a timeout; counts only with a checked receipt. |
| `native_group.script_group_obeys_the_test_deadline` | Internal only | Fake clock: the time left in the starting test limits the process. |
| `native_group.script_group_does_not_start_without_a_ready_test` | Internal only | Hooks that fail or skip every test. |
