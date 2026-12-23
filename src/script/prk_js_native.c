/**
 * @file prk_js_native.c
 * @brief prk.callNative for JavaScript test scripts (#136), the camelCase twin of prk.call_native in
 *        prk_lua_native.c.
 *
 *   const result = prk.callNative({library: './build/libfixture.so', export: 'fixture_add',
 *                                  signature: 'i32(i32, i32)', args: [2, 3], timeoutMs: 5000});
 *   result.ok, result.status, result.value, result.output, result.message, result.elapsedMs
 *
 * Every outcome is returned, never thrown (except malformed options); every status other than 'ok' is a failure.
 */
#include <stdlib.h>
#include <string.h>

#include "prk_js_internal.h"
#include "proofrunkit/prk_native_fixture.h"

/** @brief A raw JS argument and the C strings it borrows. */
typedef struct PrkJsNativeRawArgument {
    int is_string;
    int is_number;
    double number;
    const char* bytes;
    size_t byte_count;
} PrkJsNativeRawArgument;

/** @brief Reads an optional string property into a malloc-free borrowed C string. @return 0 or -1 with exception. */
static int prk_read_js_native_string(JSContext* context, JSValueConst options, const char* key, const char** out_text) {
    JSValue value = JS_GetPropertyStr(context, options, key);
    int status = 0;
    if (!JS_IsString(value)) {
        JS_ThrowTypeError(context, "prk.callNative: %s must be a string", key);
        status = -1;
    } else {
        *out_text = JS_ToCString(context, value);
        status = *out_text != NULL ? 0 : -1;
    }
    JS_FreeValue(context, value);
    return status;
}

/** @brief Reads the args array. @return Count, or -1 with an exception pending. */
static int prk_read_js_native_raw_arguments(JSContext* context, JSValueConst options, PrkJsNativeRawArgument* raw,
                                            size_t capacity) {
    JSValue array = JS_GetPropertyStr(context, options, "args");
    if (JS_IsUndefined(array) || JS_IsNull(array)) {
        JS_FreeValue(context, array);
        return 0;
    }
    if (!JS_IsArray(array)) {
        JS_FreeValue(context, array);
        JS_ThrowTypeError(context, "prk.callNative: args must be an array");
        return -1;
    }
    JSValue length_value = JS_GetPropertyStr(context, array, "length");
    uint32_t length = 0;
    JS_ToUint32(context, &length, length_value);
    JS_FreeValue(context, length_value);
    if (length > capacity) {
        JS_FreeValue(context, array);
        JS_ThrowRangeError(context, "prk.callNative: at most %d args are supported", (int)capacity);
        return -1;
    }
    for (uint32_t index = 0; index < length; ++index) {
        JSValue item = JS_GetPropertyUint32(context, array, index);
        PrkJsNativeRawArgument* const argument = &raw[index];
        memset(argument, 0, sizeof *argument);
        int bad = 0;
        if (JS_IsString(item)) {
            argument->is_string = 1;
            argument->bytes = JS_ToCStringLen(context, &argument->byte_count, item);
            bad = argument->bytes == NULL;
        } else if (JS_IsNumber(item)) {
            argument->is_number = 1;
            bad = JS_ToFloat64(context, &argument->number, item) != 0;
        } else {
            JS_ThrowTypeError(context, "prk.callNative: args[%u] must be a number or a string", index);
            bad = 1;
        }
        JS_FreeValue(context, item);
        if (bad) {
            JS_FreeValue(context, array);
            return -1;
        }
    }
    JS_FreeValue(context, array);
    return (int)length;
}

static void prk_release_js_native_raw_arguments(JSContext* context, PrkJsNativeRawArgument* raw, size_t count) {
    for (size_t index = 0; index < count; ++index) {
        if (raw[index].bytes != NULL) {
            JS_FreeCString(context, raw[index].bytes);
        }
    }
}

/** @brief Matches raw arguments to declared parameter types. @return NULL, else an error text. */
static const char* prk_match_js_native_arguments(const char* signature, const PrkJsNativeRawArgument* raw, size_t count,
                                                 PrkNativeArgument* out_arguments) {
    PrkNativeSignature parsed;
    const int is_parsed = prk_parse_native_signature(signature, &parsed, NULL);
    for (size_t index = 0; index < count; ++index) {
        PrkNativeArgument* const argument = &out_arguments[index];
        memset(argument, 0, sizeof *argument);
        const PrkNativeType declared =
            is_parsed && index < parsed.parameter_count ? parsed.parameter_types[index] : PRK_NATIVE_VOID;
        argument->type = declared;
        const int is_integer = raw[index].is_number && raw[index].number >= -9007199254740991.0 &&
                               raw[index].number <= 9007199254740991.0 &&
                               raw[index].number == (double)(int64_t)raw[index].number;
        if (declared == PRK_NATIVE_BYTES || declared == PRK_NATIVE_INOUT_BYTES) {
            if (!raw[index].is_string) {
                return "bytes and inout_bytes arguments must be strings";
            }
            argument->bytes = (const unsigned char*)raw[index].bytes;
            argument->byte_count = raw[index].byte_count;
        } else if (declared == PRK_NATIVE_F64) {
            if (!raw[index].is_number) {
                return "f64 arguments must be numbers";
            }
            argument->real = raw[index].number;
        } else if (declared == PRK_NATIVE_VOID && raw[index].is_string) {
            argument->type = PRK_NATIVE_BYTES;
            argument->bytes = (const unsigned char*)raw[index].bytes;
            argument->byte_count = raw[index].byte_count;
        } else {
            if (!is_integer) {
                return "i32, u32, and out_bytes arguments must be integers";
            }
            argument->integer = (int64_t)raw[index].number;
        }
    }
    return NULL;
}

static JSValue prk_make_js_native_result(JSContext* context, const PrkNativeCallResult* result) {
    JSValue object = JS_NewObject(context);
    if (JS_IsException(object)) {
        return object;
    }
    JS_SetPropertyStr(context, object, "ok", JS_NewBool(context, result->status == PRK_NATIVE_OK));
    JS_SetPropertyStr(context, object, "status",
                      JS_NewString(context, prk_get_native_call_status_name(result->status)));
    if (result->status == PRK_NATIVE_OK && result->return_type == PRK_NATIVE_F64) {
        JS_SetPropertyStr(context, object, "value", JS_NewFloat64(context, result->real_return));
    } else if (result->status == PRK_NATIVE_OK && result->return_type != PRK_NATIVE_VOID) {
        JS_SetPropertyStr(context, object, "value", JS_NewInt64(context, result->integer_return));
    }
    if (result->status == PRK_NATIVE_OK && result->output != NULL) {
        JS_SetPropertyStr(context, object, "output",
                          JS_NewStringLen(context, (const char*)result->output, result->output_length));
    }
    JS_SetPropertyStr(context, object, "message", JS_NewString(context, result->message));
    JS_SetPropertyStr(context, object, "elapsedMs", JS_NewInt64(context, (int64_t)result->elapsed_ms));
    return object;
}

/** @brief prk.callNative(options) -> result object. */
static JSValue prk_js_call_native(JSContext* context, JSValueConst this_value, int argc, JSValueConst* argv) {
    (void)this_value;
    const PrkJsScript* const script = prk_find_js_script(context);
    if (argc < 1 || !JS_IsObject(argv[0])) {
        return JS_ThrowTypeError(context, "prk.callNative(options) needs an options object");
    }
    if (script->host.process_runner.spawn_process == NULL) {
        return JS_ThrowTypeError(context, "prk.callNative: process spawn is not available in this host");
    }
    static const char* const known[] = {"library", "export", "signature", "args", "timeoutMs", NULL};
    if (prk_check_js_option_keys(context, argv[0], known, "prk.callNative") != 0) {
        return JS_EXCEPTION;
    }
    const char* library = NULL;
    const char* export_name = NULL;
    const char* signature = NULL;
    PrkJsNativeRawArgument raw[PRK_NATIVE_MAX_PARAMETERS + 1];
    PrkNativeArgument arguments[PRK_NATIVE_MAX_PARAMETERS + 1];
    memset(raw, 0, sizeof raw);
    int count = 0;
    JSValue answer = JS_EXCEPTION;
    uint64_t timeout_ms = 0;
    if (prk_read_js_native_string(context, argv[0], "library", &library) != 0 ||
        prk_read_js_native_string(context, argv[0], "export", &export_name) != 0 ||
        prk_read_js_native_string(context, argv[0], "signature", &signature) != 0) {
        goto cleanup;
    }
    count = prk_read_js_native_raw_arguments(context, argv[0], raw, PRK_NATIVE_MAX_PARAMETERS + 1);
    if (count < 0) {
        /* The reader may have converted earlier arguments; raw was zero-initialized. */
        count = PRK_NATIVE_MAX_PARAMETERS + 1;
        goto cleanup;
    }
    {
        const char* const problem = prk_match_js_native_arguments(signature, raw, (size_t)count, arguments);
        if (problem != NULL) {
            JS_ThrowTypeError(context, "prk.callNative: %s", problem);
            goto cleanup;
        }
    }
    {
        JSValue timeout = JS_GetPropertyStr(context, argv[0], "timeoutMs");
        int bad = 0;
        if (!JS_IsUndefined(timeout)) {
            double number = 0.0;
            if (!JS_IsNumber(timeout) || JS_ToFloat64(context, &number, timeout) != 0 || !(number >= 1 && number <= 9007199254740991.0) ||
                number != (double)(int64_t)number) {
                JS_ThrowTypeError(context, "prk.callNative: timeoutMs must be a positive integer");
                bad = 1;
            } else {
                timeout_ms = (uint64_t)number;
            }
        }
        JS_FreeValue(context, timeout);
        if (bad) {
            goto cleanup;
        }
    }
    {
        const uint64_t now = script->host.read_monotonic_milliseconds != NULL
                                 ? script->host.read_monotonic_milliseconds(script->host.host_state)
                                 : 0;
        timeout_ms = prk_cap_script_process_timeout_ms(timeout_ms != 0 ? timeout_ms : PRK_NATIVE_DEFAULT_TIMEOUT_MS,
                                                       script->deadline_ms, now);
        char runner_path[4096];
        if (!prk_find_running_executable_path(runner_path, sizeof runner_path)) {
            JS_ThrowInternalError(context,
                                  "prk.callNative: cannot find the running executable for the isolated runner");
            goto cleanup;
        }
        PrkNativeCallResult result;
        memset(&result, 0, sizeof result);
        const PrkStatus status = prk_call_native_fixture(script->host.process_runner, runner_path, library, export_name,
                                                         signature, arguments, (size_t)count, timeout_ms, &result);
        if (status != PRK_STATUS_OK) {
            prk_release_native_call_result(&result);
            JS_ThrowInternalError(context, "prk.callNative: %s", prk_get_status_name(status));
            goto cleanup;
        }
        answer = prk_make_js_native_result(context, &result);
        prk_release_native_call_result(&result);
    }
cleanup:
    JS_FreeCString(context, library);
    JS_FreeCString(context, export_name);
    JS_FreeCString(context, signature);
    prk_release_js_native_raw_arguments(context, raw, (size_t)count);
    return answer;
}

int prk_add_js_native_api(JSContext* context, JSValueConst prk) {
    JSValue function = JS_NewCFunction(context, &prk_js_call_native, "callNative", 1);
    if (JS_IsException(function)) {
        return -1;
    }
    return JS_SetPropertyStr(context, prk, "callNative", function) < 0 ? -1 : 0;
}
