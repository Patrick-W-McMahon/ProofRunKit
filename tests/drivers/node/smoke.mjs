import assert from "node:assert/strict";

const total = 5 + 2;
assert.equal(total, 7);
console.log(`node total: ${total}`);
console.error("node diagnostic");
