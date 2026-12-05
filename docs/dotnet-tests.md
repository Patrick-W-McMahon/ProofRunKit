# Build and test C# with .NET

ProofRunKit uses the installed `dotnet` CLI. It builds the C# project, checks
that the DLL and runtime configuration exist, and runs the DLL without
rebuilding it. No C# compiler is embedded in ProofRunKit.

## Run the example on Windows

Install ProofRunKit and make sure `dotnet --list-sdks` and
`dotnet --list-runtimes` show an SDK that can target .NET 9 and the .NET 9
runtime. From the repository root in PowerShell:

```powershell
$example = "build/prk-dotnet-example"
New-Item -ItemType Directory -Force $example | Out-Null
Copy-Item tests/drivers/dotnet/* $example
prk test --config "$example/prk.tests.json" --json-file "$example/results.json" --junit-file "$example/results.xml"
```

If the intended `dotnet` is not on PATH, add
`--var "dotnet=C:/Program Files/dotnet/dotnet.exe"`. The example has no NuGet
dependencies and uses no package sources. Its build artifacts, CLI home,
and temporary files stay under the example's `.prk-test` folder.

## What the test checks

- The setup builds `Hello.csproj`, checks for its intentional compiler
  warning, and verifies the DLL and runtime configuration were produced.
- The runtime tests check stdout, stderr, and exit codes 0 and 7. The console
  shows timings, and the JSON and JUnit reports include the test results and
  timings. A failed command includes captured diagnostics in the failure.
- An intentionally broken project must return exit code 1 and report
  compiler error `CS0029`. That expected failure is itself a passing test.
- If `dotnet` is missing, setup fails and the suite returns a nonzero code.
  To try this, pass `--var "dotnet=./missing-dotnet.exe"`.

To adapt this to your project, change the build command and output file checks,
then point the run command at your DLL. Set a timeout and assert the output
and exit code your program should produce. See the
[project test configuration](test-config.md) for the available assertions.
