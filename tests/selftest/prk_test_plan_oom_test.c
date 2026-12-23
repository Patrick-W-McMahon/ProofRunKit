/**
 * @file prk_test_plan_oom_test.c
 * @brief Fault injection for the test plan (#143): registering a test is all-or-nothing when its list cannot grow.
 *
 * Compiles prk_test_plan.c into this program with realloc replaced, so exactly one chosen call fails; the registry in
 * prk_core keeps the real realloc. Links prk_core only, because prk_script would define the plan a second time.
 * Exits 0 when every check holds; otherwise prints the failed check and exits 1. Not installed.
 */
#include <stdio.h>
#include <stdlib.h>

static int fail_next_realloc = 0;

static void* reallocate_or_fail(void* block, size_t size) {
    if (fail_next_realloc) {
        fail_next_realloc = 0;
        return NULL;
    }
    return realloc(block, size);
}

#define realloc reallocate_or_fail
#include "../../src/script/prk_test_plan.c"
#undef realloc

#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            (void)fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
            return 1; \
        } \
    } while (0)

static void begin_test(void* engine, uint64_t timeout_ms) {
    (void)engine;
    (void)timeout_ms;
}
static PrkScriptCallResult call_function(void* engine, PrkScriptFunction function, char* message, size_t capacity) {
    (void)engine;
    (void)function;
    (void)message;
    (void)capacity;
    return PRK_SCRIPT_CALL_OK;
}
static void release_function(void* engine, PrkScriptFunction function) {
    (void)function;
    *(size_t*)engine += 1;
}

static PrkStatus add_test(PrkTestPlan* plan, PrkRegistry* registry, size_t number) {
    char name[32];
    (void)snprintf(name, sizeof name, "case_%u", (unsigned)number);
    const PrkPlannedTestOptions options = {name, (PrkScriptFunction)number, NULL, 0, 0, NULL};
    return prk_add_planned_test(plan, registry, &options, NULL);
}

/** @brief Fails the growth needed after @p existing tests, then checks that the plan recovers. */
static int check_growth_failure(size_t existing) {
    size_t released = 0;
    const PrkScriptEngineCalls engine = {&begin_test, &call_function, &release_function, &released};
    PrkTestPlan* const plan = prk_create_test_plan(&engine, NULL);
    PrkRegistry* const registry = prk_create_registry();
    CHECK(plan != NULL && registry != NULL);
    for (size_t number = 0; number < existing; ++number) {
        CHECK(add_test(plan, registry, number) == PRK_STATUS_OK);
    }

    fail_next_realloc = 1;
    CHECK(add_test(plan, registry, existing) == PRK_STATUS_OUT_OF_MEMORY);
    CHECK(fail_next_realloc == 0); /* The failure really happened. */
    CHECK(prk_count_test_cases(registry) == existing);
    CHECK(prk_count_planned_tests(plan) == existing);
    CHECK(released == 1);

    CHECK(add_test(plan, registry, existing) == PRK_STATUS_OK); /* The name is still free. */
    CHECK(add_test(plan, registry, existing) == PRK_STATUS_DUPLICATE_NAME);
    CHECK(released == 2);

    PrkRunSummary summary;
    CHECK(prk_run_test_cases(registry, NULL, NULL, &summary) == PRK_STATUS_OK);
    CHECK(summary.total == existing + 1 && summary.passed == existing + 1);
    prk_destroy_registry(registry);
    prk_destroy_test_plan(plan);
    CHECK(released == existing + 3); /* Every accepted body once, plus the two rejected ones. */
    return 0;
}

int main(void) {
    return check_growth_failure(0) || check_growth_failure(8) || check_growth_failure(16);
}
