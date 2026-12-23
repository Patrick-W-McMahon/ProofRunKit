-- Sample used by CTest: a __gc finalizer must be rejected while loading (#143). It would run without the instruction
-- budget or the timeout, so prk would pass the test below and then never exit.
kept = setmetatable({}, { __gc = function() while true do end end })
prk.add_test("sample.never_registered", function() end)
