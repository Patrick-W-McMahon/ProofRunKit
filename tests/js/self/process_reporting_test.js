// Self-hosted process reporting (#55): what prk.expectExitCode tells the user when a real program misbehaves.
// Script-level twin of the C++ case script_process.failures_show_tool_output;
// tests/lua/self/process_reporting_test.lua is the Lua twin.
// prk test (prk.tests.json, entry self.process_reporting) runs both from the folder that holds prk_spawn_child.

prk.describe('process_reporting_js', () => {
    const child = './prk_spawn_child';

    function runChild(...args) {
        return prk.runProcess({program: child, args});
    }

    // Returns the failure text after "unexpected process result: ".
    function readFailure(result, expected) {
        const marker = 'unexpected process result: ';
        const text = prk.expectError(() => prk.expectExitCode(result, expected), marker);
        return text.slice(text.indexOf(marker) + marker.length);
    }

    prk.addTest('wrong_exit_code_shows_stdout_then_stderr', () => {
        const result = runChild('exit', '3');
        prk.expectExitCode(result, 3);
        prk.expectEqual(readFailure(result, 0),
                        'expected exit code 0, got exit code 3\nstdout: out\n\nstderr: err\n');
    });

    prk.addTest('empty_streams_are_left_out', () => {
        const onlyStderr = runChild('no-such-mode');
        prk.expectEqual(onlyStderr.stdout, '');
        prk.expectContains(onlyStderr.stderr, 'usage: prk_spawn_child');
        prk.expectEqual(readFailure(onlyStderr, 0),
                        'expected exit code 0, got exit code 64\nstderr: ' + onlyStderr.stderr);
        const onlyStdout = runChild('echo', 'hello');
        prk.expectEqual(readFailure(onlyStdout, 1), 'expected exit code 1, got exit code 0\nstdout: [hello]\n');
    });

    prk.addTest('long_output_is_cut_to_2000_characters_per_stream', () => {
        const result = runChild('flood', '5000');
        prk.expectEqual(result.stdout.length, 5000);
        prk.expectEqual(result.stderr.length, 5000);
        const expected = 'expected exit code 1, got exit code 0\nstdout: ' + 'o'.repeat(2000) +
            '\nstderr: ' + 'e'.repeat(2000);
        prk.expectTrue(readFailure(result, 1) === expected, 'each stream must be cut to its first 2000 characters');
    });

    prk.addTest('timeout_is_named_with_its_duration', () => {
        const result = prk.runProcess({program: child, args: ['sleep', '10000'], timeoutMs: 300});
        prk.expectEqual(result.outcome, 'timed out');
        prk.expectEqual(readFailure(result, 0),
                        'expected exit code 0, got timed out after ' + result.elapsedMs + ' ms');
    });

    prk.addTest('usage_mistakes_are_clear', () => {
        prk.expectError(() => prk.runProcess({program: child, argz: []}), "unknown option 'argz'");
        prk.expectError(() => prk.runProcess({args: []}), 'program must be a non-empty string');
        prk.expectError(() => prk.expectExitCode({}, 0), 'result must come from prk.runProcess');
    });
});
