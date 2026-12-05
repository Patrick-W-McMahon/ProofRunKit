import { access, readFile } from "node:fs/promises";

const [executablePath, expectedWidthArg, selector, waitArg] = process.argv.slice(2);

function positiveInteger(value, label) {
  if (!/^\d+$/.test(value ?? "") || !Number.isSafeInteger(Number(value)) || Number(value) < 1) {
    throw new Error(`${label} must be a positive integer`);
  }
  return Number(value);
}

try {
  if (!executablePath || !selector) {
    throw new Error("Usage: node check-card.mjs <Chrome path> <expected width> <selector> <wait ms>");
  }
  await access(executablePath).catch(() => {
    throw new Error(`Chrome executable not found or inaccessible: ${executablePath}`);
  });

  const expectedWidth = positiveInteger(expectedWidthArg, "Expected width");
  const waitMs = positiveInteger(waitArg, "Wait time");
  const { chromium } = await import("playwright-core");
  const fixture = await readFile(new URL("./card.html", import.meta.url), "utf-8");
  const browser = await chromium.launch({
    executablePath,
    chromiumSandbox: true,
    headless: true,
    timeout: 12000,
  });
  try {
    const context = await browser.newContext({
      viewport: { width: 800, height: 600 },
      offline: true,
      serviceWorkers: "block",
    });
    await context.route("**/*", (route) => route.abort());
    const page = await context.newPage();
    await page.setContent(fixture, { timeout: 5000 });

    const card = page.locator(selector);
    try {
      await card.waitFor({ state: "visible", timeout: waitMs });
    } catch (error) {
      if (error.name === "TimeoutError") {
        throw new Error(`Timed out after ${waitMs} ms waiting for visible selector ${selector}`);
      }
      throw error;
    }
    const box = await card.boundingBox({ timeout: waitMs });
    if (box?.width !== expectedWidth) {
      throw new Error(`Expected ${selector} width ${expectedWidth}px, got ${box?.width ?? "no box"}${box ? "px" : ""}`);
    }
    console.log(`Chrome rendered the card: width=${box.width}px`);
  } finally {
    await browser.close();
  }
} catch (error) {
  console.error(`Chrome check failed: ${error.message}`);
  process.exitCode = 1;
}
