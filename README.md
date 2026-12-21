<p align="center">
  <img src="docs/assets/banner.svg" alt="ProofRunKit" width="100%">
</p>
<p align="center">
  <a href="INSTALL.md"><img src="docs/assets/badge-install.svg" alt="Install on Windows x64"></a>
  <a href="LICENSE"><img src="docs/assets/badge-license.svg" alt="Apache 2.0"></a>
  <a href="#platform-support"><img src="docs/assets/badge-windows.svg" alt="Windows tested first"></a>
  <img src="docs/assets/badge-status.svg" alt="Pre-alpha">
</p>

# ProofRunKit

**A test runner built primarily for AI bots and AI agents to automate their testing—and usable by humans too.** ProofRunKit runs Lua and JavaScript tests from disk without rebuilding the runner, shells out to the compilers and tools you already use, and reports results in a single consistent format for agents, developers, and CI jobs.

Use it to check a CLI’s output, compile and exercise a small C++ fixture, or run an existing pytest or Vitest suite. A checked-in `prk.tests.json` brings those checks together behind one command, `prk test`.

## Get started

Install the [published Windows x64 MSI](INSTALL.md). For the latest changes on `main`, see the [Windows](docs/building-windows.md) and [Linux](docs/building-linux.md) source-build guides.

Save this as `greeting_test.js`:

```javascript
function greet(name) {
    return `Hello, ${name}!`;
}

prk.addTest("greeting.includes_name", () => {
    prk.expectEqual(greet("Ada"), "Hello, Ada!", "greeting for Ada");
});
```

Run it from the same directory:

```powershell
prk run greeting_test.js
prk run --json greeting_test.js
```

Change the expected greeting to `"Hello, Grace!"` and rerun. The failure names the test and reports the expected and actual values. The runner does not need to be rebuilt.

## Use it with an agent or CI

Check in the scripts and [suite configuration](docs/test-config.md), then have the agent or CI job run `prk test --json` from the repository root. Use the [exit code](docs/exit-codes.md) to detect a failure or tool error, and read `tests[].name`, `outcome`, and `message` in the [JSON report](docs/report-formats.md) to find the failing assertion. Check the summary too: a run with skipped tests or no selected tests can still exit zero. Use JUnit XML when your CI dashboard expects it.

## What you can test

| Target | How to test it |
| --- | --- |
| Lua or JavaScript test scripts | Run them directly with embedded [Lua 5.4](docs/lua-tests.md) or [QuickJS-ng](docs/js-tests.md). |
| C, C++, and Assembly | [Compile](docs/c-cpp-driver.md) or [assemble and link](docs/asm-driver.md) with a real toolchain. Run the result and check output, exit code, or timing. |
| C# and Java | Call the [.NET SDK](docs/dotnet-tests.md) or a [JDK](docs/java-tests.md). The Java example uses `javac` to build and `java` to run. |
| Python and JavaScript suites | Wrap [Python or pytest](docs/python-tests.md) and [Node.js, `node:test`, or Vitest](docs/node-tests.md) as external commands. |
| TypeScript, HTML, and CSS | [Type-check or run TypeScript](docs/typescript-tests.md), [validate HTML and CSS](docs/web-validation.md), or run [headless browser checks](docs/browser-tests.md). |

External tools are not bundled. Each guide lists its prerequisites. Rust and Go examples are [experimental work in review](https://github.com/Patrick-W-McMahon/ProofRunKit/pull/121); their Windows compiler tests have not been run.

## How it works

<img src="docs/assets/diagram-test-flow.svg" alt="Lua and JavaScript test scripts run in one reusable executable, which reports the results." width="100%">

The compiled runner loads test scripts at runtime. For external tools, it captures output and exit codes without compiling the tests into the runner itself. See the [architecture guide](docs/ARCHITECTURE.md) for more detail.

<details>
<summary>View the architecture and toolchain diagrams</summary>

<img src="docs/assets/diagram-architecture.svg" alt="C and C++ core with embedded Lua and QuickJS-ng, Assembly hot paths, and reporters." width="100%">

<img src="docs/assets/diagram-hybrid-execution.svg" alt="External tools build or run the code; ProofRunKit checks diagnostics, exit codes, and output." width="100%">

</details>

## Platform support

| Host | Status |
| --- | --- |
| Windows x64 | Primary test host; [published MSI](INSTALL.md) and source builds. |
| Windows x86 | Source builds tested; no x86 download in the current release. |
| Linux x86-64 | Debug and Release source builds tested on Debian 13; no installer. |
| macOS | Source presets exist; build and test results are unverified. |

ProofRunKit is pre-alpha. The [issue tracker](https://github.com/Patrick-W-McMahon/ProofRunKit/issues) holds the roadmap, including self-test migration and additional platform validation.

## Contributing and license

See [Contributing](CONTRIBUTING.md), the [Code of Conduct](CODE_OF_CONDUCT.md), and the [Security Policy](SECURITY.md). Only run scripts and binaries you trust; see the [disclaimer](DISCLAIMER.md).

ProofRunKit is licensed under the [Apache License 2.0](LICENSE). If you use it, credit [ProofRunKit](https://github.com/Patrick-W-McMahon/ProofRunKit) and retain the notices in [`NOTICE`](NOTICE) as required by the license.
