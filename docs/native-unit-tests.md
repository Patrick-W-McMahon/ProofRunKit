# Native unit tests

`prk_unit.h` is a test-only, dependency-free C99 / C++ header for checks that need direct access to a project's
internals. Compile it into a separate test executable; it does not link to or change the ProofRunKit executable.
The sample in [`tests/native/sample.c`](../tests/native/sample.c) works in both C and C++.

```c
#include "proofrunkit/prk_unit.h"

PRK_UNIT_TEST(addition) {
    PRK_UNIT_EXPECT(2 + 2 == 4);
}

PRK_UNIT_TEST(not_ready) {
    PRK_UNIT_SKIP("not implemented yet");
}

int main(int argc, char** argv) {
    static const PrkUnitCase cases[] = {PRK_UNIT_CASE(addition), PRK_UNIT_CASE(not_ready)};
    return prk_unit_main(argc, argv, cases, sizeof cases / sizeof cases[0]);
}
```

List each case explicitly in the array, once, in the order it should run. Each test receives an internal context
through the macro. `PRK_UNIT_EXPECT` records the first failure and continues; `PRK_UNIT_SKIP` returns immediately,
preserving any earlier failure. Names are C identifiers and must be unique. Put the runner and case definitions in
one translation unit. Messages and names in reports must be UTF-8.

The executable supports `--list`, `--filter TEXT` (case-sensitive substring), and `--json-file PATH`. A listing
does not execute tests and cannot be combined with `--json-file`. The report file's parent must exist. The report
uses schema version 1; `elapsed_ticks` is zero because the header does not measure duration, and its `version` is
the native protocol helper version. Exit codes are 0 for no failures, 1 for a failure or allocation error, 2 for
invalid options, and 5 when the report cannot be written.

After building the executable with your own build system, add it to `prk.tests.json`:

```json
{ "name": "native", "command": "${build_dir}/unit_tests${exe}", "report": "json",
  "skip_unless": "${build_dir}/unit_tests${exe}" }
```

`prk test` appends `--json-file` and includes each native case in its combined report. See
[test-config.md](test-config.md) for variables and [report-formats.md](report-formats.md) for the JSON schema.
Keep existing test tools as a fallback until their replacement has been verified and removal is approved.
