prk.add_test('large_file', function()
    prk.read_text_file('third_party/quickjs-ng-0.18.0/quickjs.c')
end)

prk.add_test('after', function()
    prk.expect_file_contains('LICENSE', 'Apache License')
end)
