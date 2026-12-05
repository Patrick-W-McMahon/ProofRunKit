# Check rendered layouts in Chrome

ProofRunKit can run a headless browser check as an external command. This
example uses [Playwright Core](https://playwright.dev/docs/library) with an
already installed Chrome. Only the API package is installed into the copied
example directory; the test does not download Chrome, open any existing
profile or tabs, or visit a website. Chrome renders a local fixture in an
isolated context with network requests blocked and the browser sandbox enabled.

## Run the example on Windows

With Chrome, Node.js, npm, and `prk` installed, run from the repository root:

```powershell
$example = "build/prk-browser-example"
New-Item -ItemType Directory -Force $example | Out-Null
Copy-Item tests/drivers/browser/* $example
npm.cmd --prefix $example install --no-audit --no-fund --no-save playwright-core@1.60.0
prk test --config "$example/prk.tests.json" --json-file "$example/results.json"
```

The [example](../tests/drivers/browser/check-card.mjs) passes if Chrome
renders the card at exactly 240 CSS pixels wide. If Chrome is installed in
a different location, pass `--var "chrome=<absolute path to chrome.exe>"`.
For a different interpreter, use `--var "node=<absolute path to node.exe>"`.
A missing browser or package fails with a diagnostic; it is not a skip.

## Confirm failures and timeouts

```powershell
prk test --config "$example/prk.tests.json" --var "expected_width=241"
prk test --config "$example/prk.tests.json" --var "selector=#missing"
```

The first command reports the expected and actual width. The second fails
when its selector is not visible within the configured wait (one second by
default). The ProofRunKit entry independently has a 20-second overall
`timeout_ms` for the full command. See [project test configuration](test-config.md)
for the combined console, JSON, and JUnit reports and the process timeout.

Use [static HTML and CSS validation](web-validation.md) alongside browser
checks. A rendered layout check does not replace markup or stylesheet linting.
