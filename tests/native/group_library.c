/* Native group fixture for the prk.add_native_group / prk.addNativeGroup tests (prk_group.h).
 *
 * Built as a shared library by the test scripts themselves. "group_cases" is a normal group. The other exports go
 * wrong on purpose, one way each, and none of them may ever count as a passed or skipped case.
 */
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS /* fopen and getenv are fine in a test fixture. */
#endif
#include "proofrunkit/prk_group.h"

static int cases_run = 0;

/* Every process that runs a case adds one line to the file named by PRK_GROUP_LOG. */
static void note_case(void) {
    const char* const path = cases_run++ == 0 ? getenv("PRK_GROUP_LOG") : NULL;
    FILE* const log = path != NULL ? fopen(path, "a") : NULL;
    if (log != NULL) {
        fputs("process\n", log);
        fclose(log);
    }
}

PRK_GROUP_TEST(starts_the_process) {
    note_case();
    PRK_GROUP_EXPECT(cases_run == 1);
}

PRK_GROUP_TEST(shares_the_process) {
    note_case();
    PRK_GROUP_EXPECT(cases_run > 1);
}

PRK_GROUP_TEST(has_a_new_context) {
    note_case();
    const int is_new = prk_group_context->assertion_count == 0 && prk_group_context->failure_count == 0 &&
                       !prk_group_context->is_skipped && prk_group_context->message[0] == '\0';
    PRK_GROUP_EXPECT(is_new);
}

PRK_GROUP_TEST(fails_twice) {
    const int answer = 41;
    note_case();
    PRK_GROUP_EXPECT(answer > 0);
    PRK_GROUP_EXPECT(answer == 42);
    PRK_GROUP_EXPECT(answer == 43);
}

PRK_GROUP_TEST(skips) {
    note_case();
    PRK_GROUP_SKIP("needs a\nprinter");
}

PRK_GROUP_TEST(fails_then_skips) {
    note_case();
    PRK_GROUP_EXPECT(cases_run < 0);
    PRK_GROUP_SKIP("must not hide the failure");
}

static void skip_in_helper(PrkGroupContext* prk_group_context) {
    PRK_GROUP_SKIP("must not hide the later failure");
}

PRK_GROUP_TEST(skips_then_fails) {
    note_case();
    skip_in_helper(prk_group_context);
    PRK_GROUP_EXPECT(cases_run < 0);
}

PRK_GROUP_TEST(stops_at_require) {
    note_case();
    PRK_GROUP_REQUIRE(cases_run < 0);
    PRK_GROUP_EXPECT(cases_run < 0);
}

PRK_GROUP_TEST(checks_nothing) {
    note_case();
}

static const PrkGroupCase group_case_list[] = {
    PRK_GROUP_CASE("starts the process", starts_the_process),
    PRK_GROUP_CASE("shares the process", shares_the_process),
    PRK_GROUP_CASE("has a new context", has_a_new_context),
    PRK_GROUP_CASE("fails twice", fails_twice),
    PRK_GROUP_CASE("skips", skips),
    PRK_GROUP_CASE("fails, then skips", fails_then_skips),
    PRK_GROUP_CASE("skips, then fails", skips_then_fails),
    PRK_GROUP_CASE("stops at require", stops_at_require),
    PRK_GROUP_CASE("checks nothing", checks_nothing),
    PRK_GROUP_CASE("gr\xc3\xbc\xc3\x9f" "e", has_a_new_context),
};
PRK_GROUP_EXPORT(group_cases, group_case_list)

/* ------------------------------------------------------------------ groups that end early */

PRK_GROUP_TEST(passes) {
    note_case();
    PRK_GROUP_EXPECT(cases_run > 0);
}

PRK_GROUP_TEST(crashes) {
    note_case();
    abort();
}

PRK_GROUP_TEST(leaves_with_success) {
    note_case();
    exit(0);
}

PRK_GROUP_TEST(hangs) {
    volatile int is_done = 0;
    note_case();
    while (!is_done) {
    }
}

static const PrkGroupCase crash_list[] = {PRK_GROUP_CASE("before", passes), PRK_GROUP_CASE("crash", crashes),
                                          PRK_GROUP_CASE("after", passes)};
PRK_GROUP_EXPORT(group_crash, crash_list)
static const PrkGroupCase exit_list[] = {PRK_GROUP_CASE("before", passes), PRK_GROUP_CASE("exit", leaves_with_success)};
PRK_GROUP_EXPORT(group_exit, exit_list)
static const PrkGroupCase hang_list[] = {PRK_GROUP_CASE("before", passes), PRK_GROUP_CASE("hang", hangs)};
PRK_GROUP_EXPORT(group_hang, hang_list)

/* ------------------------------------------------------------------ groups that answer wrongly */

static const PrkGroupCase plain_list[] = {PRK_GROUP_CASE("one", passes), PRK_GROUP_CASE("two", passes)};
static const PrkGroupCase twin_list[] = {PRK_GROUP_CASE("one", passes), PRK_GROUP_CASE("one", passes)};
PRK_GROUP_EXPORT(group_repeated_name, twin_list)

/* Claims success and does nothing. */
PRK_GROUP_C_LINKAGE PRK_GROUP_VISIBLE int32_t group_no_op(uint8_t* buffer, int32_t length);
PRK_GROUP_C_LINKAGE PRK_GROUP_VISIBLE int32_t group_no_op(uint8_t* buffer, int32_t length) {
    (void)buffer;
    (void)length;
    return 0;
}

/* Runs both cases, then loses the second half of the receipt. */
PRK_GROUP_C_LINKAGE PRK_GROUP_VISIBLE int32_t group_half_receipt(uint8_t* buffer, int32_t length);
PRK_GROUP_C_LINKAGE PRK_GROUP_VISIBLE int32_t group_half_receipt(uint8_t* buffer, int32_t length) {
    const int32_t status = prk_group_run(plain_list, 2, buffer, length);
    const size_t used = strlen((const char*)buffer);
    memset(buffer + used / 2, 0, used - used / 2);
    return status;
}
