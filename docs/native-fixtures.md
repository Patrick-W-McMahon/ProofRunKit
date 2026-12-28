# Native library fixtures

ProofRunKit lets Lua and JavaScript tests call declared functions of a test-owned shared library (#136).
The assertions live in the scripts, so changing an assertion never rebuilds a test executable, and no
per-suite executable is needed. The same unchanged `proofrunkit` executable runs every call.

## How it works

1. The test builds the fixture as a shared library, for example with `prk.compile{kind = "shared_library"}`,
   or uses a library the project's own build produced.
2. The script calls `prk.call_native` (Lua) or `prk.callNative` (JavaScript) with the fixture path, the
   export name, a signature string, and the arguments.
3. ProofRunKit starts **itself** again as an isolated fixture runner
   (`proofrunkit --internal-native-fixture`, an internal mode, not a shipped second executable). The request
   goes to the runner on standard input; the runner loads the library, calls the export, and writes one
   response to standard output.
4. The fixture is loaded only inside that runner process, never into ProofRunKit's own process. A fixture
   crash or hang ends only the runner, is reported as a failed call, and the rest of the suite continues.

## Declaring the C ABI

A fixture exports plain C functions with the platform default C calling convention. A C++ project provides
a narrow `extern "C"` wrapper. On Windows, export the functions with `__declspec(dllexport)`. On Windows
x86 a cdecl export may be named `_name`; the runner tries the declared name first and then that form.

The signature string is `RETURN(PARAM, ...)` (spaces are ignored):

| Position | Types | C ABI |
| --- | --- | --- |
| Return | `void`, `i32`, `u32`, `f64` | `void`, `int32_t`, `uint32_t`, `double` |
| Scalar parameter | `i32`, `u32`, `f64` | `int32_t`, `uint32_t`, `double` |
| `bytes` | input bytes | `const uint8_t* data, int32_t length` |
| `out_bytes` | zeroed output buffer; the script passes its capacity | `uint8_t* buffer, int32_t capacity` |
| `inout_bytes` | caller-owned state, passed in and returned | `uint8_t* buffer, int32_t length` |

Supported forms: 0 to 3 scalar parameters, or 1 to 2 parameters of which exactly one is a buffer. Any other
well-formed or malformed signature is reported as `unsupported_signature`. Each buffer is limited to 65536
bytes. The returned bytes of the `out_bytes` or `inout_bytes` parameter are in `result.output`.

## Calling from Lua

```lua
local library = "./libfixture.so"            -- Windows: "./fixture.dll"
local sum = prk.call_native{library = library, export = "fixture_add", signature = "i32(i32, i32)", args = {2, 3}}
prk.expect_equal(sum.status, "ok")
prk.expect_equal(sum.value, 5)               -- numeric result

-- Status code and caller-owned state. A rejected input must leave the state unchanged.
local before = "\1\2\3"
local rejected = prk.call_native{library = library, export = "fixture_scale_state",
                                 signature = "i32(i32, inout_bytes)", args = {-1, before}}
prk.expect_equal(rejected.value, 1)          -- status code
prk.expect_equal(rejected.output, before)    -- rejected input did not modify state
```

## Calling from JavaScript

```js
const library = './libfixture.so';           // Windows: './fixture.dll'
const sum = prk.callNative({library, export: 'fixture_add', signature: 'i32(i32, i32)', args: [2, 3]});
prk.expectEqual(sum.status, 'ok');
prk.expectEqual(sum.value, 5);
```

The sample fixture is `tests/native/fixture_library.c`; `tests/lua/self/native_fixture_test.lua.in` and
`tests/js/self/native_fixture_test.js.in` build it and exercise every case below on Linux and Windows.

## Options and results

| Option (Lua / JavaScript) | Meaning |
| --- | --- |
| `library` | Required. Explicit path of the fixture file; it must contain `/` or `\\`, so a bare library name can never select a system library. Relative paths are relative to the working directory. |
| `export` | Required. Exported function name: a plain C identifier. |
| `signature` | Required. Declared signature, see above. |
| `args` | Arguments in order. Scalars are numbers, `out_bytes` is the capacity (an integer), `bytes` and `inout_bytes` are strings of bytes. |
| `timeout_ms` / `timeoutMs` | Time limit for the isolated call, default 10000. Never longer than the time left in the running test. |

| Result field (Lua / JavaScript) | Value |
| --- | --- |
| `ok` | `true` only when `status` is `"ok"`. |
| `status` | See the table below. |
| `value` | Return value when the call succeeded and the return type is not `void`; otherwise absent. |
| `output` | Returned buffer bytes as a string, when the signature has an output buffer and the call succeeded. |
| `message` | Detail for a failed call. |
| `elapsed_ms` / `elapsedMs` | Wall-clock time of the isolated call. |

Every outcome is returned, not raised (only malformed options raise), so each test asserts `result.status`.
Every status other than `ok` is a failure, never a pass:

| `status` | Meaning |
| --- | --- |
| `ok` | The function ran and returned. |
| `missing_fixture` | No file at the fixture path. |
| `fixture_load_failed` | The file exists but could not be loaded as a library. |
| `missing_export` | The library does not export the declared name. |
| `unsupported_signature` | The signature or export name is outside the declared grammar or supported forms. |
| `argument_mismatch` | The arguments do not match the declared signature (count, type, range, or buffer size). |
| `invalid_fixture_path` | The path is not an explicit file path. |
| `timeout` | The call did not finish in time; the runner was killed. |
| `crash` | The runner ended without a response, for example because the fixture crashed. |
| `runner_failed` | The isolated runner could not be started or received a malformed request. |

## Groups: several named cases in one process

Each `prk.call_native` starts a process of its own. When a library has many small checks, it can export them as a
group instead: one isolated process runs the requested cases, and every case is still a test of its own in the report.
A group is opt-in and changes nothing for single calls.

The fixture includes `proofrunkit/prk_group.h`, a dependency-free C99 / C++ header, and lists its cases:

```c
#include "proofrunkit/prk_group.h"

PRK_GROUP_TEST(adds) {
    PRK_GROUP_EXPECT(add(2, 3) == 5);
}

PRK_GROUP_TEST(prints) {
    PRK_GROUP_SKIP("needs a printer");
}

static const PrkGroupCase cases[] = {PRK_GROUP_CASE("adds", adds), PRK_GROUP_CASE("prints", prints)};
PRK_GROUP_EXPORT(math_cases, cases)
```

The script names the cases, once and while it loads. This registers the tests `math.adds` and `math.prints`:

```lua
prk.describe("math", function()
    prk.add_native_group{library = library, export = "math_cases", cases = {"adds", "prints"}, timeout_ms = 5000}
end)
```

```js
prk.describe('math', () => {
    prk.addNativeGroup({library, export: 'math_cases', cases: ['adds', 'prints'], timeoutMs: 5000});
});
```

| Option | Meaning |
| --- | --- |
| `library`, `export` | Required, as for a single call. There is no `signature`: a group is always `i32(inout_bytes)`. |
| `cases` | Required. 1 to 128 different names of 1 to 200 bytes: UTF-8 without control characters. Listed cases that the script does not name are not run. |
| `timeout_ms` / `timeoutMs` | Whole number from 1 to 86400000 (one day). Time limit of each test, and so of the whole group. Without it the group has 10000 ms, or less when `--timeout` is shorter. |

Inside a case:

| Macro | Effect |
| --- | --- |
| `PRK_GROUP_EXPECT(condition)` | Counts an assertion. When it is false the case has failed, but goes on. |
| `PRK_GROUP_REQUIRE(condition)` | The same, but returns from the function when it is false. |
| `PRK_GROUP_SKIP(reason)` | Returns from the function and skips the case. |

A failed assertion is reported with file name, line, and the text of the condition. The values are not shown.

How it runs and what counts:

- The first test of the group that runs starts the process, so its time includes the whole group. The other tests
  report their own case from the same result. Cases run one after the other, in the order of `cases`.
- With `--filter` or tags, only the selected cases are requested.
- Every case starts with a new context. Global state of the library is shared by the cases of one process.
- A failure is final: a skip before or after it does not hide it. A case without any assertion fails.
- A C++ exception that leaves a case fails that case, and the next one runs.
- The fixture checks the whole request before it runs anything. An unknown or repeated name runs no case.
- Results count only when the receipt names every requested case, in order, with consistent counts and an end mark.
  Otherwise **every** test of the group fails with the reason, for example `timeout`, `crash`, `unknown_case`,
  `fixture_rejected`, or `invalid_receipt`. Nothing passes, nothing is skipped, and the group is not started again.
- A crash, a hang, or `exit()` in one case therefore fails the whole group. Run the cases alone with `--filter` to
  find the one that did it. Put a case that may crash into a group of its own.
- Reports show how many assertions a case made: `(2 assertions, ...)` on the console, `"assertions": 2` in JSON, and
  `assertions="2"` in JUnit XML. `prk test` passes the number on. A test without a checked result has no number.

C and C++ hosts can use `prk_call_native_group()` from `proofrunkit/prk_native_group.h`.

### A group runs as a whole

The process is the unit that starts, stops, and times out. The tests are the unit that is reported. This matters when
something interrupts a group:

- The time left in the test that starts the group is the limit for all its cases. A slow `before_each` in that test
  shortens it. When it ends, the process is stopped and every test of the group fails, also for cases that had
  finished: their results were never handed over.
- `before_each` and `after_each` run in the script around each test, not around the native code. A test that its hook
  skips or fails is reported that way and without a number of assertions, but its case still runs when a later test
  starts the group. When no test gets past its hooks, the group never starts.
- A script runs its tests once, and the group keeps its result for that run. Another `prk` process, such as another
  entry of `prk test`, never shares it.
- There is no way to cancel single cases, and `prk` has no cancel command. When the direct `prk run` process or a
  timed-out suite entry ends, its unfinished tests have no result. Its isolated native runner is owned by that entry;
  see [the limitations](#trust-boundary-and-limitations). Stopping the outer `prk test` with Ctrl+C does not promise
  prompt termination of an entry in a separate process group. Give the group a shorter limit than its entry to get
  a result for each of its tests.

## Trust boundary and limitations

- Fixtures are **trusted test code**. The isolated runner contains a crash, but it is not a sandbox: the
  fixture runs with the permissions of the test process and can read, write, or start anything that
  process can. Only load libraries built by the project under test.
- Scripts must name the library, the export, and the signature explicitly. There is no symbol discovery,
  no raw pointer type, and no way to call undeclared functions. Bare library names are rejected.
- Only the bounded types above are supported: no structs, callbacks, 64-bit integers, or pointers other
  than the byte buffers. Each call is independent; the library is loaded and unloaded for every call, so
  state kept inside the library does not carry over between calls. Keep state in the script and pass it
  as `inout_bytes`.
- Buffer contents are byte strings. In JavaScript, bytes that are not valid text may not round-trip
  exactly through a JavaScript string; prefer ASCII or compare numeric results for binary data.
- Output the fixture writes to standard output does not disturb the protocol; output written to standard
  error is not shown. More than about 250 lines on standard output make the call fail as `crash`; for a group, the
  lines of all its cases count together.
- A receipt shows that the group ran to its end. It does not protect against a fixture that forges one.
- Windows uses its existing job object. The POSIX isolated runner watches its direct parent and the parent's
  response pipe; loss of either ends the runner and, only when it originally led a dedicated group, that group.
  A runner that inherited someone else's group ends only itself. The watcher checks about every 100 ms when
  scheduled; if supervision cannot start, no fixture runs. This is not an outer-suite Ctrl+C guarantee. Linux
  needs a matched native gate for this revision; macOS is unverified. Descendants that move to other groups or
  sessions, a fixture that closes the private watcher descriptor, and a fixture that replaces itself with `exec`
  are outside the trust boundary. Other subprocess APIs are unchanged. A fixture runs next to one sleeping
  thread with signals blocked.
- Loading a library runs its initialization code (for example `DllMain` or constructors). A crash there is
  reported as `crash`.
- The Windows x64 code paths (LoadLibraryExW, GetProcAddress) were verified with real C and C++ fixtures on
  Windows; x86 remains pending. Linux was verified on the original fixture implementation.
