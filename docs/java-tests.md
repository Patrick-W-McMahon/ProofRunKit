# Build and test Java with a JDK on Windows

ProofRunKit can run the JDK's compiler and runtime as external commands.
It does not embed a JVM, install a JDK, or rebuild ProofRunKit when a Java
test changes.

## Run the example

With ProofRunKit and a JDK installed, run from the repository root:

```powershell
powershell -NoProfile -File tests/drivers/java/run.ps1 -OutputDirectory build/prk-java-example
```

The launcher chooses a complete JDK under `JAVA_HOME\bin` first. If that
directory lacks either executable, it searches PATH for `javac.exe` and
uses the `java.exe` next to it. This keeps compilation and execution on
the same JDK. If it finds neither, it prints a diagnostic and exits with
code 2. If `prk` isn't on PATH, pass `-ProofRunKit` with the full path to
`proofrunkit.exe`.

Use a dedicated output directory: the suite recreates its `classes` and
`broken` subdirectories on each run. By default the output directory is
`tests/drivers/java/.prk-test`. These outputs and the JSON and JUnit reports
stay outside the ProofRunKit binary. See [stable runner verification](stable-binary.md);
this does not promise what any antivirus will do.

## What the example checks

- `javac` compiles `Hello.java`, emits the expected deprecation warning,
  and produces two class files in `classes`.
- `java -cp` runs those classes and validates stdout, stderr, and exit
  codes 0 and 7. The reports record the results and timings.
- An intentionally broken source returns exit code 1 and reports the
  compiler error without producing a class file. In the example, that
  expected failure is a passing assertion.

For your own suite, adapt [the test configuration](../tests/drivers/java/prk.tests.json)
to compile your sources, check the emitted files, and run the class or JAR
with the arguments your program needs. See [test configuration](test-config.md)
for output assertions and report options.
