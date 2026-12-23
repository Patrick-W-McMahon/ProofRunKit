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
  error is not shown.
- Loading a library runs its initialization code (for example `DllMain` or constructors). A crash there is
  reported as `crash`.
- The Windows x64 code paths (LoadLibraryExW, GetProcAddress) were verified with real C and C++ fixtures on
  Windows; x86 remains pending. Linux was verified on the original fixture implementation.
