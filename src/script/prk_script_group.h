/**
 * @file prk_script_group.h
 * @brief Internal: grouped native cases behind prk.add_native_group (Lua) and prk.addNativeGroup (JavaScript).
 *
 * One registered group is one isolated call. The first of its tests that runs makes the call for all selected cases;
 * every test then reports its own case. A failed call is remembered too: it fails every case and is never repeated.
 * Must not know about Lua or JavaScript.
 */
#ifndef PROOFRUNKIT_PRK_SCRIPT_GROUP_H
#define PROOFRUNKIT_PRK_SCRIPT_GROUP_H

#include "prk_test_plan.h"
#include "proofrunkit/prk_script.h"

/** @brief Bytes that always hold the text of prk_run_script_group_case(). */
#define PRK_SCRIPT_GROUP_TEXT_CAPACITY 1024
/** @brief Bytes that always hold the text of prk_add_script_group(). */
#define PRK_SCRIPT_GROUP_PROBLEM_CAPACITY 160
/** @brief Most cases in one group; the same number as PRK_GROUP_MAX_CASES in prk_group.h. */
#define PRK_SCRIPT_GROUP_MAX_CASES 128

/** @brief One registered group. Owned by the list it was added to. */
typedef struct PrkScriptGroup PrkScriptGroup;

/**
 * @brief Checks and copies a group and adds it to @p list.
 * @param list List of the script. @param library Fixture path. @param export_name Export of the group.
 * @param case_names Case names. @param case_count Entries. @param timeout_ms Limit of the group; 0 = default.
 * @param out_problem Receives why the group is not valid. @param capacity Bytes in @p out_problem.
 * @return The group, or NULL with @p out_problem filled. No case is selected yet.
 */
PrkScriptGroup* prk_add_script_group(PrkScriptGroup** list, const char* library, const char* export_name,
                                     const char* const* case_names, size_t case_count, uint64_t timeout_ms,
                                     char* out_problem, size_t capacity);

/** @brief Returns the group with the number @p number, or NULL. @param list List. @param number See below. */
PrkScriptGroup* prk_find_script_group(PrkScriptGroup* list, uint32_t number);

/** @brief Returns the number of @p group within its list. @param group Group. Pure function. */
uint32_t prk_get_script_group_number(const PrkScriptGroup* group);

/** @brief Returns the group's own copy of a case name. @param group Group. @param index Case. Pure function. */
const char* prk_get_script_group_case_name(const PrkScriptGroup* group, size_t index);

/** @brief Marks a case as registered, so that the call asks for it. @param group Group. @param index Case. */
void prk_select_script_group_case(PrkScriptGroup* group, size_t index);

/**
 * @brief Reports one case, after making the group's isolated call if that has not happened yet.
 * @param group Group. @param index Selected case. @param host Process runner and clock.
 * @param deadline_ms Host-clock time the running test must finish by; 0 = none. It also limits the call.
 * @param out_text Receives the failure or the skip reason. @param capacity Bytes in @p out_text.
 * @param out_has_result Receives 1 when the checked receipt has a result for this case, else 0.
 * @param out_assertion_count Receives the assertions the case made according to the receipt; 0 without a result.
 * @return OK for a passed case, SKIPPED for a case that skipped itself, FAILED for everything else.
 */
PrkScriptCallResult prk_run_script_group_case(PrkScriptGroup* group, size_t index, const PrkScriptHost* host,
                                              uint64_t deadline_ms, char* out_text, size_t capacity,
                                              int* out_has_result, uint32_t* out_assertion_count);

/** @brief Frees every group and empties the list. @param list List (a documented mutator). */
void prk_release_script_groups(PrkScriptGroup** list);

#endif /* PROOFRUNKIT_PRK_SCRIPT_GROUP_H */
