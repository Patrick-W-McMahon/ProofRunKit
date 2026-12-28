/**
 * @file prk_native_internal.h
 * @brief Internal declarations shared by the native fixture modules (#136).
 */
#ifndef PROOFRUNKIT_PRK_NATIVE_INTERNAL_H
#define PROOFRUNKIT_PRK_NATIVE_INTERNAL_H

#include <stdio.h>

#include "proofrunkit/prk_native_fixture.h"
#include "proofrunkit/prk_native_group.h"

/** @brief Protocol header line. */
#define PRK_NATIVE_PROTOCOL_HEADER "PRKNF1"

/**
 * @brief Builds the request text for the isolated runner in memory (malloc'd; free it).
 * @return PRK_STATUS_OK or PRK_STATUS_OUT_OF_MEMORY.
 */
PrkStatus prk_build_native_request_text(const char* library, const char* export_name, const char* signature,
                                        const PrkNativeArgument* arguments, size_t argument_count, char** out_text,
                                        size_t* out_length);

/** @brief A decoded request. Owns its strings and argument buffers. */
typedef struct PrkNativeRequest {
    char* library;
    char* export_name;
    char* signature;
    PrkNativeArgument arguments[PRK_NATIVE_MAX_PARAMETERS + 1];
    unsigned char* argument_bytes[PRK_NATIVE_MAX_PARAMETERS + 1];
    size_t argument_count;
} PrkNativeRequest;

/** @brief Parses a request read from @p text. @return 1 on success. */
int prk_parse_native_request(const char* text, PrkNativeRequest* out_request);
/** @brief Releases a decoded request. */
void prk_release_native_request(PrkNativeRequest* request);

/** @brief Writes one response line block for @p result to @p out. */
void prk_write_native_response(FILE* out, const PrkNativeCallResult* result);
/** @brief Parses a response from @p text (which may be preceded by fixture output lines). @return 1 when found. */
int prk_parse_native_response(const char* text, size_t length, PrkNativeCallResult* out_result);

/**
 * @brief Loads @p library, finds @p export_name, checks arguments, calls the function, and fills @p out_result.
 *        Runs only inside the isolated runner.
 */
void prk_execute_native_fixture_call(const char* library, const char* export_name, const char* signature,
                                     const PrkNativeArgument* arguments, size_t argument_count,
                                     PrkNativeCallResult* out_result);

/** @brief Calls the symbol with the declared signature. @return 0, or -1 when the signature form is not dispatched. */
int prk_invoke_native_function(void* symbol, const PrkNativeSignature* signature, const PrkNativeArgument* arguments,
                               PrkNativeCallResult* out_result);

/**
 * @brief Checks a group receipt (prk_group.h) against the request, line by line and to the last byte.
 * @param text Receipt buffer. @param length Its size; the rest after the receipt must be NUL.
 * @param case_names Requested cases. @param case_count Entries, also in @p out_cases (zeroed by the caller).
 * @param out_cases Receives the results; only meaningful when this returns NULL. @param out_listed_count Listed cases.
 * @return NULL when the receipt is complete, else a static reason. Pure function.
 */
const char* prk_read_native_group_receipt(const char* text, size_t length, const char* const* case_names,
                                          size_t case_count, PrkNativeGroupCaseResult* out_cases,
                                          size_t* out_listed_count);

#if !defined(_WIN32)
#include <sys/types.h>
/** @brief Pure supervision decision; never signals or performs IO. */
typedef enum PrkNativeWatchObservation {
    PRK_NATIVE_WATCH_ALIVE,
    PRK_NATIVE_WATCH_GONE,
    PRK_NATIVE_WATCH_UNAVAILABLE
} PrkNativeWatchObservation;
PrkNativeWatchObservation prk_native_watch_observation(int poll_result, short revents, int parent_same);
/** @brief Explicit owned group signal target, or zero (no group signal). Never returns -1. */
pid_t prk_native_own_group_target(pid_t self, pid_t group);
/**
 * @brief Establish one watcher for the launcher-owned pipe and direct parent before any fixture runs.
 * @return 1 when watched, 0 when unavailable; does not return when the original response reader is already gone.
 */
int prk_start_native_parent_watch(void);
#endif

#endif /* PROOFRUNKIT_PRK_NATIVE_INTERNAL_H */
