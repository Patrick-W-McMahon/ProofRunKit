prk.addTest('sample.js_memory_budget', () => {
    const value = 'x'.repeat(4 * 1024 * 1024);
    prk.expectEqual(value.length, 4 * 1024 * 1024);
});
