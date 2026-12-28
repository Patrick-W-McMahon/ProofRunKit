# Project test configuration: `prk.tests.json` and `prk test`

`prk test` runs a whole project's tests from one checked-in file, `prk.tests.json`, and prints one combined
summary and report ([#82](https://github.com/Patrick-W-McMahon/ProofRunKit/issues/82)). Each entry gets its own
working folder, arguments (for example tags), environment, expected exit code, and expected output. Setup steps can
generate fixtures first. Variables such as `${build_dir}` replace build-system substitution, so the same file works
from CTest, from a terminal, and with the installed `prk`.

```powershell
prk test                                       # ./prk.tests.json, everything that needs no build folder
prk test --build-dir build\windows-msvc-x64-debug
prk test --filter self. --junit-file out\tests.xml
prk test --list
```

## Why JSON

- **Declarative.** Discovering the tests never runs project code, and the file can be reviewed like data.
- **Readable by other tools.** IDEs, CI, and scripts can read and edit it without embedding Lua.
- **Same family as the reports.** It matches the JSON report format, and prk already includes a strict JSON reader.
- **No second sandbox.** A Lua configuration would need a second sandbox mode that may describe processes and
  folders.

Test logic stays in Lua and JavaScript test scripts. The configuration only says how to run them.

## Schema (version 1)

```json
{
  "schema_version": 1,
  "description": "free text",
  "variables": {
    "bin_dir": ["${build_dir}/Debug", "${build_dir}"],
    "runner": ["${bin_dir}/proofrunkit${exe}", "${prk}"]
  },
  "defaults": { "env": { "PRK_OFFLINE": "1" }, "timeout_ms": 600000 },
  "runner": "${runner}",
  "work_dir": "${build_dir}/prk-test",
  "setup": [ { "name": "fixture", "run": "tests/fixture.lua", "args": ["--json-file", "${work_dir}/f.json"],
               "expect_exit_code": 1 } ],
  "tests": [
    { "name": "unit", "run": ["tests/a_test.lua", "tests/b_test.js"] },
    { "name": "tagged", "run": "tests/tags_test.lua", "args": ["--tag", "fast"] },
    { "name": "cli", "run": "tests/cli_test.js.in", "template": true, "cwd": "${bin_dir}" },
    { "name": "version", "command": ["${bin_dir}/app${exe}", "--version"], "expect_output": "App \\d+" },
    { "name": "native", "command": "${bin_dir}/unit_tests${exe}", "report": "json",
      "skip_unless": "${bin_dir}/unit_tests${exe}" }
  ]
}
```

| Key | Meaning |
| --- | --- |
| `schema_version` | Required, `1`. |
| `variables` | Name → string, or list of candidate paths (the first that exists wins). Variables may use each other. |
| `defaults.env` | Environment set for every entry, on top of the inherited one. |
| `defaults.timeout_ms` | Per-entry wall-clock limit (default 600000). The process tree is killed when it passes. |
| `runner` | The prk that runs `run` entries (default `${prk}`, the prk running `prk test`). |
| `work_dir` | Folder for templates and child reports (default `${build_dir}/prk-test`, or `.prk-test` in the config folder). |
| `setup` | Entries run first, in order. The first failure stops the run and is reported as `setup/<name>`. |
| `tests` | Test entries, in order. Unknown keys anywhere are errors, so typos are caught. |

### Entry keys

| Key | Meaning |
| --- | --- |
| `name` | Unique; letters, digits, `_`, `-`, `.`. Results are named `<name>/<test>` or `<name>`. |
| `run` | Script or scripts, run as `<runner> run <scripts> <args>`. Exactly one of `run` / `command`. |
| `command` | Program and arguments, started directly (no shell). A bare name is looked up on PATH. On Windows the lookup also tries the `PATHEXT` extensions and `.ps1`, and `.cmd`/`.bat` shims run through `cmd.exe` while `.ps1` shims run through PowerShell (see [Process-spawn layer](process-spawn.md), #151). |
| `args` | Extra arguments after the scripts or command. |
| `cwd` | Working folder (default: the config folder). |
| `env` | Environment for this entry, over `defaults.env`. |
| `expect_exit_code` | Expected exit code (default 0). |
| `expect_output` / `reject_output` | ECMAScript regular expressions searched in stdout + stderr. |
| `expect_stdout` / `reject_stdout` | ECMAScript regular expressions required or forbidden in stdout alone. |
| `expect_stderr` / `reject_stderr` | ECMAScript regular expressions required or forbidden in stderr alone. |
| `timeout_ms` | Overrides `defaults.timeout_ms`. |
| `template` | `true`: expand `${name}` inside the scripts, write them to `${work_dir}/templates/<entry>/` (dropping `.in`), and run those. `$${` stays a literal `${`. |
| `report` | `"json"`: append `--json-file` and list every test of the child's JSON report in the combined results. `"junit"`: read the JUnit XML file named by `report_file` after the command exits and list every test case (see [Reading JUnit XML reports](#reading-junit-xml-reports-from-other-frameworks)). `"none"`: one result for the entry. Default: `"json"` for `run` entries that expect exit 0. |
| `report_file` | Required with `"report": "junit"` and not allowed otherwise: the JUnit XML file the command writes. Relative to the entry's `cwd`; may use variables. |
| `skip_unless` | Path or paths that must exist, otherwise the entry is skipped with a reason. |
| `make_dirs` | Folder or folders created (with parents) before the entry starts, for example for report files. |
| `clean_dirs` | Disposable folders to remove and recreate before running the entry. Each must resolve strictly below the suite's `work_dir`; the work directory itself is rejected. |
| `expect_files` | File assertions applied after the process passes its exit-code and output checks. See below. |
| `parallel` | `true`: this entry may run at the same time as neighbouring `parallel` entries when `--jobs` allows it. Default `false`. Not for `setup`. See [Running entries in parallel](#running-entries-in-parallel). |
| `resources` | Name or names of things that only one entry may use at a time (`"database"`, `"port-8080"`). Needs `parallel`. |
| `shares_cwd` | `true`: the entry writes nothing in its `cwd` that another entry uses. Needs `parallel`. |
| `description` | Free text. |

Relative paths in `run`, `command` (when they contain a separator), `cwd`, and `skip_unless` start at the config
folder. `report_file` starts at the entry's working folder.

## Variables

| Variable | Value |
| --- | --- |
| `${prk}` | Absolute path of the running executable, `proofrunkit.exe` (also when started as `prk` through `prk.cmd`). |
| `${prk_dir}` | Folder of the running prk (for example `C:/Program Files/ProofRunKit`). |
| `${config_dir}` | Folder of `prk.tests.json`. |
| `${build_dir}` | `--build-dir DIR`, made absolute. Unset without it. |
| `${work_dir}` | See `work_dir` above. |
| `${exe}` | `.exe` on Windows, empty elsewhere. |
| `${os}` | `windows`, `linux`, or `macos`. |

Built-in paths use forward slashes on every platform (Windows accepts them), so they can be pasted into Lua and
JavaScript string literals by templates without escaping.

`--var NAME=VALUE` sets or overrides any variable (repeatable). An entry that uses an unset variable is **skipped**
with `needs ${name}`, so `prk test` without `--build-dir` still runs everything that does not need a build.

## Running entries in parallel

By default `prk test` runs one entry at a time. To run independent entries together, mark them and give a job count:

```json
{ "name": "unit.math", "run": "tests/math_test.lua", "parallel": true, "shares_cwd": true },
{ "name": "unit.text", "run": "tests/text_test.js", "parallel": true, "shares_cwd": true },
{ "name": "build.sample", "run": "tests/build_test.lua", "parallel": true,
  "cwd": "${work_dir}/build-sample", "clean_dirs": "${work_dir}/build-sample" },
{ "name": "db.create", "run": "tests/create_test.lua", "parallel": true, "shares_cwd": true, "resources": "db" },
{ "name": "db.query", "run": "tests/query_test.lua", "parallel": true, "shares_cwd": true, "resources": "db" }
```

```powershell
prk test --jobs 4
```

Both are needed: `--jobs` (1 to 64, default 1) changes nothing for unmarked entries, and marks change nothing without
`--jobs`. An older `prk` rejects these keys as unknown.

- **Every entry is its own process**, as always, with its own Lua or JavaScript state and its own report file. The tests
  inside one entry still run one after another; split a script to run parts of it in parallel.
- **An entry without `parallel` runs alone.** It waits for everything before it, and everything after it waits. `setup` steps
  always run one at a time.
- **Entries with a common name in `resources`** run one at a time, in file order. Use this for ordered groups too. A failure
  does not stop the rest of the group.
- **Some conflicts are found for you.** Two entries also run one at a time, in file order, when they have the same `cwd`
  (unless both set `shares_cwd`), or when a `clean_dirs` folder or `report_file` of one is, or contains, a folder or
  report of the other. An entry without `cwd` uses the config folder. Links are not followed.
- **Everything else is your promise.** `prk` cannot see files that a command writes elsewhere, ports, databases, or global
  settings. Give an entry that compiles its own `cwd`, because compilers write object files there, and never set `shares_cwd`
  for it.
- **Reports do not change.** Progress lines, results, counts, and the exit code are the same as with one job, in file order.
  A line appears when its entry and all entries before it are done. Times are still per entry, so their sum can be more than
  the time you waited.
- **Time limits** start when an entry starts, not while it waits. Entries that share a processor take longer, so leave room in
  `timeout_ms`.

## Results and exit codes

- `prk test` prints one progress line per entry (on stderr with `--json` / `--reporter junit`), then the combined
  results through the usual reporters: console, `--json`, `--reporter junit`, `--json-file`, and `--junit-file`.
- Times in the combined report are milliseconds per entry. Tests read from a child report show 0.
- For a script entry expecting exit 0, an ordinary exit 1 with a fresh, valid JSON report containing failed tests
  counts those named test failures once. Independent process, output, file and report errors still add an entry failure.
  External commands and JUnit imports keep their explicit exit-code contracts.
- Exit codes: 0 all passed (skips allowed), 1 a test failed, 2 usage error or no config, 4 invalid config,
  5 a report file could not be written.

## Reading JUnit XML reports from other frameworks

Most C, C++, and Python test frameworks can write JUnit XML. With `"report": "junit"`, an existing test binary or
runner keeps its own tests and options, and `prk test` lists every one of its test cases in the combined results
([#130](https://github.com/Patrick-W-McMahon/ProofRunKit/issues/130)). prk appends nothing to the command line, so
ask the framework for the report yourself and point `report_file` at the same file.

```json
{ "name": "unit.googletest", "command": ["${bin_dir}/unit_tests${exe}", "--gtest_output=xml:${work_dir}/gtest.xml"],
  "report": "junit", "report_file": "${work_dir}/gtest.xml" },
{ "name": "unit.catch2", "command": ["${bin_dir}/catch_tests${exe}", "--reporter", "junit", "--out", "catch2.xml"],
  "cwd": "${work_dir}", "report": "junit", "report_file": "catch2.xml", "expect_exit_code": 0 },
{ "name": "unit.doctest", "command": ["${bin_dir}/doctest_tests${exe}", "--reporters=junit", "--out=doctest.xml"],
  "cwd": "${work_dir}", "report": "junit", "report_file": "doctest.xml" },
{ "name": "legacy.ctest", "command": ["ctest", "--test-dir", "${build_dir}", "--output-junit", "${work_dir}/ctest.xml"],
  "report": "junit", "report_file": "${work_dir}/ctest.xml" },
{ "name": "python.pytest", "command": ["python", "-m", "pytest", "tests", "--junitxml=${work_dir}/pytest.xml"],
  "report": "junit", "report_file": "${work_dir}/pytest.xml" }
```

- **Names.** Each case becomes `<entry>/<classname>.<name>`, or `<entry>/<name>` when `classname` is empty or equal to
  the name (CTest). A repeated name gets `#2`, `#3`, ... so every result stays unique.
- **Outcomes.** A `<testcase>` with `<failure>` or `<error>` fails (errors are prefixed `error:`); one with `<skipped>`
  (also `<skipped/>`), or marked `status="notrun"` / `"disabled"` or `result="skipped"` / `"suppressed"` by GoogleTest
  and CTest, is skipped; any other case passes. Messages come from the `message` attribute and the element text.
- **Times.** `time` (seconds) becomes the result's elapsed milliseconds.
- **Supported XML.** `<testsuites>` or `<testsuite>` as the root, nested suites, the XML declaration, comments, CDATA,
  the five predefined entities, and numeric character references. `<properties>`, `<system-out>`, and other elements
  are ignored. DTDs and external entities are never processed.
- **Report errors fail the entry.** prk removes an old report before the entry starts, so a stale file never passes.
  A missing or unreadable file (`no JUnit XML report at ...`), malformed XML (`invalid JUnit XML report at
  PATH:LINE: reason`), or a report with no test cases adds a failed `<entry>` result.
- **Exit codes** work as with `"json"`: `expect_exit_code` still applies (frameworks usually exit non-zero when a test
  fails). When the exit code or output checks fail, the entry result fails with that reason and the report's test
  cases are still listed.

## Migrating a project

1. List each existing test command as an entry: `run` for prk scripts, `command` for anything else. For a framework
   that writes JUnit XML, add `"report": "junit"` and `report_file` to list its tests one by one.
2. Move working folders, arguments, environment, and expected exit codes and output from the old runner (for
   example CTest properties) into the entry.
3. Replace build-system substitution (`configure_file`, `@VAR@`) with `template: true` and `${var}`.
4. Turn fixture steps into `setup` entries that write into `${work_dir}`.
5. Let the old runner call `prk test` once, and keep the old tests until the new run is confirmed equivalent.

## Checking files produced by a command

Use `expect_files` when a process writes a report or other artifact. Each check
takes a `path` relative to the entry's working directory. A file must exist
unless `exists` is false. Check text with `contains` or an ECMAScript regex
with `matches`, compare exact bytes with `equals_file` (relative to the config
folder), or check a SHA-256 digest with `sha256`. Paths must be relative and
may not contain parent traversal. An exact comparison reports the first
differing line and byte offset.

```json
{
  "clean_dirs": ["${work_dir}/reports"],
  "expect_files": [
    {"path": "report.json", "contains": ["\"failed\": 0"]},
    {"path": "unexpected.txt", "exists": false}
  ]
}
```

In that example, set the entry's `cwd` to `${work_dir}/reports`. Only put
disposable test outputs there; `clean_dirs` removes existing contents.
