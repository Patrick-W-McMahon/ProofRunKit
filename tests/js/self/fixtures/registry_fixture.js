// Exercise registry growth and the runner's diagnostic limit through the public script API.
for (let index = 0; index < 100; index += 1) {
    prk.addTest('registry.case_' + index, () => {});
}
prk.addTest('runner.long_message', () => prk.failTest('keep-start:' + 'x'.repeat(2000) + ':drop-end'));
prk.addTest('runner.after_long_message', () => {});
