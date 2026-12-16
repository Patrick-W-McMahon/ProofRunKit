for (const [label, character] of [['two', 'é'], ['three', '€'], ['four', '😀']]) {
    for (let prefix = 0; prefix < 4; prefix += 1) {
        const message = 'x'.repeat(prefix) + character.repeat(400);
        prk.addTest('utf8.' + label + '_message_' + prefix, () => prk.failTest(message));
        prk.addTest('utf8.' + label + '_error_' + prefix, () => { throw new Error(message); });
        prk.addTest('utf8.' + label + '_skip_' + prefix, () => prk.skipTest(message));
    }
}
