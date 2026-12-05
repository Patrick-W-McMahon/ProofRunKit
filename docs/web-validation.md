# Check HTML and CSS without a browser

Use `prk test` to run [HTML-Validate](https://html-validate.org/) for markup
and document structure and [Stylelint](https://stylelint.io/) for CSS syntax
and configured rules. The example checks closing-tag order and the heading
hierarchy in HTML, plus invalid hex colors and empty CSS blocks. This does
not test rendered layout or browser behavior; use the [Chrome example](browser-tests.md) for that.

## Run the example

With Node.js, npm, and `prk` on PATH, run from the repository root in PowerShell.
The validators are installed in the copied example directory, not globally.

```powershell
$example = "build/prk-web-example"
New-Item -ItemType Directory -Force $example | Out-Null
Copy-Item tests/drivers/web/* $example
npm.cmd --prefix $example install --no-audit --no-fund --no-save html-validate@10.5.0 stylelint@16.26.1
prk test --config "$example/prk.tests.json" --json-file "$example/results.json"
```

Both entries should pass. Try the deliberately broken fixtures:

```powershell
prk test --config "$example/prk.tests.json" --filter web.html --var "html_file=bad-heading.html"
prk test --config "$example/prk.tests.json" --filter web.html --var "html_file=bad-markup.html"
prk test --config "$example/prk.tests.json" --filter web.css --var "css_file=bad-color.css"
prk test --config "$example/prk.tests.json" --filter web.css --var "css_file=bad-syntax.css"
```

Each command should exit 1 and report the validator's exit code and an
excerpt with the location and reason. A missing validator also fails with
a diagnostic. Use `--json-file` or `--junit-file` to keep results for tooling.

## Check your own files

Copy the two command entries and their rule configuration into your
project. Change the input paths or replace them with a glob passed as a
single argument to the validator. The entries use the installed JavaScript
CLI files directly, so running the tests never downloads tools. Use
`--var "node=<absolute executable>"` for a different interpreter, or
`--var "html_validator=<absolute CLI file>"` and
`--var "css_validator=<absolute CLI file>"` for alternate installed copies.
Do not mark required validators with `skip_unless`.
