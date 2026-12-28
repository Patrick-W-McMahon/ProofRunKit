/* C++ native group fixture: an exception that leaves a case is a failure of that case, and the next one still runs. */
#include <stdexcept>
#include <vector>

#include "proofrunkit/prk_group.h"

namespace {

PRK_GROUP_TEST(throws_after_a_pass) {
    PRK_GROUP_EXPECT(prk_group_context != nullptr);
    throw std::runtime_error("secret 4711");
}

PRK_GROUP_TEST(throws_a_number) {
    throw 7;
}

PRK_GROUP_TEST(runs_after_exceptions) {
    const std::vector<int> values{1, 2, 3};
    PRK_GROUP_EXPECT((values == std::vector<int>{1, 2, 3}));
}

const PrkGroupCase cpp_case_list[] = {
    PRK_GROUP_CASE("throws after a pass", throws_after_a_pass),
    PRK_GROUP_CASE("throws a number", throws_a_number),
    PRK_GROUP_CASE("runs after exceptions", runs_after_exceptions),
};

}  // namespace

PRK_GROUP_EXPORT(group_cpp_cases, cpp_case_list)
