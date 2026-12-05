# Run TypeScript checks and tests with ProofRunKit

Use `prk test` to run the TypeScript compiler, Node.js, and Vitest as separate
commands. `tsc --noEmit` checks types without writing JavaScript. Node.js type
stripping runs erasable syntax such as type annotations; it does not check
types or use `tsconfig.json`. If your sources need transpilation, compile
them into a build directory and run the emitted JavaScript in a separate
command entry.

## Run the example

The [example configuration](../tests/drivers/node/prk.typescript.json)
checks one TypeScript file, runs it directly, and reuses the
[Node/Vitest example](node-tests.md) for a Vitest TypeScript test.
Verified on Windows with Node.js 24, TypeScript 5.9.3, and Vitest 3.2.6.
From the repo root, in PowerShell:

```powershell
$example = "build/prk-typescript-example"
New-Item -ItemType Directory -Force $example | Out-Null
Copy-Item tests/drivers/node/* $example
npm.cmd --prefix $example install --no-audit --no-fund --no-save typescript@5.9.3 vitest@3.2.6
prk test --config "$example/prk.typescript.json" --json-file "$example/results.json"
```

That run should report three passes. To check a real compiler failure, run
the type-check entry against the deliberately invalid fixture:

```powershell
prk test --config "$example/prk.typescript.json" --filter typescript.check --var "ts_source=type-error.mts"
```

The suite exits 1 and reports the compiler's nonzero exit code and diagnostic
`TS2322`. Use the `typescript.run` filter to run the Node-only check without
installing TypeScript or Vitest. Report files and Vitest's cache stay in the
copied example directory; the checks do not rebuild ProofRunKit.

## Choose which tools to run

The example uses an explicit `--var` override first. Otherwise, ProofRunKit
looks up `node` on PATH and passes it the project-local CLI files from
`node_modules`. This avoids Windows npm shim scripts and prevents downloads
during a test run. Nothing is silently skipped if a tool is missing.

- For a different interpreter, set `--var "node=<absolute path to node.exe>"`.
- For a different compiler or Vitest, use `--var "tsc=<absolute CLI file>"`
  or `--var "vitest=<absolute CLI file>"`. For tools installed globally via
  npm (where command shims are on PATH), get the package directory with
  `npm root -g` and append `typescript/bin/tsc` or `vitest/vitest.mjs`.
  There is no automatic global fallback, so a missing project dependency
  does not accidentally run another version.

For your own project, copy the appropriate command entries to
[`prk.tests.json`](test-config.md). Replace the fixture arguments in the
compiler entry with `--project tsconfig.json` if the project needs its own
resolution and type settings. Use `--json-file` or `--junit-file` for the
combined command outcomes, diagnostics, and elapsed time.
