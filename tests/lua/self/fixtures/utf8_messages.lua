for _, item in ipairs({{'two', 'é'}, {'three', '€'}, {'four', '😀'}}) do
    for prefix = 0, 3 do
        local message = string.rep('x', prefix) .. string.rep(item[2], 400)
        prk.add_test('utf8.' .. item[1] .. '_message_' .. prefix, function() prk.fail_test(message) end)
        prk.add_test('utf8.' .. item[1] .. '_error_' .. prefix, function() error(message) end)
        prk.add_test('utf8.' .. item[1] .. '_skip_' .. prefix, function() prk.skip_test(message) end)
    end
end
