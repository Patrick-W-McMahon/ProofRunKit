// Self-hosted registration contract (#55): what prk.addTest does with invalid and duplicate registrations.
// Script-level twin of the C++ cases core.registry.rejects_invalid_arguments and
// core.registry.registers_in_order_and_copies_names; tests/lua/self/registration_test.lua is the Lua twin.
// Rejections are caught while the script loads and checked by the tests below. Tests run in registration order,
// so run the whole file (no --filter): the last test checks which bodies ran.
// Run with:  prk run tests/lua/self/registration_test.lua tests/js/self/registration_test.js

prk.describe('registration_js', () => {
    const executed = [];
    const rejections = new Map();
    const usage = 'needs a name string and a function';

    function record(entry) {
        return () => { executed.push(entry); };
    }

    function attempt(label, action) {
        try {
            action();
            rejections.set(label, {wasAccepted: true, message: ''});
        } catch (error) {
            rejections.set(label, {wasAccepted: false, message: String(error.message)});
        }
    }

    function expectRejected(label, text) {
        const rejection = rejections.get(label);
        prk.expectFalse(rejection.wasAccepted, label + ' must be rejected');
        prk.expectContains(rejection.message, text, label);
    }

    prk.addTest('first', record('first'));

    attempt('empty name', () => prk.addTest('', record('empty name')));
    attempt('missing name', () => prk.addTest(undefined, record('missing name')));
    attempt('missing body', () => prk.addTest('reused_name'));
    attempt('wrong body type', () => prk.addTest('reused_name', 'not a function'));
    attempt('duplicate name', () => prk.addTest('first', record('duplicate name')));

    // Loading fails here if a rejected registration kept the name.
    prk.addTest('reused_name', record('reused_name'));

    // The registry must report the name as it was at registration (checked by expect_output in prk.tests.json).
    let name = ['copied', 'name'].join('_');
    prk.addTest(name, record('copied_name'));
    name = 'changed';

    prk.addTest('rejects_invalid_arguments', () => {
        expectRejected('empty name', 'test name must not be empty');
        expectRejected('missing name', usage);
        expectRejected('missing body', usage);
        expectRejected('wrong body type', usage);
    });

    prk.addTest('rejects_a_duplicate_name', () => {
        expectRejected('duplicate name', "could not register test 'first': duplicate name");
    });

    prk.addTest('runs_only_accepted_bodies_in_order', () => {
        prk.expectDeepEqual(executed, ['first', 'reused_name', 'copied_name']);
    });
});
