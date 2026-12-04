local worker = coroutine.create(function()
    pcall(function() while true do end end)
end)
coroutine.resume(worker)
