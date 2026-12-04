import { expect, test } from "vitest";

test("adds subtotal and tax", () => {
  const total: number = 5 + 2;
  expect(total).toBe(7);
  console.log(`vitest total: ${total}`);
  console.error("vitest diagnostic");
});
