prk.addTest("spin_in_try", () => {
    for (;;) {
        try { for (;;) {} } catch (error) {}
    }
});
prk.addTest("after", () => prk.expectEqual(2 + 2, 4));
