prk.add_test("sample.lua_memory_budget", function()
    local value = string.rep("x", 4 * 1024 * 1024)
    prk.expect_equal(#value, 4 * 1024 * 1024)
end)
