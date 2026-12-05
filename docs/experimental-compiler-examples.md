# Experimental Rust and Go examples on Windows

These are opt-in external-toolchain examples. They have not been run on
Windows and are not part of the default ProofRunKit suite. They do not
install toolchains, alter system PATH, or rebuild the ProofRunKit runner.

## Rust

From a Visual Studio developer shell configured for the target, with
ProofRunKit, the MSVC linker and the matching installed Rust target:

```powershell
powershell -NoProfile -File tests/drivers/run-windows-compiler-example.ps1 rust
```

The launcher uses `rustup which` to resolve the installed stable x64 MSVC
toolchain; pass `-RustToolchain` to select another installed toolchain. If
`rustup` is not on PATH, it looks for `rustc.exe` on PATH. You can also
pass `-Compiler` with the full path to a standalone compiler. For an x86
target, pass `-RustTarget i686-pc-windows-msvc` and use an installed x86
target and appropriate linker environment.

The suite invokes `rustc` directly with JSON diagnostics. It checks a
compiler warning and an intentionally broken source, then checks stdout,
stderr and exit codes from the compiled program. Cargo is not used in this
example. See [#45](https://github.com/Patrick-W-McMahon/ProofRunKit/issues/45)
for Windows verification.

## Go

With ProofRunKit and an existing Go toolchain:

```powershell
powershell -NoProfile -File tests/drivers/run-windows-compiler-example.ps1 go
```

The launcher looks under `GOROOT\bin`, then on PATH, unless you explicitly
pass `-Compiler`. The selected executable locates its own distribution.
The example uses `go build`, `go test -json` and a deliberately failing
compile. It checks the test result and the executable's stdout, stderr and
exit code. It targets Windows amd64 without cgo. It has no third-party Go
dependencies, disables module downloads, and selects the local toolchain.
See [#46](https://github.com/Patrick-W-McMahon/ProofRunKit/issues/46) for
Windows verification.

## Outputs and feedback

The default output directories are `build/prk-rust-example` and
`build/prk-go-example`. Each holds compiled binaries, JSON and JUnit
reports with results and timings, and, for Go, the build and module caches.
Use a dedicated directory if overriding with `-OutputDirectory`. If `prk`
is not on PATH, pass `-ProofRunKit` with its executable path. A missing
compiler fails with a diagnostic rather than silently skipping.

If you try an example, please share your Windows version, compiler version,
command, and the relevant failure output on its verification issue. Avoid
posting environment variables or unrelated machine details.
