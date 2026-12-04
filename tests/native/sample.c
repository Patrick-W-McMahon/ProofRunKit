#include "proofrunkit/prk_unit.h"

PRK_UNIT_TEST(native_ok_pass) {
    PRK_UNIT_EXPECT(2 + 2 == 4);
}

PRK_UNIT_TEST(native_ok_skip) {
    PRK_UNIT_SKIP("not needed \"yet\"\nsecond line");
}

PRK_UNIT_TEST(native_failure) {
    PRK_UNIT_EXPECT(2 + 2 == 5);
}

int main(int argc, char** argv) {
    static const PrkUnitCase cases[] = {PRK_UNIT_CASE(native_ok_pass), PRK_UNIT_CASE(native_ok_skip),
                                        PRK_UNIT_CASE(native_failure)};
    return prk_unit_main(argc, argv, cases, sizeof cases / sizeof cases[0]);
}
