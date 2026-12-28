// Run by tests/js/self/native_group_test.js.in, which builds the fixtures in the working directory and checks every
// outcome below. Many of these tests fail on purpose. Lua twin: tests/lua/samples/native_group_outcomes.lua.

function findLibrary(name) {
    return prk.isFilePresent('./' + name + '.dll') ? './' + name + '.dll' : './' + name;
}
const library = findLibrary('prk_group_fixture');

prk.describe('outcomes', () => prk.addNativeGroup({
    library, export: 'group_cases',
    cases: ['starts the process', 'fails twice', 'skips', 'fails, then skips', 'skips, then fails', 'stops at require',
            'checks nothing', 'has a new context', 'shares the process'],
}));
prk.describe('cpp', () => prk.addNativeGroup({
    library: findLibrary('prk_group_fixture_cpp'), export: 'group_cpp_cases',
    cases: ['throws after a pass', 'throws a number', 'runs after exceptions'],
}));
const broken = [
    ['crash', 'group_crash', ['before', 'crash', 'after']],
    ['exit', 'group_exit', ['before', 'exit']],
    ['hang', 'group_hang', ['before', 'hang'], 1500],
    ['hang_with_test_limit', 'group_hang', ['hang']],
    ['no_op', 'group_no_op', ['one', 'two']],
    ['half_receipt', 'group_half_receipt', ['one', 'two']],
    ['unknown', 'group_crash', ['before', 'no such case']],
    ['repeated_name', 'group_repeated_name', ['one']],
    ['no_export', 'group_missing', ['one', 'two']],
];
for (const [suite, exportName, cases, timeoutMs] of broken) {
    prk.describe(suite, () => prk.addNativeGroup({library, export: exportName, cases, timeoutMs}));
}
prk.describe('no_library', () => prk.addNativeGroup({
    library: './no_such_library.so', export: 'group_cases', cases: ['skips'],
}));
// One process runs all three cases, but a test counts only when its own hooks let it run.
let hookCalls = 0;
prk.describe('hooks', () => {
    prk.beforeEach(() => {
        hookCalls += 1;
        if (hookCalls === 1) prk.skipTest('skipped by the hook');
        if (hookCalls === 3) throw new Error('broken hook');
    });
    prk.addNativeGroup({library, export: 'group_cases',
                        cases: ['starts the process', 'has a new context', 'shares the process']});
});
prk.describe('no_setup', () => {
    prk.beforeAll(() => { throw new Error('broken setup'); });
    prk.addNativeGroup({library, export: 'group_cases', cases: ['starts the process', 'skips']});
});
prk.addTest('last_test_still_runs', () => prk.expectTrue(true));
