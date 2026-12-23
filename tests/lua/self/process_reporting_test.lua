-- Self-hosted process reporting (#55): what prk.expect_exit_code tells the user when a real program misbehaves.
-- Script-level twin of the C++ case script_process.failures_show_tool_output and of the reachable part of
-- script_process.lua_failures_are_clear; tests/js/self/process_reporting_test.js is the JavaScript twin.
-- prk test (prk.tests.json, entry self.process_reporting) runs both from the folder that holds prk_spawn_child.

local child = "./prk_spawn_child"

local function run_child(...)
    return prk.run_process{program = child, args = {...}}
end

-- Returns the failure text after "unexpected process result: "; the file and line before it are checked too.
local function read_failure(result, expected)
    local text = prk.expect_error(function() prk.expect_exit_code(result, expected) end)
    local detail = text:match("process_reporting_test%.lua:%d+: unexpected process result: (.*)$")
    prk.expect_true(detail ~= nil, "unexpected failure text: " .. text)
    return detail
end

prk.describe("process_reporting_lua", function()
    prk.add_test("wrong_exit_code_shows_stdout_then_stderr", function()
        local result = run_child("exit", "3")
        prk.expect_exit_code(result, 3)
        prk.expect_equal(read_failure(result, 0),
                         "expected exit code 0, got exit code 3\nstdout: out\n\nstderr: err\n")
    end)

    prk.add_test("empty_streams_are_left_out", function()
        local only_stderr = run_child("no-such-mode")
        prk.expect_equal(only_stderr.stdout, "")
        prk.expect_contains(only_stderr.stderr, "usage: prk_spawn_child")
        prk.expect_equal(read_failure(only_stderr, 0),
                         "expected exit code 0, got exit code 64\nstderr: " .. only_stderr.stderr)
        local only_stdout = run_child("echo", "hello")
        prk.expect_equal(read_failure(only_stdout, 1), "expected exit code 1, got exit code 0\nstdout: [hello]\n")
    end)

    prk.add_test("long_output_is_cut_to_2000_characters_per_stream", function()
        local result = run_child("flood", "5000")
        prk.expect_equal(#result.stdout, 5000)
        prk.expect_equal(#result.stderr, 5000)
        local expected = "expected exit code 1, got exit code 0\nstdout: " .. ("o"):rep(2000) ..
                         "\nstderr: " .. ("e"):rep(2000)
        prk.expect_true(read_failure(result, 1) == expected, "each stream must be cut to its first 2000 characters")
    end)

    prk.add_test("timeout_is_named_with_its_duration", function()
        local result = prk.run_process{program = child, args = {"sleep", "10000"}, timeout_ms = 300}
        prk.expect_equal(result.outcome, "timed out")
        prk.expect_equal(read_failure(result, 0),
                         "expected exit code 0, got timed out after " .. result.elapsed_ms .. " ms")
    end)

    prk.add_test("usage_mistakes_are_clear", function()
        prk.expect_error(function() prk.run_process{program = child, argz = {}} end, "unknown option 'argz'")
        prk.expect_error(function() prk.run_process{args = {}} end, "program must be a non%-empty string")
        prk.expect_error(function() prk.expect_exit_code({}, 0) end, "result must come from prk%.run_process")
    end)
end)
