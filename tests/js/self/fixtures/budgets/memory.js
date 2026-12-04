// SPDX-License-Identifier: Apache-2.0
prk.addTest('hungry', () => {
    const keep = [];
    for (;;) keep.push(new Array(4096).fill(7));
});
prk.addTest('after', () => prk.expectEqual(2 + 2, 4));
prk.addTest('deep', () => {
    const recurse = () => recurse() + 1;
    recurse();
});
