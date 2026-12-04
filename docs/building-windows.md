# Building and testing ProofRunKit on Windows (x64 and x86)

Windows x64 with MSVC is the first supported build and test host (#7, #23). 32-bit (Win32) MSVC
presets and a 32-bit MASM hot path are available for the x86 installer (#38, #39).
[Linux x86-64 source builds](building-linux.md) have also been tested; macOS remains unverified (#35).
There are no GitHub Actions
workflows; every build and test runs locally.

## Prerequisites

| Tool | Version | Notes |
| --- | --- | --- |
| Visual Studio | 2026 (v18) with **Desktop development with C++** | Provides `cl.exe`, `link.exe`, `rc.exe`, `ml64.exe` (64-bit MASM), and `ml.exe` (32-bit MASM). |
| CMake | 3.21 or newer (4.x recommended) | Must know the `Visual Studio 18 2026` generator. |
| Git | any recent | |

Ninja is **not** required: the presets use the Visual Studio generator. `ml64.exe` and `ml.exe` ship with the MSVC tools; CMake finds them automatically through the
Visual Studio generator (`x64` or `Win32`).

To check what is installed, run (read-only):

```powershell
& "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * `
    -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
cmake --version
git --version
```

## Configure, build, and test

From a Developer PowerShell (or any shell, since the Visual Studio generator locates MSVC itself):

```powershell
cmake --preset windows-msvc-x64-debug
cmake --build --preset windows-msvc-x64-debug
ctest --preset windows-msvc-x64-debug --output-on-failure
```

Use `windows-msvc-x64-release` for an optimised, reproducible (`/Brepro`) build. Outputs land in
`build/<preset>/<Debug|Release>/`.

For the 32-bit (Win32) build, enter a 32-bit developer shell and use the x86 presets. On a 64-bit
machine that is `Launch-VsDevShell.ps1 -Arch x86 -HostArch amd64`. The 32-bit hot path is
`src/asm/x86_windows.asm` (MASM, `ml.exe`, **cdecl**; RDTSC returns EDX:EAX). CMake passes `/safeseh`
to `ml.exe`. The self-test asserts the implementation name `asm-masm-x86`. `PRK_FORCE_C_FALLBACK=ON`
still selects the portable C fallback.

```powershell
cmake --preset windows-msvc-x86-debug
cmake --build --preset windows-msvc-x86-debug
ctest --preset windows-msvc-x86-debug --output-on-failure
```

Or run `.\installer\build-x86.ps1`, which aborts if the working tree is dirty and never stashes,
resets, or discards changes.

If a Visual Studio update removed the compiler path recorded in an existing CMake cache,
configure a new build directory with `cmake -S . -B build/windows-x86-fresh -G "Visual Studio 18 2026" -A Win32`.
Then use `cmake --build build/windows-x86-fresh --config Debug` and
`ctest --test-dir build/windows-x86-fresh -C Debug --output-on-failure --no-tests=error`.

## What CTest runs

`prk test` is the way to test ProofRunKit. Everything, including the internal C++ cases, is listed once in
[`prk.tests.json`](../prk.tests.json), and CTest runs it with a single `prk test` (#83, #96). CTest has four entries
on Windows (three elsewhere).

CTest fails if the native self-test executable is missing or if the suite skips `cpp.selftest`.
Use `ctest -V` to confirm that the `cpp.selftest` entry actually passed.
The build-only checks are still optional when you run the suite with installed `prk` and no build.

| Test | Checks |
| --- | --- |
| `prk_cmd_shim` | Windows: the `prk.cmd` shim runs `proofrunkit.exe` with arguments (including spaces), returns exit codes 0, 1, and 2 to cmd and PowerShell, and has no `prk.exe` beside it (#93). |
| `proofrunkit_license_rtf_generation` | The installer license RTF is generated correctly from `LICENSE` (#58). |
| `prk_reports_and_exit_codes` | `--json-file` and `--junit-file` write correct reports, and exit codes 0-5 follow docs/exit-codes.md (#21). |
| `prk_test_suite` | `prk test --build-dir <this build>`: every entry of `prk.tests.json`, as described below. |

`prk.tests.json` covers:
- **Smoke tests:** `proofrunkit` version lines, the `prk.cmd` shim (Windows; skipped where it is missing), built-in checks, usage errors, help, list, `-v -offline`, and `-update` without the network.
- **Lua and JS API scripts and samples:** failures with messages (exit 1), syntax errors and missing files (exit 4), endless loops stopped by the instruction budget and by `--timeout`, and mixed Lua + JS listings.
- **The internal C++ cases** (`cpp.selftest`): `proofrunkit_selftest` keeps only what scripts cannot reach (C ABI argument checks, fake runners and services, injected clocks, the MASM cycle counter vs. its C fallback); `prk test` reads its JSON report so each case shows up in the combined summary. It has no CTest entry of its own (#96).
- **The self-hosted suite** (`tests/lua/self`, `tests/js/self`): assertions, suites and hooks, timing and files, tags, sandbox, reports (after two setup runs that write the fixture reports), process spawn, process options with `prk_spawn_child`, the CLI suite, and the compiler and assembler drivers. The compile and assemble tests skip when no compiler or assembler is found.

Run the same suite without CTest from the repository root, with the built or the installed `prk`:

```powershell
build\windows-msvc-x64-debug\Debug\prk.cmd test --build-dir build\windows-msvc-x64-debug
prk test --build-dir build\windows-msvc-x64-debug     # installed prk drives the run; the built prk is tested
prk test                                               # no build: tests the installed prk, skips build-only entries
```

To debug one internal C++ case, `proofrunkit_selftest` still accepts `--list`, `--filter TEXT`, and `--format json`
(`build\windows-msvc-x64-debug\tests\selftest\Debug\proofrunkit_selftest.exe --filter c_driver.`); for testing, use
`prk test`.

## The `prk` command (#60, #93)

ProofRunKit builds and ships one executable, `proofrunkit.exe`. On Windows every build copies the
text shim [`installer/windows/prk.cmd`](../installer/windows/prk.cmd) next to it (and removes any
`prk.exe` left by older builds), and the MSIs install the shim beside the executable in the folder
that the default `AddToPath` feature puts on the system PATH. Typing `prk` in cmd or PowerShell runs
`prk.cmd`, which starts `proofrunkit.exe` from its own folder with every argument and returns its
exit code. Help and error messages always name `prk`, whichever way it was started.

| Command | What it does |
| --- | --- |
| `prk run [scripts...] [--filter TEXT] [--json \| --reporter console\|json]` | Run tests (the built-in checks when no scripts are given). |
| `prk list [scripts...] [--filter TEXT]` | List the selected test names without running them. |
| `prk version` or `prk --version` | Print the version and the cycle-counter implementation. |
| `prk help [command]` | General help, or help for `run`, `list`, `version`, or `help`. |

The original flag form still works unchanged, for example
`prk --list --filter kit. --format json`. Because `run`, `list`, `version`, and `help` are
command words, a script with one of those names must be passed as a path (`.\run`).

## Options

| CMake option | Default | Effect |
| --- | --- | --- |
| `PRK_FORCE_C_FALLBACK` | `OFF` | Build every hot path from its portable C fallback instead of Assembly. |
| `PRK_WARNINGS_AS_ERRORS` | `OFF` | Add `/WX` (MSVC) or `-Werror`. |
| `PRK_REPRODUCIBLE_BUILD` | `ON` | MSVC `/Brepro` so identical sources produce identical binaries. |
| `PRK_BUILD_SELFTEST` | `ON` | Build `proofrunkit_selftest` and register CTest tests. |

Example: `cmake --preset windows-msvc-x64-debug -DPRK_FORCE_C_FALLBACK=ON`.

## Recording results

After a run on the Windows test host, record the OS build, Visual Studio and CMake versions, and the
CTest pass/fail counts on #23 (see its acceptance criteria).

## Packaging the x64 MSI (#37)

The `windows-msvc-x64-release` preset feeds the WiX v4 installer. Prerequisites
(the .NET SDK and WiX 4.0.6), silent-install flags, the UpgradeCode, and a
read-only verification script are documented in [installer-windows-x64.md](installer-windows-x64.md).

```powershell
.\installer\build-msi-x64.ps1
.\installer\verify-msi-x64.ps1
```

The 32-bit MSI (#38) is documented in [installer-windows-x86.md](installer-windows-x86.md):

```powershell
.\installer\build-x86.ps1
.\installer\build-msi-x86.ps1
.\installer\verify-msi-x86.ps1
```
