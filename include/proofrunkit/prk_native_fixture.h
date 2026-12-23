/**
 * @file prk_native_fixture.h
 * @brief Native library fixtures (#136): Lua and JavaScript tests call declared functions of a test-owned shared
 *        library through an isolated runner, so assertions live in scripts and no per-suite executable is built.
 *
 * A script calls prk.call_native / prk.callNative with an explicit fixture path, an export name, a signature
 * string, and the arguments. ProofRunKit starts itself again as the isolated fixture runner
 * ("proofrunkit --internal-native-fixture"), sends the request on the runner's standard input, and reads one
 * response line from its standard output. The fixture is loaded only inside that runner process, never into
 * ProofRunKit's own process, so a fixture crash or hang ends only the runner and is reported as a failure.
 *
 * Signature grammar (spaces ignored): RETURN "(" [PARAM {"," PARAM}] ")"
 *   RETURN = void | i32 | u32 | f64
 *   PARAM  = i32 | u32 | f64 | bytes | out_bytes | inout_bytes      (at most 3 parameters)
 * C ABI mapping, all with the platform default C calling convention (cdecl):
 *   i32 -> int32_t, u32 -> uint32_t, f64 -> double
 *   bytes       -> const uint8_t* data, int32_t length      (input; script passes a string)
 *   out_bytes   -> uint8_t* buffer, int32_t capacity        (zeroed buffer; script passes the capacity)
 *   inout_bytes -> uint8_t* buffer, int32_t length          (script passes the initial bytes)
 * Each buffer is limited to 65536 bytes. The returned buffers of out_bytes and inout_bytes parameters are
 * concatenated, in parameter order, into the result's output.
 */
#ifndef PROOFRUNKIT_PRK_NATIVE_FIXTURE_H
#define PROOFRUNKIT_PRK_NATIVE_FIXTURE_H

#include <stddef.h>
#include <stdint.h>

#include "proofrunkit/prk.h"
#include "proofrunkit/prk_process.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief First argument that turns proofrunkit into the isolated fixture runner. */
#define PRK_NATIVE_FIXTURE_RUNNER_ARGUMENT "--internal-native-fixture"
/** @brief Largest number of parameters a declared signature may have. */
#define PRK_NATIVE_MAX_PARAMETERS 3
/** @brief Largest buffer a bytes, out_bytes, or inout_bytes parameter may use. */
#define PRK_NATIVE_MAX_BUFFER_BYTES ((size_t)65536)
/** @brief Default time limit for one isolated call. */
#define PRK_NATIVE_DEFAULT_TIMEOUT_MS ((uint64_t)10000)

/** @brief A type in a declared signature. */
typedef enum PrkNativeType {
    PRK_NATIVE_VOID = 0,
    PRK_NATIVE_I32 = 1,
    PRK_NATIVE_U32 = 2,
    PRK_NATIVE_F64 = 3,
    PRK_NATIVE_BYTES = 4,
    PRK_NATIVE_OUT_BYTES = 5,
    PRK_NATIVE_INOUT_BYTES = 6
} PrkNativeType;

/** @brief A parsed signature. */
typedef struct PrkNativeSignature {
    PrkNativeType return_type;                                /**< void, i32, u32, or f64. */
    PrkNativeType parameter_types[PRK_NATIVE_MAX_PARAMETERS]; /**< Parameter types in order. */
    size_t parameter_count;                                   /**< Used entries in @p parameter_types. */
} PrkNativeSignature;

/** @brief One argument value supplied by a script. */
typedef struct PrkNativeArgument {
    PrkNativeType type;         /**< i32, u32, f64, bytes, out_bytes, or inout_bytes. */
    int64_t integer;            /**< i32 / u32 value; out_bytes capacity. */
    double real;                /**< f64 value. */
    const unsigned char* bytes; /**< bytes / inout_bytes content; borrowed. */
    size_t byte_count;          /**< Bytes in @p bytes. */
} PrkNativeArgument;

/** @brief How an isolated native call ended. Every value except OK is a failure, never a pass. */
typedef enum PrkNativeCallStatus {
    PRK_NATIVE_OK = 0,                    /**< The function ran and returned. */
    PRK_NATIVE_MISSING_FIXTURE = 1,       /**< The fixture file does not exist. */
    PRK_NATIVE_FIXTURE_LOAD_FAILED = 2,   /**< The fixture exists but could not be loaded as a library. */
    PRK_NATIVE_MISSING_EXPORT = 3,        /**< The fixture does not export the declared name. */
    PRK_NATIVE_UNSUPPORTED_SIGNATURE = 4, /**< The signature or export name is outside the declared grammar. */
    PRK_NATIVE_ARGUMENT_MISMATCH = 5,     /**< The arguments do not match the declared signature. */
    PRK_NATIVE_INVALID_FIXTURE_PATH = 6,  /**< The path is not an explicit file path (bare library names rejected). */
    PRK_NATIVE_TIMED_OUT = 7,             /**< The runner did not finish within the timeout and was killed. */
    PRK_NATIVE_CRASHED = 8,               /**< The runner died without a response (fixture crash). */
    PRK_NATIVE_RUNNER_FAILED = 9          /**< The runner could not be started or answered with a broken protocol. */
} PrkNativeCallStatus;

/** @brief Result of one isolated native call. Free owned buffers with prk_release_native_call_result(). */
typedef struct PrkNativeCallResult {
    PrkNativeCallStatus status; /**< How the call ended. */
    PrkNativeType return_type;  /**< Type of @p integer_return / @p real_return when status is OK. */
    int64_t integer_return;     /**< i32 / u32 return value. */
    double real_return;         /**< f64 return value. */
    unsigned char* output;      /**< Returned buffer bytes (malloc'd), or NULL. */
    size_t output_length;       /**< Bytes in @p output. */
    char message[512];          /**< Human-readable detail, "" when there is none. */
    uint64_t elapsed_ms;        /**< Wall-clock time of the isolated call. */
} PrkNativeCallResult;

/**
 * @brief Parses a declared signature string.
 * @param text Signature, e.g. "i32(i32, inout_bytes)". @param out_signature Receives the parsed signature.
 * @param out_problem Receives the reason when parsing fails; may be NULL.
 * @return 1 when the signature is supported, else 0. Pure function.
 */
int prk_parse_native_signature(const char* text, PrkNativeSignature* out_signature, const char** out_problem);

/**
 * @brief Reports whether @p name is a plain C identifier (the only export names accepted).
 * @param name Export name. @return 1 or 0. Pure function.
 */
int prk_is_native_export_name_valid(const char* name);

/**
 * @brief Reports whether @p path names a fixture file explicitly (contains a '/' or '\\'), so no system
 *        library search can pick an unrelated library.
 * @param path Fixture path. @return 1 or 0. Pure function.
 */
int prk_is_native_fixture_path_explicit(const char* path);

/**
 * @brief Checks that @p arguments match @p signature in count, types, ranges, and buffer sizes.
 * @param signature Parsed signature. @param arguments Arguments. @param argument_count Number of arguments.
 * @param out_problem Receives the reason on failure; may be NULL.
 * @return 1 when they match, else 0. Pure function.
 */
int prk_do_native_arguments_match(const PrkNativeSignature* signature, const PrkNativeArgument* arguments,
                                  size_t argument_count, const char** out_problem);

/**
 * @brief Returns the script/protocol name of a call status, e.g. "missing_export".
 * @param status Status. @return A static string. Pure function.
 */
const char* prk_get_native_call_status_name(PrkNativeCallStatus status);

/**
 * @brief Returns the name of a native type, e.g. "inout_bytes".
 * @param type Type. @return A static string. Pure function.
 */
const char* prk_get_native_type_name(PrkNativeType type);

/**
 * @brief Classifies how the isolated runner ended when it produced no usable response.
 * @param process_outcome Outcome reported by the process layer.
 * @param exit_code Exit code when the runner exited.
 * @return TIMED_OUT, CRASHED, or RUNNER_FAILED. Pure function.
 */
PrkNativeCallStatus prk_classify_native_runner_end(PrkProcessOutcome process_outcome, int exit_code);

/**
 * @brief Runs one isolated native call: validates the request, starts the runner, and decodes its response.
 * @param runner The process runner to start the isolated runner with.
 * @param runner_executable Path of the running proofrunkit (or self-test) executable.
 * @param library Fixture path. @param export_name Export name. @param signature Signature text.
 * @param arguments Arguments. @param argument_count Number of arguments.
 * @param timeout_ms Time limit; 0 selects PRK_NATIVE_DEFAULT_TIMEOUT_MS.
 * @param out_result Receives the result; release with prk_release_native_call_result().
 * @return PRK_STATUS_OK when @p out_result is filled (including failures), or an argument/memory error.
 *         Side effects: may start and wait for the isolated runner process.
 */
PrkStatus prk_call_native_fixture(PrkProcessRunner runner, const char* runner_executable, const char* library,
                                  const char* export_name, const char* signature, const PrkNativeArgument* arguments,
                                  size_t argument_count, uint64_t timeout_ms, PrkNativeCallResult* out_result);

/** @brief Releases buffers owned by @p result. @param result Result to clear; may be NULL. */
void prk_release_native_call_result(PrkNativeCallResult* result);

/**
 * @brief Copies the path of the running executable into @p out_path.
 * @return 1 on success, else 0. Side effects: asks the operating system.
 */
int prk_find_running_executable_path(char* out_path, size_t capacity);

/**
 * @brief Runs the isolated fixture runner: reads one request from stdin, calls the fixture, writes one response.
 * @return Process exit code (0 when a response was written). Side effects: loads a library, reads stdin, writes stdout.
 */
int prk_run_native_fixture_runner(void);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* PROOFRUNKIT_PRK_NATIVE_FIXTURE_H */
