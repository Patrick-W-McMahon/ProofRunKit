# Building and testing ProofRunKit on Linux

Windows remains the primary platform. Linux x86-64 Debug and Release source builds have been
tested on Debian 13. These instructions do not install a package or cover Linux x86, Linux ARM,
or macOS.

From the repository root, with CMake 3.21 or newer, a C17/C++20 toolchain, GNU assembler, and Make:

```sh
cmake --preset linux-debug
cmake --build --preset linux-debug --parallel 4
ctest --preset linux-debug --no-tests=error

cmake --preset linux-release
cmake --build --preset linux-release --parallel 4
ctest --preset linux-release --no-tests=error
```

Use `ctest --preset linux-debug -V` to inspect individual results, including `cpp.selftest`.
Run the built CLI directly with `PRK_OFFLINE=1 ./build/linux-debug/proofrunkit -version`.

## Verification

Both presets passed all three CTest entries on Debian 13 x86-64 with GCC/G++ 14.2.0,
GNU Binutils 2.44, Make 4.4.1, and CMake 4.1.3. Each ProofRunKit run reported 250 passed,
zero failed, and 15 skipped. The native suite ran: 71 passed and one Windows-only case skipped.
The run verified process spawning, GCC compilation/linking, and the GNU assembler path.
NASM was unavailable, so its optional checks were skipped; Clang was not verified.

Separately, the generic process API launched Node.js 24.22.3 and Python 3.12.16 and captured
their output. This does not imply dedicated Node.js or Python test drivers.
