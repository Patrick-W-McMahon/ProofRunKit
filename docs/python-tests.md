# Run Python and pytest with ProofRunKit

Use `prk test` to run existing Python tests alongside other checks. ProofRunKit
starts your interpreter as a separate process. It does not bundle Python,
install pytest, or replace pytest's collection and assertions.

## Run the example

From the ProofRunKit repository root, with `prk` and Python installed:

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install pytest
prk test --config tests/drivers/python/prk.tests.json --var "python=$((Get-Item .\.venv\Scripts\python.exe).FullName)" --json-file python-results.json
```

On Linux and macOS:

```sh
python3 -m venv .venv
.venv/bin/python -m pip install pytest
prk test --config tests/drivers/python/prk.tests.json --var "python=$PWD/.venv/bin/python" --json-file python-results.json
```

The example runs [one test file](../tests/drivers/python/test_totals.py) directly
and through pytest. Each entry checks stdout and stderr separately, and expects
exit code 0. Select `--filter python.file` to do the Python-only check without
installing pytest. The example disables pytest plugin auto-loading and bytecode
and cache output so it does not change the fixture folder.

## Add an existing suite

Add a command array to your own [`prk.tests.json`](test-config.md).
Set `cwd` if the suite needs to run from a subdirectory. Use the same interpreter
for package installation and execution.

```json
{
  "schema_version": 1,
  "variables": { "python": "python" },
  "tests": [
    {
      "name": "pytest",
      "command": ["${python}", "-m", "pytest", "-q", "tests"]
    }
  ]
}
```

Override `python` with `--var "python=<absolute interpreter path>"` when
using a virtual environment or when your interpreter is not on PATH. For a
required suite, do not use `skip_unless` for these dependencies. A missing
interpreter fails to launch; a missing pytest installation fails with
Python's `No module named pytest` diagnostic.

## Read results

ProofRunKit records one result and elapsed time for each command entry. It
captures both output streams for assertions and includes diagnostic excerpts
on failures rather than saving full logs of every successful command. Use
`--json-file` or `--junit-file` for the combined machine-readable report.
If you need an individual result for each collected Python test, add
pytest's `--junitxml=<path>` argument with an existing, writable parent
directory; that is a separate report produced by pytest.
