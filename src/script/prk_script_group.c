/**
 * @file prk_script_group.c
 * @brief Grouped native cases shared by the Lua and JavaScript bindings. See prk_script_group.h.
 */
#include "prk_script_group.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "proofrunkit/prk_native_group.h"

struct PrkScriptGroup {
    PrkScriptGroup* next;
    uint32_t number;
    char* library;
    char* export_name;
    uint64_t timeout_ms;
    size_t case_count;
    char* case_names[PRK_SCRIPT_GROUP_MAX_CASES];
    int is_selected[PRK_SCRIPT_GROUP_MAX_CASES];
    int is_finished;                              /**< The call was made (or could not be); never made again. */
    PrkNativeGroupResult result;                  /**< Results of the selected cases, in order. */
    char failure[PRK_SCRIPT_GROUP_TEXT_CAPACITY]; /**< Why no case has a result; "" when they have. */
};

/** @brief Frees one group. */
static void prk_free_script_group(PrkScriptGroup* group) {
    for (size_t index = 0; index < group->case_count; ++index) {
        free(group->case_names[index]);
    }
    prk_release_native_group_result(&group->result);
    free(group->library);
    free(group->export_name);
    free(group);
}

/** @brief Copies @p text. @return The copy, or NULL when memory runs out. */
static char* prk_copy_group_text(const char* text) {
    const size_t size = strlen(text) + 1;
    char* const copy = (char*)malloc(size);
    if (copy != NULL) {
        memcpy(copy, text, size);
    }
    return copy;
}

PrkScriptGroup* prk_add_script_group(PrkScriptGroup** list, const char* library, const char* export_name,
                                     const char* const* case_names, size_t case_count, uint64_t timeout_ms,
                                     char* out_problem, size_t capacity) {
    size_t bad_index = 0;
    const char* const problem = library[0] == '\0'       ? "library must not be empty"
                                : export_name[0] == '\0' ? "export must not be empty"
                                                         : NULL;
    const char* const name_problem = prk_find_native_group_name_problem(case_names, case_count, &bad_index);
    if (problem != NULL) {
        (void)snprintf(out_problem, capacity, "%s", problem);
        return NULL;
    }
    if (name_problem != NULL) {
        (void)snprintf(out_problem, capacity, "%s (case %zu)", name_problem, bad_index + 1);
        return NULL;
    }
    PrkScriptGroup* const group = (PrkScriptGroup*)calloc(1, sizeof *group);
    int is_complete = group != NULL;
    if (group != NULL) {
        group->number = *list != NULL ? (*list)->number + 1 : 0;
        group->timeout_ms = timeout_ms;
        group->library = prk_copy_group_text(library);
        group->export_name = prk_copy_group_text(export_name);
        group->case_count = case_count;
        is_complete = group->library != NULL && group->export_name != NULL;
        for (size_t index = 0; index < case_count && is_complete; ++index) {
            group->case_names[index] = prk_copy_group_text(case_names[index]);
            is_complete = group->case_names[index] != NULL;
        }
    }
    if (!is_complete) {
        if (group != NULL) {
            prk_free_script_group(group);
        }
        (void)snprintf(out_problem, capacity, "%s", "out of memory");
        return NULL;
    }
    group->next = *list;
    *list = group;
    return group;
}

PrkScriptGroup* prk_find_script_group(PrkScriptGroup* list, uint32_t number) {
    while (list != NULL && list->number != number) {
        list = list->next;
    }
    return list;
}

uint32_t prk_get_script_group_number(const PrkScriptGroup* group) {
    return group->number;
}

const char* prk_get_script_group_case_name(const PrkScriptGroup* group, size_t index) {
    return group->case_names[index];
}

void prk_select_script_group_case(PrkScriptGroup* group, size_t index) {
    group->is_selected[index] = 1;
}

/** @brief Remembers why no case of the group has a result. */
static void prk_fail_script_group(PrkScriptGroup* group, const char* status, const char* message) {
    (void)snprintf(group->failure, sizeof group->failure,
                   "native group '%.100s' has no results, so every case in it fails: %s%s%s", group->export_name,
                   status, message[0] != '\0' ? ": " : "", message);
}

/** @brief Makes the one isolated call of the group for its selected cases. */
static void prk_call_script_group(PrkScriptGroup* group, const PrkScriptHost* host, uint64_t deadline_ms) {
    const char* selected[PRK_SCRIPT_GROUP_MAX_CASES];
    size_t count = 0;
    char runner_path[4096];
    for (size_t index = 0; index < group->case_count; ++index) {
        if (group->is_selected[index]) {
            selected[count++] = group->case_names[index];
        }
    }
    if (host->process_runner.spawn_process == NULL) {
        prk_fail_script_group(group, "process spawn is not available in this host", "");
        return;
    }
    if (!prk_find_running_executable_path(runner_path, sizeof runner_path)) {
        prk_fail_script_group(group, "cannot find the running executable for the isolated runner", "");
        return;
    }
    const uint64_t now =
        host->read_monotonic_milliseconds != NULL ? host->read_monotonic_milliseconds(host->host_state) : 0;
    const uint64_t timeout_ms = prk_cap_script_process_timeout_ms(
        group->timeout_ms != 0 ? group->timeout_ms : PRK_NATIVE_DEFAULT_TIMEOUT_MS, deadline_ms, now);
    const PrkStatus status = prk_call_native_group(host->process_runner, runner_path, group->library,
                                                   group->export_name, selected, count, timeout_ms, &group->result);
    if (status != PRK_STATUS_OK) {
        prk_fail_script_group(group, prk_get_status_name(status), "");
    } else if (group->result.status != PRK_NATIVE_GROUP_OK) {
        prk_fail_script_group(group, prk_get_native_group_status_name(&group->result), group->result.message);
    }
}

PrkScriptCallResult prk_run_script_group_case(PrkScriptGroup* group, size_t index, const PrkScriptHost* host,
                                              uint64_t deadline_ms, char* out_text, size_t capacity,
                                              int* out_has_result, uint32_t* out_assertion_count) {
    *out_has_result = 0;
    *out_assertion_count = 0;
    if (!group->is_finished) {
        group->is_finished = 1;
        prk_call_script_group(group, host, deadline_ms);
    }
    if (group->failure[0] != '\0') {
        (void)snprintf(out_text, capacity, "%s", group->failure);
        return PRK_SCRIPT_CALL_FAILED;
    }
    size_t slot = 0;
    for (size_t earlier = 0; earlier < index; ++earlier) {
        slot += group->is_selected[earlier] ? 1 : 0;
    }
    if (!group->is_selected[index] || slot >= group->result.case_count) {
        (void)snprintf(out_text, capacity, "%s", "the case was not part of the group's call");
        return PRK_SCRIPT_CALL_FAILED;
    }
    const PrkNativeGroupCaseResult* const result = &group->result.cases[slot];
    *out_has_result = 1;
    *out_assertion_count = result->assertion_count;
    if (result->outcome == PRK_NATIVE_GROUP_PASSED) {
        return PRK_SCRIPT_CALL_OK;
    }
    if (result->outcome == PRK_NATIVE_GROUP_SKIPPED) {
        (void)snprintf(out_text, capacity, "%s", result->message[0] != '\0' ? result->message : "skipped");
        return PRK_SCRIPT_CALL_SKIPPED;
    }
    (void)snprintf(out_text, capacity, "%s (assertions: %lu, failures: %lu)", result->message,
                   (unsigned long)result->assertion_count, (unsigned long)result->failure_count);
    return PRK_SCRIPT_CALL_FAILED;
}

void prk_release_script_groups(PrkScriptGroup** list) {
    while (*list != NULL) {
        PrkScriptGroup* const next = (*list)->next;
        prk_free_script_group(*list);
        *list = next;
    }
}
