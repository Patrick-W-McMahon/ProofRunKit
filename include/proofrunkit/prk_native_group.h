/**
 * @file prk_native_group.h
 * @brief Runs several named cases of a native fixture (prk_group.h) in one isolated call and checks the receipt.
 *
 * A group is one ordinary call of prk_call_native_fixture() with the signature "i32(inout_bytes)": the same isolated
 * runner, time limit, and trust boundary. Case results exist only when the receipt names every requested case, in
 * order, with consistent counts. Anything else is a failed group without case results.
 */
#ifndef PROOFRUNKIT_PRK_NATIVE_GROUP_H
#define PROOFRUNKIT_PRK_NATIVE_GROUP_H

#include "proofrunkit/prk_native_fixture.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Bytes for one case message, including the terminating NUL. */
#define PRK_NATIVE_GROUP_MESSAGE_CAPACITY 244

/** @brief How a group ended. Every value except OK is a failure of all requested cases. */
typedef enum PrkNativeGroupStatus {
    PRK_NATIVE_GROUP_OK = 0,               /**< Every requested case has a result. */
    PRK_NATIVE_GROUP_CALL_FAILED = 1,      /**< The isolated call failed; see PrkNativeGroupResult.call_status. */
    PRK_NATIVE_GROUP_INVALID_REQUEST = 2,  /**< Bad, duplicate, or too many case names; nothing was started. */
    PRK_NATIVE_GROUP_UNKNOWN_CASE = 3,     /**< The fixture does not list a requested case; nothing ran. */
    PRK_NATIVE_GROUP_FIXTURE_REJECTED = 4, /**< The fixture refused the request or has a bad list; nothing ran. */
    PRK_NATIVE_GROUP_INVALID_RECEIPT = 5   /**< The receipt is missing, incomplete, or inconsistent. */
} PrkNativeGroupStatus;

/** @brief Outcome of one case. */
typedef enum PrkNativeGroupOutcome {
    PRK_NATIVE_GROUP_PASSED = 0,
    PRK_NATIVE_GROUP_FAILED = 1,
    PRK_NATIVE_GROUP_SKIPPED = 2
} PrkNativeGroupOutcome;

/** @brief Result of one case. */
typedef struct PrkNativeGroupCaseResult {
    PrkNativeGroupOutcome outcome;                   /**< A pass has at least one assertion and no failure. */
    uint32_t assertion_count;                        /**< Assertions made. */
    uint32_t failure_count;                          /**< Failed assertions, plus one for a C++ exception. */
    char message[PRK_NATIVE_GROUP_MESSAGE_CAPACITY]; /**< First failure or skip reason, else "". */
} PrkNativeGroupCaseResult;

/** @brief Result of a group. Free with prk_release_native_group_result(). */
typedef struct PrkNativeGroupResult {
    PrkNativeGroupStatus status;     /**< How the group ended. */
    PrkNativeCallStatus call_status; /**< How the isolated call ended. */
    PrkNativeGroupCaseResult* cases; /**< One per requested case, in request order; NULL unless status is OK. */
    size_t case_count;               /**< Entries in @p cases. */
    size_t listed_case_count;        /**< Cases the fixture has, requested or not; 0 unless status is OK. */
    char message[512];               /**< Why the group failed, "" when it did not. */
    uint64_t elapsed_ms;             /**< Wall-clock time of the isolated call. */
} PrkNativeGroupResult;

/**
 * @brief Checks the names of a request: 1 to 128 UTF-8 names of 1 to 200 bytes, without control
 *        characters, none twice.
 * @param case_names Names. @param case_count Entries. @param out_index Receives the bad entry; may be NULL.
 * @return NULL when they are fine, else a static reason. Pure function.
 */
const char* prk_find_native_group_name_problem(const char* const* case_names, size_t case_count, size_t* out_index);

/**
 * @brief Runs the named cases of one exported group in one isolated process.
 * @param runner Process runner. @param runner_executable Path of the running proofrunkit executable.
 * @param library Fixture path. @param export_name Export made with PRK_GROUP_EXPORT.
 * @param case_names Cases to run, in order. @param case_count Entries.
 * @param timeout_ms Limit for the whole group; 0 selects PRK_NATIVE_DEFAULT_TIMEOUT_MS.
 * @param out_result Receives the result; release with prk_release_native_group_result().
 * @return PRK_STATUS_OK when @p out_result is filled (including failures), or an argument/memory error.
 *         Side effects: starts at most one isolated runner process and waits for it.
 */
PrkStatus prk_call_native_group(PrkProcessRunner runner, const char* runner_executable, const char* library,
                                const char* export_name, const char* const* case_names, size_t case_count,
                                uint64_t timeout_ms, PrkNativeGroupResult* out_result);

/** @brief Releases the cases of @p result and resets it. @param result Result to clear; may be NULL. */
void prk_release_native_group_result(PrkNativeGroupResult* result);

/**
 * @brief Returns the script name of a group's status, e.g. "invalid_receipt"; for a failed call, the call's own
 *        status name, e.g. "timeout". @param result Result. @return A static string. Pure function.
 */
const char* prk_get_native_group_status_name(const PrkNativeGroupResult* result);

/** @brief Returns "passed", "failed", or "skipped". @param outcome Outcome. @return A static string. Pure function. */
const char* prk_get_native_group_outcome_name(PrkNativeGroupOutcome outcome);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* PROOFRUNKIT_PRK_NATIVE_GROUP_H */
