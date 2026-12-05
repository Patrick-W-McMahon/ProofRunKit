const subtotal: number = 5;
const tax: number = 2;
const total = subtotal + tax;

if (total !== 7) {
  throw new Error(`expected total 7, got ${total}`);
}
console.log(`typescript total: ${total}`);
console.error("typescript diagnostic");
