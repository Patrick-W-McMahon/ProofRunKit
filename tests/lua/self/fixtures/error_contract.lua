prk.add_test('error.exception', function() error('boom') end)
prk.add_test('error.assertion', function() assert(false, 'nope') end)
prk.add_test('error.table', function() error({}) end)
