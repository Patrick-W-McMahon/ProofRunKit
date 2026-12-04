prk.addTest('hash.js', () => {
    const expected = 'ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad';
    prk.expectEqual(prk.sha256('abc'), expected);
    prk.expectEqual(prk.sha256File('tests/fixtures/hash-abc.txt'), expected);
    prk.expectEqual(prk.sha256(''), 'e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855');
    prk.expectError(() => prk.sha256File('../outside'), /access denied/);
    prk.expectEqual(prk.sha256File('third_party/quickjs-ng-0.18.0/quickjs.c').length, 64);
    prk.expectError(() => prk.readTextFile('third_party/quickjs-ng-0.18.0/quickjs.c'), /memory limit/);
});

prk.addTest('compare.js', () => {
    const path = 'tests/fixtures/hash-abc.txt';
    prk.expectFilesEqual(path, path);
    prk.expectMatchesGolden('abc', path);
    prk.expectError(() => prk.expectMatchesGolden('abx', path), /line 1, byte offset 2/);
    prk.expectError(() => prk.expectMatchesGolden('ab', path), /byte offset 2/);
    prk.expectError(() => prk.expectFilesEqual(path, '../outside'), /access denied/);
    prk.expectError(() => prk.expectFilesEqual(path, 'tests/fixtures/compare-utf8.txt'), /byte offset 0/);
    prk.expectError(() => prk.expectMatchesGolden('first\ncafx\n', 'tests/fixtures/compare-utf8.txt'), /line 2, byte offset 9/);
    prk.expectError(() => prk.expectMatchesGolden('abc', 'tests/fixtures/missing.txt'), /not found/);
});
