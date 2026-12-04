prk.add_test("spin_in_pcall", function()
    while true do pcall(function() while true do end end) end
end)
prk.add_test("after", function() prk.expect_equal(2 + 2, 4) end)
