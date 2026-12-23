-- Self-hosted registration contract (#55): what prk.add_test does with invalid and duplicate registrations.
-- Script-level twin of the C++ cases core.registry.rejects_invalid_arguments and
-- core.registry.registers_in_order_and_copies_names; tests/js/self/registration_test.js is the JavaScript twin.
-- Rejections are caught while the script loads and checked by the tests below. Tests run in registration order,
-- so run the whole file (no --filter): the last test checks which bodies ran.
-- Run with:  prk run tests/lua/self/registration_test.lua tests/js/self/registration_test.js

local executed = {}
local rejections = {}

local function record(entry)
    return function() executed[#executed + 1] = entry end
end

local function attempt(label, action)
    local ok, problem = pcall(action)
    rejections[label] = { was_accepted = ok, message = tostring(problem) }
end

local function expect_rejected(label, text)
    local rejection = rejections[label]
    prk.expect_false(rejection.was_accepted, label .. " must be rejected")
    prk.expect_contains(rejection.message, text, label)
end

prk.describe("registration_lua", function()
    prk.add_test("first", record("first"))

    attempt("empty name", function() prk.add_test("", record("empty name")) end)
    attempt("missing name", function() prk.add_test(nil, record("missing name")) end)
    attempt("missing body", function() prk.add_test("reused_name") end)
    attempt("wrong body type", function() prk.add_test("reused_name", "not a function") end)
    attempt("duplicate name", function() prk.add_test("first", record("duplicate name")) end)

    -- Loading fails here if a rejected registration kept the name.
    prk.add_test("reused_name", record("reused_name"))

    -- The registry must report the name as it was at registration (checked by expect_output in prk.tests.json).
    local name = table.concat({ "copied", "name" }, "_")
    prk.add_test(name, record("copied_name"))
    name = "changed"

    prk.add_test("rejects_invalid_arguments", function()
        expect_rejected("empty name", "test name must not be empty")
        expect_rejected("missing name", "string expected, got nil")
        expect_rejected("missing body", "function expected, got no value")
        expect_rejected("wrong body type", "function expected, got string")
    end)

    prk.add_test("rejects_a_duplicate_name", function()
        expect_rejected("duplicate name", "could not register test 'first': duplicate name")
    end)

    prk.add_test("runs_only_accepted_bodies_in_order", function()
        prk.expect_deep_equal(executed, { "first", "reused_name", "copied_name" })
    end)
end)
