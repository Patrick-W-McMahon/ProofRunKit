# Keeping the ProofRunKit binary stable (#22)

ProofRunKit runs Lua and JavaScript tests from files. Editing those files does not
compile, relink, or replace the runner.

## What can change the binary?

- User test scripts and suite configurations are loaded at runtime. The executable
  contains the CLI, embedded interpreters, and a small set of built-in environment
  checks. The repository's optional native self-test is a separate executable.
- Running tests does not rewrite the runner. A separately invoked
  [release update](update.md) can replace the installed version through the installer;
  this is not part of running a test.
- The Windows x64 and x86 Release presets enable `PRK_REPRODUCIBLE_BUILD`.
  With MSVC this passes `/Brepro` to compilation and executable linking. This is
  intended to minimize differences from rebuilds, not a promise that binaries built
  with different toolchains or environments will match. Windows builds embed
  VERSIONINFO and an `asInvoker` application manifest. They do not use an executable packer.
- Use `prk test --build-dir <build>` or an explicit `--var work_dir=<folder>` to keep
  test-generated files in a chosen workspace. See [suite configuration](test-config.md).

## Windows verification

On December 4, 2026, the existing Windows x86 and x64 Release executables ran two
versions of a temporary JavaScript file. The original passed (exit code 0), the
edit failed as intended (exit code 1, with the new assertion message), and each
executable had the same SHA-256 before and after. No runner was recompiled.

To repeat, record `Get-FileHash -Algorithm SHA256 <path-to-proofrunkit.exe>`, run a
disposable script with `proofrunkit run --json <script>`, edit and rerun the script,
then compare the hash of the same executable. Expect the result to reflect the
edit and the hash to stay identical.

An unchanged hash does not establish what an antivirus product will do. A separate
Norton observation requires the PC owner's approval. With approval, use the same
executable and path for both runs, leave protection and settings unchanged, and
compare any new Norton Security History entries for that binary around those runs.
No Norton history was inspected for the hash check. Code signing remains a separate
decision ([#41](https://github.com/Patrick-W-McMahon/ProofRunKit/issues/41)); no
certificate or subscription is required to repeat this check.
