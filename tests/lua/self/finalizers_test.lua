-- Self-hosted tests for finalizers (#143): scripts cannot install __gc, because Lua runs it without the instruction
-- budget or the timeout. Every other use of metatables works as in standard Lua.
-- Run from the repository root with:  prk run tests/lua/self/finalizers_test.lua

local this_file = "tests/lua/self/finalizers_test.lua"
local rejection = "setmetatable: __gc is not available in test scripts"

local function collect_twice()
    collectgarbage()
    collectgarbage()
end

prk.describe("lua_finalizers", function()
    prk.add_test("a_metatable_with_gc_is_rejected", function()
        -- Lua treats every value except nil as a finalizer, also false.
        for _, value in ipairs({ function() end, "text", false }) do
            local object = {}
            prk.expect_error(function() setmetatable(object, { __gc = value }) end, rejection)
            prk.expect_nil(getmetatable(object), "a rejected metatable must not be set")
        end
    end)

    prk.add_test("gc_added_later_never_runs", function()
        local has_run = false
        local metatable = {}
        local object = setmetatable({}, metatable)
        metatable.__gc = function() has_run = true end
        prk.expect_error(function() setmetatable({}, metatable) end, rejection)
        prk.expect_equal(getmetatable(object), metatable)
        object = nil
        collect_twice()
        prk.expect_false(has_run)
    end)

    prk.add_test("inherited_gc_is_allowed_and_never_runs", function()
        local has_run = false
        local parent = { __gc = function() has_run = true end }
        local metatable = setmetatable({}, { __index = parent })
        prk.expect_equal(metatable.__gc, parent.__gc, "__gc is visible through __index")
        local object = setmetatable({}, metatable)
        prk.expect_equal(getmetatable(object), metatable)
        object = nil
        collect_twice()
        prk.expect_false(has_run)
    end)

    prk.add_test("other_metamethods_still_work", function()
        local defaults = { color = "blue" }
        local target = {}
        local object = setmetatable(target, {
            __index = defaults,
            __call = function(_, value) return value * 2 end,
            __tostring = function() return "an object" end,
        })
        prk.expect_equal(object, target, "setmetatable returns its first argument")
        prk.expect_equal(object.color, "blue")
        prk.expect_equal(object(21), 42)
        prk.expect_equal(tostring(object), "an object")
        local computed = setmetatable({}, { __index = function(_, key) return key .. "!" end })
        prk.expect_equal(computed.hello, "hello!")
        prk.expect_nil(getmetatable(setmetatable(object, nil)), "nil removes the metatable")
        prk.expect_nil(object.color)
    end)

    prk.add_test("setmetatable_keeps_its_standard_errors", function()
        prk.expect_error(function() setmetatable(1, {}) end, "bad argument #1 to 'setmetatable' %(table expected")
        local second_argument = "bad argument #2 to 'setmetatable' %(nil or table expected"
        prk.expect_error(function() setmetatable({}, 1) end, second_argument)
        prk.expect_error(function() setmetatable({}) end, second_argument)
        local protected = setmetatable({}, { __metatable = "locked" })
        prk.expect_equal(getmetatable(protected), "locked")
        prk.expect_error(function() setmetatable(protected, {}) end, "cannot change a protected metatable")
    end)

    prk.add_test("prk_error_metatables_are_protected", function()
        local _, failure = pcall(prk.expect_true, false)
        local _, skip = pcall(prk.skip_test, "not now")
        prk.expect_equal(getmetatable(failure), "prk.AssertionError")
        prk.expect_equal(getmetatable(skip), "prk.Skip")
        prk.expect_error(function() setmetatable(failure, {}) end, "cannot change a protected metatable")
        prk.expect_contains(tostring(failure), "expected a true value")
        prk.expect_equal(tostring(skip), "not now")
    end)

    prk.add_test("native_file_buffers_still_work_across_collections", function()
        -- prk.read_text_file keeps its bytes in a userdata whose metatable has a C __gc.
        for _ = 1, 3 do
            prk.expect_contains(prk.read_text_file(this_file), "lua_finalizers")
            prk.expect_false(pcall(prk.read_text_file, "tests/lua/self/no_such_file.lua"))
            collect_twice()
        end
    end)
end)
