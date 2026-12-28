-- Run by tests/js/self/native_group_test.js.in, which builds the fixtures in the working directory and checks every
-- outcome below. Many of these tests fail on purpose. JavaScript twin: tests/js/samples/native_group_outcomes.js.

local function find_library(name)
    return prk.is_file_present("./" .. name .. ".dll") and "./" .. name .. ".dll" or "./" .. name
end
local library = find_library("prk_group_fixture")

prk.describe("outcomes", function()
    prk.add_native_group{library = library, export = "group_cases",
                         cases = {"starts the process", "fails twice", "skips", "fails, then skips",
                                  "skips, then fails", "stops at require", "checks nothing", "has a new context",
                                  "shares the process"}}
end)
prk.describe("cpp", function()
    prk.add_native_group{library = find_library("prk_group_fixture_cpp"), export = "group_cpp_cases",
                         cases = {"throws after a pass", "throws a number", "runs after exceptions"}}
end)
local broken = {
    {"crash", "group_crash", {"before", "crash", "after"}},
    {"exit", "group_exit", {"before", "exit"}},
    {"hang", "group_hang", {"before", "hang"}, 1500},
    {"hang_with_test_limit", "group_hang", {"hang"}},
    {"no_op", "group_no_op", {"one", "two"}},
    {"half_receipt", "group_half_receipt", {"one", "two"}},
    {"unknown", "group_crash", {"before", "no such case"}},
    {"repeated_name", "group_repeated_name", {"one"}},
    {"no_export", "group_missing", {"one", "two"}},
}
for _, group in ipairs(broken) do
    prk.describe(group[1], function()
        prk.add_native_group{library = library, export = group[2], cases = group[3], timeout_ms = group[4]}
    end)
end
prk.describe("no_library", function()
    prk.add_native_group{library = "./no_such_library.so", export = "group_cases", cases = {"skips"}}
end)
-- One process runs all three cases, but a test counts only when its own hooks let it run.
local hook_calls = 0
prk.describe("hooks", function()
    prk.before_each(function()
        hook_calls = hook_calls + 1
        if hook_calls == 1 then prk.skip_test("skipped by the hook") end
        if hook_calls == 3 then error("broken hook") end
    end)
    prk.add_native_group{library = library, export = "group_cases",
                         cases = {"starts the process", "has a new context", "shares the process"}}
end)
prk.describe("no_setup", function()
    prk.before_all(function() error("broken setup") end)
    prk.add_native_group{library = library, export = "group_cases", cases = {"starts the process", "skips"}}
end)
prk.add_test("last_test_still_runs", function() prk.expect_true(true) end)
