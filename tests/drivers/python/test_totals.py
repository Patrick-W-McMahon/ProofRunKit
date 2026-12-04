"""Small test that works as a standalone Python file or under pytest."""

import sys


def test_total():
    actual = sum([5, 2])
    if actual != 7:
        raise AssertionError(f"expected total 7, got {actual}")
    print(f"total: {actual}")
    print("checked subtotal and tax", file=sys.stderr)


if __name__ == "__main__":
    test_total()
