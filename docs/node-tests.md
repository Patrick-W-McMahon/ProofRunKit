# Run Node.js, node:test, and Vitest with ProofRunKit

Use `prk test` to run your project's existing Node.js tests. ProofRunKit starts
your external Node.js interpreter. Its embedded JavaScript engine for
ProofRunKit-authored tests is not a replacement for Node.js or Vitest.

## Run the example

With Node.js, npm, and `prk` on PATH, run these commands from the repository
root. The example was verified with Node.js 24 and Vitest 3.2.6. Copy it to a
disposable build directory first so the npm install and Vitest output stay out
of your source tree.

```powershell
$example = "build/prk-node-example"
New-Item -ItemType Directory -Force $example | Out-Null
Copy-Item tests/drivers/node/* $example
npm --prefix $example install --no-audit --no-fund --no-save vitest@3.2.6
prk test --config "$example/prk.tests.json" --json-file node-results.json
```

```sh
example=build/prk-node-example
mkdir -p "$example"
cp tests/drivers/node/* "$example/"
npm --prefix "$example" install --no-audit --no-fund --no-save vitest@3.2.6
prk test --config "$example/prk.tests.json" --json-file node-results.json
```

The [example configuration](../tests/drivers/node/prk.tests.json) runs a
standalone script, a `node:test` file, and a TypeScript test through Vitest.
Use `--filter node.script` or `--filter node.test` to run those checks without
installing Vitest. Running TypeScript with Vitest is not a separate type check; see the [TypeScript guide](typescript-tests.md) to add one.

## Add your own tests

Use a `command` array in your [project test configuration](test-config.md).
Set the entry's `cwd` to the project folder if it is not the configuration
folder. Point at the installed Vitest JavaScript entry point instead of using
`npx`, which may download tools or prompt during a test run.

```json
{
  "schema_version": 1,
  "variables": { "node": "node" },
  "tests": [
    { "name": "node-test", "command": ["${node}", "--test", "tests/unit.test.mjs"] },
    { "name": "vitest", "command": ["${node}", "./node_modules/vitest/vitest.mjs", "run"] }
  ]
}
```

Override the interpreter with `--var "node=<absolute executable path>"`.
A missing executable fails to launch. A missing local Vitest installation
makes Node exit nonzero with a module-not-found diagnostic. Do not use
`skip_unless` for required dependencies.

ProofRunKit records the outcome and elapsed time of each command entry in its
combined report. It captures stdout and stderr for assertions and includes
diagnostic excerpts on failure. Some tools route their own diagnostics through
stdout, so check the stream the tool actually uses. Read `--json-file` or
`--junit-file` for the combined result. For individual Vitest test cases,
configure a Vitest reporter separately.
